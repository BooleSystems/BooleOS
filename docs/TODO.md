# Documentation TODO

Minimal trail of documentation still owed for work done on the `nightly`
branch. Whenever a relevant code change lands without its full write-up,
leave a one-line stub here instead of leaving no trace, for example:

- `WIP: document <feature> (files: X, Y, Z)`
- `TODO later doc. Related files: ...`

The stubs do not need to be complete at every commit. They are resolved
during the final polish of each version, before `nightly` is merged into
`stable`: write the real description into the relevant `docs/<subject>.md`,
then delete the stub from this file. This file should be empty (headers
only) whenever a version is closed.

## Pending

Known, NOT blocking any phase:

- TODO: a LAPIC timer as the tick source. A machine whose PIT raises no IRQ 0
  (some firmware gates the 8254) stops at boot with a message
  (`kernel/main.c`); the local APIC timer would let it run.

- TODO: a VirtualBox test driver (Phase 33's second hypervisor). VirtualBox
  needs VT-x or AMD-V, and neither the cloud hosts the suite runs on nor
  GitHub's standard runners offer it, so `--driver virtualbox` reports every
  case as SKIP with that reason (`tools/test/qemu_driver.py`, `Vm()`). Write
  it (`VBoxManage --headless`, serial to a file, `keyboardputscancode`,
  `screenshotpng`) when a host with hardware virtualization runs the suite.

- TODO: unexplained selftest hangs, seen BEFORE the idle-loop fix (0.24.0,
  docs/scheduler.md "Idle loop"): about 1 run in 3 never finished within
  240 s headless, stopping at a different test each time (3, 7, 27, 28, 30).
  Not fixed because there is nothing to fix yet: it does not reproduce. After
  the idle-loop fix: 0 hangs in 20 runs, then 0 in 200 and 0 in 60 more
  (`make test CASE=selftest RUNS=N`, 2026-11-20), and the selftest has passed
  in every `make test` run since.
  The idle-loop lost wakeup only cost a tick per wait, so it does not by
  itself explain a run that stops for good; the ATA IRQ timeout added in
  0.24.0 (`[ATA] IRQ timeout` on serial, then a channel reset) and the
  kill/gate fixes of 0.24.2 close the ATA-side ways to block for ever, which
  were the likely ones. If it shows again: the `selftest` case keeps
  serial.log and screen.txt; also dump `info registers`, `info pic` and
  `process_table` over QMP at that moment. The ~15 s runs sometimes seen
  (13 of 200, 5 of 60; median 6.07 s) are host disk latency (each guest
  FLUSH is an fdatasync on the host), not the guest.
  Related files: kernel/main.c, kernel/scheduler.c, kernel/drivers/ata.c.

- TODO: an incremental `make` in `tools/` sometimes rebuilds a user program
  (seen with `selftest.elf` and `install.elf`, 0.32 nightly) without
  rebuilding `ramfs.img` and the ISO in the same run; a second `make` picks
  it up. `make test`, `make test-stable` and CI build from scratch and are
  not affected. Suspect: how the `$(USER_ELFS): | user` rule hands the new
  timestamps from the `user/` sub-make back to the ramfs rule.
  Related files: tools/Makefile, user/Makefile.
