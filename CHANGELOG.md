# Changelog

All notable changes to BooleOS are documented in this file, grouped by the
version/phase they shipped in. Format loosely follows
[Keep a Changelog](https://keepachangelog.com/en/1.0.0/).

This file was reconstructed retroactively from `git log` (commit messages
and diffs) cross-referenced with what `README.md` documented at each point
in the project's history. Where the commit history doesn't have enough
detail to say exactly what changed, that's stated explicitly instead of
being guessed at. See `PROGRESS.md` for the architecture-decision/tech-debt
memory this changelog doesn't duplicate.

**A note on version numbers:** the project's own README version banner
was bumped inconsistently in a few places, and was never bumped at all
past `v0.10.1` even though Phases 11–13 were completed afterward — until
Phase 14 (below), which is the first phase since Phase 10 to actually
update the banner (now `v0.14.0`). Those older inconsistencies are
called out inline rather than silently "corrected", and `[0.11.0]`–
`[0.13.0]` for Phases 11–13 are this changelog's own numbering
(following the `Phase N → v0.N.0` pattern the project used through
Phase 10), not a version string that ever actually appeared in the repo
at the time.

## [Unreleased]

## [1.0.0-rc.8] - 2026-12-29 - Phase 35: review of the seventh release candidate

The eighth release candidate of 1.0, from a review of rc.7. None of its fixes is a security fix, so there is no new 0.34 release. The system calls, structures and error codes of rc.7 are unchanged.

### Added
- `CHANGELOG.md` in Portuguese, Spanish, Simplified Chinese, Hindi and French, in `translations/`. Each entry is translated on its own and carries the hash of its English text, so a new release only needs its new entry translated. `release_checklist` fails when an entry has no up-to-date translation.
- Tests: `uefi_boot` opens Safe Mode's restricted shell; `dir_loop` also checks a looping file, a cut chain and a directory on an invalid cluster; `shell_files` checks `edit` on a large file; the selftest checks two streams on one file and a write cut short by a full disk.

### Changed
- `kernel/version.h` is `1.0.0-rc.8`.
- `tools/prev/` holds the v1.0.0-rc.7 snapshot.

### Fixed
- Safe Mode's restricted shell (option 5) reset a machine with a graphical console, which includes every UEFI boot: paging came on while the screen was still written at its physical address. With a framebuffer above 4 GB, Safe Mode showed nothing; it now turns paging on before its menu.
- With a file open twice, a write that stayed inside its last cluster did not change the other descriptor's size, and an append from it wrote over the new data.
- A disk read error, or a FAT chain shorter than the file, read as the end of the file. `read` now returns `EIO`, so `cp` no longer reports a cut copy as done.
- A write to a file whose FAT chain loops wrote over the file itself. It now returns `EIO` and changes nothing.
- Creating a file in a directory with an invalid first cluster wrote into the FAT and lost clusters.
- `edit` saved the first 4095 bytes of a larger file, or what it had read before an error, over the whole file. It now says so and does not save.
- `fwrite`, `fflush` and `fclose` reported success when the disk filled up part way through a write.
- A PS/2 keyboard stayed silent when the firmware left its interrupt, the translation to set 1 or scanning off.
- A serial port that never became ready hung the boot on the first line.
- A USB key held when its device failed or was unplugged kept repeating.

## [1.0.0-rc.7] - 2026-12-26 - Phase 35: review of the sixth release candidate

The seventh release candidate of 1.0, from a review of rc.6. It includes the fix of 0.34.7, a security fix in the kernel: everyone on an earlier candidate should upgrade; its details follow in a later advisory. The system calls, structures and error codes of rc.6 are unchanged.

### Added
- `README.md` and `ROADMAP.md` in Portuguese, Spanish, Simplified Chinese, Hindi and French, in `translations/`, with language links in the README. `CLAUDE.md` asks for translations before any push outside `nightly`, and `release_checklist` fails when one is out of date.
- Test case `dir_loop`: a directory whose FAT chain loops.

### Changed
- `kernel/version.h` is `1.0.0-rc.7`.
- `tools/prev/` holds the v1.0.0-rc.6 snapshot.
- A directory is read up to 65536 entries, the limit FAT itself has. A listing asked for one entry after another carries on from the last one instead of walking the directory again each time.
- A machine whose PIT raises no interrupt stops at boot with a message that says so, instead of stopping silently at the first wait.
- USB: 50 ms of recovery after a port reset and 10 ms after a device gets its address, and up to three attempts to address a device.

### Fixed
- Security: a fix in the kernel, in how a process is made (details in a later advisory).
- A directory whose cluster chain loops (a damaged disk) no longer hangs `ls`; a name not found in it is an I/O error, and nothing is written into it.
- A process whose killer ends before the kill is over is no longer left unable to use the disk.
- An open file records the state of the disk from before it was looked up, so a change made during the lookup is seen at the next read.

## [1.0.0-rc.6] - 2026-12-26 - Phase 35: review of the fifth release candidate

The sixth release candidate of 1.0, from a review of rc.5 and further reviews of the candidate before its release. It has security fixes in the kernel: everyone on an earlier candidate should upgrade; their details follow in a later advisory. The system calls, structures and error codes of rc.5 are unchanged.

### Changed
- `kernel/version.h` is `1.0.0-rc.6`.
- `tools/prev/` holds the v1.0.0-rc.5 snapshot.
- A `kill` waits while its target is in `fork`, `exec`, `spawn`, a whole-file write, a rename, a directory listing, `pipe` or a memory reservation, and ends it as soon as the call is over.
- Up to 16 USB devices are kept (was 4), so a device without a driver no longer leaves a keyboard or mouse out.
- The selftest has 56 tests.

### Fixed
- Security: fixes in the kernel, in how a process is made and ended and in how an open file on the disk is named (details in a later advisory).
- SATA (AHCI): a disk that stops answering is reset (COMRESET), the port is started in the order the specification asks, and the waits are timed instead of counting register reads, so a slow command no longer loses the disk. A controller still held by the firmware is asked for (BIOS/OS handoff).
- USB: an xHCI controller with its registers above 4 GB is used.
- A read from an open file that another program is rewriting at that moment can no longer return data of a different file.
- PS/2 mouse: its setup no longer reads a pressed key as the controller's configuration, and a mouse that fails to start is switched off, either of which could leave the keyboard dead.

## [1.0.0-rc.5] - 2026-12-23 - Phase 35: review of the fourth release candidate

The fifth release candidate of 1.0, from two reviews of rc.4 (one by ChatGPT, one by Claude). It has security fixes in the kernel: everyone on an earlier candidate should upgrade; their details follow in a later advisory. The system call numbers, structures and error codes of rc.4 are unchanged except where listed below.

### Changed
- `kernel/version.h` is `1.0.0-rc.5`.
- `tools/prev/` holds the v1.0.0-rc.4 snapshot.
- **A structure the kernel only fills** (`stat`, `dir_read`, `sysinfo`, `wait_status`) takes any size from the known one up to 4096 bytes and no longer asks for zero bytes past the end: a program built for a later 1.x that passes its bigger structure failed at random on 1.0 when its stack held garbage there. The kernel writes the known part and `size` comes back as the number of bytes written (`wait_status` used to hand back the caller's size). Structures the program fills in keep the old rule (docs/compatibility.md, R5).
- `kill` of the system shell by any other process is `-EPERM` (it was allowed). `kill` of a process that is still being made is `-ESRCH`, for everyone but its creator.
- The result of a system call travels as a register-wide `uintptr_t` in libnos (`nos_arch_syscall()`), so `nos_mem_reserve()` keeps an address whole on a 64-bit port.
- docs/abi-review-1.0.md has the review of rc.4 and what was decided for each question: what changed, and what is fixed as it is and why; docs/compatibility.md R11 lists the rules written down (FS and GS, descriptors 0 to 2, partial transfers, the error lists, the calls outside the promise).

### Fixed
- Security: fixes in the kernel, in how a process is made and ended, in the disk lock and in the start of a new program (details in a later advisory).

## [1.0.0-rc.4] - 2026-12-23 - Phase 35: a fix to the third release candidate

The fourth release candidate of 1.0: one more fix in the kernel entry code, which rc.3 had changed. The system call numbers, structures and error codes of rc.3 are unchanged. It has a security fix: everyone on rc.3 should upgrade; its details follow in a later advisory.

Includes the fixes of 0.34.5 (maintenance branch `release-0.34`, entry below).

### Changed
- `kernel/version.h` is `1.0.0-rc.4`.
- `tools/prev/` holds the v1.0.0-rc.3 snapshot.
- The changelog holds the releases of the `release-0.34` maintenance branch (0.34.2 to 0.34.5) below the release candidates, ordered by version, and each candidate says which of them it includes. CLAUDE.md has the rule for the next ones.

### Fixed
- Security: a fix in the kernel entry code, in the part added in rc.3 (details in a later advisory).

## [1.0.0-rc.3] - 2026-12-22 - Phase 35: review of the second release candidate

The third release candidate of 1.0, from two reviews of rc.2. It has security fixes: everyone on an earlier candidate should upgrade; their details follow in a later advisory. The system call numbers and structures of rc.2 are unchanged; three error codes changed (below).

Includes the fixes of 0.34.4 (maintenance branch `release-0.34`, entry below).

### Changed
- `kernel/version.h` is `1.0.0-rc.3`; selftest at 55 tests.
- `tools/prev/` holds the v1.0.0-rc.2 snapshot.
- A pipe call with every pipe in use is `-EAGAIN` (was `-ENOMEM`), `open` of a directory is `-EISDIR` (was `-ENOENT`), `write_file` on a ramfs file is `-EROFS` (was `-EBADF`).
- A structure's 1.0 size stays accepted when a later 1.x appends fields to it (docs/compatibility.md, R5).
- `errno.h` of the C library defines every `NOS_E*`.
- The C library has `nos_debug_syscall_dirty()` for tests: a raw call made with a null DS/ES and the direction flag set.
- `fb_info_t` stays at 16 bytes without a size field: more about the screen would come from a new call.

### Fixed
- Security: fixes in the kernel entry code and in races between processes (details in a later advisory).
- `read` from a pipe returns what it holds; it waited for more when exactly one internal chunk had been written.
- `kill` waits for the target to leave a file system operation, so a rename or a write is never left half done.
- A whole-file write puts the new cluster chain on disk before the directory entry points at it; on a full disk the file is emptied first.
- The drive's write cache is flushed after raw disk writes and a format, and before reboot and power off.
- A partition that runs past the end of the disk is ignored.
- `disk_io` and `disk_format` check again for a mounted volume once they hold the disk.
- The boot-config sector of a FAT16 volume is used only when it is empty or BooleOS's own.
- Media and other unmapped keys and the Pause key type nothing; a key or button release is never dropped by a full queue; a half-received PS/2 mouse packet is discarded.
- A slot reserved for a new process is tied to its creator from the moment it is claimed.
- A heap expansion that fails gives its pages back.
- The `fat32` and `installer` test cases wait 600 s for the selftest under Bochs (the `fat32` run took 300 s and timed out on the CI run).

## [1.0.0-rc.2] - 2026-12-21 - Phase 35: review of the release candidate

A second release candidate: the review of `rc.1` found memory-safety and race problems in the kernel and a few rough edges in the interface. They are fixed here. The ABI is still the 1.0 candidate and is frozen at `v1.0.0`.

Includes the fixes of 0.34.2 and 0.34.3 (maintenance branch `release-0.34`, entries below).

### Security
- Memory-safety and ordering fixes in the kernel: the screen, the heap, the FAT file system, process start and exit, `kill`, pipes, the installer and the stacks. As `SECURITY.md` asks for a critical fix, the code, the tag and the image go out together and the explanation follows a few days after the release.

### Changed
- **`SYS_MEMINFO` (7) and `nos_meminfo` are gone.** It was already obsolete: use `sysinfo`. The number is never reused. `SYS_PAGEREF` stays as a test call outside the promise.
- **One rule for the size of a structure** in every call that has one: smaller than the kernel's is `EINVAL`, larger is taken only if the extra bytes are zero (docs/compatibility.md, R5). `disk_info`, `disk_io`, `disk_format` and `icmp_echo` used to want the exact size.
- **A new error, `EROFS` (30)**, for the boot image's files: a write, `unlink` or `rename` that used to say `EBADF` or `ENOENT`.
- The kernel stack of a process is 8 KB, and the user stack has a guard page below it.
- `kernel/version.h` is `1.0.0-rc.2`; `tools/prev/` holds the v1.0.0-rc.1 snapshot.

### Fixed
- `boot_image` with a length of 0 returns 0. `wait` for the caller's own pid returns `EINVAL` instead of never returning. `stat("/")` works without a disk. A program without the keyboard focus no longer empties the focused program's input queue with the flush bit. `chdir` and `rmdir` of the same directory cannot cross. The log of unknown calls on the serial port stops after 32 lines. A dead ATA drive is given up after about 16 seconds, not minutes.
- The program note: a key of 32 or more given twice is refused, the note check refuses a file that is not an i386 executable, and the entry point has to be inside a loaded segment. `NOS_APP_INFO` is a global, so a second one is a link error, and a name or version that is too long stops the build.
- `release_checklist` orders release candidates, so `rc.1` counts as older than `rc.2` when it checks the previous-release snapshot.
- Wrong comments and docs: the argument limit of `spawn`, the note sizes, the stack size, `getcwd` names, an IRQ gate message, the file of the page-fault handler, and where `make test` runs.

### Added
- A selftest case for the offscreen blit, the size rule, `EROFS`, `wait` of the caller and `boot_image` of length 0, and three cases in the host test of the ELF loader.

## [1.0.0-rc.1] - 2026-12-14 - Phase 35: ABI 1.0 release candidate

This is a release candidate, not 1.0. The interface between programs and the kernel is set to ABI 1.0, but it can still change while the candidates are tested; it is frozen at `v1.0.0`.

Includes the fixes of 0.34.1 (UEFI boot, entry below).

### Added
- **DOOM ready to run.** The boot image carries `freedoom1.wad`, the first level of Freedoom 0.13.0, censored (no blood, remains, corpses or gore decorations) and cut down to 5.7 MB, with its licence. `run doom` and Raster's new DOOM tile start it, and a WAD on the disk comes first. The tile asks which WAD to play when there are several. A loading screen shows the keys while the game file is read.
- **A demo for the site** (`tools/make_demo.sh`): BooleOS without the small WAD, and a disk with the whole censored Freedoom, Phase 1 and Phase 2, cut in zstd parts that v86 downloads as they are read (docs/demo.md).
- **New system calls:** `wait_status` (how a process ended), `stat` and `dir_read` (file type and size, directory listing as data), `spawn` (a program with its argument, input and output in one call), `sysinfo` (memory in 64 bits) and `rename`, so `mv` moves files and directories without copying them (docs/syscalls.md).
- **Long file names** on FAT16 and FAT32, up to 255 characters. Paths and program names go up to 255 bytes.
- **A guide to writing a BooleOS app** (docs/app-guide.md).
- Every USB (xHCI) controller is tried, so a keyboard on a laptop with Thunderbolt is found.
- The selftest on a machine with no usable disk skips the file tests and ends with a list of what failed.

### Changed
- **The ABI is the 1.0 candidate** (docs/abi-review-1.0.md): the program note is required, and a program built before 1.0 is refused with "recompile it". `uptime` (6) and `ping` (37) are removed and their numbers stay unused; `meminfo` is obsolete.
- **Programs are `.bapp`** instead of `.elf` (still ELF inside). An app directory holds `I686.BAPP`.
- **The program note is made of key/value entries**, with an ABI version of its own and optional name, version and needs; a program that needs a graphical screen or SSE2 the machine lacks says so instead of failing.
- **`run` waits for the program** and Ctrl+C ends it; `run <program> &` keeps it in the background.
- **Big files open much faster:** a read no longer walks the FAT chain from the start of the file.
- `README.md` is rewritten for people new to the project; the technical index is `docs/README.md`.
- Vulnerabilities are reported through GitHub's private vulnerability reporting, and a critical fix is released with code, tag and ISO together.

### Fixed
- System calls return specific error codes where they returned -1 or `EIO` (full disk, deleted or closed file, broken pipe, name too long, argument too long, bad `gotoxy` or `pci_find` values). A path longer than the limit is refused instead of cut, which could act on another file.
- libnos calls that dropped the kernel's result now return it.
- `exec_pipe` no longer keeps a copy of its input open when it fails halfway.
- The kernel copies the bootloader's information block before paging starts. GRUB may leave it above 8 MB, where reading the command line later ended in a page fault at boot.
- The `uefi_boot` test reads the GRUB menu of firmware with a wide console (Fedora's OVMF).

## [0.34.7] - 2026-12-26 - Security fix [release-0.34]

A sixth maintenance release on the 0.34 line: a security fix in the kernel, the same as in 1.0.0-rc.7, with no change to the system call ABI and no new feature. Programs built for 0.34 run unchanged. Everyone on 0.34.6 should upgrade; the details of the fix follow in a later advisory.

### Changed
- `kernel/version.h` is `0.34.7`.

### Fixed
- Security: a fix in the kernel, in how a process is made (details in a later advisory).

## [0.34.6] - 2026-12-26 - Security fixes [release-0.34]

A fifth maintenance release on the 0.34 line: security fixes in the kernel backported from 1.0.0-rc.5 and 1.0.0-rc.6, with no change to the system call ABI and no new feature. Programs built for 0.34 run unchanged. Everyone on 0.34.5 should upgrade; the details of the fixes follow in a later advisory.

### Changed
- `kernel/version.h` is `0.34.6`.
- A `kill` waits while its target is in `fork`, `exec`, a whole-file write, a directory listing, `pipe`, a memory reservation or a file system operation, and ends it as soon as the call is over. A `kill` of a process that is still being made returns "no such process".
- The selftest has 53 tests.

### Fixed
- Security: fixes in the kernel, in how a process is made and ended, in its open files, in the disk lock, in the start of a new program and in reading a file that is being rewritten (details in a later advisory).

## [0.34.5] - 2026-12-23 - Security fixes [release-0.34]

A fourth maintenance release on the 0.34 line: one more fix in the kernel entry code, with no change to the system call ABI and no new feature. Programs built for 0.34 run unchanged. Everyone on 0.34.4 should upgrade; the details of the fix follow in a later advisory.

### Changed
- `kernel/version.h` is `0.34.5`.

### Fixed
- Security: a fix in the kernel entry code, in the part added in 0.34.4 (details in a later advisory).

## [0.34.4] - 2026-12-22 - Security fixes [release-0.34]

A third maintenance release on the 0.34 line: security fixes in the kernel entry code and in races between processes, backported from the 1.0 line, with no change to the system call ABI and no new feature. Programs built for 0.34 run unchanged. Everyone on an earlier 0.34 release should upgrade; the details of the fixes follow in a later advisory.

### Changed
- `kernel/version.h` is `0.34.4`; selftest at 52 tests.
- The C library has `nos_debug_syscall_dirty()` for tests: a raw call made with a null DS/ES and the direction flag set.
- Test harness: the `fat32` case waits up to 600 s (was 300 s) for the selftest on the FAT32 disk, which takes about 5 minutes under Bochs on a CI runner.

### Fixed
- Security: fixes in the kernel entry code and in races between processes (details in a later advisory).
- A slot reserved for a new process is tied to its creator from the moment it is claimed.
- `disk_io` and `disk_format` check again for a mounted volume once they hold the disk.
- `fork()` copies the file table and counts the pipe ends with interrupts off until the child is ready.

## [0.34.3] - 2026-12-22 - Security fixes [release-0.34]

A second maintenance release on the 0.34 line: more kernel race and memory-safety fixes backported from the 1.0 line, with no change to the system call ABI and no new feature. Programs built for 0.34 run unchanged. The details of the fixes follow in a later advisory.

### Fixed
- `fork()` makes the child runnable only after its files are copied, so the timer can no longer run a child with the file table of the slot's previous owner.
- A program killed inside a disk call no longer leaves the disk marked busy, and `kill` ends a process only if its slot still holds the pid it looked up (closing the victim's files can sleep, and the slot may be reused meanwhile).
- A process's slot is released only after the disk, file-system and pipe drivers have dropped their pointers to it, so a new process cannot inherit a dead one's lock or wait entry.
- A pipe with several readers or writers wakes all of them; a process that died while waiting on a pipe is no longer left named in it.
- Unmapping a user page clears its page-table entry before the frame goes back to the pool, with interrupts off; a file descriptor re-reads the file's first cluster and size when another descriptor rewrote or truncated the file, instead of following a freed cluster chain.
- The system call entry runs with interrupts off until the call has read its saved registers, so another process's call cannot replace them in between.

### Changed
- `kernel/version.h` is `0.34.3`.
- Test harness: the `installer` case waits up to 600 s (was 300 s) for the install and for the installed system's selftest, which take about 5 minutes under Bochs on a CI runner.

## [0.34.2] - 2026-12-21 - Security fixes [release-0.34]

A maintenance release on the 0.34 line: kernel memory-safety and race fixes backported from the 1.0 line, with no change to the system call ABI and no new feature. Programs built for 0.34 run unchanged. Everyone on 0.34.1 should upgrade; the details of the fixes follow in a later advisory.

### Fixed
- The framebuffer drawing calls clip every rectangle and pixel row in 64-bit arithmetic, so a row or rectangle that ends left of or above the screen draws nothing, and a framebuffer mode the driver cannot draw into keeps the text console.
- The kernel heap allocator keeps its block list consistent when the timer switches processes inside a system call.
- A FAT volume with a damaged or hostile boot sector (sizes that overflow 32 bits, a cluster size that is not a power of two) or a damaged FAT chain (a link outside the volume, a chain that loops) is refused or ends the chain, instead of reading or writing outside the volume or the cached FAT; a file size near 4 GB no longer wraps a read length. A ramfs entry whose offset plus size wraps is treated as corrupt.
- The argument of `exec()` is passed down to the new process instead of through one kernel global, so two programs started at about the same time can no longer get each other's argument.
- A kernel stack is 8 KB instead of 4 KB, which a deep file-system call chain could run out of.

### Changed
- `kernel/version.h` is `0.34.2`.
- CI also runs on the `release-0.34` maintenance branch, with the release gate.
- Test harness: the UEFI menu reader accepts the three-digit cursor positions of Fedora's OVMF (the `uefi_boot` case failed on a host with it).

## [0.34.1] - 2026-12-14 - UEFI boot

### Added
- Test case `uefi_boot`: every GRUB entry boots under UEFI firmware (OVMF) to a screen with text on it. The harness can boot any case under UEFI (`Vm(uefi=True)`) and read GRUB's UEFI menu off the serial port.

### Changed
- `tools/prev/` holds the v0.34.0 snapshot, so the "previous release" GRUB entry is v0.34.0.

### Fixed
- Black screen after GRUB on UEFI machines (seen with 0.34.0 on a real laptop): the text mode, Safe Mode and previous release entries asked GRUB for VGA text mode, which UEFI does not have, so the kernel wrote to a screen nothing showed. Under UEFI they now keep GRUB's framebuffer and the kernel draws its text console on it.
- A framebuffer above 4 GB, which UEFI firmware on newer machines can give, was refused and the kernel fell back to VGA text mode (black under UEFI). It is now mapped with PSE-36 4 MB pages (`vmm_map_mmio64()`) when the CPU has PSE-36.
- A large ramfs that GRUB loaded above the first 8 MB (it happens under UEFI) crashed the boot with a page fault when it was mounted. The kernel now reads the module through the direct map of RAM, or the device window past it.

## [0.34.0] - 2026-12-13 - Phase 34: The DOOM port

### Added
- DOOM (docs/doom.md): `run doom`, the doomgeneric engine (GPL-2.0-or-later) with a BooleOS machine layer written on libnos. No game data is included: you bring `doom1.wad` or Freedoom. New case `doom`; `portable_build` also builds the port for x86-64.
- A C library for programs (MIT): `<stdio.h>` with `FILE`, `<stdlib.h>` with `malloc`, `<string.h>`, `<ctype.h>`, `<errno.h>` and a few more, in `libnosc.a`; `printf` takes `%f` (docs/sdk.md "The C library").
- System calls `SYS_MEM_RESERVE` (50): one block of zeroed memory per program, up to 64 MB, and `SYS_SLEEP` (51): stop the caller for at least N milliseconds. libnos `nos_mem_reserve()` and `nos_sleep()`; syscall ABI 0.34.
- Selftest at 51 tests; `abicheck` exercises the new calls and the C library, and its 0.34 build is stored in `tools/compat/0.34/`.

### Changed
- While a program has the screen, only that program reads the keyboard; before, the shell that started a graphical program with `run` read its keys too.
- `tools/prev/` holds the v0.33.0 snapshot, so the "previous release" GRUB entry is v0.33.0.

### Fixed
- A ramfs of more than about 650 KB was corrupted at boot: GRUB loaded it right after the kernel, under the IDT and the page allocator's bitmap, which then overwrote its end. The kernel image now claims the memory up to 4 MB, so modules are loaded above it.
- Test harness: Bochs could abort at start ("buffer overflow detected" in its sound mixer thread, on hosts with no sound card), so it now gets dummy sound drivers; a screen that does not change no longer times out the driver; the `safemode` and `prev_release` tests on Bochs no longer miss GRUB's menu (Bochs can run its 3 s countdown out between two screen reads, so these two boot a copy of the ISO whose menu waits for a key, and they allow 90 s for it to appear); Bochs gets 90 s to open its display; the `framebuffer` test waits for the crash banner to be drawn before it compares pixels; the `raster` test presses Esc again if `inputmon` dropped the first one while starting; the `installer` test no longer types its next command while the installation is still printing; Bochs VMs now start one at a time until each display listens, because two starting at once could claim the same RFB port and one of them died at start (4 of the 100 boots of `stability` on CI).

## [0.33.0] - 2026-12-13 - Phase 33: The test suite outside QEMU

The automatic test suite also runs on Bochs, headless, next to QEMU, and the first runs found two real bugs: a spurious interrupt that crashed the kernel and a black screen on a graphics card without VBE. VirtualBox is left for later: it needs hardware virtualization that the test hosts do not have.

### Fixed
- **A spurious IRQ 7 or 15 crashed the kernel.** The 8259 PIC raises its lowest line when a request goes away before the CPU acknowledges it; the IDT had gates only for the five lines with a driver, so a spurious IRQ 7 hit an empty entry (#GP, error code 0x13B). Every PIC line now has an entry stub and a gate (`arch/x86/isr.asm`, `arch/x86/idt.c`), and `irq_handler()` reads the PIC's in-service register: a spurious 7 or 15 is counted in `g_spurious_irqs` and gets no EOI (a spurious 15 gets the master's only). Found by the Bochs driver, where it happened right after the PS/2 mouse came up; a real PC can do the same. New case `spurious_irq` (docs/arch.md "Spurious interrupts").
- **Black screen on a VGA without VBE.** GRUB's `vga` video module answered the kernel's 1024x768x32 framebuffer request with 640x480 in 16 colors; the kernel draws only on a 24 or 32 bpp framebuffer, so it fell back to VGA text into a card that was in graphics mode, and only the serial port showed anything. The GRUB menu (`tools/grub.cfg.in`) and the installed system's `core.img` now load GRUB's video drivers without `vga`, so such a PC stays in text mode and the text console shows. Found by the Bochs driver; `boot_ok` now requires the shell's banner on the screen.

### Added
- **The test suite on Bochs (Phase 33, docs/testing.md "Test drivers").** `tools/test/bochs_driver.py`: Bochs 2.7 with SeaBIOS and its PCI VGA without VBE, COM1 to a file, keys as RFB KeyEvents, the screen read back from the RFB pixels against the VGA BIOS's font, guest memory through Bochs' debugger. `run.py --driver bochs`, `make test DRIVER=bochs`, `make test-bochs`, `make test-stable DRIVER=bochs`. What Bochs lacks (AHCI, USB, QMP, the gdb stub, frame capture) is reported as SKIP with a reason, never as PASS; a case can name the drivers it runs on (`DRIVERS`). `--driver virtualbox` is reported as SKIP: VirtualBox needs VT-x or AMD-V, which the test hosts do not have.
- CI job `bochs`: `make test` on Bochs on every branch, `make test-stable DRIVER=bochs` on `stable`.
- Case `driver_check`: a tiny Multiboot2 kernel (`tools/test/drivercheck/`) proves on each driver that serial, screen and keys work, that a triple fault is reported as a failure and that a silent kernel makes a wait time out.
- `tools/compat/0.33/`: the `abicheck` of this release, run by the `compat` case on every later kernel.

### Changed
- `kernel/version.h` is `0.33.0`, phase 33. The program ABI stays 0.32: no system call changed.
- The harness: a VM whose process is gone or whose QEMU reports a dead state (`query-status`) fails the wait at once instead of timing out; `fat32` and `installer` put their disk on AHCI where the driver has it and on IDE otherwise; `stability` does 100 boots without USB on Bochs; `prev_release` is a SKIP on Bochs while `tools/prev/` holds a release older than 0.33.0, since those kernels have the spurious IRQ 7 crash. Bochs runs with `clock: sync=slowdown`, so a slow CI runner no longer lets GRUB's countdown run out before the menu is read, and a Bochs that dies at start shows the tail of its log in the failure.
- The boot message for the IDT now reads `[3] IRQ gates (32-47)`.
- `tools/prev/` holds the v0.32.0 snapshot (kernel and ramfs built from the `v0.32.0` tree in a clean worktree), so the "previous release" GRUB entry of the next version is v0.32.0.

## [0.32.0] - 2026-12-12 - Phase 32: FAT32 and an installer

The FAT driver reads and writes FAT32 next to FAT16, finds its volume inside an MBR partition, and an installer puts BooleOS on a blank disk that then boots alone, with GRUB and no ISO.

### Added
- **FAT32 (Phase 32-A, `docs/filesystem.md`).** The FAT driver (`kernel/fs/fat16.c`, name kept) mounts FAT16 and FAT32, picked from the cluster count as the FAT spec says: 28-bit FAT entries, the root directory as a cluster chain that grows when it is full, the high half of the first cluster in directory entries, the FSInfo free count and next-free hint kept up to date, and only the FAT sectors that changed written back (before, every flush wrote the whole FAT to every copy). On FAT32 the boot config sector moves to sector 2, because sector 1 is FSInfo. `tools/make_disk.sh` makes a 64 MB FAT32 disk and a 3 GB sparse one; new case `fat32` runs the selftest on FAT32, grows the root, checks the image with `fsck.vfat` and mounts the 3 GB volume. FAT16 disks work as before.
- **Partitioned disks (Phase 32-B, first step).** `kernel/fs/volume.c` finds the FAT volume: at sector 0 as before (a "superfloppy"), or, when sector 0 is an MBR, in the first FAT partition of its table (types 0x04, 0x06, 0x0E, 0x0B, 0x0C) whose first sector is a FAT boot sector. The FAT driver, the boot config sector and the Safe Mode disk screen count from that start. `tools/make_disk.sh` makes a `fat32-mbr` disk (one FAT32 partition at sector 2048, as the installer will make), and the `fat32` case boots it on AHCI, checks the file it writes with mtools and `fsck.vfat`, and checks that the MBR and the gap before the partition are left alone.
- **The installer (Phase 32-B, `docs/install.md`).** `run install` on the ISO puts BooleOS on a blank disk: GRUB's `boot.img` in the MBR with one active FAT32 partition from sector 2048, GRUB's `core.img` (made at build time by `grub-mkimage`) in the gap before it, then the kernel, the ramfs image and the GRUB menu on the new volume; the disk then boots alone, with no ISO. It refuses a disk with a mounted volume or with data in sector 0 (`--force` erases the second kind). New system calls 46 to 49 (`SYS_DISK_INFO`, `SYS_DISK_IO`, `SYS_DISK_FORMAT`, `SYS_BOOT_IMAGE`) with libnos wrappers and 64-bit structures in `kernel/disk_api.h`; the kernel formats FAT32 itself (`kernel/fs/fat_format.c`). New case `installer`: installs to a blank AHCI disk, checks it with `fsck.vfat` and mtools, boots it with no CD and runs the selftest there. Selftest at 49 tests: the new one checks `disk_info` and that raw I/O and a format are refused while the volume is mounted.
- `tools/compat/0.32/`: the `abicheck` of this release, run by the `compat` case on every later kernel.

### Changed
- `kernel/version.h` is `0.32.0`, phase 32. The program ABI in `kernel/abi_note.h` is 0.32, for system calls 46 to 49.
- `tools/prev/` holds the v0.31.0 snapshot (kernel and ramfs built from the `v0.31.0` tree in a clean worktree), so the GRUB "previous release" entry of 0.32.0 is v0.31.0.
- The kernel and `user/` Makefiles track header dependencies (`-MMD -MP`): changing a header such as `kernel/abi_note.h` now rebuilds every object that includes it. Before, an incremental build kept stale objects (a kernel still on the old ABI with programs on the new one refused to start the shell); `make test` and `make test-stable` were not affected, since they build from scratch.
- The SDK is called Anode (`docs/sdk.md`, `README.md`); `ROADMAP.md` plans its move to a repository of its own after 1.0, as a package with the cross-compiler, libnos and Balun.
- `ROADMAP.md`: new Phase 35 between the DOOM port and 1.0: a full review of every system call and structure before the ABI is frozen (rules R1 to R13, errors, flags, sizes, 64-bit readiness, naming, documentation), fixing what DOOM showed, the freeze with the 1.0 `compat` programs as the suite every 1.x passes, a guide to writing apps, and a release candidate (`v1.0.0-rc.N`) that the owner tests with DOOM before `v1.0.0` is tagged. `docs/compatibility.md` follows.
- `ROADMAP.md`: new sub-phase 34-A0, the C library the DOOM engine needs (stdio on files, string, ctype, stdlib, `malloc` over the 34-B reservation, a sleep), with the list taken from the engine source; the engine base is doomgeneric; the line that said the engine needs no `malloc` is corrected.

### Fixed
- Selftest 47 (start state) read EFLAGS with `__builtin_ia32_readeflags_u32()`, which some GCC 13 builds (Ubuntu 24.04's GCC 13.3 at `-O2`, found by Balun's thread) compile into a `pop` to an `esp`-relative slot 4 bytes away from where the test then reads it, so the test failed on a correct kernel. It now calls the new libnos helper `nos_debug_flags()`, whose machine code is in `user/lib/arch/<arch>/nos_arch.h` and returns the value in a register. The i686-elf GCC 13.2 that builds releases was not affected.

## [0.31.0] - 2026-12-12 - Phase 31: General polish

Programs can use floating point, start in a known state with their arguments, and seek in a file, which the DOOM port needs. The shell gets the file commands it was missing and clearer errors, a PS/2 mouse works next to the USB one, and `exec()` no longer loses track of a program that ends at once.

### Added

- Floating point for programs (Phase 31, docs/scheduler.md "Floating point"): the kernel turns on the x87 unit (and SSE where the CPU has it) at boot and saves each process's registers on every switch. Programs and the SDK no longer build with `-mno-sse -mno-mmx -mno-80387`; `float` and `double` use x87 by default, `-msse2 -mfpmath=sse` for SSE.
- `argc`, `argv` and an empty `envp` on a new program's stack, as if `_start(int argc, char **argv, char **envp)` had been called (docs/sdk.md "Starting a program"). `void _start(void)` keeps working. `run prog a b` passes the words after the program name.
- `SYS_SEEK` (45), libnos `nos_seek()`: moves an open file's position, with the offset as an `int64_t` in user memory; `NOS_ESPIPE` (29) for a pipe or the screen. `kernel/file_seek.h` has `NOS_SEEK_SET`, `NOS_SEEK_CUR`, `NOS_SEEK_END`.
- Shell commands `rm`, `rmdir`, `cp` and `mv` (docs/shell.md "File commands and error messages"). `cp` refuses to copy a file onto itself or onto a file in use; `mv` copies and then removes the source, and keeps the source if that removal fails.
- `[BOOT] Kernel ready in N ms` before the shell starts, from the timer start; `boot_ok` notes it next to the host's wall time (information only, no threshold).
- Harness case `shell_files`: the new file commands, a long `echo` and a 300-character line.
- PS/2 mouse (`kernel/drivers/ps2_mouse.c`, docs/input.md): the i8042's second port on IRQ 12, standard 3-byte packets, feeding Deflection with device id 2 (`INPUT_DEV_PS2_MOUSE`), so Raster and `SYS_INPUT_EVENT` read it like the USB mouse. The boot log says `[MOUSE] PS/2 mouse... OK` or `none`. v86, which runs the site's Try It, has only a PS/2 mouse.
- Several shell commands on one line with `;` (docs/shell.md).
- Harness case `ps2_mouse`: a boot with no USB, mouse moves, a left and a right click and a key pressed in between, read through `inputmon`.
- `tools/compat/0.31/`: the `abicheck` of this release, run by the `compat` case on every later kernel.
- Selftests 46 (floating point survives a switch), 47 (start state and argc/argv) and 48 (seek); 48 tests in total.

### Changed

- `kernel/version.h` is `0.31.0`, phase 31. The program ABI in `kernel/abi_note.h` is 0.31, for `SYS_SEEK`.
- `tools/prev/` holds the v0.30.0 snapshot (kernel and ramfs built from the `v0.30.0` tree in a clean worktree), so the GRUB "previous release" entry of 0.31.0 is v0.30.0.
- A program starts with EFLAGS 0x202 and `eax`, `ebx`, `ecx`, `edx`, `esi`, `edi`, `ebp` zero, instead of the kernel's flags and leftover registers (docs/compatibility.md R11).
- Shell error messages say what went wrong in one plain sentence, each starting with the command's name (`kill: no such process`, `shell: command not found: x`).

### Fixed

- Rewriting an open file left its descriptor pointing at the file's old, freed clusters: `vfs_write_all` now refreshes the descriptor's first cluster and size.
- The `SYS_GETARG` argument was one global that the next `exec()` overwrote, so a program that asked late could get another program's argument. Each process now keeps its own copy.
- `exec()` could return 0 for a program that started: a short program could run, exit and free its slot before the kernel read its pid, and the focus-group write then hit the slot's next user. The program is now spawned blocked and made ready only after its pid is read; `exec_pipe()` and the Super key's launcher do the same.

## [0.30.0] - 2026-12-12 - Phase 30: Second pass of audit fixes

A crash in a program now ends only that program, two programs writing files at once can no longer corrupt the disk, and the kernel states its machine assumptions so it can be ported. A key pressed while the machine boots no longer leaves the keyboard dead.

### Added
- Selftest 44, "a fault in a program ends only that program", and 45, "two processes writing files at once do not mix them up" (45 tests).
- `portable_build` also checks every kernel C file for x86-64 with the R8 warnings as errors (`-fsyntax-only`, x86 arch headers; there is no `arch/x86_64` yet).
- Test case `kbd_early`: stops the CPU before the PIC reset with QEMU's gdb stub (a small client in `tools/test/qemu_driver.py`, no gdb needed), puts a key's byte in the PS/2 controller and checks that the keyboard still works (docs/testing.md).
- `tools/compat/0.30/`: the `abicheck` of this release, run by the `compat` case on every later kernel.
- `include/arch/page.h` (`ARCH_PAGE_SIZE`, 4096 on x86) and the barrier helpers `cpu_wmb()`, `cpu_rmb()` and `cpu_mb()` in `include/arch/cpu.h`.

### Changed
- `kernel/version.h` is `0.30.0`, phase 30.
- `tools/prev/` holds the v0.29.0 snapshot (kernel and ramfs built from the `v0.29.0` tree in a clean worktree), so the GRUB "previous release" entry of 0.30.0 is v0.29.0.
- **A crash in a program no longer stops the machine** (Phase 30): a divide error, bad address, protection fault or any other exception raised in ring 3 ends only that program. Its files are closed, its children reaped, whoever waits for it is woken, and the serial log and the screen get `[FAULT] stopped NAME (pid N): <exception> at 0x..., address 0x...`. The boot shell is the exception: nothing would restart it, so a fault there still takes the crash pipeline into Safe Mode, which is what the shell's `crash` command tests. An NMI, a double fault or a machine check still stops the machine wherever it happens.
- **FAT16 does one operation at a time** (Phase 30): every public FAT16 call takes one lock for the whole operation, not only per sector, so two programs writing files at once can no longer both pick the same free cluster or directory slot. The lock sleeps instead of spinning, is recursive, and is released if its owner dies holding it; before the scheduler runs (boot, Safe Mode) it is not taken.
- **Machine assumptions in the kernel** (docs/compatibility.md R8): the page size comes from `PAGE_SIZE` everywhere instead of `0x1000`/`0xFFF`; the AHCI, xHCI and e1000 drivers put a write barrier before ringing the device and a read barrier after reading what it wrote; the syscall handlers keep user addresses as `uaddr_t` (pointer-sized) and MMIO addresses as `uintptr_t`; `arch_enter_user()` takes `uintptr_t`. The places where a driver relies on i686's 1:1 map of low memory say so in a comment.
- The ramfs reads its entry count byte by byte, and keeps no ramfs if the image is not 4-byte aligned or its table runs past the end. `ramfs_count()` and `ramfs_entry()` replace reading the table through `ramfs_base` from outside `ramfs.c`.

### Fixed
- **A key pressed while the kernel boots no longer kills the keyboard** (found on the site's "Try BooleOS" page): Enter to leave the GRUB menu, released while the kernel set up its interrupts, left its byte in the PS/2 controller and the PIC reset lost its IRQ1, so the keyboard stayed silent until a reboot on v86 and real PCs. `keyboard_init()` now drops such bytes (the boot screen says how many, on a `[KB]` line) and the IRQ1 handler ignores an interrupt with nothing to read.
- `kmalloc()` rounded sizes with `& ~3U`, which is only 32 bits wide: on a 64-bit build it would have cut every size down. Sizes are rounded to the pointer size now (4 bytes on i686, so nothing changes here).
- `release_checklist` compared the first line of a stored `ABICHECK.out` with the release number; it now compares it with the program ABI of `kernel/abi_note.h`, which 0.30 leaves at 0.29 (no system call changed).
- The FAT16 race documented since 0.22 (two processes writing the same directory sector) is closed by the lock above.

## [0.29.0] - 2026-12-12 - Phase 29: Syscall compatibility

Programs get named error codes, a clock that does not wrap, and calls that refuse what they do not know. Every release from now on stores a test program that later kernels must keep running unchanged, and an app can ship one build per architecture in a single directory.

### Added
- Error codes (Phase 29, docs/compatibility.md R6): `kernel/nos_errno.h` names them with Linux's numbers (`NOS_ENOENT` 2, `NOS_EBADF` 9, `NOS_EINVAL` 22, ...), and a failed system call now returns the negative code that says why instead of a bare -1. `docs/syscalls.md` has an "Errors" section with what each code means here. A program that tests `< 0` keeps working; one that tests `== -1` no longer sees most failures.
- `SYS_CLOCK` (43): the time since boot in nanoseconds, as a `uint64_t` the program passes in (R4). The realtime clock id is reserved and returns `-ENODEV` until there is an RTC driver. The kernel keeps a 64-bit tick count, so the clock does not wrap after 497 days like `SYS_UPTIME`.
- `SYS_ICMP_ECHO` (44): `SYS_PING` with the timeout in milliseconds, the round trip in nanoseconds, a size field in `nos_echo_t` (R5) and error codes. The shell's `ping` uses it; its output is the same.
- libnos: `nos_clock()` and `nos_icmp_echo()`. `nos_setcolor()` and `nos_set_raw_mode()` now return the kernel's result.
- Selftest 43, "error codes and the nanosecond clock" (43 tests). The `ahci_disk` case reads the expected total from the `selftest` case instead of a fixed number.
- `docs/syscalls.md` has *since* and *status* columns (R12), and `release_checklist` checks them: every call has both, *since* is not newer than the release, and nothing is `stable` before 1.0.
- **Binary compatibility test** (`make test` case `compat`, the check behind the 1.0 promise): `tools/compat/X.Y/` keeps compiled programs of earlier releases with the lines each must print (`*.out`, one regular expression per line), and the case runs every one of them on the current kernel. It starts with the SDK `hello` of 0.27 (built before programs carried the ABI note) and of 0.28. Every release from 0.29 adds `ABICHECK.ELF`, built by the new `user/abicheck.c`: it calls the process, file, pipe and clock calls and prints the error codes it gets back, so a change to any of them in a later kernel fails the build. `release_checklist` checks that the release's own `ABICHECK` files are there. Format in `tools/compat/README.md`.
- `docs/syscalls.md` is split: the list of calls, their arguments and results is the same on every architecture, and the "x86 32-bit binding" section says how a program enters the kernel there (`int 0x80`, registers). It also says which calls print text meant for people (`SYS_PS`, `SYS_READDIR`, `SYS_PCI_LIST`, `SYS_USB_LIST`) and are not a format to parse (R11).

### Changed
- `kernel/version.h` is `0.29.0`, phase 29.
- The program ABI is 0.29 (`kernel/abi_note.h`), since the error values and two new calls changed it. A 0.28 program still loads (pre-1.0 policy, R10).
- `SYS_UPTIME` and `SYS_PING` are obsolete: they keep working unchanged until 1.0 removes them. `fetch` and `sdk/hello.c` read the time with `nos_clock()`.
- `SYS_SET_RAW_MODE` takes only 0 and 1, and `SYS_SETCOLOR` only colors 0 to 15; anything else is `-EINVAL` (R5).
- **Apps with more than one architecture** (`docs/compatibility.md`): an app can be a directory `NAME.APP` with one ELF per architecture (`I686.ELF` today) and a `key=value` `MANIFEST` (name, version, arches, abi). `run name.app` loads the file for this machine; an app with no build for it fails with `-ENOEXEC` and says so. The kernel reads none of the manifest: the ELF's ABI note decides, as for every program. `tools/mkapp.py` makes the directory; `make test` case `app_dir`. The test harness can now put files in directories on the test disk.
- `CLAUDE.md`: two Definition of Done items: a release from 0.29 stores its `ABICHECK` files, and a new system call gets *since*/*status* in `docs/syscalls.md` and named error codes.
- User programs and the SDK samples link libgcc (`-lgcc`), the compiler's integer helpers for 64-bit division on a 32-bit CPU. A program that divides a `uint64_t` did not link before.
- `tools/prev/` holds the v0.28.0 snapshot (kernel and ramfs built from the `v0.28.0` tag in a clean worktree), so the "previous release" GRUB entry of the next version is v0.28.0.
- CI has a second job, `newest-gcc`: `source_rules` and `portable_build` with the newest GCC release (`gcc:latest`), so a warning that only a newer compiler gives fails on CI too (docs/testing.md, "CI").

### Fixed
- `edit` built a 32-space line in a `char[32]` with no room for the string's 0. GCC 15 and later warn about it (`-Wunterminated-string-initialization`), so `portable_build` failed on a machine with GCC 16 while CI's older compiler passed. The array has room for the 0 now, and `source_rules` fails on any `char` array a string fills exactly.

## [0.28.0] - 2026-12-12 - Phase 28: Framebuffer and the Raster GUI

BooleOS boots into a graphical launcher by default. The console draws on the framebuffer with BooleOS's own font, Raster shows the programs as tiles you open with the keyboard or the mouse, and the Windows key opens Raster from anywhere. Programs now carry the ABI version they were built for, and the source follows rules that keep it portable to the architectures planned after 1.0.

### Changed
- `kernel/version.h` is `0.28.0`, phase 28.
- `tools/prev/` holds the v0.27.0 snapshot (kernel and ramfs built from the `v0.27.0` tag in a clean worktree), so the "previous release" GRUB entry of the next version is v0.27.0.
- **System calls refuse what they do not know** (`docs/compatibility.md` R5): `SYS_INPUT_EVENT` returns -1 on an unknown flag bit, `SYS_FB_TAKE` takes only 0 or 1, and `SYS_FB_BLIT` checks the new `reserved` field of `fb_rect_t` (24 bytes now). An unknown syscall number is logged on the serial port only; it also printed a line on the screen before, so any program could write there through it.
- The kernel, the programs and the SDK build with `-mno-sse -mno-mmx -mno-80387`: the kernel does not save the FPU registers between processes yet (Phase 31), so floating point is a build error instead of silent corruption.
- `portable_build` also builds with `-funsigned-char`, `-Wcast-align=strict` and the pointer-size cast warnings as errors.
- The test cases pick GRUB entries by title (`grub_boot()` in `tools/test/qemu_driver.py`), never by position, since the menu differs between nightly, stable and snapshot builds.
- `sdk/Makefile` and `user/Makefile` take `ARCH` (`x86`) and add `user/lib/arch/$(ARCH)` to the include path.
- CI on `nightly` and `current` runs the test cases as three parallel jobs (`make test SHARD=k/3`, groups balanced by each case's `COST`), about 3.5 minutes instead of 7; every case still runs once. The release gate on `stable` is unchanged.
- `run` says "could not start the program (reason above)" instead of "program not found" when `exec()` fails, since the kernel line above it already names the reason.
- Boot and `exec` lines printed addresses as `0x0x...` (the message and `console_put_hex()` both added `0x`); now `0x...` once.

### Added
- `docs/compatibility.md`: the long-term compatibility plan. What the ABI promises from 1.0 (the kernel syscall interface, since libnos is linked statically), thirteen rules that apply now with the check that enforces each (fixed-layout structures, 64-bit time and offsets, unknown flags rejected, calls only through libnos, a second-architecture CI build), the work each phase up to 1.0 does, the post-1.0 port plan, what other systems ran into and what will not be supported. Linked from `README.md` and Phase 29 in `ROADMAP.md`.
- **Cathode, a framebuffer console (Phase 28-A).** GRUB now sets a 1024x768x32 linear framebuffer (an optional Multiboot2 tag, so a machine without one boots in text mode as before) and `kernel/drivers/cathode.c` draws on it: pixels, rectangles and glyphs of BooleOS's own 5x8 font (`tools/font/booleos-5x8.txt`, turned into `kernel/drivers/font_data.c` by `tools/gen_font.py`). The 80x25 console is drawn on it at scale 2 with the VGA palette, centered, so everything that printed before looks the same. The framebuffer is mapped in the kernel's MMIO window after paging. New GRUB entry `BooleOS (text mode)`; Safe Mode and the previous-release entry stay in text mode. Details in `docs/graphics.md`.
- **Raster, the graphical launcher (Phase 28-B).** `raster` in the shell: a grid of tiles chosen with the arrow keys and Enter or with the USB mouse. A tile runs its program on the console and comes back after a key. The tiles come from `raster.apps` in the ramfs and from `/apps.txt` on the disk (`program|label|description`, up to 64), so a new program shows up by adding a line; the grid fits the screen and goes on pages with PgUp/PgDn, Home/End and `<` `>` buttons when there are more tiles than fit.
- `SYS_FB_INFO` (40), `SYS_FB_TAKE` (41) and `SYS_FB_BLIT` (42): a program reads the screen size, takes the screen from the console and copies pixels to it. A process that exits gives the screen back. libnos wrappers `nos_fb_info()`, `nos_fb_take()`, `nos_fb_blit()`.
- The crash handler takes the screen back before it prints, so the crash text shows over a program's picture. `crash fb` in the shell tests it.
- **Portability rules for programs (Phase 28-C, `docs/compatibility.md`).** Programs reach the kernel only through libnos; the instruction that enters the kernel and the other machine code libnos needs live in `user/lib/arch/x86/nos_arch.h`. `nos_syscall()` and `nos_debug_fault()` replace the inline assembly that `selftest` and the shell's `crash` command had. ABI structures (`input_event_t`, `fb_info_t`, `fb_rect_t`) have their sizes and offsets checked at compile time (`kernel/abi.h`). `CLAUDE.md` has the rules.
- Test cases `framebuffer` (every console cell compared with the screen's pixels, `crash fb`, the text-mode entry), `raster` (keys and the USB mouse in Raster, checked on the pixels, plus 27 tiles on three pages from an `/apps.txt`) and `portable_build` (libnos, every program and the SDK examples compiled for x86-64 with `-Werror`, no QEMU). `source_rules` also fails on assembly in `user/` or `sdk/` outside `user/lib/arch/`, and on a `font_data.c` that does not match the font file.
- The test driver reads the screen from the framebuffer as well as from text mode.
- Selftest 42: unknown flag bits and a nonzero reserved field are refused (42 tests in total).
- **BooleOS ABI note in every program** (docs/compatibility.md R10): libnos adds a 28-byte ELF note (`PT_NOTE`, owner `BooleOS`) with the ABI version the program was built for (`kernel/abi_note.h`, 0.28). `exec()` reads it before loading: a program built for a newer ABI is refused with "this program needs BooleOS X.Y or later"; one with no note or an older note still runs, with a warning on the serial log only. From 1.0 the note is required and programs built before 1.0 are refused with "recompile it".
- Test case `abi_note` (a copy marked 255.0 is refused, a copy with no note runs); `elf_load` checks that every built program carries the current note and runs the policy on hand-built notes.
- **The Super (Windows) key** opens Raster from anywhere: at the shell prompt, over a program started from the shell, or over a program started from Raster. The program underneath waits and keeps its place (the shell keeps a half typed line), and gets none of the keys typed into Raster. Super inside Raster closes it. New `kernel/launcher.c`, docs/input.md "Super key", test case `super_key`.
- Text a program writes to the console while it owns the framebuffer goes to the serial log only, so it no longer shows up in the console when the console comes back.
- ROADMAP: windows and Alt+Tab move to "After 1.0: windows".
- **Boot menu:** the default entry boots with `gui` and the shell opens Raster before its first prompt (Esc, Super or the exit tile give the prompt). "BooleOS (GUI debug)" (nightly builds only) replaces "serial debug mode": `debug` serial detail, the shell, no Raster. "BooleOS (text mode)" is the VGA text shell.
- Safe Mode's Reboot submenu: "3. GUI debug (reset boot failure counter)" writes a one-shot `next_boot=guidebug` key; the next boot is a GUI debug boot (`[BOOT] GUI debug (asked for in Safe Mode)`), the one after it is normal. docs/safemode.md "Boot menu", test case `boot_menu`.

### Fixed
- The boot failure counter went back to 0 only on the first keyboard read on fd 0. With the default entry opening Raster, which reads input events, a boot that stayed in Raster counted as a failed boot, and three of them would have sent the next boot to Safe Mode. The first input event read now counts too (`boot_menu` checks the counter with Raster up).
- The test driver could read GRUB's menu while GRUB was still drawing it (an entry cut at "(previous rel"); it now waits for the countdown line, which is drawn last.
- The `BooleOS (text mode)` and Safe Mode boot entries came up on the framebuffer: GRUB's multiboot2 loader set the graphics mode from the kernel's framebuffer request after `gfxpayload=text`. `gfxpayload=text` now comes after the `multiboot2` and `module2` lines.

## [0.27.0] - 2026-12-12 - Phase 27: Kernel memory and arch/x86

The kernel can now use memory above 8 MB and run programs up to 16 MB, and the code that is specific to x86 lives in its own directory, ready for other architectures after 1.0.

### Added
- **Kernel memory above 8 MB (Phase 27-A).** The kernel now has a direct map of physical RAM at `0xC0000000` (4 MB pages, up to 512 MB), a 64 MB heap at `0xE0000000` and an MMIO window at `0xE4000000` (`vmm_map_mmio()`). The PMM manages up to 512 MB and hands out high frames first; `pmm_alloc_page_low()` gives frames below 16 MB for drivers that need them (e1000 rings). The address space table is in `docs/memory.md`.
- `exec()` takes programs up to 16 MB (it stopped at 192 KB). Test case `bigprog`: a program with 1 MB of initialized data and 4 MB of `.bss` is copied to the disk and run four times; every byte is checked and `Heap`/`PMM` must not move after the first run. Test case `heap`: after one such run `Heap` free is above 1 MB, and rounds of short programs plus another big one leave `Heap` and `PMM` unchanged.
- `LICENSES/GPL-3.0-or-later.txt`, a copy of `COPYING` under its SPDX name, so the tree follows the REUSE layout (`reuse lint`). The `release_checklist` case checks that every license has its file in `LICENSES/` and that the copy matches.
- `docs/arch.md`: what is specific to x86 and the interfaces a port implements.
- Selftest tests 35-41 (Phase 27), 41 in total: a 12 MB program (`bigmem`, new in the ramfs) runs above the 8 MB mark and returns its pages; 200 rounds of `fork()`+`exec()`+exit leak no page, heap byte or process slot; invalid syscall numbers return -1; syscalls refuse kernel addresses and buffers that cross into kernel space; `exec()` of a missing program fails cleanly; a 50-tick timer wait, also timed by the host clock in the harness; and a disk-full test that fills the disk twice and checks writes fail cleanly, files stay intact and the space comes back. The disk-full test runs only on a disk with the marker file `FULLTEST.OK`, which the harness puts on its test disk.
- Test case `input_queue`: `make test-input` builds the real `kernel/input.c` on the host with `tools/test_input_queue.c` (event order, device ids, modifiers, the text a key gives, a full queue, wrap-around). There is no way to inject an input event from user space, and this avoids a test-only syscall.
- Test case `mem_sizes`: boots with 32 MB and with 1 GB of RAM; the PMM manages what is there up to its 512 MB limit and `bigprog` runs on both.
- `Vm(disk_files=...)` in the test driver copies host files onto the VM's FAT16 disk before boot, and `Vm(mem=...)` sets the RAM size.

### Changed
- **`user/lib/` (libnos: the system call wrappers, the printf family, the message table) is MIT from this version on**, like `sdk/`; it was LGPL-3.0-or-later in 0.25.0 and 0.26.0, and those releases keep that license. Programs link these libraries statically, and under the LGPL a closed program would have had to ship its object files so the library could be relinked; under MIT it ships only the notice. Kernel, tools and user programs stay GPL-3.0-or-later with the system call exception. `COPYING.LESSER` is gone, since no file is LGPL any more; `LICENSE`, the syscall exception text, `README.md`, `CONTRIBUTING.md`, `CLAUDE.md`, `PROGRESS.md`, `docs/quickstart.md`, the release `README.txt` template and `release_checklist` follow.
- `kernel/version.h` is `0.27.0`, phase 27.
- `tools/prev/` holds the v0.26.0 snapshot (kernel and ramfs built from the `v0.26.0` tag in a clean worktree), so the "previous release" GRUB entry of the next version is v0.26.0.
- `tools/verify_release.sh` reads the Release and downloads its zip through GitHub's REST API (`gh api`) instead of `gh release view`/`gh release download`, so it also runs where the GraphQL API is not available.
- `CLAUDE.md`: after the Release is published, the release checklist runs the website's `update.yml` workflow so the site shows the new version.
- Page tables, user frames, the AHCI and xHCI rings and the ELF loader reach physical memory through `phys_to_virt()` instead of relying on identity-mapped frames. The identity map now covers only the first 8 MB, which the boot code and the legacy drivers use.
- **x86 code moved to `arch/x86/` (Phase 27-B).** The boot code, GDT/IDT/PIC/TSS/PIT, the context switch, the user-mode entry, the Multiboot2 parsing and the paging code now live in `arch/x86/`. The rest of the kernel uses small neutral interfaces in `include/arch/` (`cpu.h`, `io.h`, `interrupts.h`, `timer.h`, `context.h`) instead of inline `cli`/`sti`/`hlt`, copied port I/O helpers and a hand-built x86 stack frame in `process.c`. No change in behavior. The `source_rules` test case now fails on assembly or an `arch/` header used outside `arch/`.
- `make test-elf` checks big programs (by file size or by memory size) with coarser truncation steps and fewer fuzz rounds, so it still runs in seconds.

### Fixed
- Rewriting a file on a full FAT16 disk (`SYS_WRITE_FILE`) corrupted it and lost space: `fat16_write_file()` freed the old clusters, wrote over them and then failed when the new content did not fit. It now checks the room first, writes to fresh clusters when it can and frees the old chain only afterwards, and returns -1 with nothing changed when the content cannot fit. Found by the new disk-full selftest.
- The test driver read the process table with the wrong record size, so every slot after the first was garbage in its state dumps.
- A new program's user stack was not cleared, so it could start with bytes an earlier process left in the same frames. `exec()` now zeroes the stack frames, as the ELF loader already did for code and data.
- The shell's welcome line showed three wrong characters in place of a dash: the message had a UTF-8 em dash, which VGA text mode (code page 437) draws as three other characters. That line, the `help` text and the kernel's "no module" boot line now use plain ASCII, and the new host case `source_rules` fails if a string literal in `kernel/`, `user/` or `sdk/` has a non-ASCII character.

## [0.26.0] - 2026-12-12 - Phase 26: USB HID via xHCI

BooleOS now drives a USB keyboard and mouse through an xHCI controller, and every input device feeds one event queue that programs can read.

### Added
- **USB keyboard and mouse through xHCI (Phase 26-A to 26-E).** `kernel/drivers/xhci.c`: finds the controller by PCI class, takes it from the BIOS, resets it, sets up the command ring, the event ring and the device context array (static memory below 8 MB), resets the root hub ports with a device, and enumerates each one (Enable Slot, Address Device, descriptors, SET_CONFIGURATION, and for a HID boot keyboard or mouse SET_PROTOCOL, SET_IDLE and Configure Endpoint for its interrupt endpoint). After the boot enumeration the event ring is drained from the timer interrupt. `kernel/drivers/usb_hid.c` turns boot reports into input events, with host-side key repeat (500 ms, then every 40 ms). No hotplug, hubs or interrupts yet; Safe Mode stays PS/2 only. Details in `docs/usb.md`.
- **Deflection, one input queue for every device (Phase 26-F).** `kernel/input.c` with `input_event_t` and BooleOS key codes in `kernel/input_event.h`. The PS/2 driver and the USB HID driver push key, move and button events; `SYS_READ`, `SYS_READ_RAW` (the editor), the crash screen and Safe Mode read from it, so a USB keyboard works everywhere the PS/2 one did. Details in `docs/input.md`.
- `SYS_USB_LIST` (38) with shell command `lsusb`, and `SYS_INPUT_EVENT` (39) with the program `inputmon`, which prints events until Esc. libnos wrappers `nos_usb_list()` and `nos_input_event()`.
- Test case `usb_hid`: boots with `qemu-xhci`, `usb-kbd` and `usb-mouse`; checks enumeration, `lsusb`, a shell command typed on the USB keyboard, device ids in `inputmon`, key repeat, mouse movement and a click, and that keys read by `inputmon` do not reach the shell. `Vm(usb=True)`, `press(..., device=USB)` and `mouse_move()`/`mouse_button()` in the test driver.
- `pci_find_class()` in `kernel/drivers/pci.c`.

### Changed
- `kernel/keyboard.c` no longer keeps a character buffer: it translates scan codes to key codes and pushes them to the input queue.
- `kernel/version.h` is `0.26.0`, phase 26.
- `tools/prev/` holds the v0.25.0 snapshot (kernel and ramfs built from the `v0.25.0` tag in a clean worktree), so the "previous release" GRUB entry of the next version is v0.25.0.
- The `stability` case of the release gate boots each VM to the shell prompt, not only to the FAT16 line, and every other boot has the USB controller, keyboard and mouse.

### Fixed
- **Triple fault right after "Shell started!", about 1 boot in 200 under load.** `scheduler_run_once()` marks a process current and running a few instructions before `context_switch()` saves the scheduler's stack pointer. A timer tick in that gap that found the time slice used up switched back to the scheduler through a stack pointer that was not saved yet (0 on the first switch). The slice can look used up there because QEMU delivers late ticks in a burst when the host is busy. The timer now preempts a process only when the tick interrupted that process, which means the handler runs on the process's own kernel stack. Found by the release gate (`usb_hid` hung once); a build that holds the gap open for 12 ticks hung on every boot before the fix and boots after it. Details in `docs/scheduler.md`.

## [0.25.0] - 2026-12-12 - Phase 25: AHCI disk driver

BooleOS can now use a SATA disk behind an AHCI controller. The release also adds the checks that a `stable` release has to pass, a new license for the code from this version on, and a longer roadmap.

### Added
- **AHCI (SATA) disk driver (Phase 25).** `kernel/drivers/ahci.c`: finds the controller by PCI class, starts the first SATA port, reads IDENTIFY (LBA48 and size), and does `READ DMA EXT`/`WRITE DMA EXT` one sector at a time, polling, with interrupts off for the length of one command, static buffers only (so it works in Safe Mode and before the PMM/heap/scheduler), and every wait bounded with a port reset on failure. The HAL picks the backend: `block_init()` uses the IDE disk if there is one and the AHCI disk otherwise; `block_vmm_ready()` maps the controller's registers after `vmm_init()` (in `kmain` and in Safe Mode's own init). The same kernel now boots on QEMU's `-machine q35`. Details in `docs/ahci.md`. New case `ahci_disk` (AHCI-only boot, the selftest 34/34 and a persistence check on it, IDE preferred when both exist, `-machine q35`) and `safemode` now walks Safe Mode on an AHCI-only machine too.
- **Release gate for `stable`: `make test-stable`.** It builds the release zip with the new `tools/make_release.sh` (ISO, blank disk, `README.txt` from `tools/release_readme.txt`) and runs every `make test` case against the zip's own ISO and disk (`BOOLEOS_TEST_ISO`, `TEST_DISK`), so Safe Mode, the previous-release GRUB entry, the selftest and the network cases test the artifact that gets published. Four new cases, marked `STAGE = "stable"` and skipped by plain `make test`: `zip_artifact` (zip content, blank disk, BIOS and UEFI entries, README command), `zip_uefi` (the ISO boots under OVMF), `stability` (300 boots, any one without the disk fails) and `release_checklist` (version, CHANGELOG, banner, `SECURITY.md`, `PROGRESS.md`, syscall table, `tools/prev`, docs links, English text, SPDX headers, clean tree; it also runs in the CI container, which has no git checkout).
- `tools/verify_release.sh vX.Y.Z`: checks a published tag and Release (annotated tag on `stable`, not a draft, title and body format, zip content).
- **New license from the 0.25.0 development builds on.** Kernel, tools and user programs: GPL-3.0-or-later with a system call exception (a program that only uses the syscalls is not covered by the GPL, like the Linux syscall note). `user/lib/` (the libraries programs link against): LGPL-3.0-or-later. `sdk/` (the new-program template): MIT. Versions up to and including 0.24.2 were published under MIT and stay MIT. New files: `COPYING` (GPLv3), `COPYING.LESSER` (LGPLv3), `LICENSES/MIT.txt`, `LICENSES/LicenseRef-BooleOS-syscall-exception.txt`; `LICENSE` is now the overview. Every source file got an `SPDX-License-Identifier:` line (119 files); `README.md`, `CONTRIBUTING.md`, `docs/quickstart.md`, the release `README.txt` template and `CLAUDE.md` (new "License" section) follow, and `release_checklist` fails a source file without the line.
- `Vm(ahci=True)` in the test driver puts the disk behind an ICH9 AHCI controller (`ahci="both"`: IDE plus a second AHCI disk).

### Changed
- **Three branches instead of two.** `nightly` takes everything, tested or not. New `current` takes only commits that passed `make test` and had a green CI run on `nightly`, fast-forwarded to that exact commit. `main` is renamed `stable` (the default branch): released versions only, every tag and zip comes out of it, and it only receives merges from `current`. Nothing was deleted, and the release tags are unchanged. `CLAUDE.md` (branch strategy, the release checklist, the push rule, the Safe Mode fallback note), `docs/setup.md` and `SECURITY.md` follow.
- CI runs `make test` on pushes to `nightly` and `current` and `make test-stable` on `stable` (`tools/ci_test.sh` takes `STAGE=stable`, installs `grub-efi-amd64-bin`, `ovmf`, `zip`, `unzip`; the job timeout is 60 minutes). The runs on `current` and `stable` confirm a promotion.
- `CLAUDE.md`: a "Promotion gates" section (what `current` and `stable` each need), the release checklist asks for `make test-stable` and for publishing the zip it built, and a standing rule: before closing any version, read CLAUDE.md in full, do the whole checklist and verify it item by item against the files.
- **ROADMAP.md: new Phase 27, heap and identity-map redesign + architecture separation (`arch/x86`).** The old Phases 27 to 31 are now 28 to 31 and 34 (GUI, syscall compatibility, audit fixes, polish, DOOM); the references in `README.md`, `PROGRESS.md`, `SECURITY.md`, `docs/` and the source comments follow, older CHANGELOG entries are left as they were. Phase 29 (syscall compatibility) gets an item to make the syscall ABI independent of the architecture before it is frozen, and a short "After 1.0" section lays out the ports (x86-64, ARM, LoongArch, RISC-V), the minimal x86-64 boot test near the end of 0.x and the frozen 32-bit LTS. Phase 25 in the roadmap no longer says `-machine q35` is required (see `docs/ahci.md`). Also in the roadmap: Phase 29 gets a binary-compatibility test (the compiled programs of each release run on every change in CI); new Phase 32 (FAT32, FAT16 keeps working, plus an installer that puts the system on a disk and boots from it) and new Phase 33 (the test suite on Bochs and VirtualBox, headless, besides QEMU), both before the DOOM port, which is now Phase 34.
- `tools/prev/` holds the v0.24.2 snapshot (kernel and ramfs built from the `v0.24.2` tag in a clean worktree), so the "previous release" GRUB entry of this version is v0.24.2.
- `kernel/version.h` is `0.25.0`, phase 25.

### Fixed
- `boot/linker.ld` still had Portuguese comments after 0.24.1 (found by `release_checklist` run on the `v0.24.2` tree); translated, and the header now says `i686-elf` instead of `x86_64-elf`.

## [0.24.2] - 2026-12-12 - Patch: known bugs of 0.24.0 fixed

The bugs left open in `docs/TODO.md` by 0.24.0, each reproduced or traced first, fixed at the cause, and covered by a `make test` case where a test can reach it.

### Fixed
- **ATA `probe()` reported "no disk" on about 1 boot in 100** (`kernel/drivers/ata.c`). The failing boot's trace showed the cause: after the soft reset BSY clears at once, but the master still reads status `0x00` (good boots read `0x50`), and the IDENTIFY sent then is ignored, so all four slots came back empty. `probe()` now holds SRST for a real delay, waits 2 ms (one tick) after it, and polls the status for DRDY (up to 300 ms) before IDENTIFY; `ata_init()` scans again, up to 3 passes, if nothing answered. Measured: 1 failure in 120 boots before, 0 in 300 boots after (4 VMs in parallel). The `TEMP-DEBUG(ata-probe)` trace is removed, the `boot_flake` case no longer carries XFAIL, and `booted_vm()` and the `safemode` case no longer retry a boot without a disk. Details in `docs/filesystem.md`, "Disk detection".
- **A process killed inside an ATA command left the disk dead or woke the wrong process** (`kernel/drivers/ata.c`, `kernel/process.c`). `process_exit()` now calls `ata_process_exited()`: it drops the process from the IRQ-waiter and gate-waiter bookkeeping, and if the process owned the gate it resets the channel and releases the gate. Before, the gate stayed held and every later disk access blocked for good, and a reused slot could be woken by an IRQ that was not for it. The new `ata_kill` case kills `selftest` 12 times, each inside a disk operation, and requires `ls` to work after every kill: it fails on the old kernel (the `ls` after the kill never returns) and passes now.
- **Kernel heap lost 44 bytes when `selftest` was killed during "file create"** (`kernel/syscall.c`, `kernel/exec.c`, `kernel/process.c`). The 44 bytes were `sys_write_file()`'s copy of the user data (27 bytes plus the allocator header), held while the process blocks on the disk; a killed process never frees it. `sys_write_file()` and `exec()` now register their buffer with `process_track_kbuf()` and `process_exit()` frees what is still registered. `pmm_leak` now requires Heap and PMM to be the same after the kill (it failed with `Heap -44 B` on the old kernel). `exec()` also leaked its program copy when `vmm_create_directory()` failed; fixed.
- **A child reserved by `SYS_EXEC_PIPE` stayed blocked for ever if its parent died first** (`kernel/syscall.c`, `kernel/process.c`). `process_t.reserved_by` records the parent while the child is reserved; `reap_reserved_children()` reaps such children when the parent exits or is killed. The window is a few instructions long, so no harness case reaches it; this one is fixed by reading the code, not proven by a test (`docs/scheduler.md`).
- **`elf_load()` leaked a frame when two `PT_LOAD` segments shared a page** (`kernel/elf.c`): it allocated a new frame for every page of every segment and mapped it over the first one. A page already mapped is now reused. The host test (`tools/test_elf_load.c`) has a hand-built image with two segments on one page and counts live frames; it fails on the old loader and passes now. No program in the tree had such segments.

### Added
- Harness cases `ata_kill` and `elf_load` (12 cases in all). `elf_load` runs `make test-elf` into the harness's own build directory.

### Changed
- `kernel/version.h` is `0.24.2`; the phase stays 24. The README banner and `SECURITY.md` follow.
- `tools/prev/` still holds the v0.24.1 snapshot, so the "previous release" GRUB entry of this version is v0.24.1.
- `docs/TODO.md` keeps only the selftest hangs, which do not reproduce (0 in 280 runs since the idle-loop fix, and none in the `make test` runs after it), with the reason it was not fixed.
- `PROGRESS.md`: the ATA probe debt is gone, and two architecture notes were added (state held across a blocking syscall has to be released by `process_exit()`; `probe()` waits for readiness).

### Changed
- `kernel/version.h` is `0.25.0-nightly`.
- `tools/prev/` now holds the v0.24.1 snapshot (kernel + ramfs built from the `v0.24.1` tag in a clean worktree), so the "previous release" GRUB entry of the next version is v0.24.1.

## [0.24.1] - 2026-12-12 - Patch: audit of 0.24.0, CLAUDE.md in English

No kernel or userland behavior changed. This patch fixes documentation that 0.24.0 (and in two cases older releases) left out of date, and refreshes the previous-release snapshot.

### Changed
- Development moved from Claude Code to Claude Duet, and the project is in transition to it. `PROGRESS.md` says so for the next session.
- `tools/prev/` holds the v0.24.0 snapshot (kernel + ramfs built from the `v0.24.0` tag in a clean worktree), so the "previous release" GRUB entry of this version is v0.24.0. The 0.24.0 package had v0.23.0 there.
- `CLAUDE.md` is now in English, as the project rule since v0.10.1 says everything committed must be. It was the only large file still in Portuguese. Same sections and rules, only the language changed; the section names that other files quote changed with it (`docs/syscalls.md` now points at "End-of-phase conventions (syscall numbers)"). The rule itself now says that docs and this file are English too.
- Audit of the rest of the repository for Portuguese: `boot/linker.ld` (two comments) and `tools/readme.txt`, the `readme.txt` every blank disk starts with (it also listed only the commands of Phase 7, and now lists the current ones), are translated. Nothing else is left: the accented text that remains in `CHANGELOG.md` quotes the old Portuguese section names of `CLAUDE.md` in past entries, and `.claude/skills/de-ai-writing/` only uses accents in its examples.
- `kernel/version.h` is `0.24.1`; the phase stays 24. The README banner follows.

### Fixed
- `SECURITY.md` named `v0.21.0` as the supported version; it had not been updated since 0.21.0. It now says `v0.24.1`.
- `README.md`: the build section did not list `make test`, `make test-fast` or `make run-net`, and the structure listing had no `.github/workflows/test.yml`, `tools/ci_test.sh` or `tools/prev/`. All added.
- `README.md` and `docs/setup.md` said the kernel cannot `exec()` from FAT16 until Phase 19. Phase 19 is closed; the text now says what works.
- `docs/setup.md` had no section on `make test`, `make test-fast` or `make run-net`.
- `docs/testing.md` said the CI workflow had not run on GitHub yet. It has run on every push to `nightly` since 0.24.0.

## [0.24.0] - 2026-12-12 - Phase 24: e1000 network driver and ping

### Added
- **Networking: an Intel e1000 driver and a minimal IPv4 stack, enough to answer ping and to ping (Phase 24).** Validated in QEMU by the `net_ping_out`, `net_ping_in` and `net_malformed` harness cases. Fixed addressing, QEMU's user-mode defaults: 10.0.2.15/24, gateway 10.0.2.2. Full description in `docs/network.md`.
  - **Driver (24-A), `kernel/drivers/e1000.c/h`.** Finds the 82540EM (`8086:100E`, from a table of accepted IDs), turns on Memory Space and Bus Master, maps its 128 KB register window uncached into the kernel, resets it with every interrupt masked, reads the MAC (from `RAL0`/`RAH0`, or the EEPROM through `EERD`), brings the link up and sets up 16-descriptor RX and TX rings in PMM pages. `e1000_send()` and `e1000_poll_rx()` move raw frames by polling. Every wait has a timeout, and an init failure releases what it took, PCI command register included, and lets the boot continue without network. The driver keeps 11 PMM pages (44 KB).
  - **ARP (24-B), `kernel/net/arp.c/h`.** An 8-entry cache with a 60 s lifetime (oldest entry replaced when full), `arp_lookup()` (cache only), `arp_request()` (one who-has) and `arp_input()`, which checks the 28 ARP bytes, answers a request for our IP with a unicast reply and learns the sender.
  - **IPv4 (24-C), `kernel/net/ip.c/h`.** `ip_input()` drops, in order, a frame under 34 bytes, a version other than 4, IHL below 5 (options are skipped), a total length below the header or past the frame, a bad header checksum, any fragment, and any destination other than 10.0.2.15. `ip_next_hop()` (inside 10.0.2.0/24 or the gateway) and `ip_send_to()` (TTL 64, no fragmentation, payload up to 1480 bytes).
  - **ICMP (24-C), `kernel/net/icmp.c/h`.** An echo request to us gets an echo reply with the same id, seq and data (0 to 1472 data bytes checked). An echo reply completes the pending ping only if the source, id `0x424F`, seq and the 32 data bytes all match; anything else is dropped.
  - `kernel/net/net.c`: the addressing, big-endian helpers, `net_checksum()` (RFC 1071), `net_is_local()`, and `net_service()`, which drains received frames, dispatches them by ethertype and moves the pending ping along.
- `SYS_PING` (37), libnos `nos_ping(ip, seq, timeout_ticks)`: one echo request, returns the RTT in ticks or -1 (no card), -2 (no ARP answer after 3 who-has 500 ms apart), -3 (timeout), -4 (another ping pending), -5 (send failed).
- Shell command `ping <a.b.c.d>`: four requests, `Reply from A: seq=N time=T ms` or `Request timed out: seq=N`, then `Packets: S sent, R received`. Listed in `help`, docs/shell.md and docs/quickstart.md.
- `pci_config_write32()`/`pci_config_write16()` (the 16-bit write leaves the status register alone) and `pci_bar_size()` in `kernel/drivers/pci.c`.
- `make run-net` in `tools/Makefile`: `make run` plus an explicit e1000 on a user-mode backend and a packet dump in `build/net.pcap`. `make run` is unchanged and already gets QEMU's default e1000.
- Headless QEMU test harness, `make test` (docs/testing.md). `tools/test/qemu_driver.py` (Python 3, stdlib only) starts QEMU with the `make run` flags but `-display none`, a QMP socket, the serial port in a file and a pcap of the e1000. It types into the shell with QMP `send-key`, reads the screen from 0xB8000, puts a hard timeout on every wait and keeps the logs of a failing case. `tools/test/netpkt.py` builds and parses Ethernet, ARP, IPv4 and ICMP frames and lets a case inject raw frames through QEMU's `dgram` netdev. Ten cases: `boot_ok`, `selftest`, `pmm_leak`, `net_ping_out`, `net_ping_in`, `net_malformed`, `ata_timeout`, `boot_flake` (a known intermittent failure, below), `safemode` (GRUB's Safe Mode entry, then every Safe Mode screen and the restricted shell driven key by key) and `prev_release` (GRUB's previous-release entry boots v0.23.0 to its shell). `make test` builds into its own `build-test/` and never touches `build/`; `make test-fast` adds `-icount` (fast, not faithful); `make test CASE=selftest RUNS=N` runs the selftest in N fresh VMs and saves the guest state of slow runs.
- CI: `.github/workflows/test.yml` runs `make test` on pushes to `nightly` (`tools/ci_test.sh`, in the `randomdude/gcc-cross-i686-elf` image). Not a required check.
- `ata_wait_irq()` safety net (`kernel/drivers/ata.c`): the wait gives up after 500 ticks (5 s), logs `[ATA] IRQ timeout: <read|write|flush> after N ticks` on the serial port, software-resets the channel (a drive left in BSY or DRQ ignores every new command, so one lost IRQ would otherwise leave the disk dead until reboot) and returns an error. The waiting process sleeps with the timeout as its wake tick, so the timer wakes it if the IRQ does not. Checked by the `ata_timeout` case, which masks IRQ14 through QEMU's monitor.
- `tools/Makefile`: the `user` target passes `BUILD` down to `user/`, so the whole tree can be built elsewhere with `make BUILD=...`. `.gitignore` ignores `*.img` and `*.iso` (`tools/prev/ramfs.img` stays tracked).
- Documentation: `docs/network.md`; new sections in `docs/pci.md`, `docs/memory.md` (kernel mappings above 8 MB), `docs/scheduler.md` ("Idle loop"), `docs/filesystem.md` (the ATA timeout) and `docs/testing.md` (the harness). CLAUDE.md makes `make test` part of the Definition of Done.

### Changed
- The network stack runs from the kmain idle loop (`net_service()` after `scheduler_run_once()`), which the timer never preempts into a process, so nothing in it is locked. A process in `SYS_PING` only posts a request into one state block and reads the result, under `irq_save()`/`irq_restore()`, sleeping one tick between reads. The e1000 IRQ stays masked.
- `vmm_create_directory()` copies every kernel PDE present at that moment, not only PDE 0/1, so boot-time kernel mappings above 8 MB (the e1000 registers) reach every process. `process_fork()` skips PDEs without `VMM_USER`, and `vmm_map_user_page_flags()` refuses an address whose PDE is a kernel one.
- Free PMM after boot is 3756 KB: the driver's 11 pages, and a fourth page for the shell, whose `ping` code took `shell.elf` from 10642 to 12290 bytes. Pinging allocates nothing.
- `tools/prev/` now holds the v0.23.0 snapshot (kernel + ramfs built from the `v0.23.0` tag in a clean worktree), so the "previous release" GRUB entry of this version is v0.23.0.
- `kernel/version.h` is `0.24.0`, phase `24` "e1000 network driver and ping"; the README banner, phase table and documentation list follow, and ROADMAP.md marks Phase 24 and 24-A to 24-C done.

### Fixed
- Idle loop lost wakeups (`kernel/main.c`, `kernel/scheduler.c`): it checked for nothing and halted with interrupts on, so a process woken by an IRQ between its block and the `hlt` (an ATA completion, nearly every time) waited for the next PIT tick, and the loop also halted after running one process while others were READY. Now it checks `scheduler_has_ready()` with interrupts off and runs `sti; hlt` as one asm statement only when nothing is READY. Headless selftest: ~120 s to ~7 s. The same check-then-`hlt` window is closed in the Safe Mode `read_key()`s, `keyboard_getchar()` and `timer_sleep()` (those could only add up to one tick of latency).
- `kernel/drivers/ata.c`: `g_irq_fired` is now reset before `outb(REG_CMD)` for read, write and flush (it was reset after, for read and flush), so a completion IRQ raised right after the command is written can no longer be erased and leave `ata_wait_irq()` blocked for good. `ata_wait_irq()` uses `irq_save()`/`irq_restore()` instead of a bare `cli`/`sti`.
- `timer_poll_delay_ms()` waited half as long as asked: channel 0 runs in mode 3 (square wave), where the counter wraps twice per 10 ms period, and it counted one wrap. It now counts two. The crash handler's red screen and reset wait (`kernel/crashdump.c`) use it, and now last as documented.
- `pt_next` in `kernel/memory/vmm.c` started on top of the two identity-map page tables, so the first new kernel page table would have overwritten the 0–4 MB map. Nothing hit it until the e1000 mapping, the first kernel mapping outside 0–8 MB.

### Known issues
- `probe()` in `kernel/drivers/ata.c` sometimes reports "no disk" at boot: about 3% of headless boots, more with the host busy, also on v0.23.0. The `boot_flake` case is marked as an expected failure until it is fixed (`docs/TODO.md`).
- The network does one ping at a time (a second caller gets -4), the RTT has the PIT's 10 ms resolution, no ICMP errors are sent, and fragments are dropped. QEMU's e1000 holds received frames for about 1 s after the receiver is turned on, so a ping typed right after boot may need a second who-has. Details in `docs/network.md`, "Limits".
- The older problems listed in `docs/TODO.md` are still open: selftest hangs seen only before the idle-loop fix (none since, in 280 runs), a stale ATA waiter after a process is killed mid-command, a reserved child that stays blocked if its parent dies first, a possible `elf_load()` frame leak, and 44 bytes of kernel heap lost when `selftest` is killed during "file create".

## [0.23.0] - 2026-10-02 - Phase 23: process memory release

### Added
- **A process's page directory and page tables are freed when it exits (Phase 23-B).** Until now `process_exit()` released the user data pages (since Phase 21) but kept the page directory and every per-process page table, 3 to 4 pages per process, so each `run`, `fork()` and `exec()` that ended took memory out of the pool for good. The new `vmm_destroy_directory()` in `kernel/memory/vmm.c` does the whole teardown in one interrupt-off section:
  1. If the directory being freed is the one loaded in CR3, it loads the kernel directory first. That directory has the same PDE 0 and 1 (the identity map of 0–8 MB), so a process that is exiting itself keeps running on its static kernel stack until `scheduler_yield()`, and only loses its user mapping.
  2. For each PDE from 2 up with `VMM_USER`, it drops one reference to every present user page and frees the page table. A page still shared copy-on-write with another process stays allocated until its last holder lets go.
  3. It frees the directory page.
  - PDE 0 and 1 point at the two static kernel page tables, which every directory shares; they are never touched, and a PDE without `VMM_USER` is skipped. The kernel directory itself and 0 are refused.
  - There is no zombie state and no deferred reaper, because the kernel stack is a static per-slot array and nothing else needs to outlive the exit. `process_exit()` copies and zeroes `cr3`, frees the directory and marks the slot unused in the same section, so a second exit of the same process finds the slot unused and does nothing.
  - A process killed while blocked on `waitpid`, a pipe or an ATA command is never scheduled again, so nothing walks its freed directory.
- selftest tests 33 and 34 (34 total, was 32): 30 `fork()`+exit cycles (each child forces a copy-on-write copy) and 20 `exec()`+exit cycles of `cat` must leave the free PMM page count exactly where it was.
- `pmm_free_page()` of a page that is not allocated (already free, or out of range) prints `pmm: ERROR free of a page that is not allocated (double free?): 0x...` on the serial port. It used to return without a word. Nothing else changes in that case.
- Documentation: "Freeing a process's address space" and "Double frees" in `docs/memory.md`, "Exit and the CR3 in use" in `docs/scheduler.md`, tests 33 and 34 in `docs/testing.md`.

### Changed
- `fork()` and `exec()` failure paths (ELF load, user stack, no free slot) free the half-built directory, its page tables and the pages already mapped. They leaked them before.
- `sys_kill()` of the caller's own pid now leaves the CPU like `sys_exit()`. It used to return to user mode, which only worked because the directory leaked.
- ROADMAP.md: Phase 23 and sub-phases 23-A to 23-C are marked done. The earlier note that Phase 23 would fix the heap/identity-map design was wrong: the fixed 256 KB kernel heap, the 192 KB limit on FAT16 programs that follows from it, and the way the kernel reaches physical frames only through the 0–8 MB identity map were not touched. That work has no phase scheduled and has to happen before the DOOM port (Phase 31). ROADMAP.md, `PROGRESS.md` and `docs/memory.md` say so now.
- `docs/kernel.md`, `docs/testing.md`, `docs/security.md` and `docs/pipes.md` no longer describe the directory leak as present, and `docs/kernel.md` points at Phase 28 (not 23) for syscall deprecation.
- `tools/prev/` now holds the v0.22.1 snapshot (kernel + ramfs built from the `v0.22.1` tag in a clean worktree), so the "previous release" GRUB entry of this version is v0.22.1.
- `kernel/version.h` is `0.23.0`, phase `23` "process memory release"; the README banner and phase table follow.

### Known issues
- Four older problems are recorded in `docs/TODO.md` and not fixed. The first, seen while validating this release: after killing `selftest` with Ctrl+C during its "file create" test, the kernel heap shrank by 44 bytes (229344 B to 229300 B) and stayed there; the cause is not known. The other three were found while doing this work: a process killed mid ATA command leaves a stale waiter pointer in `kernel/drivers/ata.c` (it can wake the wrong process if the slot is reused, and the ATA gate is never released if the process held it); a child reserved by `fork()` or `SYS_EXEC_PIPE` stays blocked forever if its parent is killed before making it ready; `elf_load()` would leak a frame if two segments of a program shared a page, which no program in the tree does.

## [0.22.1] - 2026-10-02 - Patch: console output race fixed

### Fixed
- **Console output race, found while validating Phase 22.** Typing at the shell while a background `run` program kept printing corrupted the screen: characters lost or doubled, a command's name scrambled, and in the worst case what looked like a command running again by itself.
  - Cause: `vga_putchar()`, `vga_clear()` and `vga_set_cursor()` in `kernel/drivers/vga.c` read and wrote `term_col`, `term_row` and the VGA buffer with nothing stopping a preemption. Any process reaches them through `SYS_WRITE` (the shell's key echo included), `SYS_CLEAR` and `SYS_GOTOXY`. A timer tick landing mid-write left that shared state half-updated for whichever process ran next. A tick inside the roughly 2000-cell copy loop of `vga_scroll()` could tear a whole scroll, duplicating or dropping a line; that was the "command ran again by itself" symptom.
  - The shell's line buffer and the keyboard ring buffer were checked and are not involved: the first is private to each process and the second has one producer and one consumer.
  - Fix: the whole body of each of the three functions now runs between `irq_save()` and `irq_restore()`, the same pattern `fat16.c` uses. That is safe here because nothing in `vga.c` waits on an IRQ, unlike disk I/O.
  - Not changed: two processes that print at the same time still interleave their output line by line, and the echo of what you type mixes with another process's output. That is how a shared terminal behaves. The FAT16 buffers held across blocking disk writes (lock planned for Phase 29) are a separate problem and were not touched.

### Added
- selftest test 32 (32 tests in total, was 31): four children and the parent each write about 4000 bytes at once, which forces the race above. No syscall reads the screen back, so the test checks what it can: every child is reaped and an unrelated syscall still behaves normally afterwards.
- A manual test in `docs/testing.md`: type a command while `run selftest` is still printing and check by eye that no line is duplicated or lost and no command runs twice.

### Changed
- `kernel/version.h` bumped to `0.22.1` (PATCH: no new phase, `BOOLEOS_PHASE` stays `22`); the README banner follows.
- `docs/hal.md` and `PROGRESS.md` describe the interrupt-off section in `vga.c`; the known issue about typing while a program prints is gone from `docs/TODO.md`.

## [0.22.0] - 2026-09-28 - Phase 22: unlink()/rmdir()

### Added
- **`unlink()`/`rmdir()` (Phase 22).** `fat16_unlink()`/`fat16_rmdir()` mark the dirent `0xE5` and free the cluster chain in every FAT copy, dirent first and then the FAT (a crash between the two loses space, never leaves a live entry pointing at freed clusters). `rmdir` refuses a non-empty directory (not recursive) and both refuse a file open in any live process or a directory that is any process's cwd, checked through a `fat16_busy_fn` callback so `fat16.c` stays free of process knowledge. `SYS_UNLINK` (35) and `SYS_RMDIR` (36); libnos wrappers `nos_unlink()`/`nos_rmdir()`. Freeing and allocating FAT clusters now run with interrupts off (disk I/O can't: `ata_wait_irq()` blocks on the IRQ with interrupts on).
- selftest tests 25–31 (31 total, was 24): `unlink()` of a file and a second `unlink()` failing, `unlink()` refusing an open file then succeeding after close, `rmdir()` of an empty directory and a second `rmdir()` failing, `rmdir()` refusing a non-empty directory then succeeding once emptied, `unlink()`/`rmdir()` refusing the wrong kind and the root/`.`/`..`, `rmdir()` refusing a directory that is a live process's cwd (its own included), and a counted cleanup that deletes every file and directory the suite created. The old `[INFO]` note about files left on disk is gone.
- Documentation for the phase: a "Deleting files and directories" section in `docs/filesystem.md` (the delete steps, why the dirent is written before the FAT, the in-use checks, and the directory-sector race left open as Phase 29 debt, with a reproduced case: two `run selftest` at once can fail cleanup, though shared test names and the cwd refusal can cause that on their own, so it isn't proof of the race by itself); `docs/syscalls.md` rows 35/36; `docs/sdk.md` lists the new wrappers.
- `SECURITY.md` (repository root, the file GitHub's Security tab shows): supported versions (only the latest tag, `v0.21.0` at the time), how to report a vulnerability (email `theshannondev@gmail.com`, best effort, no SLA, no bounty, receipt of the report is confirmed), and a "Phase 21: Copy-on-write fork() hardening" section (per-page reference count, `user_kptr_write()` breaking copy-on-write before kernel writes, `CR0.WP`, known limits). The Phase 14 and Phase 19 material stays in `docs/security.md` and is linked, not copied.

### Changed
- `sys_kill()` now closes the killed process's fds and pipe ends before `process_exit()` (only `sys_exit()` did before), so `unlink()` no longer refuses a file forever just because the process that had it open was killed rather than exited.
- Two known issues found while validating this phase, recorded and not fixed: two concurrent `run selftest` can fail the cleanup test (30/31, cause not isolated, see `docs/filesystem.md`); typing at the shell while a `run` program is still printing garbles the input (lost/doubled characters, a command re-running by itself — `run` doesn't wait for the program, so the shell's line reading and the program's output run at once), recorded in `docs/TODO.md`.
- `CLAUDE.md`, "Regra de push": a scope line makes explicit that the section (including the doc-only exception) only decides what justifies a push to `main`; `nightly` always takes a push at the end of a finished unit of work or a session, documentation-only included. The one bullet that referred to `nightly` in parentheses now correctly says `main`.
- `docs/security.md`: the short Phase 21 note became a full section, "Copy-on-write fork() and memory safety (Phase 21)", and the "Relevant files" block lists the Phase 21 files.
- `docs/syscalls.md` row 25 no longer describes `fork()` as "not copy-on-write" (stale since Phase 21).
- `tools/prev/` now holds the v0.21.0 snapshot (kernel + ramfs built from the `v0.21.0` tag in a clean worktree), so the "previous release" GRUB entry of this version is v0.21.0.

## [0.21.0] - 2026-09-27 - Phase 21: Copy-on-write fork()

### Added
- **Copy-on-write `fork()` (Phase 21).** `process_fork()` no longer copies the parent's pages. Each user page is mapped into the child at the same physical frame, a writable page becomes read-only with the new `VMM_COW` PTE bit (bit 9, one of the bits the CPU leaves to the OS) in both processes, and the frame's reference count goes up by one. The parent's TLB entry is flushed with `invlpg` right after its PTE changes. The whole pass runs with interrupts off. A page that was already read-only without `VMM_COW` stays read-only in both, and a write to it is still a genuine fault.
- Per-page reference count in the PMM (`pmm_refcount[]`, a `uint16_t` per page, 4 KB in `.bss`; `PROCESS_MAX` is 16, and a compile-time check fails the build if it ever reaches the type's limit). Every allocation starts at 1; `pmm_page_ref()` adds one, and `pmm_free_page()` now drops one and returns the page to the pool only at 0. A page mapped with no count (reserved with `pmm_mark_used()`) counts as having one owner, so sharing it can never make it look free. Allocation, reference and free run with interrupts off.
- `vmm_cow_break()`: makes a copy-on-write page privately writable. The last owner gets the page back writable in place with no copy; any other owner gets a fresh copy and drops its reference to the shared one. The page-fault handler calls it for a write to a present page (`exception_handler()`, error code bits 0 and 1) and returns so the CPU retries the write; with no memory for the copy the fault takes the fatal path as before.
- Kernel writes into user memory (`copy_to_user()`, `SYS_GETARG`) go through a new `user_kptr_write()` that breaks copy-on-write first. The kernel writes through physical addresses, so the read-only PTE alone would not stop it from writing into a frame another process still maps.
- `SYS_PAGEREF` (34) / `nos_pageref(addr)`: reference count of the page behind a user address (1 = private, N = shared by N processes), for tests.
- `kernel/irq.h`: `irq_save()`/`irq_restore()`, moved out of `process.c` and shared with `pmm.c`/`vmm.c`.
- selftest tests 22–24 (24 tests total): parent and child writes stay private in both orders, with the refcount at 2 after `fork()` and 1 after the first write; three generations share one page and the refcount goes 3 → 2 → 1 as the youngest and then the middle process exit without writing, with the page content intact; four children rewrite four shared pages for ~300 ms each under timer preemption, and the parent ends with its own content and a refcount of 1 on every page.
- Documentation for the phase: a "Copy-on-write fork()" section in `docs/memory.md` (the `VMM_COW` bit, the reference count, what `fork()` and the page-fault handler do, `CR0.WP`, what `process_exit()` releases and what still leaks), `SYS_PAGEREF` in `docs/syscalls.md`, and updates to `docs/scheduler.md`, `docs/security.md` and `docs/testing.md` (tests 22 to 24, 24 tests in total).
- `.claude/skills/de-ai-writing/`: project skill for rewriting text without the signs of AI writing catalogued in Wikipedia's "Signs of AI writing" guide (`SKILL.md` with the workflow, `references/signs.md` with the full catalogue and a fix for each sign). `CLAUDE.md` gains a section requiring public text (README, CHANGELOG, CONTRIBUTING, code comments, social posts, issue templates) to go through it; facts, numbers and claims stay unchanged. The optional `scripts/check_ai_signs.py` scanner was not added; the manual pass over `references/signs.md` is the fallback. Not yet run over the existing docs.
- GitHub issue templates in `.github/ISSUE_TEMPLATE/` (bug report, feature request, boot/compatibility report).
- `CONTRIBUTING.md`: contribution guide with the pull request policy. PRs must be AI-generated, and the commit must prove it with a `Co-Authored-By` trailer naming the AI tool (Claude Code adds it automatically); PRs without the trailer are closed, and code that reads as hand-written despite it is sent back to be redone. It also lists what to read before opening a PR (`CLAUDE.md`, `ROADMAP.md`), the local build-and-boot expectation, and what kinds of contributions are welcome.

### Changed
- `process_exit()` now drops the exiting process's reference to each of its user pages, so a page is freed when no process maps it any more (the data-page part of ROADMAP 23-A/23-C, pulled into Phase 21). The page directory and page tables are still leaked (23-B). The release, clearing `cr3` and marking the slot unused happen in one interrupt-off section, and a slot claimed by `fork()`/spawn starts with `cr3 = 0`, so killing a half-built process never walks the previous occupant's directory.
- CR0.WP is set together with paging, so a ring-0 write through a read-only user PTE faults (and is resolved if it is copy-on-write) instead of writing into the shared frame.
- `vmm_map_user_page()` is now a wrapper over `vmm_map_user_page_flags()`; new `vmm_get_user_pte()`.
- ROADMAP.md: Phase 26 gains sub-phase 26-E (USB HID keyboard driver) and the canonical input event, which was 26-E, becomes 26-F and is named **Deflection**; Phase 27 is split into 27-A **Cathode** (graphics API / framebuffer driver) and 27-B **Raster** (launcher/grid, the GUI delivered in the phase, on top of Cathode).
- `tools/prev/` now holds the v0.20.1 snapshot (kernel + ramfs built from the `v0.20.1` tag), so the "previous release" GRUB entry of the next version is a real release.
- ROADMAP.md: Phase 21 is marked closed; the data-page parts of 23-A and 23-C are marked done in Phase 21's work.
- `kernel/version.h` bumped to `0.21.0`, phase `21` "Copy-on-write fork()".

### Fixed
- `make test-elf` failed on whichever program it loaded last once `selftest.elf` grew (its new page-aligned test buffers): `tools/test_elf_load.c` never unmapped the pages and image buffers of earlier loads, and its thousands of fuzzing loads ran the host out of 32-bit `mmap` space. Each load is now released before the next one. The kernel's ELF loader was not involved.
- `CONTRIBUTING.md`: removed a reference to a component (`cathode_host`, SDL2) that does not exist in the BooleOS kernel.
- Repository links in `README.md`, `docs/quickstart.md` and `docs/setup.md` (releases page, source link, `git clone` URL) now point to `github.com/BooleSystems/BooleOS`; they still had the pre-relocation path.

## [0.20.1] - 2026-09-25 - Patch: the `debug` boot argument works; BooleOS rename and repository move

### Added
- ROADMAP.md: new sub-phase 26-E (canonical `input_event_t` unifying PS/2 and USB HID input), closing Phase 26.
- Release tags for every version in this changelog: `v0.2.0` through `v0.16.0` were created retroactively (annotated, at the commit that closed each version, with the original commit date), joining the existing `v0.0.1`, `v0.1.0` and `v0.17.0`–`v0.20.0`. All 26 tags `v0.0.1`–`v0.20.0` now exist.
- Retroactive release packages for `v0.0.1`–`v0.20.0`, each built from a clean checkout of its tag: the bootable ISO (named as the build produced it, `nullos.iso`), a blank FAT16 `disk.img` for the versions that have one (0.10.0 and later), a per-version `README.txt` that describes what that specific ISO does and how to run it in QEMU, the original docs of that version untouched, and an English translation of the docs of the Portuguese-language versions (0.0.1–0.10.0).

### Changed
- **Project renamed from NullOS to BooleOS.** The old name was too generic and already saturated on GitHub (several unrelated projects called "NullOS"). The new name references George Boole and Boolean algebra, the mathematical basis of every digital circuit.
  - Prose and UI text (boot banner, ASCII logo, `fetch`, GRUB entries, README, ROADMAP, `docs/*.md`, `CLAUDE.md`) now say "BooleOS".
  - Macros/prefixes `NULLOS_*` -> `BOOLEOS_*` (`kernel/version.h`, build env vars, `@BOOLEOS_VERSION@` in `tools/grub.cfg.in`).
  - Build artifacts: `nullos.elf` -> `booleos.elf`, `nullos.iso` -> `booleos.iso`, `/boot/prev-booleos.elf`, release zip `booleos-X.Y.Z.zip`, FAT volume label `BOOLEOS`; `user/lib/nullos.{c,h}` -> `user/lib/booleos.{c,h}`; `tools/prev/nullos.elf` renamed only (the v0.20.0 snapshot content is untouched).
  - Deliberately unchanged: the `nos_*`/`libnos`/`nosstdio` API prefix, the repository links inside the docs (they still have to be pointed at the new repository location), C `NULL` and "null-terminated" terminology, and the historical entries of this changelog.
- Repository relocated to the BooleSystems organization (`github.com/BooleSystems/BooleOS`); project history and tags were carried over.
- Copyright and license attribution updated to reflect the current maintainer.
- Git history rewritten for the move: author, committer and tagger identity, the copyright holder in `LICENSE` and the repository links in the historical docs were normalized. Every commit hash changed, so hashes quoted in older notes or issues no longer resolve; the commit messages, dates and tag names are unchanged in substance.
- `.gitignore` gains `*.log` (serial logs captured by hand with `make run ... | tee boot_serial.log` shouldn't be tracked — see Removed).
- `kernel/version.h` bumped to `0.20.1` (PATCH: no new phase, only the `debug` boot argument fix below); the README banner follows.

### Fixed
- **The `debug` boot argument of the "serial debug mode" GRUB entry did nothing.** GRUB passed it and the kernel could read the command line, but no code ever looked for it, so that entry booted exactly like the default one. `hal_boot_init()` now sets a global flag, `g_debug_boot`, when the word `debug` is on the command line. While it is set, `kmain` writes extra `[DEBUG]` detail to the serial port only (nothing changes on screen): the command line and the bootloader's memory map region by region, the boot configuration values that decide Safe Mode (`fail_count`, threshold, `safemode` flag, pending crash), and one line per boot step (ATA, boot config, PMM, paging, heap, scheduler, FAT16, PCI, ramfs/shell) with the PIT tick count. No new subsystem, no allocation. Without the argument the boot output is unchanged. Docs: `docs/setup.md` ("Debug via serial"), `docs/quickstart.md`, `docs/safemode.md`.

### Removed
- `kernel/main.c.save`: an editor backup file that had been committed by mistake.
- `tools/boot_serial.log`: a 491-line hand-captured serial transcript from testing the v0.20.0 crash handler, committed by mistake in that version's polish; untracked now that `.gitignore` excludes `*.log`.
- A stray `Untagged` tag (left over from a draft release) that did not correspond to any version.

## [0.20.0] - 2026-09-20 - Phase 20: Crash handler leads into Safe Mode

### Added

- **A crash restarts into Safe Mode.** An unhandled CPU exception used to end in
  a red screen and a `hlt` loop; now `exception_handler()` saves a crash record in
  the boot configuration sector (LBA 1, the same one as `boot_fail_count`), shows
  the red screen for ~3 s, and resets the machine (the 8042 pulse, then a triple
  fault if it does not answer within ~0.5 s counted on the raw PIT). The next
  boot goes straight to Safe Mode with a crash banner (`system crashed: #PF Page
  Fault at EIP 0x...`) and a new menu item "6. View last crash details" (exception,
  EIP, error code, CR2 and decoded flags for a page fault, uptime). The record
  (keys `crash_pending`, `crash_type`, `crash_eip`, `crash_err`, `crash_cr2`,
  `crash_ticks`) is acknowledged by "Reboot normally" and removed after the next
  complete normal boot, so entering and leaving Safe Mode never loses it. A crash
  that could not be saved (no disk yet, no config sector) halts with the screen
  readable, as before, instead of restarting. A second exception during the
  handling skips the dump and goes straight to the reset. New `kernel/crashdump.c/h`
  hold the record format and the save/load/clear logic.
- The save path depends on nothing that may be broken: polling-only ATA I/O
  (`ata_crash_read_sector`/`ata_crash_write_sector`, `block_*_polled()` in the HAL —
  no lock, no IRQ, no scheduler, bounded waits, soft reset of a channel left
  mid-command), a static buffer, no heap. New `bootcfg_buf_*` functions (the text
  store on an explicit buffer, hex numbers, `bootcfg_remove()`), `timer_poll_delay_ms()`
  (new `kernel/timer.c/h`), `power_reboot_request()` (split out of `power_reboot()`),
  `exception_name()`.
- A temporary serial-only trace of every step of the ATA `probe()`
  (`[ATADBG]`, marked `TEMP-DEBUG(ata-probe)` in `kernel/drivers/ata.c`) stays in
  the kernel to catch the rare intermittent "no disk" at boot (see `PROGRESS.md`);
  it writes to the serial port only.
- **`crash <de|pf|gpf>` shell command**, a debug tool that faults on purpose
  (#DE, a read of `0xDEADBEEF`, #GP) so the whole pipeline can be tested repeatably
  with `make run-reboot-test`. Documented in `docs/safemode.md`.
- `tools/boot_serial.log`: a hand-captured serial transcript of the `crash`
  command exercising all three fault types, added to the tree during this
  phase's testing and later found to have been committed by mistake (removed
  in 0.20.1).

### Changed

- **Roadmap renumbered:** the crash-handler phase took number 20, so every
  planned phase after it moved up by one (copy-on-write `fork()` is now 21,
  `unlink()` 22, memory release 23, `e1000` 24, AHCI 25, xHCI 26, framebuffer/GUI
  27, syscall deprecation 28, audit pass 2 29, polish 30, the DOOM port 31).
  References in `ROADMAP.md`, `PROGRESS.md`, the docs and code comments were
  updated; older CHANGELOG entries keep the numbers of their time.
- `power_reboot()` was split: `power_reboot_request()` only pulses the reset line.
- Documentation: `docs/safemode.md` (the crash handler, the record format, the
  flow, how to test), `docs/kernel.md`, `docs/hal.md` (the polled block I/O),
  `docs/shell.md` (`crash`), `docs/testing.md` (the manual crash test),
  `docs/setup.md` (`make run-reboot-test` for the crash test) and the README.

## [0.19.0] - 2026-09-20 - Phase 19: SDK / app-development experience

### Added

- **`exec()` runs programs from FAT16**, not only from the ramfs baked into the
  ISO. The program is found with `vfs_open()` — the lookup every file open
  uses: the ramfs first (so a disk file can never shadow a system program),
  then FAT16 resolved against the caller's cwd, so `run dir/prog.elf` works. A
  FAT16 program is read from disk whole by its directory-entry size (at most
  192 KB) into a temporary heap buffer, loaded and freed; the ramfs path stays
  zero-copy. No change to the on-disk format.
- **SDK for writing programs from outside the kernel tree:** `sdk/hello.c` (the
  template) and `sdk/Makefile`, which builds every `*.c` to `build/<name>.elf`
  reusing the system's own compiler flags, linker script (`user/link.ld`) and
  library sources, and `make inject PROG=<name>` to copy the result into
  `build/disk.img` without rebuilding the ISO. New guide `docs/sdk.md` for
  someone writing a program (rules, build, running it, the library, `printf`).
- **`printf` family in libnos** (`user/lib/nosstdio.c`, 253 new lines):
  `printf`, `vprintf`, `sprintf`, `snprintf`, `vsnprintf` with the standard libc
  names — `%d %i %u %x %X %c %s %p %%`, flags `- 0 + space`, width and
  precision (also `*`), `h`/`hh`/`l`. No floating point, no 64-bit, no `#`. A
  separate object linked only into the programs that use it.
- **`make test-elf`** (`tools/test_elf_load.c`, 151 new lines): a host-side test
  of the real `kernel/elf.c` on every built user program, plus truncation,
  header fuzzing and crafted hostile headers.
- selftest: three new tests (exec of a program that exists only on FAT16;
  malformed, truncated and missing programs rejected; the printf family),
  154 new lines in `user/selftest.c` — 21 tests total.
- `docs/quickstart.md` (124 new lines) and `docs/sdk.md` (103 new lines).

### Changed

- `elf_load()` (`kernel/elf.c`/`elf.h`) takes the file size and no longer trusts
  the image: the program header table and every segment's file data are
  checked against it, segments must lie in `[0x00800000, 0x02000000)`, and all
  checks use 64-bit arithmetic so a 32-bit field cannot wrap. All headers are
  validated before anything is mapped. This also closes the "`elf_load` never
  receives the file size / `page_end` overflow" item of the Phase 28 plan.
  `exec()`/`exec.h` thread the size through.
- The kernel heap is grown to 256 KB when it is initialized, and `heap_expand()`
  takes exactly the physical page at `heap_end` (`pmm_alloc_page_at()`, new in
  `kernel/memory/pmm.c/h`) instead of the lowest free one — the heap's virtual
  addresses are the identity-mapped physical ones (see Fixed). The heap can no
  longer grow once processes exist, a limit recorded in `PROGRESS.md` for
  Phase 22.
- `tools/Makefile`: the user ELFs have the `user` target as an order-only
  prerequisite, so any target that needs them builds `user/` first.
- `tools/prev/` holds the v0.18.0 build (the "previous release" GRUB entry of
  this version).
- Documentation brought up to date for this phase: `docs/testing.md` (the 21-test
  selftest and `make test-elf`), `docs/filesystem.md` (`exec()` as a `vfs_open()`
  consumer and the shared-buffer hazard), `docs/syscalls.md` (`SYS_EXEC` /
  `SYS_EXEC_PIPE` name resolution), `docs/security.md` (the ELF loader does not
  trust the file), `docs/shell.md` (`run` a FAT16 program), `docs/setup.md`
  (`make test-elf`, the order-only rule) and the README (file list, docs list,
  `make test-elf`).
- `CLAUDE.md`: a "Definition of Done" checklist (literal, not prose) at the top —
  what must be done in every subtask commit (a `docs/TODO.md` trace, a
  `[Unreleased]` CHANGELOG entry) and in the closing commit of a phase (the
  consolidated CHANGELOG entry as a blocking item, README, ROADMAP,
  `version.h`, TODO resolved into real docs, PROGRESS, syscall table, selftest),
  ending with "read this checklist item by item against the real state of the
  files"; plus the release conventions: every version merged into `main` gets an
  annotated `vX.Y.Z` tag, `make snapshot` is run on the tagged tree and
  `tools/prev/` committed back to `nightly`, and a GitHub Release with a
  ready-to-run zip (bootable ISO, a blank disk image, a README with the QEMU
  command) is published — a version is not released with only the tag.
- `ROADMAP.md`: a proposed phase "Crash handler leads into Safe Mode" is
  recorded (unnumbered, outside the priority order until it gets a place): a
  kernel crash saves its dump in the boot config sector, resets by itself and
  lands in Safe Mode with the reason and a "view last crash" item.
- Documentation split by audience: the new `docs/quickstart.md` covers only
  "download a release zip, install QEMU, run one command" (no toolchain, no
  Docker, no compiling), and `docs/setup.md` is now developer-only. `setup.md`
  was re-checked against `tools/Makefile` and the scripts: it now states that the
  Makefile runs `grub2-mkrescue` (the Fedora name) and that the Docker script
  installs neither `dosfstools` nor `python3` (both unverified), documents
  `make disk`, `make snapshot`, the exact `make run` flags (including `-display
  sdl`), the four-entry GRUB menu, that the `debug` boot argument is parsed but
  not acted on yet, and adds a "Branches and versions" section (`main` = last
  release with an annotated tag, `nightly` = daily work, the `-nightly` suffix,
  `tools/prev/`). `README.md` and `docs/kernel.md` now link the right document
  for each case.
  Follow-up: version numbers in the quickstart's explanatory text are now the
  placeholders `vX.Y.Z` (current) and `vA.B.C` (previous release) instead of
  hardcoded values; the QEMU installation section covers Linux, macOS (Homebrew,
  MacPorts) and Windows evenly; a new section explains running the ISO and disk
  image in other virtual machines (general requirements, plus step-by-step
  VirtualBox and VMware Workstation/Player, including the one-time raw-to-VDI/VMDK
  conversion — general guidance, not verified by the project); and `setup.md` now
  explains how to switch to the `nightly` branch to build the development
  version.

### Fixed

- A kernel page fault (`#PF` inside `vmm_get_user_phys_from_dir`) when the heap
  had to grow after a process existed. `heap_expand()` mapped `heap_end` — an
  address inside the identity-mapped 4–8 MB range — to the lowest free physical
  page, which repointed the kernel's view of the physical page at that address;
  if it held a process's page directory or page table, the kernel read another
  page's contents through it. Latent since the heap and processes shared that
  range; the first `kmalloc` large enough to grow the heap after boot (an
  `exec()` from FAT16) exposed it.
- `make run` (or any target that needs the user programs) right after `make
  clean` failed with "No rule to make target ../build/user/init.elf"; it now builds
  `user/` first.

## [0.18.0] - Phase 18: Safety/portability foundation (HAL, msg(ID), Safe Mode)

### Added
- **Hardware abstraction layer** (`kernel/hal.h`, `kernel/hal.c`,
  `docs/hal.md`): an arch-neutral interface over the existing drivers, as thin
  forwarding wrappers (the drivers were not rewritten).
  - Console: `console_putc`, `console_puts`, `console_put_hex`,
    `console_put_dec`, `console_set_color`, `console_clear`,
    `console_set_cursor`, `console_color_t` (`CONSOLE_*`).
  - Input: `input_poll_key`, `input_poll_raw`, `input_flush`.
  - Block device: `block_read_sector`, `block_write_sector`.
  - Power: `power_reboot`, `power_shutdown` (reachable through `hal.h`).
  - Boot info: `hal_boot_init`, `boot_get_memory_map`, `boot_get_module`,
    `boot_get_info_region`, `boot_get_cmdline`, `boot_has_flag`, backed by new
    Multiboot2 parsers (memory map, command line) in `kernel/multiboot2.h`.
    The kernel used to ignore the command line entirely (the `debug` word of the
    "serial debug mode" GRUB entry was never read).
- **`msg(ID)`**, a central table for all user-visible text (one English
  column; not a translation system): `kernel/messages.h/.c` (279/288 new
  lines) for the kernel (boot log, errors, dumps, exception names, `ps`
  states) and `user/lib/messages.h/.c` (85/98 new lines) for the shell,
  editor and `cat` (`umsg_id_t`, `UMSG_*`, linked only into those programs).
  `msg()` never returns NULL (`"(?)"` for a bad ID) and works from the
  exception handler. Output is unchanged. `selftest`/`forktest` and
  `init`/`spintest` are not migrated.
- **Safe Mode** (`docs/safemode.md`), a recovery environment inside the same
  kernel binary that runs in ring 0 before the PMM, VMM, heap, scheduler,
  `exec` and syscalls exist:
  - a boot configuration store in one raw sector (LBA 1, inside FAT16's
    reserved region, read and written only through the HAL block I/O, magic
    line `# nullos-config v1`, empty defaults when the sector is invalid,
    guarded by the boot sector's `reserved_sectors`) — `kernel/bootcfg.h/.c`
    (64/175 new lines);
  - a boot failure counter (`boot_fail_count`): incremented right after the
    disk is up, reset on the first keyboard read; at
    `BOOTCFG_FAIL_THRESHOLD` (3) failed boots in a row, or with `safemode` on
    the boot command line, the kernel enters Safe Mode instead of booting;
  - a text UI (`kernel/safemode.c`, 392 new lines, static buffers, no heap):
    reboot normally (resets the counter), a reboot submenu, disk info from the
    raw boot sector, and a sector hexdump; Safe Mode is left only by rebooting;
  - a restricted read-only shell (menu item 5, `kernel/safeshell.c`, 180 new
    lines) that initializes the PMM, VMM, heap and FAT16 on demand, once per
    session, and offers `help`, `ls`, `cat`, `pwd`, `cd`, `back` calling FAT16
    directly — no processes, no `exec`;
  - GRUB entries "NullOS (Safe Mode)" (`safemode` flag) and "NullOS
    v<version> (previous release)", which boots the last release's kernel and
    ramfs kept together in the tracked `tools/prev/`; `make snapshot` records
    the current build there (run by hand after tagging a release, never
    automatically). `tools/prev/` holds the v0.17.1 build.

### Changed
- Everything outside the drivers goes through the HAL: `kmain`, `syscall.c`,
  `process.c`, `scheduler.c`, `exec.c`, `power.c`, `memory/{pmm,vmm,heap}.c`,
  `drivers/pci.c`, all disk access in `fs/fat16.c`, and `idt.c`'s exception
  handler and progress lines (the HAL console holds no state of its own, so
  this adds no risk there). Driver bring-up calls stay direct. `kmain`'s
  Multiboot magic check goes through `hal_boot_init()`.
- `ata_init()` runs right after interrupts are enabled, before the PMM (it is
  still called once), so the boot log shows `[ATA]` before `[PMM]`.
- `pmm_init()` consumes the bootloader's real memory map instead of one fixed
  contiguous block: only usable regions are freed (rounded inward to pages,
  fragmented maps supported), the first 1 MB and 1–4 MB stay reserved, and
  `kmain` marks the ramfs module and the Multiboot2 info block used by their
  real addresses. The allocation ceiling is an explicit 8 MB (`PMM_LIMIT_ADDR`,
  2048 pages): the kernel touches physical pages through its 0–8 MB identity
  map, so nothing above it is handed out. This is a mitigation of a
  pre-existing bug recorded in `PROGRESS.md` (fix: Phase 22); `[PMM] Total`
  in the boot log now shows the allocatable 8192 KB (it used to show the old
  compile-time 32768 KB cap).
- `tools/make_disk.sh` passes `-R 8` to `mkfs.vfat` so sector 1 is explicitly
  outside FAT16 (existing disks already have it: 4 reserved sectors).
- `PROGRESS.md` records two pre-existing problems found during this phase:
  the kernel writes to physical pages through the identity map without
  checking (`elf.c`, `process.c`; Phase 22), and `edit` with no file name
  cannot save (Ctrl+S reports the misleading "saved (no disk)").
- `kernel/version.h`: `0.18.0`, phase `18`, "Safety/portability foundation".

### Fixed
- `pmm_free_pages()` over-reported by the total page count since Phase 2:
  `pmm_used` started at 0 while the bitmap started all-used, so releasing a
  region drove it negative (the old boot log showed `Free: 61440KB` for
  `Total: 32768KB`). It now starts at the total; boot free is 1024 pages
  (4096 KB), the real figure.

## [0.17.1] - Documentation patch: v0.17.0 closing gaps + ROADMAP restructuring

### Fixed
- README.md/PROGRESS.md: "For planned Phases 17–31" corrected to "17–30" (ROADMAP was restructured to end at Phase 30, the DOOM port, with v1.0.0 closing right after it).
- README.md: `make run` documented as keeping `-no-reboot`; the new `make run-reboot-test`/`make inject` targets from `[0.17.0]` documented in the "Build and run" section.
- docs/testing.md: expected selftest output block updated to the real 18/18-test output introduced in `[0.17.0]` (it still showed the old 13/13 block).

### Changed
- PROGRESS.md: noted the permanent "NullOS vX.Y.Z (anterior)" GRUB fallback entry CLAUDE.md requires at every merge into `main` was never actually implemented for the `v0.16.0`/`v0.17.0` merges, and is owed to ROADMAP's Phase 18-B.

## [0.17.0] - Phase 17: Cleanup A (audit fixes, libnos/shell tools, test/build infrastructure)

### Added
- **Power management** (`kernel/power.c/h`): `power_reboot()` pulses the 8042 controller (`0xFE` → port `0x64`) after draining its input buffer, printing a failure message if the machine is still running afterward; `power_shutdown()` finds the PIIX4 power-management function (8086:7113) via `pci_find_device()` and writes SLP_EN/SLP_TYP=0 to its `PM1a_CNT` I/O register (ACPI S5, works under QEMU). `SYS_REBOOT (31)`/`SYS_SHUTDOWN (32)` and shell `reboot`/`shutdown` commands.
- `pci_find_device(vendor, device, &bus, &dev, &fn)` and `SYS_PCI_FIND (33)` / `nos_pci_find()`, so `selftest` can check for a specific device (Intel 440FX, 8086:1237) instead of only "found ≥ 1"; noted as expected to break once Phase 24 moves QEMU to `-machine q35`. PCI BAR reads are now per header type (type 0: 6 BARs, type 1 bridge: 2, type 2 CardBus: 1).
- `fat16_get_path(cluster, out, size)` / `SYS_GETCWD (30)` / `nos_getcwd()` / shell `pwd`: rebuilds a directory's absolute path by walking `..` entries and looking up each child's name in its parent, capped at `FAT16_PATH_MAX_DEPTH` (16) against a corrupted chain.
- `vfs_write_all()` (whole-file replace, backs `SYS_WRITE_FILE`) is now distinct from `vfs_write()` (stream write at `fd->pos`, backs `SYS_WRITE`); `fat16_write_at(parent_cluster, name, pos, ...)` does the positional write, growing the cluster chain as needed, re-looking-up the dirent fresh every call, writing data → FAT → dirent in that order so an I/O failure can't leave a dirent claiming more than was written.
- Shell: `cat [file]` (`user/cat.c` extended to print a named file, or copy stdin when given none), `cmd < file` / `cmd > file` (`run_redirected()`) — the file is opened by the shell and passed as an fd through the same `SYS_EXEC_PIPE` the pipe operator uses (external programs only, not combinable with `|`, builtins can't be redirected).
- `user/lib/nullos.c/h` gains standard-named string/memory helpers (`memcpy`/`memset`/`memmove`/`memcmp`/`strlen`/`strcmp`/`strncmp`, plus `nos_uitoa`) — needed because GCC itself can emit calls to `memcpy`/`memset`/`memmove` (struct copies, loop-idiom recognition); the `mem*` ones use `rep movsb`/`rep stosb` so GCC can't turn the implementation into a call to itself. Per-program copies of these helpers were removed.
- `tools/Makefile`: `make run-reboot-test` (same as `make run` but without `-no-reboot`, so `reboot` actually restarts the guest instead of looking like a shutdown); `make inject FILE=... [NAME=...]` copies a file onto `build/disk.img` via `mcopy` without rebuilding the ISO (host-side only — `exec()` still can't load from FAT16, that's Phase 19).
- `docs/TODO.md`: a running stub file for documentation owed but not yet written, to be emptied at each version's polish (per the new CLAUDE.md "Definition of Done" convention).
- `user/selftest.c`: 6 more tests (18 total) — `SYS_WRITE` accumulating past 128 bytes across a cluster boundary, the 440FX PCI check, a real two-process pipeline (`fork()` + `SYS_EXEC_PIPE` cat), `waitpid` correctness across 3 concurrently-exiting children, and 3-level-deep `mkdir`/`cd`/`pwd`.

### Fixed
- **`vmm_map_page()`/`vmm_map_user_page()` used to return `void`, silently swallowing an out-of-range address or an exhausted page-table pool.** They now return `int` (0 success, `VMM_ERR_RANGE`/`VMM_ERR_NOMEM`); every caller (`heap_expand()`, `exec()`'s user-stack loop, `elf_load()`, `process_fork()`) checks the result, and the three `vmm_map_user_page` call sites now free the physical page they'd already allocated instead of leaking it on failure.
- `vmm_map_user_page()` now rejects `virt < 0x800000`: the first 8 MB is the kernel identity map shared by every process's page directory, so a user mapping there would have altered it for every process.
- **`pmm_init(mem_upper)`'s page-count formula, `(1024 + mem_upper) * 1024 / PAGE_SIZE`, overflowed `uint32_t` for a large `mem_upper` and wrapped to a tiny page count.** Replaced with `256 + mem_upper / 4`; freeing memory above 1 MB is now skipped with a warning if `total_pages <= 256`.
- `alloc_pid()` used a bare `cli`/`sti`, which would re-enable interrupts too early when called from inside `process_fork()`'s own `cli` section; switched to `irq_save()`/`irq_restore()` (saves/restores EFLAGS).
- `process_spawn_user()` now reserves its process-table slot atomically (`cli`/EFLAGS-save, pick slot, mark `PROCESS_BLOCKED`, assign pid) the same way `process_fork()` already did, closing the previously-documented race between two concurrent spawns and the scheduler running a slot whose `esp`/`cr3` weren't built yet.
- `fat16_init()` now rejects a BPB with `sectors_per_cluster == 0` before using it as a divisor.
- `fat16_write_file()` refuses a directory entry and no longer re-reads the dirent sector `dir_lookup()` just left in `dir_buf`.
- `sys_read()` no longer echoes a backspace on an empty line, which used to blank the shell's own `> ` prompt.
- `SYS_READ_RAW` now packs a Shift bit (bit 9) alongside Ctrl's (bit 8), since the kernel consumes the Shift make/break scancodes itself before `user/edit.c` ever sees them; `edit.c` gains its own `sc_map_shift[]` table.
- `sys_exec_pipe()` clears the global `exec_arg`, since it carries no argument of its own — without this, a leftover `arg` from an earlier plain `exec()` could reach the new process's `SYS_GETARG` (e.g. a piped `cat` seeing a stale filename instead of just reading its redirected stdin).

### Removed
- The dead kernel-task spawn path, `process_spawn()`/`scheduler_spawn()` and `scheduler_task_bootstrap()` (unused since real user processes replaced it), was removed.
- `tools/run_qemu.sh`, the older standalone script that booted the ISO without attaching the disk, was removed in favor of `cd tools && make run`; `tools/setup_env.sh`'s printed next-steps updated to match.
- `-no-reboot` was removed from the base `QEMU_FLAGS` (kept only in the new `QEMU_FLAGS_RUN` used by `run`/`debug`) so `run-reboot-test` can omit it.

### Changed
- `docs/setup.md`/`docs/kernel.md`/`docs/pipes.md`/`docs/filesystem.md`/`docs/scheduler.md`/`docs/syscalls.md`/`docs/shell.md`/`docs/testing.md`/`docs/pci.md`/`docs/memory.md` all updated for the above; `PROGRESS.md` reorganized/condensed per its own >200-300-line maintenance rule (closed-phase detail moved out into one line each, referring to CHANGELOG.md/README.md).

## [0.16.0] - Phase 16: pipes and real waitpid

### Added
- **Inter-process pipes** (`kernel/pipe.c/h`): a fixed static pool, `pipe_table[PIPE_MAX]` (`PIPE_MAX=8`, `PIPE_BUF_SIZE=512` bytes each), never `kmalloc()`'d — following the same fixed-array style as `process_table`/`g_gate_waiters`, and deliberately avoiding a second unreclaimed heap allocation on top of the known `process_exit()` leak. Single reader/single writer per pipe, mirroring `ata.c`'s `g_irq_waiter` precedent.
- `vfs_fd_t` gains two backend tags, `VFS_PIPE_READ`/`VFS_PIPE_WRITE`, and a new `vfs_dup()` that bumps a pipe's refcount on duplication (`fork()`, `SYS_EXEC_PIPE`) — needed because a raw struct copy without it would let one holder's `close()` drop the pipe's refcount below the number of copies still genuinely open.
- Blocking read/write on pipes, reusing `PROCESS_BLOCKED`/`scheduler_block_current()`: a full-buffer write blocks on `pipe->write_waiter`, an empty-buffer read blocks on `pipe->read_waiter` (unless `write_refs == 0`, in which case it returns EOF immediately); each side wakes the other under `cli`/`sti` when it frees space/produces data. Writer exit propagates EOF to a blocked reader; reader exit propagates a broken-pipe error (-1) to a blocked writer.
- `SYS_PIPE (28)` / `nos_pipe(fds)`: creates a pipe, returns a read fd and a write fd usable with `SYS_READ`/`SYS_WRITE` like any other fd.
- `SYS_EXEC_PIPE (29)` / `nos_exec_pipe(name, stdin_fd, stdout_fd)`: launches a pipeline stage without `fork()`+`dup2()`+`exec()` (which doesn't apply here — NullOS's `exec()` spawns a brand-new process rather than replacing the caller's image, the same reason the Phase 15 `cwd_cluster` bug existed). `process_spawn_user()` gains a `start_blocked` parameter, threaded through `scheduler_spawn_user()`/`exec()` the same way `cwd_cluster` was in Phase 15: the new process is left `PROCESS_BLOCKED` until `sys_exec_pipe()` seeds its `fd_table` with the redirected end(s) and sets `stdin_redirect`/`stdout_redirect` (new `process_t` fields, default `-1`), then calls the new `process_make_ready()` to flip it to `PROCESS_READY`.
- `sys_read()`/`sys_write()` transparently resolve fd 0/1/2 through `stdin_redirect`/`stdout_redirect` when set, so a program (e.g. `user/cat.c`, a minimal pipe sink reading stdin and writing stdout) needs zero pipe-awareness.
- Shell: `cmd1 | cmd2` (`run_pipeline()` in `user/shell.c`) — both sides must be real ramfs programs, not builtins (builtins write straight to VGA, never through fd 1). The shell closes its own copies of the pipe's read/write fds after launching both stages (skipping this would leave the write end's refcount above 0 even after the real writer exits, hanging the reader forever) and calls `nos_wait()` on both pids.
- Real blocking `waitpid`: `process_t.waiting_for_pid` set right before blocking and cleared right after waking (inside one `cli`/`sti` section, same discipline as `ata_wait_irq()`); `process_exit()` scans for any `PROCESS_BLOCKED` process whose `waiting_for_pid` matches and wakes only those. `SYS_WAIT`'s interface (already a specific pid, not "any child") is unchanged — only the previous 100ms-polling implementation (`scheduler_sleep_current(10)`) is replaced.
- `docs/pipes.md`: new file with the full pipe design (storage, blocking protocol, refcounting/EOF, `SYS_EXEC_PIPE`, manual test).
- `user/cat.c`: minimal pipe sink, added specifically to have a real second endpoint to test `forktest | cat` against (existing builtins like `ps`/`echo` bypass fd 1 entirely).

### Fixed
- **`kernel/keyboard.c` had no Shift handling at all** — found because it blocked typing `cmd1 | cmd2` in the shell (`Shift+\` never produced `|`, `Shift+5` never produced `%`). There was no shifted scancode table and no Shift press/release tracking (only `ctrl_pressed` existed); every character came from the single unshifted `scancode_map`. Fixed by tracking Shift (`0x2A`/`0x36` press, `0xAA`/`0xB6` release) and adding a second, index-matched `scancode_map_shift` table. The raw-scancode path used by `user/edit.c`'s own `sc_map` table has the identical gap and was deliberately left unfixed (out of scope — see below).
- `sys_exit()`'s fd cleanup used to zero `fd_table[slot][j].used` directly, bypassing `vfs_close()` — harmless for ramfs/FAT16 (no-op beyond that flag) but for pipes this was the only place a process's pipe-end references were ever released on exit. `sys_exit()` now calls `vfs_close()` per used fd.

### Changed
- `SYS_FORK`'s existing raw `fd_table` copy is now followed by `vfs_dup()` on every duplicated entry, so a forked child's pipe-end reference is properly counted (no-op for ramfs/FAT16 entries).
- `process_fork()` also copies the new `stdin_redirect`/`stdout_redirect` fields parent→child.

### Removed / known limitations
- `user/edit.c`'s raw-scancode input still has no Shift support (typing an uppercase letter or a shifted symbol inside the editor is unaffected by this phase's keyboard fix) — tracked as known technical debt, needs its own fix in both `keyboard.c`'s raw path and `edit.c`'s `sc_map` table.
- `SYS_EXEC_PIPE` has no `arg` parameter — all 3 syscall registers are spent on `name`+`stdin_fd`+`stdout_fd`, so a piped command can't take a `SYS_EXEC`-style filename argument in this first cut.

## [0.15.1] - libnos: shared user-space syscall wrapper library

### Added
- `user/lib/nullos.c/h` ("libnos"): one thin `nos_*` wrapper per syscall (`nos_write`, `nos_open`, `nos_fork`, `nos_mkdir`, etc.), doing `int $0x80` with the matching `SYS_*` number included straight from `kernel/syscall.h` and returning whatever the kernel put in `eax` — no added logic, no retries. Replaces six independent, hand-written copies of the same wrappers previously duplicated across `shell.c`, `edit.c`, `forktest.c`, `selftest.c`, `init.c`, `spintest.c`.
- `user/Makefile`: `lib/nullos.c` compiles once to `$(BUILD)/lib/nullos.o`, which every program's link line now includes alongside its own `.c` file.
- `docs/kernel.md`: new "User-space syscall library (libnos)" section documenting the design and the steps to add a syscall wrapper for a new syscall (one function in `nullos.c`/`nullos.h`, no changes to programs that don't need it).

### Changed
- `nos_write`/`nos_read` take an explicit `fd` argument. The wrappers they replaced had `fd` hardcoded inline (`1` for write, `0` for read) in some programs even though the real `SYS_WRITE`/`SYS_READ` syscalls always took `(fd, buf, len)`; `edit.c` and `selftest.c` had already independently converged on the explicit form, so this standardizes on that.
- `nos_exec(name, arg)` replaces `shell.c`'s old `sys_exec(name)` / `sys_exec_arg(name, arg)` split with the syscall's real 2-argument signature (`arg` may be `NULL`).

### Fixed
- The old single-argument `sys_exec(name)` inline asm never constrained `ecx`, so the kernel's `sys_exec` read whatever garbage was in `ecx` as the argument pointer. Harmless in practice (an invalid address just made `copy_user_str` fail silently), but fixed by `nos_exec`'s unified 2-argument form rather than preserved.

## [0.15.0] - Phase 15: FAT16 subdirectories

### Added
- **FAT16 subdirectories**: `mkdir`/`cd`, and path-aware `touch`/`edit`/`ls` (e.g. `edit docs/notes.txt`). A subdirectory is an ordinary dirent with `ATTR_DIRECTORY` whose `first_cluster` starts a regular FAT chain (grows like file data); its first sector holds `.`/`..` entries. The root stays the old fixed-size region with no chain and no `.`/`..`.
- Shared lookup/insert/path-walk core in `kernel/fs/fat16.c`, replacing the old root-only scan, so every FAT16 code path goes through the same logic instead of duplicating it: `dir_iter_t`/`dir_iter_next_sector()` (steps through a directory's sectors, root or chain), `dir_lookup()` (the one place that builds the 11-byte name and compares it), `dir_insert()` (the one place that finds a free/deleted slot and writes a dirent, extending a subdirectory's chain via `fat16_alloc_cluster()` when full), `resolve_path()` (walks a `"/"`-separated path via `dir_lookup()`, stopping right before the final component), `fat16_flush_fat()`, `fat16_free_chain()`. `fat16_find`, `fat16_create`, `fat16_mkdir`, `fat16_readdir`, `fat16_resolve_dir` are now thin wrappers over this core.
- `process_t.cwd_cluster` (`kernel/process.h`): the process's current directory (0 = root). Copied parent→child in `process_fork()`. `exec()` gained an explicit `cwd_cluster` parameter (`kernel/exec.c/.h`), threaded through `scheduler_spawn_user()`/`process_spawn_user()`, so `run`/`edit` (which spawn a brand-new process, not a fork of the caller) also inherit the launching process's cwd instead of always starting at the root.
- `SYS_CHDIR (26)` / `chdir(path)`: changes the caller's `cwd_cluster`, only on confirmed success (`fat16_resolve_dir()` returning 1) — every failure path leaves it untouched.
- `SYS_MKDIR (27)` / `mkdir(path)`: creates a directory; idempotent if a directory of that name exists, fails if a file does.
- `SYS_READDIR`'s signature changed to take an optional path argument (NULL/empty = caller's cwd); a given path is resolved via `fat16_resolve_dir()` before anything is printed, and an unresolvable path is reported without falling back to the cwd. `ls` output now marks directories with `<DIR>` instead of a byte size.
- `user/selftest.c`: four new tests (`mkdir`, file write/read roundtrip inside a subdirectory, `fork()` inheriting `cwd_cluster`, subdirectory files not leaking into the root), bringing the suite to 11/11. Test filenames were deliberately renamed to have distinct FAT 8.3 encodings (`st_root.txt`/`st_sub.txt`/`st_mark.txt`) after an earlier revision using `selftest_*.txt` names collided (see Fixed).
- `docs/setup.md`: Arch Linux manual package list, and a Windows/macOS section documenting the `tools/docker_build.sh` path (untested on either platform, flagged as such).

### Fixed
- **`to_8_3()` dropped the extension of any base name longer than 8 characters** (e.g. `"selftest_tmp.txt"` → `"SELFTEST"` instead of `"SELFTEST.TXT"`): the base-name loop stopped scanning at the 8-char cap without checking further ahead for a real `.`. It now keeps scanning (without writing) past the cap until it finds the `.` or the end of the string. This had already produced a real collision: `selftest_tmp.txt`/`selftest_sub.txt`/`selftest_fork_marker.txt` all packed to the identical on-disk name `SELFTESTTXT`, causing a false test failure in `user/selftest.c`'s subdirectory-isolation check (fixed by renaming the test files, not by changing the truncation rule further — an inherent 8.3 limitation).
- `to_8_3(".")`/`to_8_3("..")` now special-cased up front instead of going through the normal name/extension split, which treated the leading `.` as the extension separator and produced the wrong bytes for both — without this, `resolve_path()` could never match the `.`/`..` entries `fat16_mkdir` writes, breaking `cd .`/`cd ..` in every subdirectory.
- **`g_irq_fired` (`kernel/drivers/ata.c`) is now reset the moment a new ATA command is issued** (`ata_read_sector`/`ata_write_sector`, for `CMD_READ`/`CMD_WRITE`/`CMD_FLUSH`), not only when a wait for one finishes. Found via an intermittent bug during this phase's testing: `fat16_init()`'s ~65 boot-time reads go through the polling fallback (no current process yet) and never consume `g_irq_fired`, so a real completion IRQ from one of them could sit stale until a later, genuinely IRQ-driven wait mistook it for its own command's completion and returned without actually waiting.
- `run`/`edit` (`exec()`/`SYS_EXEC`) previously always started the new process at the root regardless of the caller's cwd, unlike `fork()`, which already inherited it — found during this phase's own manual testing.
- A freshly allocated directory cluster is now explicitly zeroed sector-by-sector before `.`/`..` are written into it, so leftover data from a reused cluster can't be misread as real dirents on the first scan.

### Changed
- `fat16_find`/`fat16_create`/`fat16_mkdir`/`fat16_resolve_dir` all now take an explicit directory cluster (cwd) parameter and resolve relative paths against it; `vfs_open`/`vfs_create` (`kernel/fs/vfs.c`) pass the caller's `cwd_cluster` through. `vfs_fd_t` caches `parent_cluster` + the final path component at open/create time rather than the full path, so a later `vfs_write()` doesn't depend on the process's cwd at write time (which could have changed via `cd` since the file was opened).
- `fat16_write_file(parent_cluster, name, buf, len)` now takes an already-resolved parent cluster and single final path component instead of a full path.
- Name-collision policy: `fat16_create` fails if a directory already exists under that name; `fat16_mkdir` fails if a file already exists under that name (both remain idempotent for a matching-type existing entry).
- ROADMAP.md phase numbers 15+ shifted by one: FAT16 subdirectories was originally planned as "Phase 17" but landed before the two process-related phases (pipes, copy-on-write fork) that preceded it in that list, taking the next available completed-phase slot (15); those two are renumbered 16/17.

## [0.14.2] - Docs audit fixes, LICENSE, push-rule convention, `make debug`

### Added
- `LICENSE`: MIT license file (previously the README just said "MIT" with no actual license file in the repo).
- `tools/Makefile`: new `make debug` target using `qemu-system-i386` (not `qemu-system-x86_64`) with `-s -S` for GDB — the x86_64 QEMU binary's gdbstub always reports the 64-bit register set over the wire regardless of `-cpu`, which GDB rejects with "g packet reply is too long"; the i386 binary reports plain i386 as expected. `make run` is unaffected and keeps using `qemu-system-x86_64`.
- `.gitignore`: editor/IDE artifacts (`.vscode/`, `.idea/`, `*.swp`/`*.swo`, `*~`, `.DS_Store`, `Thumbs.db`).
- `CLAUDE.md`: new "Regra de push" section (push to the working branch requires at least one `.c`/`.h`/`.asm` file changed in the task; documentation-only changes don't trigger a push unless they retroactively correct an already-pushed version) and a refined "`[Unreleased]`" CHANGELOG flow — intermediate work accumulates under `[Unreleased]` and `kernel/version.h` is only bumped when the user explicitly asks to close a version, replacing the previous rule of bumping PATCH immediately on every small task.

### Fixed
- `docs/setup.md`: corrected several stale/inaccurate claims found by auditing against the actual scripts — the cross-compiler must be `i686-elf-gcc` (32-bit), not `x86_64-elf-gcc` as the old text suggested; the Docker section now describes the project's actual `tools/docker_build.sh` instead of a generic `ghcr.io/osdev/osdev-env` image; the crosstool-ng instructions target `i686-unknown-elf` instead of `x86_64-unknown-elf`.
- `docs/kernel.md`: the "Using the ramfs" section previously described `tools/mkramfs` as "to be implemented" and gave manual build steps; corrected to reflect that `tools/make_ramfs.py` is fully implemented and already wired into `make`/`make all`, and replaced with the real steps for adding a new user program to the ramfs.
- `README.md`: license line now links to the new `LICENSE` file instead of just naming "MIT".

## [0.14.1] - Documentation reorganization + selftest tool

### Added
- `user/selftest.c`: an automated regression test suite (`run selftest` from the shell) covering file create/write/read via `SYS_CREATE`/`SYS_WRITE_FILE`/`SYS_READ`, `fork()`+`SYS_WAIT`, and `SYS_PCI_LIST`'s device count — a PASS/FAIL readout instead of manually exercising `touch`/`edit`/`ls`/`fork` by hand after every kernel change.
- `docs/kernel.md`, `docs/memory.md`, `docs/scheduler.md`, `docs/syscalls.md`, `docs/filesystem.md`, `docs/security.md`, `docs/pci.md`, `docs/shell.md`, `docs/testing.md`: per-system technical documentation split out of `README.md`, one file per subsystem.
- `kernel/drivers/pci.c`/`pci.h`: `pci_device_count()` — returns the count from the last `pci_scan_bus()` without rescanning, so a caller can check "found anything?" without parsing VGA text output.

### Changed
- `README.md` restructured into a lean index: short overview, version banner, a table of only *completed* phases, links to `ROADMAP.md` (new — future-phase planning moved there) and to each `docs/<subject>.md`, build instructions, license. The detailed Phase 15-21 planning section previously inline in the README moved to `ROADMAP.md` unchanged in content.
- `kernel/syscall.c`: `SYS_PCI_LIST` now returns `pci_device_count()` instead of always `0`.
- `CLAUDE.md`: documents the new README/ROADMAP/docs split and the `MAJOR.MINOR.PATCH` versioning scheme (MINOR reserved exclusively for a completed phase number; PATCH for intermediate work — doc reorganization, test tooling, small additive functions — that doesn't touch MINOR/`NULLOS_PHASE`).
- This release is itself a PATCH under that new scheme (`0.14.0` → `0.14.1`): no new phase, just the documentation split and `selftest.c`/`pci_device_count()`.

## [0.14.0] - Phase 14: kernel memory-safety hardening

### Added
- `PROGRESS.md`: new working-memory file for future sessions — current phase status, non-obvious architecture decisions, and known technical debt, explicitly not duplicating README content.
- `kernel/version.h`: single source of truth for the version string (`NULLOS_VERSION`/`NULLOS_PHASE`/`NULLOS_PHASE_DESC`, composed `NULLOS_BANNER`/`NULLOS_SHORT_BANNER`); `kernel/main.c`'s boot banner, `user/shell.c`'s `fetch`/`uname` (included directly since it's plain-text macros with no kernel types), and `tools/grub.cfg` (generated at build time from a new `tools/grub.cfg.in`) all read from it instead of each hardcoding the version string.
- `kernel/syscall.c`: `user_ptr_valid()`/`copy_from_user()`/`copy_to_user()` — confirm the whole `[addr, addr+len)` range is mapped **and** carries `VMM_USER` (via the new, stricter `vmm_get_user_phys_from_dir()`) before touching a single byte. `sys_write`, `sys_read`, `sys_write_file` and `sys_meminfo` are rewired to go through these, closing 4 confirmed ring 3 → ring 0 arbitrary memory read/write bugs where a process could point a syscall at the kernel's own identity-mapped memory (heap, page tables) to read or corrupt it.
- `kernel/memory/vmm.c`/`vmm.h`: `vmm_get_user_phys_from_dir()` — like the existing `vmm_get_phys_from_dir()` but also requires `VMM_USER` on both the PDE and PTE, not just "present" (every process's page directory clones the kernel's PDE0/PDE1, so that region is always "present" everywhere but never `VMM_USER`).
- `kernel/memory/heap.c`: `kmalloc()` now rejects any `size > HEAP_MAX - HEAP_START` up front, before the "align to 4 bytes" arithmetic (`size + 3`) that could otherwise silently overflow for a size close to `UINT32_MAX` and hand back a much smaller block than requested.

### Fixed
- `kernel/syscall.c`: `user_kptr()` (the byte-resolution helper behind `sys_open`/`sys_create`/`sys_exec`/`sys_getarg`'s filename/argument copying) now resolves through `vmm_get_user_phys_from_dir()` instead of the looser `vmm_get_phys_from_dir()`, closing the same kernel-memory-disclosure gap in those four syscalls with no change needed at any of their call sites.
- `sys_open`: removed leftover debug output.

## [0.13.0] - Phase 13: fork()

### Added
- `process_fork()` (`kernel/process.c`): full (not copy-on-write) address-space duplication — a fresh page directory, a fresh physical page for every page actually mapped in the parent (code/data/stack), and a duplicated fd table entry for every open file. Atomically claims a free process-table slot under `cli`/`sti` (pid assigned and state set to `PROCESS_BLOCKED` in one uninterruptible step) so two concurrent `fork()`s can't collide on the same slot.
- Child resumption via a fabricated kernel stack: the 13-word frame captured from the parent's syscall entry (8 `pusha` registers + the CPU's ring3→ring0 trap frame) is copied onto the child's stack with `eax` forced to 0, with the return address pointed at a new `isr128_resume` label in `isr.asm` (right before the existing `popa`/`iret`) instead of the normal bootstrap function. The first scheduler switch into the child lands on `isr128_resume`, resuming in ring 3 at the instruction after the parent's `fork()` call with `eax=0`.
- `g_syscall_frame` (`kernel/syscall.c`): set by `isr128` right after `pusha`; `sys_fork()` copies it into a local buffer as its very first action (before anything preemptible) so a different process's syscall entry can't overwrite it mid-copy.
- `SYS_FORK` (25): `fork() → child pid (parent) / 0 (child) / -1`. After `process_fork()` succeeds, duplicates `fd_table[parent_slot]` into `fd_table[child_slot]` (a shallow copy — each fd then tracks its own read/write position independently, not POSIX's shared-offset semantics).
- `user/forktest.c`: calls `fork()` and prints whether it's the parent or the child.
- `CLAUDE.md`: new "Documentação" section requiring the README to be updated as part of the same task whenever a phase/feature completes and testing is confirmed.

Known, explicitly out-of-scope limitations documented in code comments: `process_spawn()`/`process_spawn_user()` still claim a free slot without `cli`/`sti` protection; `process_exit()` never frees a process's `cr3` or its mapped pages (forked children included); the page-copy assumes physical pages fall in the identity-mapped first 8MB, the same assumption `elf_load()` already makes.

## [0.12.0] - Phase 12: IRQ-driven ATA

### Changed
- `kernel/drivers/ata.c`: `ata_read_sector`/`ata_write_sector` now wait for command completion via IRQ14/15 instead of busy-wait polling, whenever called from a scheduled process; the original polling path is kept as a fallback when there's no current process (early boot, e.g. `fat16_init()` reading the BPB before the scheduler runs anything). `probe()` and the reset/detect path are unchanged — they only ever run once at boot.
- `kernel/isr.asm`/`idt.c`: new `irq14`/`irq15` stubs (vectors 46/47) following the existing IRQ0/IRQ1 pattern; `ata_init()` registers the handler and unmasks the detected channel's line, plus the master PIC's IRQ2 cascade line (required for any slave-PIC IRQ to reach the CPU).
- `ata_irq_handler()`: intentionally minimal — acknowledges the drive's IRQ (reading Status clears the line) and flips a waiting process back to `PROCESS_READY`; never touches the scheduler or performs a context switch itself.
- `ata_wait_irq()`: checks an "IRQ already fired?" flag and, if not set, marks the process `PROCESS_BLOCKED` and calls the new `scheduler_block_current()` — both the check and the state transition happen inside the same `cli`/`sti` section so an IRQ firing before the block completes is never lost.
- New exclusion gate (`ata_gate_acquire`/`ata_gate_release`) serializing ATA controller access across processes, since a process no longer holds the CPU for a whole disk operation; a second process waiting on the gate also blocks for real (no busy-wait) and rechecks the gate state after being woken.

### Added
- `PROCESS_BLOCKED` (`kernel/process.h`): a new process state distinct from `PROCESS_SLEEPING`, so the timer's tick-based wake-up (`process_wake_sleepers`) never touches a process waiting on an external event like a disk IRQ.
- `scheduler_block_current()` (`kernel/scheduler.c`): a sibling of `scheduler_yield()` that switches away from the CPU without forcing the process's state back to `READY` — the caller (or whoever owns the wait) is responsible for that transition. Both the IRQ handler and the gate re-check that a waiter is still `PROCESS_BLOCKED` before waking it, so a process killed while waiting can't resurrect a possibly-reused process-table slot.

## [0.11.0] - Phase 11: PCI bus enumeration

### Added
- `kernel/drivers/pci.c`/`pci.h`: PCI configuration space access via the legacy Configuration Mechanism #1 (32-bit `outl`/`inl` on `CONFIG_ADDRESS`/`0xCF8` and `CONFIG_DATA`/`0xCFC`); `pci_config_read32/16/8` always read the containing dword and shift/mask for the narrower widths.
- `pci_scan_bus()`: iterates bus 0-255 × device 0-31 × function 0-7 (vendor ID `0xFFFF` = empty slot; only probes functions 1-7 when the function-0 header type declares itself multi-function via bit `0x80`), storing vendor/device ID, class/subclass/prog IF, header type and all 6 raw BARs for up to 64 devices in a static table.
- `pci_print_list()`: dumps that table to VGA as `bus:device.function  vendor=XXXX device=XXXX class=XX/XX progif=XX htype=XX`, plus a `bars:` line for devices with at least one non-zero BAR.
- `SYS_PCI_LIST` (24): reprints the table captured at boot without rescanning; `user/shell.c` gains the `lspci` command.
- `kmain` calls `pci_scan_bus()` + `pci_print_list()` right after FAT16 init (`[PCI]` in the boot log) — independent hardware discovery, not on the disk-mount critical path.

## [0.10.1] - Phase 10: English translation

Pure text/comment translation pass — no functional change. Every kernel, userland and tool source file with Portuguese comments, boot/error/help strings, and identifiers had them translated to English (`boot/boot.asm`, `docs/setup.md`, all of `kernel/drivers/`, `kernel/fs/`, `kernel/memory/`, `kernel/{gdt,idt,isr,keyboard,main,pic,process,ramfs,scheduler,syscall,timer,usermode}.*`, `tools/{Makefile,grub.cfg,make_disk.sh,make_ramfs.py,setup_env.sh}`, `user/{edit,init,shell,spintest}.c`), touching 46 files. `README.md` was rewritten fully in English (previously mixed Portuguese/English).

### Changed
- `CLAUDE.md`: expanded substantially — new "Debug e instrumentação temporária" section (serial-only debug prints, never duplicate a mirrored `serial_putchar` call, remove temporary instrumentation after investigating, always reproduce with a clean disk state) and "Convenções técnicas" section (C99 strict, no libc, no allocation outside `kmalloc`/`kfree`, care with fixed-size FAT16 dirent arrays and undefined behavior, watch for duplicated find/compare logic between `fat16_find` and `fat16_write_file`, distinguish "primary I/O operation failed" from "flush/confirmation failed" in low-level disk functions). Adds a new **"Idioma do código"** rule: starting from this version, all new code (comments, boot messages, error strings, help text, identifiers) must be written in English, and touching an existing file is an opportunity to translate nearby Portuguese text still in scope — chat prompts stay in Portuguese, only code/system output becomes English going forward.

## [0.10.0] - Phase 10: persistent disk (ATA PIO + FAT16)

### Added
- `kernel/drivers/ata.c`/`ata.h`: polling-only ATA PIO driver (no IRQ/DMA). `ata_init()` probes all four possible drives (primary/secondary × master/slave) with `IDENTIFY` (`0xEC`) and rejects ATAPI devices by their `LBA_MID=0x14`/`LBA_HI=0xEB` signature; `ata_read_sector`/`ata_write_sector` do LBA28 `READ SECTORS`(`0x20`)/`WRITE SECTORS`(`0x30`)+`CACHE FLUSH`(`0xE7`), polling the `BSY`/`DRQ` status bits (`wait_not_busy`/`wait_drq`) rather than using a fixed delay.
- `kernel/fs/fat16.c`/`fat16.h`: FAT16 filesystem over the ATA driver. Reads the BPB from sector 0, caches the whole FAT table in the kernel heap; `fat16_find`/`fat16_readdir` scan the root directory (8.3 names via `to_8_3`); `fat16_read_at` follows the cluster chain from an arbitrary byte offset; `fat16_write_file` frees the file's old cluster chain, allocates a fresh one (`fat16_alloc_cluster`), writes the data and flushes the updated FAT back to disk (`fat16_flush_fat`); `fat16_create` finds a free/deleted root directory entry and writes an empty dirent (idempotent — succeeds silently if the file already exists).
- `kernel/fs/vfs.c`/`vfs.h`: single dispatcher used by the file syscalls — `vfs_open` tries the (read-only) ramfs first, then FAT16; `vfs_create` tries `vfs_open` first and only creates a FAT16 entry if nothing was found; `vfs_write` refuses to write to a ramfs-backed fd.
- Eleven new syscalls: `SYS_READ_RAW` (13, blocking raw-scancode read with no echo, `scancode | (ctrl<<8)`), `SYS_GOTOXY` (14), `SYS_CLEAR` (15), `SYS_GETARG` (16, reads the argument string passed by the extended `SYS_EXEC`), `SYS_KBD_FLUSH` (17), `SYS_SETCOLOR` (18), `SYS_SET_RAW_MODE` (19, disables `SYS_READ`'s echo), `SYS_WAIT` (20, blocks until a PID exits), `SYS_READDIR` (21, lists ramfs + FAT16 entries via VGA), `SYS_WRITE_FILE` (22, writes to a FAT16-backed fd), `SYS_CREATE` (23, open-or-create against FAT16).
- `kernel/keyboard.c`/`.h`: a second, parallel raw-scancode ring buffer (`kb_raw_buf`) alongside the existing translated-character one, plus `keyboard_raw_nowait()` and `keyboard_flush()` (empties both buffers) backing `SYS_READ_RAW`/`SYS_KBD_FLUSH`.
- `user/edit.c`: a full-screen text editor — loads a file into an in-memory buffer (`load_file`, creating it via `SYS_CREATE` if it doesn't exist and keeping the fd open), renders with `SYS_GOTOXY`/`SYS_SETCOLOR`/`SYS_CLEAR`, reads raw keystrokes via `SYS_READ_RAW` with `SYS_SET_RAW_MODE` enabled, and saves the whole buffer with `SYS_WRITE_FILE` on Ctrl+S (status line shows "salvo" or "salvo (sem disco)" if there's no backing disk); Ctrl+Q closes the fd and exits.
- `user/shell.c`: new `touch <name>` (creates an empty file via `SYS_CREATE`+`SYS_CLOSE`) and `ls` (lists ramfs and FAT16 entries separately via `SYS_READDIR`) commands; `run` now also passes an argument string through the extended `SYS_EXEC`/`SYS_GETARG`.
- `tools/make_disk.sh`, `tools/Makefile` (`disk` target): generates a 32 MB FAT16 `build/disk.img` via `mkfs.vfat` only if it doesn't already exist, so on-disk data persists across rebuilds; `make run` attaches it as `-drive file=build/disk.img,format=raw,if=ide`.
- `tools/readme.txt`: template file copied onto the generated FAT16 disk image.

### Changed
- `kmain` now calls `ata_init()` and `fat16_init()` right after the scheduler starts; if no disk is present or it isn't valid FAT16, boot continues normally and file operations against the disk simply return -1 instead of crashing.
- `SYS_WRITE` (fd 1/2) still only writes to VGA; file writes go through the new dedicated `SYS_WRITE_FILE`, which routes through `vfs_write`/`fat16_write_file` — the ramfs stays read-only.

## [0.9.0] - Phase 9: `SYS_OPEN`/`SYS_CLOSE`/`SYS_READ` for ramfs files

### Added
- `SYS_OPEN` (11): `open(name) → fd (≥3) or -1`. Copies the name from userland (same `user_kptr` technique as `SYS_EXEC`), looks it up with `ramfs_find`, and allocates the first free slot in a new per-process file descriptor table.
- `SYS_CLOSE` (12): `close(fd) → 0 or -1`, frees the fd slot.
- `kernel/syscall.c`: a global `fd_table[PROCESS_MAX][FD_PER_PROC]` (8 descriptors per process, fds 0-2 reserved for stdin/stdout/stderr, file fds start at 3) tracking `{used, offset, size, pos}` for each open ramfs file, indexed by `proc_slot()` (the process's index in the process table). `sys_exit()` now zeroes every fd slot belonging to the exiting process to prevent slot leaks.
- `kernel/ramfs.h`: exposes `ramfs_base` (previously file-local to `ramfs.c`) so `syscall.c` can read file bytes directly out of the mounted image.

### Changed
- `SYS_READ` is now polymorphic: fd 0 still blocks on the keyboard with echo/backspace as before; fd ≥ 3 reads up to `len` bytes from `ramfs_base + offset + pos` for an fd opened via `SYS_OPEN`, advances the position non-blockingly, and returns 0 at EOF instead of blocking.

## [0.8.0] - Phase 8: `SYS_EXEC`, Ctrl+C, foreground PID

### Added
- `SYS_EXEC` (10): `exec(name) → pid or -1`. `sys_exec()` copies the program name byte-by-byte out of the calling process's virtual address space via `vmm_get_phys_from_dir(cur->cr3, vaddr)` (the new `user_kptr()` helper), then calls the kernel's `exec()` and returns the new process's PID.
- `kernel/keyboard.c`: tracks left-Ctrl press/release (scancodes `0x1D`/`0x9D`); when Ctrl is held and `C` (`0x2E`) is pressed, injects `0x03` into the ring buffer instead of a normal character.
- `kernel/syscall.c`: `sys_read()` returns immediately with `buf[0] = 0x03` and echoes `^C\n` when it sees that byte, instead of treating it as an ordinary keystroke.
- `user/shell.c`: new `run <program>` command (calls `sys_exec`); the shell tracks the spawned PID in `foreground_pid` and, on receiving Ctrl+C from `sys_read`, calls `sys_kill(foreground_pid)` and clears it. `foreground_pid` is reset whenever a different command is typed.

## [0.7.0] - Phase 7: `SYS_READ` + interactive userland shell

### Added
- Five new syscalls: `SYS_READ` (5, `read(fd, buf, len)` — reads from the keyboard ring buffer), `SYS_UPTIME` (6, PIT ticks since boot), `SYS_MEMINFO` (7, `meminfo(*pmm_pages, *heap_bytes, *nprocs)`), `SYS_PS` (8, dumps the process table to VGA), `SYS_KILL` (9, `kill(pid)`).
- `kernel/keyboard.c`/`.h`: `keyboard_getchar_nowait()`, a non-blocking read of the ring buffer (returns -1 if empty), used by `sys_read`'s poll loop.
- `kernel/syscall.c`: `sys_read(fd=0, buf, len)` polls `keyboard_getchar_nowait()` with `scheduler_sleep_current(1)` between attempts (so it doesn't starve other processes), echoes each character to VGA, and handles backspace by decrementing the write index without buffering it.
- `kernel/memory/heap.c`/`.h`: `heap_free_bytes()` — sums free block sizes without the `heap_dump()` VGA output, for `SYS_MEMINFO` to consume.
- `user/shell.c`: the first interactive shell. Reads a line via `SYS_READ`, dispatches to `help`, `uname`, `fetch` (ASCII banner with OS/arch/uptime/free PMM/free heap/running process count), `ps`, `mem`, `echo <text>`, `kill <pid>`, `clear`, `exit`. Its own hand-rolled `sh_strlen`/`sh_strcmp`/`sh_strncmp`/`sh_uitoa` (no libc).
- `tools/Makefile`, `user/Makefile`: build and package `shell.elf`.

### Changed
- `kernel/keyboard.c`: the IRQ1 handler no longer echoes characters to VGA directly (`vga_putchar(c)` removed from `keyboard_callback`) — echo is now the responsibility of `sys_read`, since a blind hardware-level echo would double up with a syscall-level one.
- `kernel/process.c`: `process_exit()` now sets the process back to `PROCESS_UNUSED` (freeing its table slot for reuse) instead of `PROCESS_ZOMBIE`, which the scheduler never reclaimed.
- `kernel/main.c`: the `heartbeat_task`/`heap_watch_task` background kernel debug tasks from Phase 3 are removed, and `kmain` now `exec()`s `shell` instead of `init`/`spintest` — the shell owns VGA/keyboard exclusively at boot.
- `user/init.c`: simplified to `SYS_WRITE` + `SYS_EXIT` (previously looped forever calling `SYS_YIELD`).

## [0.6.0] - Phase 6: syscall return values + IRQ0 preemption

### Added
- `kernel/timer.c`: the PIT IRQ0 handler now enforces a preemption time slice — after `scheduler_tick()`, if the currently running process has held the CPU for `PREEMPT_TICKS` (10 ticks = 100 ms at 100 Hz), it calls `scheduler_yield()` on its behalf, so a process that never calls `yield`/`sleep` no longer monopolizes the CPU.
- `user/spintest.c`: a new userland test program with a tight busy loop that never yields (prints "spintest: still spinning" every 5,000,000 iterations), added specifically to exercise the new preemption path.
- `kmain` now `exec()`s both `init` and `spintest` when a ramfs module is present.
- `tools/Makefile`, `user/Makefile`: build and package `spintest.elf` into the ramfs image alongside `init.elf`.

### Fixed
- `kernel/isr.asm`: `isr128` now writes the syscall's return value into the saved `eax` slot of the `pusha` frame before `popa`, so a ring-3 program actually receives the syscall's result in `eax` after `int 0x80` — this had been implemented once in v0.4.0 and then reverted in v0.5.0.
- `user/init.c`: `sys_write`/`sys_yield` inline `int $0x80` blocks gained `"=a"`/`"0"` output/input constraints so GCC doesn't assume `eax` is unchanged across the syscall (without this, `-O2` could reuse a stale `eax` value for the next syscall instead of reloading the syscall number).

## [0.5.0] - Phase 5: ramfs + ELF32 loader + `exec()`

### Added
- `kernel/multiboot2.h`: minimal Multiboot2 info parser (`multiboot2_find_module()`) that walks the MBI's 8-byte-aligned tag list looking for a type-3 (module) tag, returning the module's physical start/end address if GRUB loaded one.
- `kernel/ramfs.c`/`ramfs.h`: flat read-only ramfs over a GRUB module — `ramfs_init(data, size)` reads a `uint32_t` entry count followed by an array of `ramfs_entry_t` (32-byte name + offset + size), and `ramfs_find(name)` does a linear scan with a hand-rolled `strcmp` (no libc).
- `kernel/elf.c`/`elf.h`: minimal ELF32 loader (`elf_load(cr3, elf_data, &entry_point)`). Validates the ELF magic, class (32-bit), endianness (little-endian), type (`ET_EXEC`) and machine (`EM_386`); walks `PT_LOAD` program headers, allocates and zeroes one physical page per page covered by `[vaddr, vaddr+memsz)`, maps them into the target process's page directory via `vmm_map_user_page`, and copies `p_filesz` bytes of file data into the mapped pages (resolving each destination through the new `vmm_get_phys_from_dir()` since the target CR3 isn't active yet).
- `kernel/exec.c`/`exec.h`: `exec(name)` ties ramfs lookup, ELF loading and process spawning together — finds the file in the ramfs, creates a fresh page directory, loads the ELF into it, maps an 8 KB (`USER_STACK_PAGES` = 2) user stack at `0x02000000`, and spawns it with `scheduler_spawn_user`.
- `tools/make_ramfs.py`: builds the ramfs image (`num_entries` header + fixed-size entry table + concatenated file data) from `name=path` arguments on the command line.
- `user/Makefile`, `user/link.ld`, `user/init.c`: the first userland program. Statically linked at `0x01000000` with `-nostdlib`, it calls `SYS_WRITE`/`SYS_YIELD` directly via inline `int $0x80` and prints `"init: hello from userland!\n"` in a `sys_yield()` loop.
- `tools/Makefile`: new `user` target builds `user/init.c` via `user/Makefile`; a `$(RAMFS_IMG)` rule runs `make_ramfs.py` against the built `init.elf`, and the ISO rule now copies `ramfs.img` alongside the kernel and registers it with `module2` in `tools/grub.cfg` (for both the default and serial-debug GRUB entries).

### Changed
- `kernel/main.c`: the Phase 3b/4 embedded ring-3 test blob (`user_blob`, `spawn_user_test`) and the unused `test_heap()` helper are both removed; `kmain` now looks for a GRUB module, and if present, calls `ramfs_init()` on it and `exec("init")`. Absence of a module is non-fatal — the kernel logs it and continues without a user process.
- `kernel/isr.asm`: `isr128` no longer writes the syscall's return value into the saved `eax` slot before `popa` — a ring-3 program now gets its own original `eax` back after `int 0x80`, not the syscall's result. (`SYS_GETPID`'s return value, for instance, is no longer observable in userland after this change; no caller currently depends on it.)

## [0.4.0] - Phase 3b + Phase 4: context switch, exception handlers, ring 3 usermode, syscalls

The project's own version banner stayed at `v0.4.0` across both phases in this entry — Phase 4 shipped without its own version bump (the diff below is combined rather than split into an invented intermediate version the project never actually used).

### Added
- `CLAUDE.md`: first version of the project's verification rules (never boot QEMU automatically, no long sleeps, always report the exact command for the user to run manually).
- `kernel/tss.c`/`tss.h`: Task State Segment (`tss_entry_t`, the full 26-field x86 TSS layout) — `tss_init()` zeroes it and sets `ss0`/`esp0` (the ring-0 stack the CPU loads on a ring 3 → ring 0 transition) plus the ring-3 segment values; `tss_set_stack()` updates `ss0`/`esp0` per-process before each context switch; a new GDT entry (`GDT_TSS`, selector `0x28`) is loaded with `ltr` in `gdt_init()`.
- `kernel/usermode.asm`/`usermode.h`: `jump_to_usermode(entry, user_esp)` builds the 5-word `iret` frame (`ss`, `esp`, `eflags` with `IF` forced on, `cs`, `eip`) targeting the ring-3 selectors (`CS=0x1B`, `SS/DS/ES/FS/GS=0x23`) and executes `iret` to drop into ring 3. Does not return.
- `kernel/syscall.c`/`syscall.h`: syscall dispatcher (`syscall_handler(num, arg1, arg2, arg3)`) with four syscalls — `SYS_WRITE` (writes to VGA only, no real fd table yet), `SYS_EXIT` (exits and yields, never returns), `SYS_YIELD`, `SYS_GETPID`. Unknown syscall numbers print a warning and return `-1`.
- `kernel/idt.c`/`kernel/isr.asm`: full 256-entry IDT (up from 48), CPU exception handling for vectors 0-31 via an `ISR_NOERRCODE`/`ISR_ERRCODE` NASM macro pair generating `isr0`-`isr31`, a shared `isr_exc_common` stub that calls the new `exception_handler(int_no, err_code, eip)` in C — which prints the exception name (a 32-entry name table), EIP, error code, and (for `#PF`) `CR2` plus decoded page-fault flags (protection/write/user) before halting. The syscall gate (`isr128`, vector `0x80`) is installed with DPL=3 so ring 3 can invoke it directly via `int 0x80`; it copies `eax`/`ebx`/`ecx`/`edx` into cdecl call arguments for `syscall_handler` and restores registers via `popa` before `iret`.
- `kernel/serial.c`/`serial.h`: COM1 (`0x3F8`) driver (`serial_init`, `serial_putchar`) mirroring all VGA output to the serial port for `-serial stdio` capture; `vga_putchar()` now also calls `serial_putchar()` for every character (including the automatic `\r` on `\n`).
- `kernel/memory/vmm.c`/`vmm.h`: `vmm_create_directory()` allocates a new page directory (must be within the first 8 MB), clones the two kernel page-table entries (0-8 MB identity map) into it, and leaves the rest zeroed; `vmm_map_user_page(pd_phys, virt, phys)` maps a page with user+writable flags in an arbitrary (non-active) directory by walking it via its identity-mapped physical address; `vmm_get_kernel_directory()`, `vmm_switch_directory()`.
- `kernel/process.c`/`process.h`: adds `cr3`, `user_stack`, `user_esp` fields; `process_spawn()` now creates a private page directory per process (falling back to the kernel's if creation fails); new `process_spawn_user()` builds a process whose `arg` field holds the ring-3 entry EIP and `user_esp` holds the ring-3 stack pointer.
- `kernel/scheduler.c`/`scheduler.h`: `scheduler_spawn_user()` wraps `process_spawn_user` with a `user_task_bootstrap` trampoline that updates the TSS (`tss_set_stack`) and calls `jump_to_usermode`. `scheduler_run_once()` now also calls `tss_set_stack()` before switching into any process (kernel or user) so a subsequent `int 0x80`/exception returns to the right kernel stack.
- `kernel/context_switch.asm`: `context_switch()` gained a third argument, `new_cr3` — if non-zero, it's loaded into `CR3` between saving the old stack and switching to the new one, giving each process its own address space across a context switch.
- `kernel/main.c`: adds an embedded ring-3 test program (`user_blob`, raw x86 machine code performing `SYS_WRITE`, `SYS_GETPID`, then a `SYS_YIELD` loop) and `spawn_user_test()`, which creates an isolated page directory, maps the blob's code and stack pages, and spawns it via `scheduler_spawn_user`.
- `tools/Makefile`: adds `kernel/{serial,syscall,tss}.c` and `kernel/usermode.asm`; switches `grub-mkrescue` to `grub2-mkrescue`.

`isr128`'s return path also writes `syscall_handler`'s result into the `eax` slot of the saved `pusha` frame before `popa`, so ring 3 receives the syscall's return value in `eax` after `int 0x80` (this was undone in v0.5.0 — see that entry).

## [0.3.0] - Phase 3a: cooperative scheduler

### Added
- `kernel/process.c`/`process.h`: fixed-size process table (`PROCESS_MAX` = 16), each with its own 4 KB kernel stack (`process_stacks[PROCESS_MAX][PROCESS_STACK_SIZE]`). `process_spawn()` builds an initial stack frame via `build_initial_stack()` (pushes the bootstrap entry point plus four zeroed callee-saved slots so `context_switch`'s `pop`s land correctly on first run) and assigns a name (`copy_name`, defaulting to `"kernel-task"`), a monotonically increasing PID, and `PROCESS_READY` state. States: `UNUSED`/`READY`/`RUNNING`/`SLEEPING`/`ZOMBIE`. `process_sleep`/`process_wake_sleepers` (tick-based), `process_exit` (marks `ZOMBIE`, no reclamation yet), `process_dump()` for a PID/state/runs/ESP/name table.
- `kernel/scheduler.c`/`scheduler.h`: cooperative round-robin scheduler on top of `process.c`. `scheduler_spawn()` wraps `process_spawn` with a `scheduler_task_bootstrap` trampoline that calls the task entry point, then `process_exit`s and `scheduler_yield()`s when it returns. `scheduler_run_once()` scans the process table starting after the last-run index and switches into the first `READY` one found; `scheduler_yield()`/`scheduler_sleep_current(ticks)` let a running task voluntarily give up the CPU. `scheduler_tick()` (called from the PIT IRQ) wakes sleeping processes whose deadline has passed.
- `kernel/context_switch.asm`: `context_switch(uint32_t *old_esp, uint32_t new_esp)` — saves `ebp`/`ebx`/`esi`/`edi` onto the current stack, stores `esp` into `*old_esp`, switches `esp` to `new_esp`, and restores the four registers before returning (now on the new stack).
- `kernel/timer.c`: the PIT IRQ0 callback now also calls `scheduler_tick(ticks)` on every tick.
- `kernel/main.c`: spawns two kernel tasks via `scheduler_spawn` — `heartbeat_task` (prints a beat counter every 100 ticks) and `heap_watch_task` (dumps the heap every 250 ticks) — and the main loop now calls `scheduler_run_once()` before each `hlt` instead of just halting.
- `tools/docker_build.sh`, `tools/run_qemu.sh`: new helper scripts wrapping the Docker cross-compile image (`randomdude/gcc-cross-i686-elf`) and the QEMU invocation, replacing the manual instructions in `tools/setup_env.sh`.
- `tools/Makefile`: cross-compiler switched from `x86_64-elf-gcc`/`-ld` to `i686-elf-gcc`/`-ld`; adds `kernel/context_switch.asm` to `ASM_SRCS` and `kernel/{process,scheduler}.c` to `C_SRCS`.

### Fixed
- `kernel/memory/heap.c`: `kmalloc()`'s heap-expansion path now appends the newly grown region onto the existing free-block list (walking to the tail and coalescing with it if free) instead of overwriting `heap_start_ptr` with a block that only covers the last page — the v0.2.0 behavior effectively leaked every page allocated before the first expansion.
- `kernel/memory/pmm.c`: the region marked used for the kernel image in `pmm_init()` grew from `0x10000` (64 KB) to `0x300000` (3 MB) bytes starting at `0x100000`, now that the process stacks and other statically-placed structures need more of low memory reserved.
- `boot/boot.asm`: `MB2_CHECKSUM` is now computed as `0x100000000 - (...)` instead of a bare negation, avoiding relying on NASM's handling of a negative immediate for an unsigned 32-bit field.
- `boot/linker.ld`: `.multiboot2` section gets `ALIGN(8)` and its header is wrapped in `KEEP(...)` so the linker can't garbage-collect it as unreferenced.

## [0.2.0] - Phase 2: PMM, VMM, kernel heap

### Added
- `kernel/memory/pmm.c`/`pmm.h`: bitmap-based Physical Memory Manager. Fixed bitmap at `0x202000` (right after the IDT), tracks up to 8192 pages (32 MB); `pmm_init(mem_upper)` marks everything used by default, frees high memory above 1 MB, then re-marks the kernel image (`0x100000`, 64 KB), the IDT region (`0x200000`, 12 KB) and low memory (`0x0F0000`, 64 KB) as used. `pmm_alloc_page`/`pmm_free_page`/`pmm_mark_used`/`pmm_mark_free`/`pmm_free_pages`/`pmm_total_pages`/`pmm_dump`.
- `kernel/memory/vmm.c`/`vmm.h`: Virtual Memory Manager with a page directory at the fixed physical address `0x10A000` and page tables starting at `0x10B000`. `vmm_init()` identity-maps the first 8 MB (two page tables, `pt0`/`pt1`) and enables paging by setting `CR3` and the `CR0.PG` bit. `vmm_map_page`/`vmm_unmap_page`/`vmm_get_phys`/`vmm_dump`; page tables for not-yet-mapped directory entries are allocated on demand from a bump pointer (`pt_next`) into the reserved `PAGE_TABLE_START`-`PAGE_TABLE_END` range.
- `kernel/memory/heap.c`/`heap.h`: kernel heap (`kmalloc`/`kfree`) starting at `0x400000` (4 MB), growing up to `0x800000` (8 MB) via `heap_expand()`, which allocates physical pages from the PMM and maps them through the VMM. Blocks are a doubly-linked list of `block_header_t` (magic `MAGIC_FREE`/`MAGIC_USED`, size, next/prev), first-fit allocation with block splitting, coalescing of adjacent free blocks on `kfree`, and `heap_dump()` for free/used byte counts. (A known issue at this point: growing the heap when no free block fits recreates a single block covering only the newly-added page, rather than appending it to the existing free list — fixed in v0.3.0.)
- `kernel/main.c`: adds a `test_heap()` helper exercising `kmalloc`/`kfree`/`heap_dump` (allocates 64/128/256-byte blocks, frees the middle one, reallocates, frees the rest), wires PMM → VMM → heap init into the boot sequence with `OK`/dump output for each, and updates the Phase 2 status banner. `test_heap()` itself isn't called from the normal boot path in this commit.
- `tools/Makefile`: adds `kernel/memory/{pmm,vmm,heap}.c` to `C_SRCS` and creates `build/kernel/memory/` in `dirs`.

## [0.1.0] - Phase 1: GDT, IDT, PIC, PIT, PS/2 keyboard

### Added
- `kernel/gdt.c`/`gdt.h`: 5-entry GDT (null, kernel code, kernel data, user code, user data — the ring-3 entries are defined but not yet used by any code path) built with `gdt_set_entry()` and loaded via the new `kernel/gdt_flush.asm` (`lgdt` + segment register reload + far jump to reload `CS`).
- `kernel/idt.c`/`idt.h`, `kernel/isr.asm`: 48-entry IDT placed at the fixed physical address `0x200000`, `idt_flush` (`lidt`), a generic `isr_handler()` that prints `*** EXCEPTION N ***` and halts, an `irq_handler()` dispatch table (`idt_register_handler`) that sends PIC EOI (`0x20`, plus `0xA0` for the slave) before invoking the registered callback, and hand-written `irq0`/`irq1` stubs in assembly (`pusha`/`call irq_handler`/`popa`/`iret`).
- `kernel/pic.c`/`pic.h`: 8259 PIC driver — `pic_init()` remaps IRQ0-7 to interrupt vectors 32-39 and IRQ8-15 to 40-47 (ICW1-ICW4 sequence with `io_wait()` delays), plus `pic_mask_irq`/`pic_unmask_irq`.
- `kernel/timer.c`/`timer.h`: PIT driver at a configurable frequency (100 Hz from `kmain`) using channel 0 (`0x40`)/command port (`0x43`), registered as the IRQ0 handler; `timer_get_ticks()` and a busy-`hlt` `timer_sleep(ms)`.
- `kernel/keyboard.c`/`keyboard.h`: PS/2 keyboard driver — a 128-entry US-layout scancode table, a 256-byte circular buffer fed by the IRQ1 handler (`keyboard_callback`, port `0x60`), `keyboard_getchar()` (blocks on `hlt` until a key is buffered) and `keyboard_haschar()`. Every received character is also echoed straight to `vga_putchar`.
- `kernel/main.c`: `kmain` now runs GDT → PIC (all 16 IRQs masked initially) → IDT → PIT (100 Hz) → keyboard init, then `sti`, and prints an `OK`/`FALHOU` status line per step (`print_tag`/`print_ok`) instead of the Phase 0 output.
- `tools/Makefile`: `CFLAGS`/`ASM_SRCS`/`C_SRCS` extended for the five new files; the `debug`/GDB target and `-nostdinc` flag from Phase 0 were dropped in this pass.

### Fixed
- None — this is the first phase past the initial boot skeleton, so there's nothing to regress against yet.

Note: a stray `kernel/main.c.save` editor backup (an accidental duplicate of `main.c` from mid-session with a couple of `#include` typos, e.g. `#include "timer.c"` instead of `timer.h`) was committed alongside this phase and stayed in the tree until it was removed in v0.20.1.

## [0.0.1] - Phase 0: boot + VGA driver

Initial commit. State of the tree at this tag:

### Added
- `boot/boot.asm`: Multiboot2 header (`mb2_header`, magic `0xE85250D6`, i386 arch tag, checksum computed as a negative sum, one mandatory end tag) and `_start`, which disables interrupts, sets up a 16 KB `.bss` stack (`stack_bottom`/`stack_top`), pushes the Multiboot magic/info pointer GRUB leaves in `eax`/`ebx`, and calls `kmain`.
- `boot/linker.ld`: links the kernel at `0x100000` (1 MB, where GRUB loads it), with `.multiboot2`, `.text`, `.rodata`, `.data`, `.bss` sections in that order and `.comment`/`.note*`/`.eh_frame*` discarded.
- `kernel/drivers/vga.c`/`vga.h`: VGA text-mode 80x25 driver writing directly to `0xB8000`. `vga_init`/`vga_clear`/`vga_set_color`/`vga_set_cursor`/`vga_putchar`/`vga_puts`/`vga_puthex`/`vga_putdec`; `vga_putchar` handles `\n`/`\r`/`\t`/`\b`, scrolls the buffer up a line via `vga_scroll` once past row 25, and moves the hardware cursor through I/O ports `0x3D4`/`0x3D5`.
- `kernel/main.c`: `kmain(multiboot_magic, multiboot_info_addr)` initializes VGA, prints an ASCII "NullOS" banner and a "Fase 0" status line, validates the Multiboot2 magic (`0x36d76289`) and halts with an error message if it doesn't match, prints the kernel load address and confirms VGA is active, then hangs in a `cli`/`hlt` loop (no scheduler yet).
- `tools/Makefile`: cross-compiles with `x86_64-elf-gcc`/`x86_64-elf-ld`/`nasm` (`-m32 -std=c99 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib -nostdinc -O2 -Wall -Wextra`), links with the custom `linker.ld`, and packages a bootable ISO via `grub-mkrescue`. Targets: `all`, `run` (QEMU with serial stdio, no reboot/shutdown), `debug` (QEMU + GDB attached at `kmain`), `clean`.
- `tools/grub.cfg`, `tools/setup_env.sh`: GRUB menu entry and a helper script documenting cross-compiler setup options.
- `docs/setup.md`: build/toolchain setup notes.
- `README.md`: project pitch ("an experimental operating system built entirely with AI assistance"), phase roadmap table (0 done, 1–9 planned), and a text architecture diagram (`User Applications` / `Core Apps + GUI` / `libnull` / `System Services` / `NullKernel` / `Hardware`).

All source comments, boot messages and the README were in Portuguese/mixed Portuguese-English at this point (the English-only rule wasn't introduced until v0.10.1).
