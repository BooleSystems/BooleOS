# Networking (Phase 24)

Status: 24-A (raw e1000 driver), 24-B (ARP) and 24-C (IPv4, ICMP echo, `ping`) are done and validated in QEMU by the `net_ping_out`, `net_ping_in` and `net_malformed` harness cases (`docs/testing.md`). The guest answers ping and can ping. Userland reaches the stack through one syscall, `SYS_ICMP_ECHO` (44; `SYS_PING`, 37, until it was removed at the 1.0 freeze), and one shell command, `ping <a.b.c.d>`.

## Layers

```
user/shell.c        ping <ip>: 4 requests, one line each, summary     (24-C)
SYS_ICMP_ECHO (44)  icmp_ping(): posts the request, sleeps            (24-C, 29)
kernel/net/icmp.c   echo reply to anyone, echo request state machine  (24-C)
kernel/net/ip.c     IPv4 receive checks, next hop, send               (24-C)
kernel/net/arp.c    ARP: cache, lookup, who-has, responder            (24-B)
kernel/net/net.c    config, big-endian helpers, checksum, dispatch    (24-B)
kernel/drivers/e1000.c   raw frames in and out                        (24-A)
```

`net_service()` runs once per pass of the kmain idle loop: `net_poll()` drains up to 16 frames from `e1000_poll_rx()` and hands each to `net_input()`, which dispatches on the ethertype (`0x0806` to `arp_input()`, `0x0800` to `ip_input()`, anything else is dropped), then `icmp_service()` moves the pending ping along. There are no interrupts: the e1000 IRQ stays masked.

## The e1000 driver (24-A)

`kernel/drivers/e1000.c/h` drives the Intel 82540EM (PCI `8086:100E`), the NIC QEMU's `pc` machine adds by default at `00:03.0`. Supported IDs live in the `e1000_ids[]` table at the top of the file; another 8254x part is one more line there.

`kmain` calls `e1000_init()` right after the PCI scan and before the ramfs and the shell. Without a card it prints `[NET] no e1000 found` and the boot goes on. Init:

1. Finds the card with `pci_find_device()`, checks that BAR0 is a 32-bit memory BAR of at least 128 KB above `0x10000000` (`pci_bar_size()`).
2. Sets Memory Space and Bus Master in the PCI command register, keeping the other bits. Without Bus Master the card cannot read or write the rings by DMA and nothing ever moves.
3. Maps the 128 KB register window into the kernel directory at virtual == physical, with `VMM_PCD | VMM_PWT` (uncached) and no `VMM_USER`.
4. Masks every interrupt (`IMC = 0xFFFFFFFF`), sets `CTRL.RST`, waits for it to clear, masks again and reads `ICR` to clear it.
5. Reads the MAC from `RAL0`/`RAH0`; if `RAH0.AV` is clear, reads EEPROM words 0–2 through `EERD` and writes them into `RAL0`/`RAH0`.
6. Clears the multicast table, sets `CTRL.SLU` (and `ASDE`), clears `LRST`/`PHY_RST`/`ILOS`/`VME`.
7. Sets up the rings (below), then waits for `STATUS.LU`. A link that stays down is reported (`link down`) but the driver stays usable.

Every wait has a timeout in PIT ticks and a spin cap, so even a stopped timer cannot hang the boot (the Safe Mode failed-boot counter would count a hang as a failed boot). Any init failure prints `[NET] e1000: init failed, continuing without network: <reason>`, turns RX/TX off, writes the PCI command register back to its value before init (Bus Master off again), gives back every page it took and unmaps the registers. Checked in QEMU by forcing a failure right after the register mapping: the command register read 263 (Bus Master on) before the unwind and 259 (the value SeaBIOS left) after, the boot reached the shell, and `ping` answered `no network card`. Memory Space was already on from the firmware, so QEMU keeps showing BAR0 mapped.

### Rings and buffers

- 16 RX and 16 TX descriptors, 16 bytes each, one zeroed PMM page per ring (aligned, and inside one page).
- 16 RX buffers of 2048 bytes (8 PMM pages, two buffers per page) and one 2048-byte TX buffer (one page).
- The ring and buffer frames come from `pmm_alloc_page_low()`, below 8 MB, inside the identity map, so the address the kernel writes through is the bus address handed to the card. The high halves (`RDBAH`, `TDBAH`, descriptor bits 63:32) are 0.
- `RCTL = EN | BAM | SECRC`, buffer size 2048, no promiscuous mode. `RDH = 0`, `RDT = 15`: the card owns every descriptor but one.
- `TCTL = EN | PSP | CT 0x10 | COLD 0x40`, `TIPG = 0x0060200A`. Every TX descriptor points at the single TX buffer.
- Descriptors are read and written as four 32-bit words at fixed offsets. No struct is laid over hardware memory.

The driver keeps 11 PMM pages (44 KB) for as long as the system runs. The free PMM count after boot drops by that much: from 3804 KB to 3760 KB, measured with `mem` on the 24-B build.

### Internal API

- `e1000_send(frame, len)`: `len` must be 14..1514 (no FCS; the card appends it and pads short frames). Copies the frame into the TX buffer, sets `EOP | IFCS | RS`, advances `TDT` and waits up to 10 ticks for `DD`. Returns 0 or -1.
- `e1000_poll_rx(out, max)`: returns the length of the next received frame (FCS stripped), 0 if nothing is waiting, -1 if the frame was split, flagged with an error, or longer than `max` (it is dropped). The descriptor goes back to the card in every case (status cleared, `RDT` moved onto it).
- `e1000_ready()`, `e1000_get_mac()`, `e1000_tx_count()`, `e1000_rx_enable_tick()` (tick of the `RCTL.EN` write), `e1000_rx_diag()`.

### Concurrency

See "Concurrency (24-C)" below: the whole stack, this driver included, runs in one context and needs no lock.

### One TX buffer

Every TX descriptor points at the single TX buffer. `e1000_send()` waits for the frame's `DD`, but it can give up after 10 ticks while the card still owns the descriptor. The next send therefore checks the descriptor before the tail (the last one handed to the card) and returns -1 if it has no `DD` yet, instead of overwriting the buffer under the card. Every descriptor starts with `DD` set, so the first send passes. `e1000_tx_count()` counts frames handed to the card.

## Network configuration

`net_config` (`kernel/net/net.h`) holds our IP 10.0.2.15, netmask 255.255.255.0 and gateway 10.0.2.2, the defaults of QEMU's user-mode network, plus the MAC copied from the driver by `net_init()`. No DHCP. IPv4 addresses are `uint32_t` in host order (`NET_IP(10,0,2,15)`); `net_get_be16/32()` and `net_put_be16/32()` move them in and out of frames. No struct is laid over a frame.

## ARP (24-B)

- **Cache:** 8 static entries `{ip, mac, tick, valid}`. An entry is fresh for 6000 ticks (60 s). A new address refreshes its own entry, else takes a free or expired one, else replaces the oldest.
- **`arp_lookup(ip, mac)`:** cache only. Returns 0 with the MAC for a fresh entry, -1 otherwise. Sends nothing.
- **`arp_request(ip)`:** broadcasts "who-has ip, tell 10.0.2.15" once. The caller waits for the cache to fill: ICMP retries every `ARP_WAIT_TICKS` (50 ticks, 500 ms), up to `ARP_TRIES` (3) requests. Until 24-C, `arp_resolve()` did the waiting itself by spinning on `net_poll()`. A spin cannot run inside a syscall without holding the CPU, so 24-C split it in two and moved the waiting into the ping state machine below.
- **`arp_input(frame, len)`:** needs `len >= 42`, hardware type 1, protocol type 0x0800, hlen 6, plen 4, and ignores anything else. Only the 28 ARP bytes after the Ethernet header are read; slirp pads its frames to 60–64 bytes and the padding is never looked at. A request whose target IP is ours: the sender goes into the cache and a unicast reply goes to the sender's MAC. A reply: the sender goes into the cache, unless its IP is 0.0.0.0.
- Frames are built in one static 42-byte buffer. `e1000_send()` copies it into the card's TX buffer before returning, so it can be reused right away.

### The boot self-test (removed in 24-C)

24-B ran `net_boot_selftest()` from kmain: wait out QEMU's RX hold, resolve 10.0.2.2 twice (the second time from the cache), feed a synthetic who-has to `net_input()`. It cost about 1.2 s of boot time. `ping` now covers the same path on demand, and the `net_ping_out` and `net_ping_in` cases check it on the wire, so 24-C removed it and the boot no longer waits on the network.

Two things it found still matter:

- `timer_poll_delay_ms()` (`kernel/timer.c`) counted one PIT counter wrap as one 10 ms period, but `timer_init()` runs channel 0 in mode 3, where the counter wraps twice per period, so every wait lasted half as long as written. It now counts two wraps per period.
- `e1000_rx_diag()` prints, on the serial port only, `[NET] diag: RCTL=... RDLEN=... RDH=... RDT=... RDBAL=... STATUS=... RAL0=... RAH0=... D0STA=... D0LEN=... next=... GPRC=... MPC=... RNBC=...`: the RX registers, the status and length of descriptor 0, the next descriptor the driver expects, and the card's good-packets-received, missed-packets and no-buffer counters (clear-on-read, read once each). GPRC > 0 means the card took a frame; RNBC or MPC > 0 means it had no buffer; all zero means the frame was filtered or never reached the card. A ping that gets no ARP answer prints it.

### 24-A history: the receive window

The first QEMU run of 24-A saw the ARP reply in the pcap 26 µs after the request while the driver's self-test reported none, with every RX setting checked and correct. The self-test wait was too short: it also stopped after 10M fast polls, and QEMU's e1000 model holds received frames for about one second of virtual time after each `RCTL` write (`flush_queue_timer` in QEMU's `hw/net/e1000.c`) and only then delivers them. With a 300-tick wait the reply arrived, about 1 s into the wait. 24-B moved the self-test from the driver into `kernel/net/net.c`, and 24-C removed it. The hold still applies: a ping typed in the first second after boot may need a second who-has, which the `net_ping_out` case allows (up to 3).

## Concurrency (24-C)

The 24-C plan offered two designs: (A) polling from the idle loop and from the ping wait, or (B) the e1000 RX interrupt, with the handler only setting a flag and the work done outside IRQ context, plus `irq_save()`/`irq_restore()` around everything shared between syscall, idle and handler. It recommended B. 24-C implements a variant of A, because in this kernel the idle loop is already a context that never interleaves with a process. A needs no lock at all there, and B would add an IRQ handler and a hand-off for a latency gain the shell cannot see.

**The network context.** Every function in `kernel/net/` and every e1000 send or receive runs in one place: `net_service()`, called by the kmain idle loop right after `scheduler_run_once()` returns. At that point there is no current process, and the timer only preempts a process that is RUNNING (`kernel/timer.c`), so the idle loop is never preempted into one. No IRQ handler and no syscall calls into the stack. Two pieces of stack code therefore never interleave, and the ring indexes, the TX buffer, the ARP cache and the static frame buffers need no guard.

**The one crossing.** A process asks for a ping through `SYS_ICMP_ECHO`, and the only data shared between the two contexts is one `volatile` state block in `kernel/net/icmp.c`. `icmp_ping()` (process context) does three things, each inside `irq_save()`/`irq_restore()` so neither the timer nor the idle loop can run in the middle:

1. post the request (`QUEUED`), or return -4 if another ping holds the block;
2. read the state once per tick, sleeping with `scheduler_sleep_current(1)` in between, never spinning;
3. take the result when the state is `DONE`, or give up and set it back to `IDLE` on timeout.

`icmp_service()` and `icmp_input()` (network context) do the rest: next hop, ARP lookup and who-has, the echo request, matching the reply. A reply that arrives after the process gave up finds the block `IDLE` and is dropped.

**Waking.** The network context wakes no process: the ping caller sleeps one tick at a time and checks. The idle loop rule from `docs/scheduler.md` (check the run queue with interrupts off, then `sti; hlt` adjacent) is untouched, since `net_service()` runs before the `cli`.

**Latency.** With nothing READY, `hlt` lasts until the next IRQ, at most one tick, so a received frame waits at most 10 ms. With a process keeping the CPU busy, the idle loop runs between its time slices, so a frame can wait up to one slice (`PREEMPT_TICKS`, 100 ms). Turning on the RX interrupt would cut that and would then need option B's hand-off ("Limits" below).

**A killed caller.** If the process is killed while it sleeps in `SYS_ICMP_ECHO`, nobody sets the block back to `IDLE`. Each request records a deadline (start + `ARP_TRIES * ARP_WAIT_TICKS` + timeout + 10 ticks, the longest a ping can legitimately take). Past it, the next `icmp_ping()` takes the block over.

## IPv4 (24-C)

`kernel/net/ip.c` reads every field by explicit offset through the big-endian helpers, with no struct over the frame. `ip_input()` drops the packet silently, in this order, when:

1. the frame is shorter than 34 bytes (Ethernet + minimal IPv4 header);
2. the version is not 4;
3. IHL is below 5. Options (IHL above 5) are accepted and skipped, never read;
4. the total length is below the header length or above what the frame holds. Ethernet padding past the total length is ignored;
5. the header checksum (RFC 1071, `net_checksum()`) is wrong;
6. it is a fragment (MF set or a non-zero offset). Fragments are dropped, not reassembled;
7. the destination is not 10.0.2.15. Broadcast is not answered.

Protocol 1 goes to `icmp_input()` with the source MAC, the source IP and the payload; any other protocol is dropped. No ICMP error is ever sent back.

Sending: `ip_next_hop(dst)` is `dst` itself inside 10.0.2.0/24, otherwise the gateway 10.0.2.2. `ip_send_to(mac, dst, proto, payload, len)` builds the frame in one static buffer: version 4, IHL 5, TOS 0, an identification that goes up by one per packet, flags and offset 0 (it never fragments: a payload above 1480 bytes is refused with -1), TTL 64, the header checksum. `ip_send()` does the same after an `arp_lookup()` and returns -2 on a cache miss; nothing calls it yet.

## ICMP and ping (24-C)

`icmp_input()` needs at least the 8-byte header, a valid ICMP checksum over the whole message and code 0. Then:

- **Echo request (type 8):** copies the message, sets type 0, recomputes the checksum and sends it back to the source IP at the source MAC (no ARP lookup: the request just gave us the MAC). Id, seq and payload are kept, so replies to 0 to 1472 data bytes work.
- **Echo reply (type 0):** completes the pending ping only if it is waiting (`SENT`), the source is the pinged address, the id is `PING_ID` (`0x424F`, "BO"), the seq matches, and the 32 data bytes are the ones sent (`'a'` to `'z'`, then `'a'` again). Anything else is dropped.
- Any other type is dropped.

The pending ping moves `IDLE → QUEUED → RESOLVING → SENT → DONE` (`RESOLVING` is skipped on an ARP cache hit). `icmp_ping(dst, seq, timeout)` returns the RTT in ticks (0 when the reply came within the same tick), or a negative code:

| code | meaning | shell prints |
|---|---|---|
| -1 | no network card | `ping: no network card` |
| -2 | no ARP answer from the next hop after 3 who-has (prints the diag line on serial) | `ping: no ARP reply from the next hop` |
| -3 | no reply within the timeout | `Request timed out: seq=N` |
| -4 | another ping is pending | `ping: another ping is in progress` |
| -5 | the send failed | `ping: send failed` |

The timeout is in ticks: 0 means the default 100 (1 s), and anything above 1000 is capped at 1000. `ping <a.b.c.d>` in the shell (strict dotted quad, `user/shell.c`) sends seq 1 to 4 back to back with the default timeout, prints `Reply from A: seq=N time=T ms` (`<10 ms` for 0 ticks) or the timeout line, stops at the first -1, -2, -4 or -5, and ends with `Packets: S sent, R received`. The RTT has the PIT's 10 ms resolution. Under QEMU's slirp a reply from 10.0.2.2 reads `time=10 ms`, which is the one-tick wait of the idle loop, not the network.

## Memory use

The driver keeps 11 PMM pages (44 KB) from boot on: two descriptor rings, 8 pages of RX buffers and one TX buffer. Everything above the driver uses static buffers only (one ARP frame, one IPv4 frame, one ICMP message, the ping block, the 8-entry cache) and allocates nothing. Measured in QEMU with 24-C (`mem` in the shell): 3756 KB free after boot, and still 3756 KB after three successful pings and one that got no ARP answer. The 4 KB below the 24-B build's 3760 KB is not the stack: the kernel image sits in the reserved 1 to 4 MB region either way. It is the shell. The `ping` code took `shell.elf` from 10642 to 12290 bytes, 2 bytes past three pages, so `exec` gives the shell a fourth page.

## Kernel mappings above 8 MB

The e1000 register window is mapped with `vmm_map_mmio()` into the kernel's device window (`0xE4000000`–`0xE8000000`, docs/memory.md "Address space"). Since 0.27 the page tables of that window are made in `vmm_init()` and shared by every page directory, so a device mapping made at any time reaches every process. Before 0.27 the window was mapped at its physical address and only a mapping made before the first `exec()` reached every process.

## Limits

Known and left for later phases:

- **One ping at a time.** A second caller gets -4 until the first finishes or its deadline passes. Enough for the shell; a second network user (UDP, TCP) needs a request queue (`kernel/net/icmp.c`).
- **Latency.** The RTT has the PIT's 10 ms resolution, and the idle loop reads a received frame up to one tick late, or up to one 100 ms time slice while a process keeps the CPU busy. `ping` prints `<10 ms` for a reply inside the same tick. The e1000 IRQ stays masked; turning it on would cut the latency but needs a hand-off from the IRQ to the network code, which runs only in the idle loop.
- **IPv4 subset.** No ICMP errors are sent (no "destination unreachable" for an unknown protocol), fragments are dropped rather than reassembled, and IPv4 options are skipped, never read (`kernel/net/ip.c`).
- **Late kernel mappings.** See "Kernel mappings above 8 MB" above.
- **QEMU's receive hold.** QEMU's e1000 holds received frames for about 1 s after `RCTL` is written, so a ping typed within a second of boot may need a second who-has.

## Running with the network

- `make run`: no network option, so QEMU adds its default NIC, an e1000 on a user-mode backend. The driver finds it there too.
- `make run-net`: the same e1000 given explicitly (`-netdev user,id=n0 -device e1000,netdev=n0`) plus `-object filter-dump,...,file=../build/net.pcap`. Type `ping 10.0.2.2` and read the dump with `tcpdump -nn -e -r ../build/net.pcap`: one who-has 10.0.2.2 (two if typed within a second of boot), slirp's reply, then four echo request/reply pairs.
- The harness cases `net_ping_in` and `net_malformed` use a `dgram` socket backend instead of slirp, so the test itself is the other end of the wire and can inject hand-built frames (`docs/testing.md`).

## Things that bite

- **Uncached MMIO.** The register window is mapped `PCD | PWT`; a cached mapping can return stale register values and delay writes.
- **The PDE has to exist before the first process.** Process directories copy the kernel PDEs present when they are created ([memory.md](memory.md)), so the mapping is made at boot. A kernel PDE added later would reach no existing process.
- **Bus Master.** Memory Space alone lets the CPU reach the registers; the card still cannot DMA the rings without Bus Master.
- **EERD done bit.** The 82540EM reports done in bit 4; some later parts use bit 1. Adding such a part to `e1000_ids[]` needs that handled.
- **`fork()` and kernel PDEs.** Before 24-A, `process_fork()` treated every PDE from 2 up as user memory; with the MMIO PDE copied into every directory it would have tried to share MMIO frames and failed every fork. It now skips PDEs without `VMM_USER`.

## Relevant files

```
kernel/drivers/e1000.c/h   driver, rings, send/poll, RX diag line, init unwind
kernel/net/net.c/h         config, big-endian helpers, checksum, net_service/net_poll/net_input
kernel/net/arp.c/h         ARP cache, arp_lookup, arp_request, arp_input
kernel/net/ip.c/h          IPv4 checks, next hop, ip_send_to
kernel/net/icmp.c/h        echo reply, ping state machine, icmp_ping
kernel/syscall.c/h         SYS_ICMP_ECHO (44)
kernel/main.c              net_service() in the idle loop
user/shell.c               ping command
kernel/drivers/pci.c/h     config writes, BAR sizing
arch/x86/vmm.c             kernel PDEs copied into every new directory
tools/Makefile             run-net target
tools/test/netpkt.py       frame builders and parsers for the net_* cases
```
