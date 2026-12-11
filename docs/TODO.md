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

- TODO: unexplained selftest hangs, seen BEFORE the idle-loop fix (0.24.0,
  docs/scheduler.md "Idle loop"): about 1 run in 3 never finished within
  240 s headless, stopping at a different test each time (3, 7, 27, 28, 30).
  The idle-loop lost wakeup only cost a tick per wait (the PIT always runs),
  so it does not explain a run that stops for good. After the fix: 0 hangs in
  20 runs without the trace, then 0 in 200 and 0 in 60 more (`make test
  CASE=selftest RUNS=N`, 2026-11-20), every run finished. Not proven gone.
  The ~15 s runs seen meanwhile (13 of 200, 5 of 60; median 6.07 s) are host
  disk latency, not the guest: the timeline shows every disk test ~2x slower
  instead of one stall, no `[ATA] IRQ timeout` appears, and with the disk
  image on tmpfs instead of btrfs the selftest takes 1.30-1.56 s with 0 slow
  runs in 60 (each guest FLUSH is an fdatasync on the host). If it shows
  again: the `selftest` case keeps serial.log and screen.txt; also dump
  `info registers`, `info pic` and `process_table` over QMP at that moment.
  `ata_wait_irq()` now times out instead of blocking forever, so a lost ATA
  IRQ would show as `[ATA] IRQ timeout` on the serial port.
  Related files: kernel/main.c, kernel/scheduler.c, kernel/drivers/ata.c.
- TODO: `probe()` "no disk" now reproduces headless: 10 of 100 boots in
  total. 2/10, 2/10 and 2/10 on fresh disks from make_disk.sh and 2/10 on a
  used disk, each set run with two VMs in parallel; 1/30 and 1/30 in two
  boot_flake runs with one VM. So ~3% alone and ~20% with the host busier,
  which looks like a timing race. Also on v0.23.0. The disk content is not
  the cause. Then 0/30 twice after the idle-loop fix, which does not touch
  probe() (it runs before the scheduler): chance (~16%) until shown otherwise. Signature, every time: `altstatus BEFORE soft reset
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
- TODO later: kernel mappings above 8 MB only reach process directories
  created after them (`vmm_create_directory()` copies the kernel PDEs present
  at that moment). Fine for drivers mapped at boot; a mapping made later
  needs the PDE pushed into every live directory. Related files:
  kernel/memory/vmm.c.

Phase 24-C (IP, ICMP, `ping`), left for later:

- TODO later: one ping at a time. A second caller gets -4 (busy) until the
  first finishes or its deadline passes. Enough for the shell; a second
  network user (UDP, 25+) needs a request queue. Related files:
  kernel/net/icmp.c.
- TODO later: the RTT has the PIT's 10 ms resolution, and the idle loop reads
  a received frame up to one tick late (up to one 100 ms time slice while a
  process keeps the CPU busy). `ping` prints `<10 ms` for a reply
  inside the same tick. The e1000 IRQ stays masked; turning it on would cut
  the latency but needs the IRQ-to-network-context hand-off in
  docs/network.md. Related files: kernel/net/icmp.c, kernel/main.c.
- TODO later: no ICMP errors are sent (no "destination unreachable" for an
  unknown protocol), fragments are dropped rather than reassembled, and IPv4
  options are skipped, never read. Related files: kernel/net/ip.c.
