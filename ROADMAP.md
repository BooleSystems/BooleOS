# BooleOS — Future roadmap

The table below is the granular phase table: one row per phase AND per
sub-phase, for both completed work (Phases 0–24, detailed in `README.md`,
`CHANGELOG.md` and `docs/`) and planned work (Phases 25–31, ending at the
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
| **25** | AHCI driver | 🔜 Planned | below |
| **26** | USB HID via xHCI | 🔜 Planned | below |
| **26-A** | Enumerate the xHCI controller | 🔜 Planned | below |
| **26-B** | Port reset | 🔜 Planned | below |
| **26-C** | Enumerate the connected device | 🔜 Planned | below |
| **26-D** | Parse HID reports | 🔜 Planned | below |
| **26-E** | USB HID keyboard driver | 🔜 Planned | below |
| **26-F** | Deflection — canonical input event (unifies PS/2 + USB HID) | 🔜 Planned | below |
| **27** | Linear framebuffer + simple GUI | 🔜 Planned | below |
| **27-A** | Cathode — graphics API / framebuffer driver | 🔜 Planned | below |
| **27-B** | Raster — launcher/grid, the GUI delivered in this phase (on top of Cathode) | 🔜 Planned | below |
| **28** | Syscall deprecation/compatibility strategy | 🔜 Planned | below |
| **29** | Second pass of audit fixes | 🔜 Planned | below |
| **30** | General polish | 🔜 Planned | below |
| **31** | DOOM engine port (v1.0.0 milestone) | 🔜 Planned | below |
| **31-A** | Portability layer (`i_video`/`i_system`/`i_input`) | 🔜 Planned | below |
| **31-B** | Single-block memory reservation syscall integration for the engine's allocator | 🔜 Planned | below |
| **31-C** | Full engine build/link, first menu screen | 🔜 Planned | below |
| **31-D** | Playable without crashing (no audio) | 🔜 Planned | below |

## Detailed planning (Phases 21–31)

The table above gives the one-line summary of each planned phase. This section expands each one with its goal, intended approach, main risk, and dependencies on other phases, as of the current planning pass. No code has changed as part of this — this is a documentation-only update.

History of the numbering: the phases once listed as 17–22 (copy-on-write `fork()`, `e1000`, AHCI, xHCI, framebuffer/GUI, syscall deprecation) were renumbered in a full restructuring of the roadmap after Phase 16 (FAT16 subdirectories landing as Phase 15 and pipes as Phase 16 are recorded in CHANGELOG.md `[0.15.0]`/`[0.16.0]`). Later, the separate "technical prerequisites for DOOM" phase was folded away: `lseek` moved into general polish (alongside `mv`/`cp`, since it is a generic filesystem capability) and the single-block memory reservation syscall DOOM needs — its own allocator asks for one large contiguous block once at startup — was folded into the DOOM engine port phase itself; DOOM does not need a full userland `malloc`/`free`. Finally, when the crash-handler phase was implemented it took number 20, and every planned phase after it moved up by one (copy-on-write `fork()` is now 21, `unlink()` 22, memory release 23, `e1000` 24, AHCI 25, xHCI 26, framebuffer/GUI 27, syscall deprecation 28, audit pass 2 29, polish 30, the DOOM port 31). Numbers quoted in older CHANGELOG entries and commit messages use the numbering of their time.

### Phase 17 — Cleanup A (closed in 0.17.0)

Done; see the table above and CHANGELOG `[0.17.0]`. One item carried over, not blocking: **test `docs/setup.md` end-to-end on Windows** (no machine available; macOS is out of scope). Do it whenever a Windows environment is available, or in Phase 30 (polish).

### Phase 18 — Safety/portability foundation (closed in 0.18.0)

Done; see the table above, CHANGELOG `[0.18.0]`, `docs/hal.md` and `docs/safemode.md`. Items from the original plan that were deliberately **not** done in this phase, carried over:

- Safe Mode's GRUB entries **GUI debug** and **Text mode**, and "reboot into GUI debug" in its reboot submenu — they need the GUI (Phase 27); for now the menu has Default, serial debug mode, Safe Mode and the previous release.
- Safe Mode's **erase** action (can call `fat16_unlink()` directly since Phase 22; not written yet) and the **disk check with verify-only vs. verify-and-repair** submenu (an fsck-like feature; its own sub-phase, not scheduled yet). The restricted shell is read-only for now.

### Phase 19 — SDK / app-development experience (closed in 0.19.0)

Done; see the table above, CHANGELOG `[0.19.0]` and `docs/sdk.md`. `exec()` finds programs with `vfs_open()` (ramfs, then FAT16) — no second lookup — the ELF loader validates the file against its real size, libnos has a minimal `printf` family, and `sdk/` plus `docs/sdk.md` let someone write, build and run a program without rebuilding the ISO. Carried over, not done in this phase:

- Programs on FAT16 are limited to 192 KB and are read whole into a fixed 256 KB heap that cannot grow once processes exist (`PROGRESS.md`, "Known technical debt"). Phase 23 did not fix the underlying heap/identity-map design, so this limit is still there and that work has no phase scheduled yet; a program bigger than that, such as the DOOM engine of Phase 31, needs it first.
- `run` passes no arguments to a program (`nos_exec()` can); there is no `argc`/`argv` convention yet.
- The printf family has no floating point, no 64-bit integers and no `#` flag.

### Phase 20 — Crash handler leads into Safe Mode (closed in 0.20.0)

Done; see the table above, CHANGELOG `[0.20.0]` and `docs/safemode.md`. An unhandled CPU exception saves a crash record in the boot config sector through polling-only ATA I/O, shows the red screen, and resets the machine; the next boot goes to Safe Mode with the reason and a "view last crash details" screen; the `crash <de|pf|gpf>` shell command tests the whole pipeline (`make run-reboot-test`). Carried over, not done in this phase:

- A crash *inside* the saving code (the re-entry guard), a crash before the disk is up (the halt path) and a fault in kernel mode were not exercised by the manual test; the `crash` command faults in ring 3 (BooleOS has no per-process fault isolation yet, so it takes the same fatal path).
- Per-process fault isolation (a user-mode fault killing only that process instead of the machine) is Phase 29's item ("Per-process fault isolation in `idt.c`") and would change what a user-mode crash does.

### Phase 21 — Copy-on-write `fork()` (closed in 0.21.0)

Done; see the table above, CHANGELOG `[0.21.0]` and `docs/memory.md`. `fork()` shares the parent's pages read-only with a `VMM_COW` PTE bit and a per-page reference count in the PMM; the first write copies the page. It also took over the data-page part of Phase 23: `process_exit()` drops the process's reference to each user page, so 23-A and the data-page half of 23-C are done. The page directory and page tables still leaked then (23-B, closed in Phase 23).

### Phase 22 — `unlink()`/`rmdir()` (closed in 0.22.0)

Done; see the table above, CHANGELOG `[0.22.0]` and `docs/filesystem.md`. `fat16_unlink()`/`fat16_rmdir()` mark the dirent `0xE5` and free the cluster chain in every FAT copy, dirent first. `rmdir` of a non-empty directory is an error, not recursive, matching the approach decided here. `SYS_UNLINK`/`SYS_RMDIR` (35/36), libnos `nos_unlink()`/`nos_rmdir()`, selftest expanded to 31 tests. The directory-sector race under concurrent access (two processes writing the same sector) is documented as known debt, not fixed — still Phase 29's whole-operation FAT16 lock.

### Phase 23 — Memory/CR3 release in `process_exit()` (closed in 0.23.0)

Done; see the table above, CHANGELOG `[0.23.0]` and `docs/memory.md`. 23-A and 23-C (data pages, per-page reference count) had already landed inside Phase 21; 23-B was the rest: `process_exit()` now frees the page directory and the process's page tables through `vmm_destroy_directory()`. The `fork()` and `exec()` failure paths free their half-built directory, `sys_kill()` of the caller's own pid no longer returns to user mode, and `pmm_free_page()` reports a double free on the serial port. Carried over, not done in this phase:

- The fixed 256 KB kernel heap and the identity-map design (the heap lives in the 4–8 MB range the PMM also hands to processes, and the kernel reaches physical frames only through the 0–8 MB identity map) were not touched. The 192 KB limit on FAT16 programs follows from them. This work has no phase scheduled and is a prerequisite of the DOOM port (Phase 31).
- Three older problems found on the way are recorded in `docs/TODO.md` and not fixed: a stale ATA waiter pointer after a process is killed mid-command, a reserved child that stays blocked if its parent dies before making it ready, and `elf_load()` leaking a frame if two segments share a page.

### Phase 24 — `e1000` driver + minimal TCP/IP (closed in 0.24.0)

Done; see the table above, CHANGELOG `[0.24.0]` and `docs/network.md`. 24-A is the raw driver (`kernel/drivers/e1000.c`: BAR mapped uncached, 16-descriptor RX/TX rings, polling), 24-B is ARP and 24-C is IPv4 plus ICMP echo: the guest answers ping and can ping (`SYS_PING`, shell `ping`). The stack runs from the idle loop, needs no lock, and keeps the e1000 IRQ masked. Validated in QEMU by the headless harness (`make test`), which this phase also added. Carried over, not done in this phase (`docs/network.md`, "Limits"):

- One ping at a time, no ICMP errors, no fragment reassembly, no IPv4 options. A second network user (UDP, TCP) needs a request queue first.
- Turning on the e1000 IRQ would cut the receive latency below one tick; it needs an IRQ-to-network hand-off that does not exist yet.
- A kernel mapping made after the first process exists reaches no live process directory (`docs/memory.md`). Every driver maps at boot today.

### Phase 25 — AHCI driver (modern SATA)

- **Goal:** disk access on a real SATA controller via AHCI, not just the legacy emulated IDE.
- **Approach:** requires switching the QEMU machine to `-machine q35` (the ICH9 chipset exposes AHCI; the default i440FX chipset doesn't). **Also update `user/selftest.c`'s Intel 440FX check (`8086:1237`, test "PCI: Intel 440FX host bridge") to q35's host bridge IDs — it fails there by design.** AHCI uses memory-mapped registers (BAR5) with a "command list" + "FIS" structure, quite different from the current ATA PIO interface. The VFS interface (`vfs_read`/`vfs_write`) shouldn't need to change — only the driver underneath it.
- **Main risk / note:** switching QEMU machine type also changes which PCI devices get enumerated (different chipset = different IDs) — this is expected, not a bug, but can be confusing if tested without knowing this in advance.
- **Depends on:** Phase 11 (PCI). Recommended after Phase 24 (networking), since networking doesn't require a chipset switch — this isolates the environment change to a single phase.

### Phase 26 — USB HID via the xHCI controller

- **Goal:** keyboard/mouse working over USB — essential for running on modern hardware without a physical PS/2 port.
- **Approach:** xHCI has its own descriptor structures and considerably more state than AHCI, with a full USB protocol stack on top (device enumeration, descriptors, endpoints, control and interrupt transfers).
- **Main risk:** by far the largest scope/complexity jump in the entire roadmap — treated as its own sub-roadmap rather than one monolithic phase.
- **Depends on:** Phase 11 (PCI). Technically independent of Phases 24–25, but recommended to come last among the driver phases since it's the largest complexity jump.

- 26-A: enumerate the xHCI controller
- 26-B: port reset
- 26-C: enumerate the connected device
- 26-D: parse HID reports (a real keyboard/mouse)
- 26-E: USB HID keyboard driver (takes the parsed HID reports of 26-D and turns them into key events; the mouse side stays with 26-D)
- 26-F: **Deflection**, the canonical input event (unifies PS/2 + USB HID)
  - **Why:** the PS/2 driver and the new USB HID driver each deliver data in their own raw format (PS/2 scancode vs. parsed HID report). This sub-phase unifies them before any app reads input, so no app needs to know whether the keyboard is PS/2 or USB.
  - Define a single `input_event_t`: event type (key down / key up) + a BooleOS-own standardized keycode enum (neither raw PS/2 scancodes nor USB usage codes) + source `device_id`.
  - The PS/2 driver and the USB HID driver (built in 26-A–26-E) translate their raw format into `input_event_t` and push it onto one kernel-wide queue.
  - Apps read only from that single queue, never from a device driver directly.
  - `device_id` will later allow telling apart several keyboards plugged in at once (e.g. per-device local multiplayer); no extra implementation now — the field just has to exist and be filled in correctly from the start.
  - **Why here and not later:** every GUI app built from Phase 27 on (launcher, settings, DOOM) reads input through the standard queue from day one, avoiding rewrites when more input backends (Bluetooth, etc.) appear.

### Phase 27 — Linear framebuffer + simple GUI

- **Goal:** move off VGA text mode into a real graphics mode (pixels), with rectangular windows and mouse support.
- **Approach:** GRUB2/Multiboot2 can hand over a linear framebuffer directly via a Multiboot2 protocol tag (no need for a real GPU driver like VBE/BIOS calls, which don't work anymore once protected mode has been entered) — just request it in `grub.cfg` and read the physical address from the structure.
- **Main risk / note:** without a working mouse (Phase 26), a "GUI" with no decent input has limited value — recommended after Phase 26, even though the framebuffer itself has no technical dependency on USB.
- **Depends on:** none technically, but gains much more value after Phase 26 (mouse).

- 27-A: **Cathode**, the graphics API / framebuffer driver (the linear framebuffer from the Multiboot2 tag and the drawing primitives on top of it)
- 27-B: **Raster**, the launcher/grid: the GUI this phase delivers, built on top of Cathode

### Phase 28 — Syscall deprecation and compatibility strategy

- **Goal:** allow evolving/fixing existing syscalls without breaking already-compiled user programs — important especially once the project adopts real semver (documented milestone: once the project reaches v1.0.0, the syscall interface becomes the reference "public API", per `CHANGELOG.md`).
- **Approach (to be decided in detail when this phase is implemented, but the general direction is):**
  - Never remove or rewrite the behavior of an existing syscall number once the project is past v1.0 — instead, add a NEW syscall number (e.g. `SYS_WRITE_FILE_V2`) for the new behavior, keeping the old one working as before, documented as deprecated in `kernel/syscall.h` with an explicit comment pointing to its replacement.
  - Consider introducing a small shared library (a minimal libc-style layer) that user programs link against, instead of issuing `int 0x80` with a raw syscall number directly — this allows swapping the implementation underneath (including redirecting old calls to new syscalls internally) without recompiling existing user programs, similar to glibc's role on Linux. (libnos, added in `[0.15.1]`, is the start of this.)
  - Before v1.0.0, syscall changes remain free (as already documented — major version 0 allows any change), so this phase's compatibility discipline only actually takes effect once the project reaches v1.0.0.
- **Main risk / note:** this is more an architecture/process discipline decision than a single isolated code feature — it may not require one-off "implementation," but rather be applied gradually as each future syscall is added/changed after v1.0.0.
- **Depends on:** none technically, but only makes sense to actively apply starting at the v1.0.0 milestone (real semver).

### Phase 29 — Second pass of audit fixes

- **Goal:** close the items from the old audit that require design, not just a mechanical fix (they were left out of 17-A on purpose).
- **Depends on:** Phase 18 (HAL) — part of this touches the same I/O areas the HAL abstracts.

- Per-process fault isolation in `idt.c` — today any exception (including a user process's page fault) hangs the whole kernel; it should kill only the offending process
- Whole-operation lock in FAT16 — today only the individual sector is protected by the ATA gate, not the complete `fat16_write_file`/`fat16_create` operation against two processes writing at the same time

### Phase 30 — General polish

- **Goal:** final UX/consistency review before the v1.0 milestone, not a new feature.
- **Depends on:** makes the most sense with the command/error surface already mature (hence it sits near the end).

- `mv`/`cp` (once `unlink` — Phase 22 — exists)
- `lseek` (positional file access; a generic filesystem capability like `mv`/`cp` — the DOOM port's WAD reading (`W_wad.c`) needs it as a hard requirement, so it must land before Phase 31)
- Standardize shell error messages (today each command has its own style)
- Stress test with a huge command line / many spaces
- Measure boot time as a reference for future performance
- Re-read the README with "a stranger's eyes" before the release
- Multiple commands per line with `;` (low priority, optional)
- Actually test `docs/setup.md` on Windows (not blocking; no environment was available when this was written — carried over from Phase 17; macOS is out of scope)

### Phase 31 — DOOM engine port (v1.0.0 milestone)

- **Goal:** the first proof that BooleOS runs real, complex third-party software, closing out pre-1.0. Scope explicitly cut: no audio, no performance target, just actually running.
- **Licensing:** the engine (GPL since 1997) can go in the repo; the WAD NEVER goes in the repo — the user injects `doom1.wad` (shareware) or Freedoom on their own.
- **Depends on:** Phase 27 (framebuffer/GUI). Also uses `lseek` from Phase 30 (general polish).

- 31-A: portability layer (`i_video`/`i_system`/`i_input` in the original code) using BooleOS's framebuffer, input and timer — reuse 100% of the original game logic (physics, AI, software rendering) untouched
- 31-B: integrate the single-block memory reservation syscall (a one-shot "reserve N MB contiguous" call, `sbrk`-style but called once — DOOM's Z_Zone allocator requests one large block at startup and manages it itself, so no userland `malloc`/`free` is needed); `lseek` for WAD reading already comes from Phase 30
- 31-C: build/link of the full engine running on BooleOS, first menu screen appearing
- 31-D: actually playing without crashing (functional level, no audio)

**v1.0.0** closes right after Phase 31.

## Recommended priority order

**Phase 24 → 25 → 26 → 27 → 28 → 29 → 30 → 31 → v1.0.0.**

Dependency notes:

- Phase 23-C depended on Phase 21 (COW fork), which closed in 0.21.0.
- The heap/identity-map redesign (a heap that does not share the 4–8 MB pool with processes, and a way to reach physical frames above 8 MB) has no phase scheduled. The DOOM port (Phase 31) needs it first.
- Phase 29 depends on Phase 18 (HAL).
- Phase 31 depends on Phase 27 (framebuffer) and on `lseek` from Phase 30.

Rationale: first close accumulated debt and build the safety/portability foundation, then improve the app-development flow, then the process/filesystem/memory work, then the drivers (lowest environment-change risk first, the largest complexity jump — xHCI — last), then the GUI, and finally the second audit pass, polish and the DOOM port that closes pre-1.0.
