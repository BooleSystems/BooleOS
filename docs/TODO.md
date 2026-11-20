# Documentation TODO

Minimal trail of documentation still owed for work done on the `nightly`
branch. Whenever a relevant code change lands without its full write-up,
leave a one-line stub here instead of leaving no trace, for example:

- `WIP: document <feature> (files: X, Y, Z)`
- `TODO later doc. Related files: ...`

The stubs do not need to be complete at every commit. They are resolved
during the final polish of each version, before `nightly` is merged into
`main`: write the real description into the relevant `docs/<subject>.md`,
then delete the stub from this file. This file should be empty (headers
only) whenever a version is closed.

## Pending

Known, intermittent, NOT blocking any phase:

- TODO later (now measured, see "Measured by the headless harness" below):
  `probe()` in `kernel/drivers/ata.c` occasionally reports "no disk"
  at boot (seen in 17-B, in a Phase 20 test session, never reproduced on demand:
  9 cycles in 17-C and a 6-boot crash/reboot session in Phase 20 all showed
  `bsy cleared` in 1-2 ticks and status `0x58` after IDENTIFY). The temporary
  serial-only trace `TEMP-DEBUG(ata-probe)` (`[ATADBG]` lines, with its `dbg_*`
  helpers, in `kernel/drivers/ata.c`) is deliberately LEFT in the kernel to catch
  the next occurrence: when it happens, keep the serial log of that boot and of the
  one before it, look at `altstatus BEFORE soft reset` and the step that failed,
  fix the cause, then REMOVE the trace. Related files: kernel/drivers/ata.c.

Measured by the headless harness (`make test`, docs/testing.md), 2026-11-20:

- TODO: ATA lost wakeup. Headless (`-display none`), `run selftest` takes
  ~143 s instead of a few seconds, advancing in steps of ~2.7 s (2.7, 5.4,
  10.7, 28 s between tests), and in about 1 run of 3 it never finishes (240 s
  limit). Same timeline on v0.23.0, so not a Phase 24 regression. Experiments,
  N=3 each: plain TCG 143 s (1 hang), `-accel kvm` 146 s (1 hang), a QMP
  `pmemsave` every 50 ms (keeps QEMU's main loop awake) 143 s (1 hang), no
  effect, so not QEMU's main loop sleeping and not a TCG-only quirk;
  `-icount shift=auto,sleep=off` 1.7 s, no hang: the guest waits on the clock
  for something it missed. During a stall the PIT ticks at 100 Hz, the PIC has
  nothing masked or pending, `g_ata_busy` is 1, `g_irq_waiter` is 0 and no
  process is on the gate. Suspect (read, not yet proven): `ata_read_sector()`
  and the FLUSH in `ata_write_sector()` clear `g_irq_fired` AFTER
  `outb(CMD)`, so an IRQ that arrives in between is erased and
  `ata_wait_irq()` blocks with no timeout. That explains the hangs, not yet the
  ~2.7 s steps. The `selftest` harness case is XFAIL until this is fixed.
  Measured with `TEMP-DEBUG(ata-wait)` (7 selftest runs, ~14 000 waits each,
  119-125 s): no IRQ was lost (0 waits with an IRQ between `outb(CMD)` and the
  wait while `g_irq_fired` was 0; every wait returned). Per run: 654 reads,
  6639 writes, 6639 flushes. Every flush and ~65% of reads/writes block, the
  IRQ arrives in the same tick as the wait starts, and the process runs again
  1 tick later (~90%) or 2 (~10%): ~11 000 x 10 ms = the ~120 s. So the time
  goes between the IRQ marking the process READY and the scheduler running
  it. Lead: the idle loop in kmain (`scheduler_run_once(); sti; hlt`) halts
  even when a process became READY while the CPU was switching back to it,
  so the process waits for the next PIT tick. Not yet confirmed.
  Clearing `g_irq_fired` before `outb(CMD)` (commit after the trace) is
  right but changed nothing: 120.5 / 119.7 / 127.1 s, same distribution.
  Related files: kernel/drivers/ata.c, kernel/scheduler.c, kernel/main.c (idle loop).
- TODO: `probe()` "no disk" now reproduces headless: 10 of 100 boots in
  total. 2/10, 2/10 and 2/10 on fresh disks from make_disk.sh and 2/10 on a
  used disk, each set run with two VMs in parallel; 1/30 and 1/30 in two
  boot_flake runs with one VM. So ~3% alone and ~20% with the host busier,
  which looks like a timing race. Also on v0.23.0. The disk content is not
  the cause. Signature, every time: `altstatus BEFORE soft reset
  0x00000000` on 0x1F0 (master and slave), then status 0x00 after IDENTIFY.
  `make test CASE=boot_flake RUNS=50` collects the logs. The `boot_flake`
  case is XFAIL until this is fixed. Related files: kernel/drivers/ata.c.

Found during Phase 23-B, outside its scope (not memory release):

- TODO later: a process killed while blocked on an ATA command leaves
  `g_irq_waiter` (or an entry of `g_gate_waiters[]`) in
  `kernel/drivers/ata.c` pointing at its slot. If the slot is reused by a
  process that is `PROCESS_BLOCKED` when the IRQ arrives (a spawn reserves a
  slot as BLOCKED while it builds it), the handler wakes the wrong process.
  Killed while holding the gate (`g_ata_busy`), it is never released.
  Pre-existing. Related files: kernel/drivers/ata.c, kernel/process.c.
- TODO later: if a parent is killed between reserving a child (fork() or
  `SYS_EXEC_PIPE`'s start-blocked exec()) and making it ready, the child
  stays `PROCESS_BLOCKED` forever, holding its slot and its address space.
  Pre-existing. Related files: kernel/process.c, kernel/syscall.c.
- TODO later: `elf_load()` allocates a fresh frame for every page of every
  PT_LOAD segment; two segments sharing a page would map it twice and leak
  the first frame. The current linker script page-aligns the segments, so
  no program in the tree hits it. Related files: kernel/elf.c.
- TODO later (reproduced every run by `make test CASE=pmm_leak`, same
  229344 -> 229300 B, PMM unchanged): after killing `selftest` with Ctrl+C during the "file create"
  test, the kernel heap (the "Heap" field of `fetch`) went from 229344 B to
  229300 B, 44 bytes less, and did not change after a full selftest. Not
  investigated, not blocking. Unconfirmed guesses: a kernel structure of a
  process killed in the middle of a file operation (an open-file or fd
  structure) is not released by the kill, or it is allocator fragmentation.
  Related files: kernel/syscall.c (`sys_kill()`, `close_all_fds()`),
  kernel/fs/fat16.c, kernel/memory/heap.c.

Phase 24-A (raw e1000 driver), left for later:

- WIP: `docs/network.md` is a work in progress until Phase 24 closes; link it
  from the README documentation list at that point (the README is only touched
  when a phase closes). Related files: docs/network.md, README.md.
- TODO later: `e1000_send()`, `e1000_poll_rx()` and `net_poll()` (with the
  ARP cache and the static frame buffers behind it) have no lock. Today only
  kmain calls them, at boot. 24-C decides what runs in IRQ context and what a
  process can reach, and has to add `irq_save()`/`irq_restore()` or a lock
  then. Related files: kernel/drivers/e1000.c, kernel/net/net.c,
  kernel/net/arp.c.
- TODO later: the network boot self-test (`net_boot_selftest()`) costs about
  1 s of boot time, because QEMU's e1000 holds received frames for ~1 s after
  RCTL is written. Remove it once `ping` (24-C) can exercise the same path on
  demand. Related files: kernel/net/net.c, kernel/main.c.
- TODO later: on an init failure after the PCI command register was changed,
  Memory Space and Bus Master stay on (RX/TX are disabled). Related files:
  kernel/drivers/e1000.c.
- TODO later: kernel mappings above 8 MB only reach process directories
  created after them (`vmm_create_directory()` copies the kernel PDEs present
  at that moment). Fine for drivers mapped at boot; a mapping made later
  needs the PDE pushed into every live directory. Related files:
  kernel/memory/vmm.c.
