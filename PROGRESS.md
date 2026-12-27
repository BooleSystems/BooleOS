# PROGRESS.md — working memory for future sessions

This file is **not** end-user documentation — that's what `README.md` is for.
Each Claude Code session starts with zero memory of prior sessions and only
sees `CLAUDE.md`, the code, and `git log`. This file answers two questions:
"where are we now" and "what's left", plus the non-obvious "why" behind
code that would otherwise be silently re-broken.

Do not duplicate README/docs content here. `README.md` is a lean index
(completed-phases table, links, build); `ROADMAP.md` holds future phases;
`docs/<system>.md` holds detailed per-system content; `CHANGELOG.md` and
`git log` hold history. Closed-phase detail does NOT belong here.

## Current status

Current version: **0.34.7** (`kernel/version.h`). Last closed phase:
**Phase 34** (the DOOM port, `user/doom/`, docs/doom.md; the C library in
libnos; `SYS_MEM_RESERVE` 50 and `SYS_SLEEP` 51, ABI 0.34), released as
`0.34.0`, tagged `v0.34.0`. The patch release `0.34.1` fixes the black screen
on UEFI machines (framebuffer in every GRUB entry, framebuffer above 4 GB, a
ramfs loaded high; case `uefi_boot`). The maintenance release `0.34.2` backports the rc.2 kernel security fixes
to the 0.34 line (branch `release-0.34`), with no ABI change; `0.34.3` adds the race fixes (fork, kill, exit, pipes, vmm, vfs); `0.34.4` fixes the kernel entry code and more races; `0.34.5` fixes a flaw in `0.34.4`'s entry code; `0.34.6` backports the kernel security fixes of 1.0.0-rc.5 and rc.6 (a `kill` now waits out `fork`, `exec` and disk operations: `process_hold()`, `doomed`); `0.34.7` backports the security fix of 1.0.0-rc.7. The owner's test of DOOM on real hardware
is still to come. Next: Phase 35 (ABI review, freeze, `v1.0.0-rc.1`). Choices made in
34: one reservation per program at a fixed address (no region list in the
kernel), all pages taken at the call (no lazy allocation, so no new fault
path), 64 MB at most; DOOM engine vendored and unchanged but for config paths;
`doom` in the ramfs; the screen owner has the keyboard. For 35: `rename` is
copy + remove in libnos (decide whether 1.0 needs `SYS_RENAME`), a waiting
`run` in the shell, and slow `fseek` on large files (the FAT chain is walked
from the start on every read), which makes a 28 MB WAD take a minute to start.
The kernel image claims 1-4 MB (linker.ld): before that the ramfs sat right
after the kernel and anything over ~650 KB was overwritten by the IDT and the
PMM bitmap (found when `doom` reached the ramfs).

Licensing: GPL-3.0-or-later (+ syscall exception) for the kernel and tools,
MIT for `user/lib/` (from 0.27.0; LGPL-3.0-or-later in 0.25.0 and 0.26.0) and
`sdk/`, from 0.25.0-nightly; releases up to 0.24.2 stay MIT. See `LICENSE`; new files need the SPDX line (CLAUDE.md,
"License").

Tooling: development moved from Claude Code to Claude Duet and the project is
in transition to it. The process in CLAUDE.md is unchanged; read it first.

`cd tools && make test` validates headless (docs/testing.md, 35 cases; `make test-bochs` runs them on Bochs, where 17 pass and 18 skip); it
builds into `build-test/` and never touches `build/`. CI runs it on every
push to `nightly` and `current`; on `stable` it runs `make test-stable`, the
release gate (the zip itself, UEFI boot, 300 boots, Safe Mode, previous
release, release checklist; docs/testing.md "Release gate"). Still open in docs/TODO.md: the selftest hangs seen
before the idle-loop fix (none since, not reproducible) and an incremental
`make` that sometimes needs a second run to repack the ramfs. The harness covers Safe Mode's menu and
restricted shell (`safemode`) and the GRUB previous-release entry
(`prev_release`); it does not cover the editor or a crash and reboot
(QEMU runs with `-no-reboot`).

### Closed phases (one line each; detail in CHANGELOG.md / README.md)

- Phases 1–14: see the README "Completed phases" table.
- 15 subdirectories (`0.15.x`); 16 pipes, blocking `waitpid`; 17 cleanup A;
  18 HAL, `msg(ID)`, Safe Mode; 19 SDK, `exec()` from FAT16; 20 crash into
  Safe Mode; 21 copy-on-write `fork()`; 22 `unlink`/`rmdir`; 23 process
  memory release; 24 e1000, ARP, ICMP, `make test`; 25 AHCI, release gate,
  three branches, GPL; 26 USB HID (xHCI), Deflection; 27 direct map, heap,
  `arch/x86`; 28 framebuffer, Raster, ABI note; 29 syscall compatibility;
  30 fault isolation, FAT lock; 31 polish, floating point, `SYS_SEEK`,
  PS/2 mouse; 32 FAT32, MBR partitions, the installer; 33 the suite on Bochs;
  34 DOOM, the C library, memory and sleep calls. Each phase N closed
  as `0.N.0`; the patches are in CHANGELOG.md.

### Next: Phase 35 — ABI review, freeze, release candidate

**Standing instruction from the owner (set 2026-12-12, the day 0.25.0 shipped):**
keep going through the ROADMAP phase by phase, one version after another
(0.26, 0.27, ...), with no input from the owner. Stop at a pre-1.0 release
candidate with DOOM running at the latest: no `v1.0.0` tag and no 1.0 on
`stable` until the owner has tested DOOM. Tell the owner when that candidate
is out. The 0.25.0 work ran on the owner's PC; from 0.26.0 on it runs
in a cloud session. Per version: read CLAUDE.md in full, work on `nightly`,
`make test` green, push, CI green, promote to `current` (fast-forward), close the
version with the whole release checklist verified against the files, `make
test-stable` green, merge to `stable`, CI green there, annotated tag, the zip
that `make test-stable` built (`build-test/release/booleos-X.Y.Z.zip`) as the
Release asset, `tools/verify_release.sh vX.Y.Z`, then `make snapshot` in the tag's
tree, merge `stable` back into `nightly`/`current`, and bump `nightly`. No force
push, no branch deleted. A design choice the roadmap leaves open (GUI look, the
ABI freeze at 1.0): take the safest, most conservative option and write the choice
and the reason in the repo.

Things that cost time in 0.25.0, so they are not a surprise again:
- `make test` is about 5 minutes, `make test-stable` about 10 locally, and the CI
  run on `stable` (the gate) about 25. A change that touches only tests still has
  to go nightly -> current -> stable before the tag, with each CI green.
- Every new source file needs its `SPDX-License-Identifier:` line; the
  `release_checklist` case fails the gate otherwise (and fails on Portuguese
  accents, a `[Unreleased]` left in the CHANGELOG, a stale README banner, ...).
- The CI container has no git checkout; code run by the gate must not need git.
- MINOR must equal the phase number being closed (ROADMAP.md has the numbers).

See ROADMAP.md. Release routine after tagging: `make clean && make &&
make snapshot` on the tagged tree, commit `tools/prev/`, and publish the
GitHub Release with the zip (see the Definition of Done in CLAUDE.md).
Deferred, not blocking: test `docs/setup.md` on Windows (carried over from Phase 31).

### Future roadmap

See `ROADMAP.md` for the full per-phase breakdown and priority order
(Phase 35 reviews and freezes the ABI and ends at a release candidate; v1.0.0
is tagged only after the owner tests it). A package manager phase was
deliberately decided against — don't add one.

## Architecture decisions (non-obvious; detail lives in the linked docs)

- **GRUB never loads its `vga` video module (0.33).** On a card without VBE it hands the kernel a 640x480 16-color planar framebuffer, which the kernel cannot draw on, so it fell back to VGA text into a card left in graphics mode: a black screen. `tools/grub.cfg.in` and `GRUB_CORE_MODULES` load `vbe` (or `efi_gop`/`efi_uga`), `video_bochs` and `video_cirrus` only; do not put `all_video` back. See docs/testing.md "Test drivers".
- **Every 8259 line has an IDT gate, and a spurious IRQ 7/15 gets no EOI (0.33).** `irq_handler()` reads the in-service register before treating 7 or 15 as real; a spurious 15 gets only the master's EOI. A driver added on line 7 or 15 must keep that check first. See docs/arch.md "Spurious interrupts".
- **Bochs runs the suite without VBE (0.33).** Its RFB display cannot draw 32 bpp, and Bochs dies when typing starts with VBE on, so the Bochs driver boots in VGA text mode and the GUI cases skip there; QEMU keeps covering the GUI. `BOCHS_VGA_EXT=vbe` is for trying a newer Bochs.
- **The xHCI driver is polled, from the timer interrupt (docs/usb.md).** Boot enumeration runs with interrupts on, waiting on timer ticks; after it `xhci_poll()` drains the event ring at 100 Hz from `timer_callback()`, before `scheduler_tick()`. No MSI, no IRQ line, no hotplug, no hubs. All rings and contexts are static memory below 8 MB; the MMIO window is mapped before the first `exec()`. Safe Mode starts before USB and reads PS/2 only.
- **Deflection: one input queue for every device (docs/input.md).** Drivers push `input_event_t`s with BooleOS key codes; the queue keeps three views: text (for `SYS_READ`), raw key events (`SYS_READ_RAW`) and full events (`SYS_INPUT_EVENT`). Reading a full event drops the matching text, so a program that reads events (like `inputmon`) does not leave its keys at the next prompt.
- **Test harness USB input.** QEMU 8.2 aborts on `input-send-event` with a device when a text console exists, and `usb-mouse` has no `display` property. The harness runs `-vga none -device VGA,id=vga0 -monitor none -parallel none` and binds `usb-kbd` to `vga0`: `input-send-event device=vga0` then reaches only the USB keyboard, `send-key` only PS/2, and unbound mouse events the USB mouse. Build user programs and the ramfs with a plain `make`: `make -j` can pack an old ramfs image.

- **The AHCI driver runs with interrupts off per command and polls (docs/ahci.md).** It is the HAL's second block backend (`block_init()`: IDE first, AHCI if no IDE disk). Static buffers and the controller's physical address before paging are what let Safe Mode and the boot config use it; `block_vmm_ready()` must follow every `vmm_init()` (kmain and Safe Mode's own init), before the first `exec()`. No NCQ, no IRQ, no write-cache flush.
- **Three branches, code only moves up (since 0.24.2): `nightly` (everything,
  tested or not) -> `current` (only commits that passed `make test` and had a
  green CI run on `nightly`, fast-forwarded to that exact commit) -> `stable`
  (the old `main`, the default branch: released versions only, tags and zips
  come out of it).** After a release, `stable` is merged back into `nightly`
  and `current`. No branch is ever deleted or force-pushed (a ruleset forbids
  both). See CLAUDE.md "Branch strategy", `docs/setup.md`.

- **A syscall that holds kernel state across a call that can block must
  register it with the process, because a killed process never resumes
  (0.24.2).** `process_exit()` runs the cleanup: `ata_process_exited()`
  (IRQ waiter, gate waiters, gate owner; a dead gate holder gets a channel
  reset and the gate is released), the heap buffers registered with
  `process_track_kbuf()` (`sys_write_file()`, `exec()`), and, in the syscall
  layer, the children reserved with `start_blocked` that never became ready
  (`reap_reserved_children()`, `process_t.reserved_by`). A new syscall that
  holds a `kmalloc()` buffer, a lock or a pointer to its `process_t` while it
  sleeps has to do the same. See `docs/scheduler.md`, `docs/filesystem.md`.
- **`probe()` waits for the drive to be ready after the soft reset, and the
  scan repeats up to 3 times when nothing answers (0.24.2).** BSY clear is not
  "reset finished": the master can read status 0x00 for a moment, and an
  IDENTIFY sent then is ignored. See `docs/filesystem.md`.

- **Every process directory copies the kernel PDEs, and kernel PDEs never
  have `VMM_USER`.** Since 0.27 all kernel page tables (identity map, direct
  map, heap, MMIO window) exist from `vmm_init()`, so a later kernel mapping
  reaches every process. Code walking a process directory must skip
  non-`VMM_USER` PDEs (`process_fork()`, `vmm_destroy_directory()`). See
  `docs/memory.md`.
- **The network stack runs only in the kmain idle loop (24-C), so it has no
  locks.** `net_service()` runs after `scheduler_run_once()`, where the timer
  never preempts into a process. Nothing in `kernel/net/` or the e1000
  send/receive path may be called from a process or an IRQ handler; a
  process (`SYS_PING`) only touches the ping state block under
  `irq_save()`/`irq_restore()` and sleeps a tick between reads. A new
  network user (UDP, TCP) or turning on the e1000 IRQ has to keep that rule
  or add a hand-off. See `docs/network.md`, "Concurrency (24-C)".
- **`vga_putchar()`/`vga_clear()`/`vga_set_cursor()` run with interrupts off
  for their whole body (0.22.1).** Any process reaches them through
  `SYS_WRITE`/`SYS_CLEAR`/`SYS_GOTOXY` and the echo of `SYS_READ`, and a
  preempted write tore `vga_scroll()` (a line duplicated or dropped). Safe
  because nothing in `vga.c` blocks on an IRQ. See `docs/hal.md`,
  `docs/testing.md` (test 32).
- **`process_exit()` frees the whole address space immediately; no zombie,
  no reaper (23-B).** `vmm_destroy_directory()` loads the kernel directory
  first if the dying process is running on the one being freed (same kernel
  half, so its kernel code and static per-slot kernel stack stay mapped),
  then frees user page references, PTs with `VMM_USER` at PDE ≥ 2,
  and the PD, all in one interrupt-off section with `PROCESS_UNUSED`. Never
  free a PDE 0/1 table or one without `VMM_USER` (kernel). `sys_kill()` of
  one's own pid must not return to user mode. `pmm_free_page()` of a page
  that isn't allocated reports on serial. See `docs/memory.md`.
- **exec() is NOT POSIX exec — it spawns a brand-new `process_t`.** Any
  per-process state (cwd, redirects, ...) must be threaded explicitly
  through `syscall → exec()/fork() → scheduler_spawn_user →
  process_spawn_user`; only `process_fork()` copies fields, each one
  explicitly (e.g. `cwd_cluster`). Hence `SYS_EXEC_PIPE(name, stdin_fd,
  stdout_fd)` passes redirects down `exec()`'s chain instead of
  fork+dup2, and `process_spawn_user(start_blocked)` keeps the new process
  unschedulable until `sys_exec_pipe()` seeds its `fd_table`
  (`process_make_ready()`). See `docs/pipes.md`, `docs/scheduler.md`.
- **Pipes are a fixed static pool** (`kernel/pipe.c`, `PIPE_MAX=8`, 512 B),
  never `kmalloc()`'d. One waiter per direction (precedent: ATA `g_irq_waiter`).
  `vfs_dup()` bumps pipe refcounts on fork/exec duplication. See
  `docs/pipes.md`.
- **`SYS_WAIT` blocks for real** via `process_t.waiting_for_pid` +
  `PROCESS_BLOCKED`, woken by `process_exit()`; interface unchanged. See
  `docs/scheduler.md`.
- **`PROCESS_BLOCKED` ≠ `PROCESS_SLEEPING`.** Sleeping is timer-woken;
  blocked is only ever woken by the owning IRQ/event, never the timer.
- **Check-then-block is atomic under `cli`/`sti`** (ATA IRQ wait, ATA
  exclusion gate): check condition → register waiter + set
  `PROCESS_BLOCKED` in the same section, else a wakeup can be lost. See
  `docs/filesystem.md`.
- **ATA `g_irq_fired` is reset right after each `outb(REG_CMD, ...)`**
  (READ/WRITE/FLUSH), not after a wait completes — boot-time polling reads
  leave a stale flag that a later IRQ-driven wait would mistake for its
  own completion. Never move the reset. See `docs/filesystem.md`.
- **`ata_write_sector` returns 0 if only the CACHE FLUSH times out** — the
  WRITE was already confirmed, so it must not be reported as "nothing
  written". Don't "fix" it into a failure.
- **Copy-on-write `fork()`: the refcount counts mappings, and
  `pmm_free_page()` means "drop one reference".** Every allocation starts at
  1; never free a user page any other way. A write-protected PTE does NOT
  protect a page from the kernel, which writes user memory through the
  direct map: every kernel write into user memory must go through
  `user_kptr_write()`/`copy_to_user()` (they call `vmm_cow_break()` first).
  `VMM_COW` (PTE bit 9) is the only thing that makes a read-only page
  copy-on-write. fork's sharing pass, the break, and exit's release are each
  one interrupt-off section; `process_exit()` clears `cr3` and marks the slot
  unused in the same section (a tick in between would switch to CR3 = 0).
- **`fork()` resumes the child via `isr128_resume` + `g_syscall_frame`**
  (copies the 13-word trap block, `eax` forced to 0). See
  `docs/scheduler.md`.
- **FAT16 has one shared lookup/insert/path-walk core** (`dir_iter_t`,
  `dir_lookup`, `dir_insert`, `resolve_path`) because of the Phase 10
  duplicated-lookup bug. `to_8_3()` gotchas: special-case `"."`/`".."`, and
  find the real `.` in the ORIGINAL string before the 8-char truncation.
  Any new FAT16 test filename must have a distinct 8.3 encoding (check the
  truncation rule, not by eye). See `docs/filesystem.md`, `docs/testing.md`.
- **`vfs_fd_t` caches `parent_cluster` + final path component** at
  open/create, so a later write isn't affected by an intervening `cd`.
- **`vfs_write` = stream write (`fd->pos`); `vfs_write_all` = whole-file
  replace** (`SYS_WRITE_FILE`). `fat16_write_at` re-looks-up the dirent
  every call, so stale cached `fd->first`/`fd->size` is harmless.
- **Keyboard Shift:** since Phase 26 the input queue (`kernel/input.c`)
  tracks Shift/Ctrl/Caps Lock for every keyboard and builds characters from
  two key-code-indexed tables (`docs/input.md`). The raw path (`SYS_READ_RAW`, `edit.c` only) packs
  a Shift bit (bit 9, next to Ctrl's bit 8) because the kernel swallows
  Shift scancodes; `edit.c` keeps its own deliberate copy of the shifted
  table. See `docs/kernel.md`.
- **Userland pointers are validated in `kernel/syscall.c`**
  (`user_ptr_valid`/`copy_from_user`/`copy_to_user`/`user_kptr`), built on
  `vmm_get_user_phys_from_dir()`, which requires `VMM_USER` on PDE and PTE
  (the shared kernel identity map is present but never USER). Every
  syscall touching a user address must use them. See `docs/security.md`.
- **libnos (`user/lib/booleos.c/h`, `nos_*`)** is the single syscall wrapper
  layer for all user programs (`0.15.1`), so changing a syscall's internals
  means recompiling one file. See `docs/kernel.md`.
- **`msg(ID)`: fragments, not format strings; only OUTPUT text** (never
  strcmp keys / exec names / file names); kernel and userland get separate
  tables (user programs can't call the kernel). See `docs/hal.md`.
- **The previous release is kept as files in the repo (`tools/prev/`: kernel +
  ramfs together, ABI must match) and refreshed by hand with `make snapshot`
  after a release tag** — never automatically. See `docs/safemode.md`.
- **Safe Mode config lives in raw sector LBA 1 (FAT16 reserved region), not a
  file**, so it works when FAT16/VFS/heap are broken; unavailable (defaults,
  no writes) if the boot sector's `reserved_sectors` < 2. See
  `docs/safemode.md`.
- **Kernel direct map instead of identity-mapped frames (0.27):** the kernel
  reaches every frame at `phys_to_virt()` (0xC0000000 + physical, 4 MB pages),
  the heap has its own 64 MB virtual range at 0xE0000000, devices are mapped at
  0xE4000000, and the PMM manages RAM up to 512 MB. All kernel page tables are
  made in `vmm_init()` so every directory shares them. See `docs/memory.md`.
- **x86 code lives in `arch/x86/`, behind `include/arch/*.h` (0.27):** code
  outside `arch/` has no assembly, no inline asm and no x86 header; it calls
  `irq_save`/`cpu_*`, `arch/io.h`, `arch_irq_install`, `arch_stack_for_*`.
  The PC drivers stay in `kernel/`. `source_rules` enforces it. See
  `docs/arch.md`.
- **HAL (`kernel/hal.h`) is a forwarding layer, not a rewrite**: the
  interface is arch-neutral, `hal.c` just calls the existing drivers; the
  exception handler (`idt.c`) and driver bring-up deliberately bypass it.
  See `docs/hal.md`.
- **`kernel/version.h` is macros-only** so userland may include it; it is
  the single version source. Any shared kernel/user header needs the same
  "macros only" property.
- **`unlink`/`rmdir` write the `0xE5` dirent before freeing the FAT chain**
  (a crash loses space, never leaves a live entry on free clusters), refuse a
  file open in any process and a directory that is any process's cwd (via a
  `fat16_busy_fn` callback from `syscall.c`, so `fat16.c` stays process-free),
  and are not recursive. See `docs/filesystem.md`.
- **One FAT driver for FAT16 and FAT32, at an offset (0.32).** `fat16.c`
  (name kept) picks the type from the cluster count; `volume.c` finds where
  the volume starts (sector 0, or the first FAT partition of an MBR) and
  every FAT, boot config and Safe Mode disk read counts from there. Block
  sector numbers stay `uint32_t` inside the kernel; the disk system calls
  already carry `uint64_t`. See `docs/filesystem.md`.
- **The installer writes GRUB's own images, built at build time (0.32).**
  `grub-mkimage` makes `core.img` into the ramfs with `boot.img` and the menu;
  the kernel only formats FAT32 (`fat_format.c`) and refuses raw disk I/O
  and a format while a volume is mounted, reads included, so a program never
  sees the disk under the FAT driver. See `docs/install.md`.
- **`SYS_PCI_LIST` returns the device count** (for `selftest`); `lspci`
  ignores it. See `docs/testing.md`.

## Known technical debt

- **`edit` with no file name cannot save.** `user/edit.c` only calls
  `load_file()` when a name was given, so `file_fd` stays -1 and Ctrl+S takes
  its `else` branch, reporting the misleading "saved (no disk)" — a message
  that covers two cases ("no disk", "no file name"). Expected: ask for a name
  (save as). Pre-existing since the editor got file saving.
- **Safe Mode gaps:** no erase action (`fat16_unlink()` exists since Phase 22,
  the menu action doesn't), no fsck-like
  verify/repair submenu (its own future sub-phase). `kmain` keeps its own copy of the module/boot-info PMM
  reservations that could use `boot_get_module()`/`boot_get_info_region()`.
- **The selftest's Intel 440FX check (`8086:1237`) only holds on QEMU's `-machine pc`.**
  Phase 25 kept `pc` and added the AHCI controller to it, so it passes; it fails
  under `-machine q35` by design (docs/ahci.md).

- **No exit-code syscall:** `SYS_EXIT` ignores its code and `SYS_WAIT`
  returns nothing but 0 (the selftest passes child results through pipes).
- **Shell redirection limits:** builtins can't be redirected; `>`/`<`
  can't combine with `|` and pass no arguments (`docs/shell.md`).
- **`SYS_WRITE` chunks at 128 bytes**, each chunk doing its own dirent
  lookup (slow for large redirected output).
- **GUI debug boots to the shell on the framebuffer console**: there are no
  windows yet, so it is the debug output plus the shell, without Raster.
- **No syscall exposes `kmalloc()` to userland**, so userland can't test a
  real heap allocation (`SYS_MEMINFO` only reads counters).

## Maintenance rule for this file

If this file grows past roughly 200–300 lines, consolidate before adding
more: remove resolved debt (git log is the history), one line per closed
phase, and move design rationale into `docs/`.
