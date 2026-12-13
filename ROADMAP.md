# BooleOS — Future roadmap

The table below is the granular phase table: one row per phase AND per
sub-phase, for both completed work (Phases 0–27, detailed in `README.md`,
`CHANGELOG.md` and `docs/`) and planned work (Phases 28–35, ending at the
v1.0.0 milestone, detailed in the section further down). Planned
sub-phases become completed rows as they land.

There is deliberately no package-manager phase anywhere in this roadmap — it was considered and decided against.

**Sub-phase notation:** historical phases (0–16) keep the notation they
actually used in the original commits and CHANGELOG — a lowercase letter
with no hyphen (`2b`, `3a`, `3b`). New phases (17 onward, defined in the
restructuring after Phase 16) use a hyphen and an uppercase letter
(`17-A`, `18-B`). The difference is deliberate, not an inconsistency to
"fix".

| Phase | Description | Status | Details |
|------|-----------|--------|---------|
| **0** | Bootloader (Multiboot2) + VGA text output | ✅ Done | CHANGELOG `[0.0.1]`, `docs/kernel.md` |
| **1** | GDT, IDT, PIC, PIT (100 Hz), PS/2 keyboard | ✅ Done | CHANGELOG `[0.1.0]`, `docs/kernel.md` |
| **2** | PMM (Physical Memory Manager) + VMM with paging + kernel heap (`kmalloc`/`kfree`) | ✅ Done | CHANGELOG `[0.2.0]`, `docs/memory.md` |
| **2b** | VMM with paging + heap (`kmalloc`/`kfree`) | ✅ Done | CHANGELOG `[0.2.0]`, `docs/memory.md` |
| **3** | Process table + cooperative round-robin scheduler, per-process context switch, per-process CR3, exception handlers | ✅ Done | CHANGELOG `[0.3.0]`/`[0.4.0]`, `docs/scheduler.md` |
| **3a** | Process table + cooperative round-robin scheduler | ✅ Done | CHANGELOG `[0.3.0]`, `docs/scheduler.md` |
| **3b** | Per-process context switch, per-process CR3, exception handlers | ✅ Done | CHANGELOG `[0.4.0]`, `docs/scheduler.md` |
| **4** | TSS, ring 3 usermode, syscalls via `int 0x80` | ✅ Done | CHANGELOG `[0.4.0]`, `docs/kernel.md`, `docs/syscalls.md` |
| **5** | Multiboot2 module parser, flat ramfs, ELF32 loader, `exec()`, `user/init` | ✅ Done | CHANGELOG `[0.5.0]`, `docs/kernel.md` |
| **6** | Syscall return value in `eax`, preemption via IRQ0 (10-tick slice) | ✅ Done | CHANGELOG `[0.6.0]`, `docs/scheduler.md`, `docs/syscalls.md` |
| **7** | `SYS_READ`, keyboard ringbuffer, interactive userland shell | ✅ Done | CHANGELOG `[0.7.0]`, `docs/shell.md`, `docs/syscalls.md` |
| **8** | `SYS_EXEC`, Ctrl+C, foreground PID, copy-from-user | ✅ Done | CHANGELOG `[0.8.0]`, `docs/shell.md`, `docs/syscalls.md` |
| **9** | `SYS_OPEN`, `SYS_CLOSE`, `SYS_READ` for ramfs files, per-process fd table | ✅ Done | CHANGELOG `[0.9.0]`, `docs/syscalls.md`, `docs/filesystem.md` |
| **10** | Persistent disk: ATA PIO driver, FAT16 read/write, `SYS_CREATE`/`SYS_WRITE_FILE`, `touch`, editor with real saving | ✅ Done | CHANGELOG `[0.10.0]`/`[0.10.1]`, `docs/filesystem.md` |
| **11** | PCI bus enumeration (legacy Configuration Mechanism #1), device table, `SYS_PCI_LIST`/`lspci` | ✅ Done | CHANGELOG `[0.11.0]`, `docs/pci.md` |
| **12** | ATA IRQ-driven I/O: IRQ14/15 handlers, process blocking instead of busy-wait, exclusion gate, `PROCESS_BLOCKED` | ✅ Done | CHANGELOG `[0.12.0]`, `docs/scheduler.md`, `docs/filesystem.md` |
| **13** | `fork()`: full address-space duplication, fabricated child kernel stack (resumes via `isr128_resume`), fd table duplication, `SYS_FORK` | ✅ Done | CHANGELOG `[0.13.0]`, `docs/scheduler.md` |
| **14** | Kernel memory-safety hardening: userland pointer validation (4 confirmed ring 3 → ring 0 bugs), `kmalloc()` overflow fix, `sys_open`/`sys_create`/`sys_exec`/`sys_getarg` string validation; version centralized in `kernel/version.h` | ✅ Done | CHANGELOG `[0.14.0]`, `docs/security.md` |
| **15** | FAT16 subdirectories: `mkdir`/`cd`, path-aware `touch`/`edit`/`ls`, shared `dir_lookup()`/`dir_insert()`/`resolve_path()` core, `SYS_CHDIR`/`SYS_MKDIR`, `exec()` inherits `cwd_cluster` | ✅ Done | CHANGELOG `[0.15.0]`, `docs/filesystem.md` |
| **16** | Inter-process pipes (`SYS_PIPE`/`SYS_EXEC_PIPE`) and a real blocking `waitpid()`; shell gains `cmd1 \| cmd2` | ✅ Done | CHANGELOG `[0.16.0]`, `docs/pipes.md`, `docs/scheduler.md` |
| **17** | Cleanup A — mechanical fixes from the old audit, known technical debt, libnos/shell tool consolidation, test/build infrastructure | ✅ Done | CHANGELOG `[0.17.0]`, `README.md` |
| **17-A** | Mechanical fixes from the old audit | ✅ Done | CHANGELOG `[0.17.0]` |
| **17-B** | Known technical debt | ✅ Done | CHANGELOG `[0.17.0]` |
| **17-C** | libnos consolidation + shell tools | ✅ Done | CHANGELOG `[0.17.0]` |
| **17-D** | Test/build infrastructure | ✅ Done | CHANGELOG `[0.17.0]` |
| **18** | Safety/portability foundation (HAL + Safe Mode) | ✅ Done | CHANGELOG `[0.18.0]`, `docs/hal.md`, `docs/safemode.md` |
| **18-A** | HAL (hardware abstraction layer), `msg(ID)`, real memory map in the PMM | ✅ Done | CHANGELOG `[0.18.0]`, `docs/hal.md`, `docs/memory.md` |
| **18-B** | Safe Mode (failure counter, text UI, restricted shell, previous-release GRUB entry) | ✅ Done | CHANGELOG `[0.18.0]`, `docs/safemode.md` |
| **19** | SDK / app-development experience | ✅ Done | CHANGELOG `[0.19.0]`, `docs/sdk.md`, `docs/kernel.md` |
| **20** | Crash handler leads into Safe Mode (a crash saves a dump, resets, and Safe Mode shows it) | ✅ Done | CHANGELOG `[0.20.0]`, `docs/safemode.md` |
| **21** | Copy-on-write `fork()` | ✅ Done | CHANGELOG `[0.21.0]`, `docs/memory.md`, `docs/scheduler.md`, `docs/syscalls.md` |
| **22** | `unlink()`/`rmdir()` | ✅ Done | CHANGELOG `[0.22.0]`, `docs/filesystem.md` |
| **23** | Memory/CR3 release in `process_exit()` | ✅ Done | CHANGELOG `[0.23.0]`, `docs/memory.md`, `docs/scheduler.md` |
| **23-A** | Free the process's physical data pages | ✅ Done | CHANGELOG `[0.21.0]` (done inside Phase 21), `docs/memory.md` |
| **23-B** | Free the page directory (CR3) and page tables | ✅ Done | CHANGELOG `[0.23.0]`, `docs/memory.md` |
| **23-C** | Page sharing via fork/COW (needs PMM refcount) | ✅ Done | CHANGELOG `[0.21.0]` (done inside Phase 21), `docs/memory.md` |
| **24** | `e1000` driver + minimal TCP/IP (ping) | ✅ Done | CHANGELOG `[0.24.0]`, `docs/network.md` |
| **24-A** | Raw driver: BAR mapping, RX/TX rings, one Ethernet frame | ✅ Done | CHANGELOG `[0.24.0]`, `docs/network.md` |
| **24-B** | ARP | ✅ Done | CHANGELOG `[0.24.0]`, `docs/network.md` |
| **24-C** | IP + ICMP (answer ping) | ✅ Done | CHANGELOG `[0.24.0]`, `docs/network.md` |
| **25** | AHCI driver | ✅ Done | CHANGELOG `[0.25.0]`, `docs/ahci.md` |
| **26** | USB HID via xHCI | ✅ Done | CHANGELOG `[0.26.0]`, `docs/usb.md`, `docs/input.md` |
| **26-A** | Enumerate the xHCI controller | ✅ Done | CHANGELOG `[0.26.0]`, `docs/usb.md` |
| **26-B** | Port reset | ✅ Done | CHANGELOG `[0.26.0]`, `docs/usb.md` |
| **26-C** | Enumerate the connected device | ✅ Done | CHANGELOG `[0.26.0]`, `docs/usb.md` |
| **26-D** | Parse HID reports | ✅ Done | CHANGELOG `[0.26.0]`, `docs/usb.md` |
| **26-E** | USB HID keyboard driver | ✅ Done | CHANGELOG `[0.26.0]`, `docs/usb.md` |
| **26-F** | Deflection — canonical input event (unifies PS/2 + USB HID) | ✅ Done | CHANGELOG `[0.26.0]`, `docs/input.md` |
| **27** | Heap and identity-map redesign + architecture separation (`arch/x86`) | ✅ Done | CHANGELOG `[0.27.0]`, `docs/memory.md`, `docs/arch.md` |
| **27-A** | Heap and identity map: a heap that does not share the 4–8 MB pool, access to frames above 8 MB | ✅ Done | CHANGELOG `[0.27.0]`, `docs/memory.md` |
| **27-B** | Move the x86-specific code into `arch/x86` behind the HAL | ✅ Done | CHANGELOG `[0.27.0]`, `docs/arch.md` |
| **28** | Linear framebuffer + simple GUI | ✅ Done | CHANGELOG `[0.28.0]`, `docs/graphics.md` |
| **28-A** | Cathode — graphics API / framebuffer driver | ✅ Done | CHANGELOG `[0.28.0]`, `docs/graphics.md` |
| **28-B** | Raster — launcher/grid, the GUI delivered in this phase (on top of Cathode) | ✅ Done | CHANGELOG `[0.28.0]`, `docs/graphics.md` |
| **28-C** | Portability groundwork for programs, the ABI note, the Super key and the boot menu | ✅ Done | CHANGELOG `[0.28.0]`, `docs/compatibility.md`, `docs/input.md`, `docs/safemode.md` |
| **29** | Syscall deprecation/compatibility strategy | ✅ Done | CHANGELOG `[0.29.0]`, `docs/syscalls.md`, `docs/compatibility.md` |
| **30** | Second pass of audit fixes | ✅ Done | CHANGELOG `[0.30.0]`, `docs/scheduler.md`, `docs/filesystem.md`, `docs/compatibility.md` |
| **31** | General polish | ✅ Done | CHANGELOG `[0.31.0]`, `docs/sdk.md`, `docs/shell.md`, `docs/input.md` |
| **32** | FAT32 (FAT16 keeps working) + an installer that puts the system on a disk | ✅ Done | CHANGELOG `[0.32.0]`, `docs/filesystem.md`, `docs/install.md` |
| **32-A** | FAT32 driver next to FAT16 (format detected at mount) | ✅ Done | CHANGELOG `[0.32.0]`, `docs/filesystem.md` |
| **32-B** | Installer: copy the system to a disk and boot from it | ✅ Done | CHANGELOG `[0.32.0]`, `docs/install.md`, `docs/filesystem.md` |
| **33** | Run the test suite outside QEMU (Bochs, VirtualBox), headless | ✅ Done (Bochs; VirtualBox deferred, see the Phase 33 section) | CHANGELOG `[0.33.0]`, `docs/testing.md`, `docs/arch.md` |
| **34** | DOOM engine port | ✅ Done | CHANGELOG `[0.34.0]`, `docs/doom.md`, `docs/sdk.md` |
| **34-A0** | Minimal C library in libnos for the engine: stdio on files, string/ctype/stdlib, `malloc`, a sleep | ✅ Done | CHANGELOG `[0.34.0]`, `docs/doom.md`, `docs/sdk.md` |
| **34-A** | Portability layer (`i_video`/`i_system`/`i_input`) | ✅ Done | CHANGELOG `[0.34.0]`, `docs/doom.md`, `docs/sdk.md` |
| **34-B** | Single-block memory reservation syscall integration for the engine's allocator | ✅ Done | CHANGELOG `[0.34.0]`, `docs/doom.md`, `docs/sdk.md` |
| **34-C** | Full engine build/link, first menu screen | ✅ Done | CHANGELOG `[0.34.0]`, `docs/doom.md`, `docs/sdk.md` |
| **34-D** | Playable without crashing (no audio) | ✅ Done | CHANGELOG `[0.34.0]`, `docs/doom.md`, `docs/sdk.md` |
| **35** | Full ABI review, freeze and release candidate (v1.0.0 milestone) | 🔜 Planned | below |
| **35-A** | Review every system call and structure before the freeze, and fix what it finds | 🔜 Planned | below |
| **35-B** | Fix what the DOOM port showed is missing or wrong in the ABI | 🔜 Planned | below |
| **35-C** | Freeze: the 1.0 `compat` programs become the suite every 1.x passes | 🔜 Planned | below |
| **35-D** | Guide to writing a BooleOS app | 🔜 Planned | below |
| **35-E** | Release candidate the owner tests with DOOM on real hardware | 🔜 Planned | below |

## Detailed planning (Phases 21–35)

The table above gives the one-line summary of each planned phase. This section expands each one with its goal, intended approach, main risk, and dependencies on other phases, as of the current planning pass. No code has changed as part of this — this is a documentation-only update.

History of the numbering: the phases once listed as 17–22 (copy-on-write `fork()`, `e1000`, AHCI, xHCI, framebuffer/GUI, syscall deprecation) were renumbered in a full restructuring of the roadmap after Phase 16 (FAT16 subdirectories landing as Phase 15 and pipes as Phase 16 are recorded in CHANGELOG.md `[0.15.0]`/`[0.16.0]`). Later, the separate "technical prerequisites for DOOM" phase was folded away: `lseek` moved into general polish (alongside `mv`/`cp`, since it is a generic filesystem capability) and the single-block memory reservation syscall DOOM needs — its own allocator asks for one large contiguous block once at startup — was folded into the DOOM engine port phase itself; DOOM does not need a full userland `malloc`/`free`. Finally, when the crash-handler phase was implemented it took number 20, and every planned phase after it moved up by one (copy-on-write `fork()` is now 21, `unlink()` 22, memory release 23, `e1000` 24, AHCI 25, xHCI 26, framebuffer/GUI 27, syscall deprecation 28, audit pass 2 29, polish 30, the DOOM port 31). Numbers quoted in older CHANGELOG entries and commit messages use the numbering of their time.

### Phase 17 — Cleanup A (closed in 0.17.0)

Done; see the table above and CHANGELOG `[0.17.0]`. One item carried over, not blocking: **test `docs/setup.md` end-to-end on Windows** (no machine available; macOS is out of scope). Do it whenever a Windows environment is available, or in Phase 31 (polish).

### Phase 18 — Safety/portability foundation (closed in 0.18.0)

Done; see the table above, CHANGELOG `[0.18.0]`, `docs/hal.md` and `docs/safemode.md`. Items from the original plan that were deliberately **not** done in this phase, carried over:

- Safe Mode's GRUB entries **GUI debug** and **Text mode**, and "reboot into GUI debug" in its reboot submenu: done in 0.28.0 (Phase 28, docs/safemode.md "Boot menu").
- Safe Mode's **erase** action (can call `fat16_unlink()` directly since Phase 22; not written yet) and the **disk check with verify-only vs. verify-and-repair** submenu (an fsck-like feature; its own sub-phase, not scheduled yet). The restricted shell is read-only for now.

### Phase 19 — SDK / app-development experience (closed in 0.19.0)

Done; see the table above, CHANGELOG `[0.19.0]` and `docs/sdk.md`. `exec()` finds programs with `vfs_open()` (ramfs, then FAT16) — no second lookup — the ELF loader validates the file against its real size, libnos has a minimal `printf` family, and `sdk/` plus `docs/sdk.md` let someone write, build and run a program without rebuilding the ISO. Carried over, not done in this phase:

- Programs on FAT16 are limited to 192 KB and are read whole into a fixed 256 KB heap that cannot grow once processes exist (`PROGRESS.md`, "Known technical debt"). Phase 23 did not fix the underlying heap/identity-map design, so this limit is still there and that work is Phase 27; a program bigger than that, such as the DOOM engine of Phase 34, needs it first.
- `run` passes no arguments to a program (`nos_exec()` can); there is no `argc`/`argv` convention yet. Done in 0.31 (Phase 31, docs/sdk.md "Starting a program").
- The printf family has no floating point, no 64-bit integers and no `#` flag.

### Phase 20 — Crash handler leads into Safe Mode (closed in 0.20.0)

Done; see the table above, CHANGELOG `[0.20.0]` and `docs/safemode.md`. An unhandled CPU exception saves a crash record in the boot config sector through polling-only ATA I/O, shows the red screen, and resets the machine; the next boot goes to Safe Mode with the reason and a "view last crash details" screen; the `crash <de|pf|gpf>` shell command tests the whole pipeline (`make run-reboot-test`). Carried over, not done in this phase:

- A crash *inside* the saving code (the re-entry guard), a crash before the disk is up (the halt path) and a fault in kernel mode were not exercised by the manual test; the `crash` command faults in ring 3 (BooleOS has no per-process fault isolation yet, so it takes the same fatal path).
- Per-process fault isolation (a user-mode fault killing only that process instead of the machine) is Phase 30's item ("Per-process fault isolation in `idt.c`") and would change what a user-mode crash does.

### Phase 21 — Copy-on-write `fork()` (closed in 0.21.0)

Done; see the table above, CHANGELOG `[0.21.0]` and `docs/memory.md`. `fork()` shares the parent's pages read-only with a `VMM_COW` PTE bit and a per-page reference count in the PMM; the first write copies the page. It also took over the data-page part of Phase 23: `process_exit()` drops the process's reference to each user page, so 23-A and the data-page half of 23-C are done. The page directory and page tables still leaked then (23-B, closed in Phase 23).

### Phase 22 — `unlink()`/`rmdir()` (closed in 0.22.0)

Done; see the table above, CHANGELOG `[0.22.0]` and `docs/filesystem.md`. `fat16_unlink()`/`fat16_rmdir()` mark the dirent `0xE5` and free the cluster chain in every FAT copy, dirent first. `rmdir` of a non-empty directory is an error, not recursive, matching the approach decided here. `SYS_UNLINK`/`SYS_RMDIR` (35/36), libnos `nos_unlink()`/`nos_rmdir()`, selftest expanded to 31 tests. The directory-sector race under concurrent access (two processes writing the same sector) is documented as known debt, not fixed — still Phase 30's whole-operation FAT16 lock.

### Phase 23 — Memory/CR3 release in `process_exit()` (closed in 0.23.0)

Done; see the table above, CHANGELOG `[0.23.0]` and `docs/memory.md`. 23-A and 23-C (data pages, per-page reference count) had already landed inside Phase 21; 23-B was the rest: `process_exit()` now frees the page directory and the process's page tables through `vmm_destroy_directory()`. The `fork()` and `exec()` failure paths free their half-built directory, `sys_kill()` of the caller's own pid no longer returns to user mode, and `pmm_free_page()` reports a double free on the serial port. Carried over, not done in this phase:

- The fixed 256 KB kernel heap and the identity-map design (the heap lives in the 4–8 MB range the PMM also hands to processes, and the kernel reaches physical frames only through the 0–8 MB identity map) were not touched. The 192 KB limit on FAT16 programs follows from them. This work is Phase 27 and is a prerequisite of the DOOM port (Phase 34).
- Three older problems found on the way are recorded in `docs/TODO.md` and not fixed: a stale ATA waiter pointer after a process is killed mid-command, a reserved child that stays blocked if its parent dies before making it ready, and `elf_load()` leaking a frame if two segments share a page.

### Phase 24 — `e1000` driver + minimal TCP/IP (closed in 0.24.0)

Done; see the table above, CHANGELOG `[0.24.0]` and `docs/network.md`. 24-A is the raw driver (`kernel/drivers/e1000.c`: BAR mapped uncached, 16-descriptor RX/TX rings, polling), 24-B is ARP and 24-C is IPv4 plus ICMP echo: the guest answers ping and can ping (`SYS_PING`, shell `ping`). The stack runs from the idle loop, needs no lock, and keeps the e1000 IRQ masked. Validated in QEMU by the headless harness (`make test`), which this phase also added. Carried over, not done in this phase (`docs/network.md`, "Limits"):

- One ping at a time, no ICMP errors, no fragment reassembly, no IPv4 options. A second network user (UDP, TCP) needs a request queue first.
- Turning on the e1000 IRQ would cut the receive latency below one tick; it needs an IRQ-to-network hand-off that does not exist yet.
- A kernel mapping made after the first process exists reaches no live process directory (`docs/memory.md`). Every driver maps at boot today.

### Phase 25 — AHCI driver (modern SATA) (closed in 0.25.0)

Done; see the table above, CHANGELOG `[0.25.0]` and `docs/ahci.md`. A polling driver for one SATA port (LBA48 DMA, one sector per command, static buffers), chosen by the HAL when there is no IDE disk. QEMU's default `pc` machine stays, with an `ich9-ahci` controller added, so the selftest's 440FX check still holds; the same kernel also boots on `-machine q35`. Not done on purpose: NCQ, interrupts, hot-plug, a write-cache flush, more than one disk.

### Phase 26 — USB HID via the xHCI controller (closed in 0.26.0)

Done; see the table above, CHANGELOG `[0.26.0]`, `docs/usb.md` and `docs/input.md`. 26-A to 26-C are the xHCI driver (controller bring-up, port reset, enumeration of each device on a root hub port), 26-D and 26-E turn the reports of a HID boot keyboard or mouse into input events, and 26-F is Deflection: one `input_event_t` with BooleOS key codes and a device id, one kernel queue fed by the PS/2 and USB drivers, read by `SYS_READ`, `SYS_READ_RAW`, `SYS_INPUT_EVENT`, the crash screen and Safe Mode. The event ring is drained from the timer interrupt. Not done on purpose, carried over (`docs/usb.md`, "Not supported yet"):

- Hotplug: devices are enumerated once at boot.
- Hubs, interrupts or MSI, the report protocol (scroll wheel), and every class other than HID boot devices.
- Safe Mode starts before USB, so it reads the PS/2 keyboard only (firmware PS/2 emulation covers most real machines).

### Phase 27 — Heap and identity-map redesign + architecture separation (closed in 0.27.0)

Done; see the table above, CHANGELOG `[0.27.0]`, `docs/memory.md` and `docs/arch.md`. 27-A gave the kernel a direct map of physical RAM at `0xC0000000` (up to 512 MB), a 64 MB heap of its own at `0xE0000000` and an MMIO window, so the PMM manages up to 512 MB and `exec()` takes programs up to 16 MB. 27-B moved the x86 code to `arch/x86/` behind `include/arch/`; the `source_rules` case fails on assembly or an `arch/` header outside `arch/`. The selftest grew to 41 tests, and its disk-full test found a FAT16 rewrite bug, fixed in this phase. Carried over, not done in this phase:

- The identity map still covers the first 8 MB: the boot code and the legacy drivers (VGA text, ATA, the static AHCI/xHCI structures) use it. Moving them to `phys_to_virt()` is not needed by any later phase.
- The kernel heap grows a page at a time up to 64 MB and never shrinks (`docs/memory.md`).

### Phase 28 — Linear framebuffer + simple GUI

- **Goal:** move off VGA text mode into a real graphics mode (pixels), with rectangular windows and mouse support.
- **Approach:** GRUB2/Multiboot2 can hand over a linear framebuffer directly via a Multiboot2 protocol tag (no need for a real GPU driver like VBE/BIOS calls, which don't work anymore once protected mode has been entered) — just request it in `grub.cfg` and read the physical address from the structure.
- **Main risk / note:** without a working mouse (Phase 26), a "GUI" with no decent input has limited value — recommended after Phase 26, even though the framebuffer itself has no technical dependency on USB.
- **Depends on:** none technically, but gains much more value after Phase 26 (mouse).

- 28-A: **Cathode**, the graphics API / framebuffer driver (the linear framebuffer from the Multiboot2 tag and the drawing primitives on top of it)
- 28-B: **Raster**, the launcher/grid: the GUI this phase delivers, built on top of Cathode
- 28-C: **portability groundwork for programs** ([compatibility.md](docs/compatibility.md)): programs reach the kernel only through libnos, and the instruction that enters the kernel lives in `user/lib/arch/<arch>/`; ABI structures use fixed-size fields with their size and offsets checked at compile time; machine code only in `arch/` and `user/lib/arch/`, enforced by `source_rules`; CI compiles libnos and every program for a second architecture (x86-64, host compiler, `portable_build`) so a 32-bit assumption fails the build long before a port exists.
- 28-C: **the Super (Windows) key** opens Raster from anywhere, also with another program open (Raster on top, the program waits and keeps its place), and closes it from inside Raster (`kernel/launcher.c`, docs/input.md)
- Windows are not part of this phase: several programs on screen at once and **Alt+Tab** to switch between them go to "After 1.0: windows" below. Raster runs one program at a time.

### Phase 29 — Syscall deprecation and compatibility strategy

- **Goal:** allow evolving/fixing existing syscalls without breaking already-compiled user programs — important especially once the project adopts real semver (documented milestone: once the project reaches v1.0.0, the syscall interface becomes the reference "public API", per `CHANGELOG.md`).
- **Approach (to be decided in detail when this phase is implemented, but the general direction is):**
  - Never remove or rewrite the behavior of an existing syscall number once the project is past v1.0 — instead, add a NEW syscall number (e.g. `SYS_WRITE_FILE_V2`) for the new behavior, keeping the old one working as before, documented as deprecated in `kernel/syscall.h` with an explicit comment pointing to its replacement.
  - Consider introducing a small shared library (a minimal libc-style layer) that user programs link against, instead of issuing `int 0x80` with a raw syscall number directly — this allows swapping the implementation underneath (including redirecting old calls to new syscalls internally) without recompiling existing user programs, similar to glibc's role on Linux. (libnos, added in `[0.15.1]`, is the start of this.)
  - Before v1.0.0, syscall changes remain free (as already documented — major version 0 allows any change), so this phase's compatibility discipline only actually takes effect once the project reaches v1.0.0.
- **Make the syscall ABI independent of the architecture, before it is frozen at 1.0.** Fixed-size types only in every syscall argument and result (`uint32_t`, `uint64_t`, never `int`, `long` or a pointer-sized integer where the width matters), pointers passed as explicit 64-bit-safe values, structure layouts with fixed sizes and explicit padding, and nothing in the documented interface that depends on `int 0x80` (the instruction that enters the kernel becomes an implementation detail of the architecture, listed in `docs/syscalls.md` as "x86 32-bit: `int 0x80`"). Once 1.0 freezes the ABI, a port to another architecture then needs a new entry mechanism and not a new ABI.
- **Binary compatibility test, the thing that backs the 1.0 promise.** Keep the compiled programs of every released version (the user ELF files and, for each, a small script of what it must print) in the repository, and run all of them on the current kernel in CI on every change (`make test` case `compat`): an old program that stops running, or prints something else, fails the build. Starts with the programs of the first release made after the ABI freeze and is extended at every release (`make snapshot` already stores the previous kernel; this stores its programs too).
- **Detailed rules:** [docs/compatibility.md](docs/compatibility.md) lists the rules this phase turns into code and tests (R1-R13) and the lessons from Linux, Windows, macOS and Android behind them.
- **The compatibility rules of [compatibility.md](docs/compatibility.md) that are still open:** 64-bit time in nanoseconds with no tick rate exposed, replacing the 32-bit `SYS_UPTIME` (R4), unknown flags and reserved fields refused in every call and a size field in structures that may grow (R5), named error codes (R6), 64-bit pointers in any structure that holds one (R3), and *since*/*status* columns in `docs/syscalls.md` (R12).
- **An application format that can carry more than one architecture.** Today a program is one i686 ELF file. Before the ABI freezes, decide the package layout that lets one download hold a build per architecture (for example a directory or archive with `x86/prog.elf`, `x86_64/prog.elf` and a small manifest with the name, the ABI version and the architectures), and teach `exec` and the installer of Phase 32 to pick the right one. Decided and documented in this phase, built as far as 32-bit x86 needs it; the other entries fill in as ports arrive. See [compatibility.md](docs/compatibility.md).
- **Done in 0.29** (CHANGELOG `[0.29.0]`): named error codes with Linux's numbers in every call (R6); `SYS_CLOCK`, 64-bit nanoseconds since boot, and `SYS_ICMP_ECHO` with a size field, replacing `SYS_UPTIME` and `SYS_PING`, which are obsolete and leave at 1.0 (R4, R5); every flag, mode, color and clock id checked (R5); *since*/*status* columns in `docs/syscalls.md`, checked by `release_checklist` (R12); `docs/syscalls.md` split into the call list and an "x86 32-bit binding" section; the printing calls documented as output for people only (R11); the `compat` case with programs of 0.27 and 0.28 and the new `abicheck`, which every release from 0.29 stores; app directories `NAME.APP` with one ELF per architecture and a manifest (`tools/mkapp.py`, case `app_dir`). R3 waits for the first structure that holds a pointer; none does today.
- **Main risk / note:** this is more an architecture/process discipline decision than a single isolated code feature — it may not require one-off "implementation," but rather be applied gradually as each future syscall is added/changed after v1.0.0.
- **Depends on:** none technically, but only makes sense to actively apply starting at the v1.0.0 milestone (real semver).

### Phase 30 — Second pass of audit fixes

- **Goal:** close the items from the old audit that require design, not just a mechanical fix (they were left out of 17-A on purpose).
- **Depends on:** Phase 18 (HAL) — part of this touches the same I/O areas the HAL abstracts.

- Per-process fault isolation in `idt.c` — today any exception (including a user process's page fault) hangs the whole kernel; it should kill only the offending process
- Whole-operation lock in FAT16 — today only the individual sector is protected by the ATA gate, not the complete `fat16_write_file`/`fat16_create` operation against two processes writing at the same time
- Machine assumptions in the kernel ([compatibility.md](docs/compatibility.md) R8): the page size from one `arch/` constant, memory barrier helpers (`cpu_wmb()`/`cpu_rmb()`/`cpu_mb()`) on the AHCI, xHCI and e1000 rings, a `uaddr_t` type for user addresses in the syscall handlers, byte-wise helpers for unaligned data in packets and disk structures; then the portable kernel files join the x86-64 build of `portable_build` (R9)
- **Done in 0.30** (CHANGELOG `[0.30.0]`): a fault in a user program (divide error, bad address, protection fault) ends only that program, with a `[FAULT]` line, and the boot shell still takes the crash pipeline so `crash` keeps working ([scheduler.md](docs/scheduler.md)); every public FAT16 call runs whole under one sleeping, recursive lock, released if its owner dies ([filesystem.md](docs/filesystem.md)); R8 in the kernel as listed above, and every kernel C file passes the 64-bit checks of `portable_build`. Selftest 44 and 45 cover the first two. Unaligned data needed no new helpers: the network code already reads headers byte-wise and the disk and ELF structures are `packed`; the ramfs count is now read byte by byte.

### Phase 31 — General polish (closed in 0.31.0)

Done in 0.31.0, except the Windows test of `docs/setup.md` (last item), which is carried over again: there is still no Windows machine to run it on. Added on the owner's request: a PS/2 mouse driver, for v86 (the site's Try It), which has no USB.

- **Goal:** final UX/consistency review before the v1.0 milestone, not a new feature.
- **Depends on:** makes the most sense with the command/error surface already mature (hence it sits near the end).

- `mv`/`cp` (once `unlink` — Phase 22 — exists)
- Process start state and FPU ([compatibility.md](docs/compatibility.md) R11): a program starts with every general register zero except the stack and instruction pointers and EFLAGS with only the interrupt flag (today it gets what the kernel left), `argc`/`argv` on the stack in a documented layout, and the x87/SSE registers saved per process on a context switch (`fxsave`), so two programs using floating point no longer corrupt each other. Only then do the Makefiles drop `-mno-sse -mno-mmx -mno-80387`. DOOM needs this.
- `lseek` (positional file access; a generic filesystem capability like `mv`/`cp` — the DOOM port's WAD reading (`W_wad.c`) needs it as a hard requirement, so it must land before Phase 34)
- Standardize shell error messages (today each command has its own style)
- Stress test with a huge command line / many spaces
- Measure boot time as a reference for future performance
- Re-read the README with "a stranger's eyes" before the release
- Multiple commands per line with `;` (low priority, optional). Done in 0.31.
- Actually test `docs/setup.md` on Windows (not blocking; no environment was available when this was written — carried over from Phase 17; macOS is out of scope)

### Phase 32 — FAT32 and an installer (closed in 0.32.0)

Done in 0.32.0. One part of the approach changed: block LBAs stay 32-bit inside the kernel (`block_read_sector()` takes a `uint32_t`, 2 TB). The structures the new disk system calls exchange already use 64-bit sector numbers, and the installer caps its partition at 32 GB, so the internal type can widen later without an ABI change. The installer refuses any disk whose sector 0 holds data (not only one with partitions) unless given `--force`.

- **Goal:** FAT16 tops out at 2 GB per volume, and with AHCI (Phase 25) the disks are bigger than that. FAT32 raises the limit, and an installer lets the system live on a disk of its own instead of only running from an ISO. FAT16 keeps working: existing 32 MB images and the whole test suite stay valid.
- **Approach (32-A):** a FAT32 implementation beside `kernel/fs/fat16.c`, picked at mount time from the BPB (the cluster count decides the type, as the FAT spec says, not the label): 32-bit FAT entries, the root directory as a normal cluster chain (`BPB_RootClus`), FSInfo, the second FAT kept in sync, long enough clusters chains for multi-GB volumes. The VFS interface does not change; common code (dirent lookup, path resolution) is shared rather than copied, and the duplicated-logic rule of CLAUDE.md applies (a fix lands in both). `tools/make_disk.sh` learns to build a FAT32 image too. Block LBAs become 64-bit-capable (today `block_read_sector()` takes a `uint32_t`, which is 2 TB).
- **Approach (32-B), the installer:** a program (or a Safe-Mode-free shell command) that partitions a blank disk (MBR, one FAT32 partition), copies the kernel, the ramfs and the boot configuration to it and writes the boot code. The boot code is not reimplemented in the kernel: the build produces an install payload with GRUB's own images (`grub-mkimage`/`grub-install` run at build time into a template), and the installer only writes it and the files. The test boots an empty AHCI disk from the ISO, runs the installer, powers off, and boots from that disk alone with the ISO removed.
- **Tests:** FAT32 round trips (create, write across clusters, delete, directories, a volume bigger than 2 GB sparse-file image), the selftest on a FAT32 disk, FAT16 untouched (`make test` unchanged), the installer boot test above.
- **Main risk / note:** two filesystems doubles the surface of the code that already had races (docs/filesystem.md); Phase 30's whole-operation FAT lock should land first or together. Writing a bootable disk is the first operation that can make a real machine unbootable, so the installer refuses a disk that has partitions unless told otherwise and is exercised only on test images.
- **Depends on:** Phase 25 (AHCI), Phase 30 (FAT lock).

- 32-A: FAT32
- 32-B: installer

### Phase 33 — Run the test suite outside QEMU (closed in 0.33.0)

Done in 0.33.0 with Bochs. VirtualBox was not done: it needs VT-x or AMD-V, which neither the cloud hosts nor GitHub's standard runners offer, so it would only ever report SKIP. It stays as an item in `docs/TODO.md` (not blocking) and is written when a host with hardware virtualization runs the suite; the phase closes on what can run headless and unattended today.

- **Goal:** QEMU hides bugs (its IDE, timer and e1000 models are forgiving; the ATA probe flake of 0.24.2 and the idle-loop wakeup showed it). Run the same automatic suite on other virtual machines too, headless and without a person, so a bug that one emulator masks shows up in another.
- **Approach:** the harness (`tools/test/qemu_driver.py`) gets a driver interface (start, serial log, screen text, keys, power off) with one implementation per hypervisor. Bochs first (it has a headless mode, a serial port to a file, a debugger console to read the screen and a keyboard injection command), then VirtualBox through `VBoxManage` (`--headless`, serial to a file, `controlvm keyboardputscancode`, a screenshot or the VM's text screen for the screen checks). Each case declares what it needs (screen read, key injection, a network backend with frame injection, a second disk); a case that a driver cannot do is reported as SKIP for that driver, never as a pass. CI installs Bochs and runs it on every push to `current` and `stable`; VirtualBox needs a host with hardware virtualization, so it runs where the runner allows it and the gate (`make test-stable`) reports it plainly when it cannot.
- **Tests:** the suite itself on each VM (boot, selftest, Safe Mode, AHCI where the VM has it, stability boots); a deliberately broken kernel in each driver's own test to prove a failure is reported as a failure.
- **Main risk / note:** the three VMs differ on timing and on what they emulate (Bochs has no e1000 filter-dump, VirtualBox has no QMP); expect new real bugs in BooleOS, which is the point, and keep each as its own item.
- **Depends on:** Phase 25 (AHCI, since VirtualBox's usual disk is SATA) and the stable-gate tooling of 0.25.0 (`make test-stable`).
- **Result (0.33.0):** the Bochs driver runs the suite (`make test-bochs`, CI job `bochs` on every branch, `make test-stable DRIVER=bochs` on `stable`); `driver_check` proves on each driver that a failure is seen as one. Bochs found two real bugs, both fixed with a case each: a spurious IRQ 7 crashed the kernel, and a VGA without VBE gave a black screen. Bochs runs without VBE because its RFB display cannot draw the 32 bpp framebuffer (docs/testing.md "Test drivers"), so the GUI stays covered by QEMU. VirtualBox is not done: it needs VT-x or AMD-V, which the hosts that run the suite lack; `--driver virtualbox` reports SKIP and docs/TODO.md keeps the item.

### Phase 34 — DOOM engine port

- **Goal:** the first proof that BooleOS runs real, complex third-party software. It is the last feature phase before 1.0; Phase 35 then reviews and freezes the ABI. Scope explicitly cut: no audio, no performance target, just actually running.
- **Engine source:** doomgeneric (a Chocolate Doom fork made for porting: GPL-2.0-or-later, so it can be used in a GPL-3.0-or-later tree). Its machine layer is six functions (`DG_Init`, `DG_DrawFrame`, `DG_SleepMs`, `DG_GetTicksMs`, `DG_GetKey`, `DG_SetWindowTitle`) that 34-A writes against libnos and Cathode. Chosen as the conservative option: the original 1997 release needs more rewriting of its Linux-specific `i_*` files, and doomgeneric is what most hobby OS ports use.
- **Licensing:** the engine (GPL since 1997) can go in the repo; the WAD NEVER goes in the repo — the user injects `doom1.wad` (shareware) or Freedoom on their own.
- **Depends on:** Phase 28 (framebuffer/GUI). Also uses `lseek` from Phase 31 (general polish). It comes after Phases 32 (FAT32, installer) and 33 (tests outside QEMU) so the game's disk and the emulators it will be run on are already covered.

- 34-A0: the C library the engine calls, in libnos (MIT), each part with selftests and an `abicheck`-style compat check. Nothing in the roadmap planned it until the owner approved it on 2026-12-12. The list comes from the engine source itself, not from memory: building doomgeneric's engine files (the ones its own Makefile lists, without a platform file) leaves these symbols undefined:
  - files: `fopen`, `fclose`, `fread`, `fwrite`, `fseek`, `ftell`, `fflush`, `remove`, `rename`, `mkdir`, with `FILE` on the file system calls and `SYS_SEEK`;
  - output: `printf`, `fprintf`, `vfprintf`, `snprintf`, `vsnprintf`, `puts`, `putchar`, `stdout`, `stderr`;
  - strings: `strcpy`/`strncpy`, `strcasecmp`/`strncasecmp`, `strdup`, `strchr`, `strrchr`, `strstr` (next to the `mem*`, `strlen`, `strcmp`, `strncmp` libnos has);
  - ctype: `isspace`, `isalpha`, `isprint`, `toupper`, `tolower`;
  - stdlib: `malloc`, `calloc`, `realloc`, `free`, `atoi`, `atof`, `abs`, `fabs`, `exit`, `errno`, and `sscanf` with `%d`, `%i`, `%x`, `%o` (the config file);
  - `system` is only called to show an error box with zenity and can fail, so it is a stub that returns -1;
  - a sleep in milliseconds for the frame loop (`DG_SleepMs`): a small system call that puts the process to sleep is preferred to a busy loop on `SYS_CLOCK` and `yield`, so DOOM does not burn the CPU while it waits.
  `malloc` is a small allocator over the block of 34-B: the engine's zone takes one big block from it at startup, and other code calls `malloc` and `free` directly.
- 34-A: portability layer (`i_video`/`i_system`/`i_input` in the original code) using BooleOS's framebuffer, input and timer — reuse 100% of the original game logic (physics, AI, software rendering) untouched
- 34-B: integrate the single-block memory reservation syscall (a one-shot "reserve N MB contiguous" call, `sbrk`-style but called once — DOOM's Z_Zone allocator requests one large block at startup and manages it itself; the rest of the engine still calls `malloc`, `calloc`, `realloc` and `free`, which 34-A0's allocator serves from the same reservation); `lseek` for WAD reading already comes from Phase 31
- 34-C: build/link of the full engine running on BooleOS, first menu screen appearing
- 34-D: actually playing without crashing (functional level, no audio)
- **DOOM is also the model of a portable program.** Its code touches the machine only through `i_video`/`i_system`/`i_input`, and those are written against libnos and Cathode alone (no assembly, no x86 assumption), so the same port builds for x86-64 in `portable_build` and later runs on every architecture BooleOS supports without changes. Third-party software ported later follows the same pattern ([compatibility.md](docs/compatibility.md)).
- **Result (0.34.0):** `run doom` plays under QEMU with Freedoom: title, new game, walking and quitting (case `doom`, which plays only when `DOOM_WAD` points at a WAD). The C library and the two calls landed as planned. Left for Phase 35: `rename` as a system call, a shell `run` that waits, and faster seeking in large files (a 28 MB WAD takes about a minute to start). A test on real hardware by the owner is still to come.

### Phase 35 — Full ABI review, freeze and release candidate (v1.0.0 milestone)

- **Goal:** 1.0 promises that a program built for it runs on every 1.x release, so everything in the ABI at that point stays for good. This phase checks the whole interface once more before that promise starts, instead of freezing it as it happens to be. Added on the owner's request on 2026-12-12, who also asked that it recheck everything and not only what DOOM touches.
- 35-A: **full review of the ABI before the freeze.** Every system call and every structure in the shared headers, not only the ones DOOM used. Each one is checked against:
  - the rules of [compatibility.md](docs/compatibility.md) (R1 to R13), one by one;
  - its error codes: named, Linux's numbers (R6), and every failure path documented;
  - its flags and reserved fields: unknown bits rejected (R5), room left where a later version may need it;
  - sizes and layout: fixed-width types, explicit padding, sizes pinned by `_Static_assert` (R2);
  - 64-bit readiness: pointers inside structures as 64-bit integers (R3), times, sizes and offsets as 64-bit (R4), nothing that depends on `int 0x80` beyond the x86 32-bit binding;
  - naming: one style for calls, structures, constants and libnos functions;
  - documentation: `docs/syscalls.md` matches the code, with its *since* and *status* columns right (R12), and no behavior programs can rely on that is not written down (R11).
  The findings go in a written list (`docs/abi-review-1.0.md`), each one with what was found and what was done, and every one is fixed or explicitly kept with a reason before 35-C. The obsolete calls that Phase 29 marked to leave at 1.0 (`SYS_UPTIME`, `SYS_PING`) leave here.
- 35-B: fix what the DOOM port showed is missing or badly shaped: a call DOOM needed that does not exist, one it had to work around, a structure it had to convert. Same rules as 35-A.
- 35-C: **the freeze.** The system call table and the structures are locked; from here, a change follows Phase 29 (a new number, the old one kept and marked deprecated). The `compat` programs of the release candidate become the conformance suite that every 1.x release must pass, in CI, with no exceptions. R10's policy switches to required (a program without the ABI note, or built before 1.0, is refused with a "recompile" message, as already decided in 0.28).
- 35-D: a guide to writing a BooleOS app (`docs/` and the site): setting up the SDK, building, the app directory format, the calls a program may use and the promise it gets. It is written after the freeze so it describes the ABI that stays.
- 35-E: **release candidate, not 1.0.** The cloud work stops at a pre-1.0 tag (`v1.0.0-rc.1`), which carries DOOM ready to run. The owner tests DOOM on a real PC. If something fails, the fix goes out as `v1.0.0-rc.2` and so on; `v1.0.0` is tagged only after the owner has tested it himself and said so.
- **Depends on:** Phase 34 (DOOM is the first large outside program on the ABI, which is where gaps show up) and the release gate.

**v1.0.0** closes after Phase 35, once the owner has tested the release candidate.

## Recommended priority order

**Phase 24 → 25 → 26 → 27 → 28 → 29 → 30 → 31 → 32 → 33 → 34 → 35 → v1.0.0.**

Dependency notes:

- Phase 23-C depended on Phase 21 (COW fork), which closed in 0.21.0.
- The heap/identity-map redesign (a heap that does not share the 4–8 MB pool with processes, and a way to reach physical frames above 8 MB) is Phase 27, together with the `arch/x86` separation. The DOOM port (Phase 34) needs it first.
- Phase 27 depends on Phase 18 (HAL).
- Phase 30 depends on Phase 18 (HAL).
- Phase 32 depends on Phase 25 (AHCI) and Phase 30 (FAT lock); Phase 33 on Phase 25 and the release gate.
- Phase 34 depends on Phase 27 (heap), on Phase 28 (framebuffer), on `lseek` and floating point from Phase 31, and 34-A depends on the C library of 34-A0.
- Phase 35 depends on Phase 34.

Rationale: first close accumulated debt and build the safety/portability foundation, then improve the app-development flow, then the process/filesystem/memory work, then the drivers (lowest environment-change risk first, the largest complexity jump — xHCI — last), then the GUI, and finally the second audit pass, polish, the DOOM port and a full review of the ABI before it is frozen at 1.0.

## After 1.0: Anode, the SDK in its own repository

Anode is the name of the BooleOS SDK, chosen by the owner on 2026-12-12. Until 1.0 it stays in this repository (`sdk/`, libnos in `user/lib/`, `docs/sdk.md`), because the ABI changes with each version and a separate repository would need two matching releases every time. Once Phase 35 freezes the ABI, Anode moves to its own repository as a package ready to download: the cross-compiler, the libnos headers and library, and Balun to run programs on the developer's own system.

## After 1.0: windows

Moved out of Phase 28, which delivers a full-screen launcher (Raster) and the Super key. A window system is new API on top of the frozen ABI, so it is MINOR work, not a new MAJOR.

- Windows: several programs on screen at once, each drawing into its own rectangle; Cathode composes them.
- **Alt+Tab** switches between the open programs (the keyboard goes to the one in front, the others wait, as the Super key's Raster already does with the program underneath).
- The Super key keeps opening and closing Raster on top of the windows.

## After 1.0: other architectures

A short plan, not a commitment to dates. The order matters more than the list.

- **1.0 = the ABI frozen**, with compatibility for old programs: a program built for 1.0 keeps running on every 1.x release (Phase 29 sets the rules, including an ABI that does not depend on the architecture).
- **Ports come after that:** x86-64, ARM, LoongArch and RISC-V, each as a new directory next to `arch/x86` (Phase 27) behind the same interfaces. A port is MINOR work (additive), not a new MAJOR, as long as the syscall ABI does not change.
- **Near the end of 0.x, a minimal x86-64 that only boots in QEMU** (long mode, paging, serial output, the HAL answering) to prove that the separation of Phase 27 and the architecture-independent ABI of Phase 29 hold up before 1.0 freezes them. It is a test of the design, not a supported port.
- **A portable program format, in the spirit of WebAssembly.** One binary that runs on every architecture, compiled or interpreted by the system on first run, so a program does not need one build per architecture. Researched after 1.0; the multi-architecture package of Phase 29 covers the gap until then.
- **An x86-32 translator for the other ports**, so programs built for 32-bit x86 1.x keep running on x86-64, ARM, LoongArch and RISC-V (like Rosetta or FEX). x86-64 can run them natively in a compatibility mode first; the translator is for the rest.
- **The 32-bit x86 system becomes a frozen LTS** (security and bug fixes only) in the 1.x release in which the other ports are ready.
