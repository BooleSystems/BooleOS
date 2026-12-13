# BooleOS

> A bare-metal x86 (32-bit) operating system written from scratch in C99 and x86 Assembly.

```
  ____                 _         ___   ____  
 | __ )   ___    ___  | |  ___  / _ \ / ___| 
 |  _ \  / _ \  / _ \ | | / _ \| | | |\___ \ 
 | |_) || (_) || (_) || ||  __/| |_| | ___) |
 |____/  \___/  \___/ |_| \___| \___/ |____/ 

 BooleOS v0.34.0 - Phase 34: The DOOM port
```

## Overview

BooleOS is an experimental x86 OS written from scratch in C99 and NASM assembly. It boots via GRUB (Multiboot2), runs user programs in ring 3 with their own address spaces, preempts them on a timer, and gives them a disk (FAT16 on IDE or SATA), pipes, a network card (e1000, ping), USB keyboard and mouse, a framebuffer console and Raster, a small graphical launcher. Programs are loaded from the ramfs built into the ISO or from the disk, and call the kernel through `int 0x80`.

**Try it without compiling anything:** download the zip from a [release](https://github.com/BooleSystems/BooleOS/releases) and follow [docs/quickstart.md](docs/quickstart.md). It boots in QEMU in a few seconds; `help` in the shell lists the commands.

See [CHANGELOG.md](CHANGELOG.md) for version history and [ROADMAP.md](ROADMAP.md) for planned future phases.

## Completed phases

| Phase | Description | Status |
|------|-----------|--------|
| **0** | Bootloader (Multiboot2) + VGA text output | ✅ Done |
| **1** | GDT, IDT, PIC, PIT (100 Hz), PS/2 keyboard | ✅ Done |
| **2** | PMM (Physical Memory Manager) + VMM with paging + kernel heap (`kmalloc`/`kfree`) | ✅ Done |
| **3** | Process table + cooperative round-robin scheduler, per-process context switch, per-process CR3, exception handlers | ✅ Done |
| **4** | TSS, ring 3 usermode, syscalls via `int 0x80` | ✅ Done |
| **5** | Multiboot2 module parser, flat ramfs, ELF32 loader, `exec()`, `user/init` | ✅ Done |
| **6** | Syscall return value in `eax`, preemption via IRQ0 (10-tick slice) | ✅ Done |
| **7** | `SYS_READ`, keyboard ringbuffer, interactive userland shell | ✅ Done |
| **8** | `SYS_EXEC`, Ctrl+C, foreground PID, copy-from-user | ✅ Done |
| **9** | `SYS_OPEN`, `SYS_CLOSE`, `SYS_READ` for ramfs files, per-process fd table | ✅ Done |
| **10** | Persistent disk: ATA PIO driver, FAT16 read/write, `SYS_CREATE`/`SYS_WRITE_FILE`, `touch`, editor with real saving | ✅ Done |
| **11** | PCI bus enumeration (legacy Configuration Mechanism #1), device table, `SYS_PCI_LIST`/`lspci` | ✅ Done |
| **12** | ATA IRQ-driven I/O: IRQ14/15 handlers, process blocking instead of busy-wait, exclusion gate, `PROCESS_BLOCKED` | ✅ Done |
| **13** | `fork()`: full address-space duplication, fabricated child kernel stack (resumes via `isr128_resume`), fd table duplication, `SYS_FORK` | ✅ Done |
| **14** | Kernel memory-safety hardening: userland pointer validation closing 4 confirmed ring 3 → ring 0 arbitrary memory read/write bugs, a `kmalloc()` integer-overflow bug, and the same gap in `sys_open`/`sys_create`/`sys_exec`/`sys_getarg`; version string centralized in `kernel/version.h` | ✅ Done |
| **15** | FAT16 subdirectories: `mkdir`/`cd`, path-aware `touch`/`edit`/`ls`; shared `dir_lookup()`/`dir_insert()`/`resolve_path()` core (resolves the Phase 10 duplicated-lookup tech debt); `SYS_CHDIR`/`SYS_MKDIR`; `exec()` (`run`/`edit`) now inherits the caller's `cwd_cluster` instead of always starting at the root | ✅ Done |
| **16** | Inter-process pipes (`kernel/pipe.c`, fixed pool, `SYS_PIPE`/`SYS_EXEC_PIPE`) and a real blocking `waitpid()` (`process_t.waiting_for_pid`, woken by `process_exit()`); shell gains `cmd1 \| cmd2` (`user/cat.c` as a minimal pipe sink) | ✅ Done |
| **17** | Cleanup A: audit fixes (`pmm_init` overflow, checked `vmm_map_page` returns, atomic pid/slot allocation, `fat16_init` validation), edit.c Shift and `process_spawn_user` race fixes, libnos string helpers, stream FAT16 writes (`fat16_write_at`), shell `>`/`<` redirection, `cat <file>`, `pwd`/`SYS_GETCWD`, `reboot`/`shutdown`, selftest expanded to 18 tests (`SYS_PCI_FIND`), `make inject` / `make run-reboot-test` | ✅ Done |
| **18** | Safety/portability foundation: a hardware abstraction layer (`kernel/hal.*`: console, input, block I/O, power, boot info — [docs/hal.md](docs/hal.md)); `msg(ID)` centralized output text for the kernel and the userland; the exception handler and all disk access through the HAL; `pmm_init()` on the bootloader's real memory map (8 MB allocatable ceiling); and **Safe Mode** ([docs/safemode.md](docs/safemode.md)): boot failure counter in a raw config sector, automatic entry after 3 failed boots or from the GRUB menu, a text UI (reboot, disk info, sector hexdump) and a restricted read-only shell, plus a "previous release" GRUB entry (`tools/prev/`, `make snapshot`) | ✅ Done |
| **19** | SDK / app-development experience: `exec()` loads programs from FAT16 as well as the ramfs (found by `vfs_open()`, read from disk by the directory-entry size), so a program no longer needs an ISO rebuild to be tested; the ELF loader validates the file against its real size; a minimal `printf` family in libnos (`printf`, `sprintf`, `snprintf`, `vsnprintf`); an SDK template and Makefile (`sdk/`, `make inject`) and a developer guide ([docs/sdk.md](docs/sdk.md)); `make test-elf` (host-side loader test); a kernel heap fix (its pages must be virt == phys) | ✅ Done |
| **20** | Crash handler leads into Safe Mode: an unhandled CPU exception saves a crash record in the boot config sector (polling-only ATA I/O, no heap or scheduler), shows the red screen and resets the machine; the next boot goes to Safe Mode with the reason and a "View last crash details" screen; the `crash <de\|pf\|gpf>` shell command tests the pipeline ([docs/safemode.md](docs/safemode.md)) | ✅ Done |
| **21** | Copy-on-write `fork()`: the parent's pages are shared read-only with the child (new `VMM_COW` PTE bit, a reference count per physical page in the PMM) and the first write copies the page, from the page-fault handler or from a kernel write into user memory (`vmm_cow_break()`); `CR0.WP` set; `process_exit()` now releases a process's data pages through the refcount; `SYS_PAGEREF`; selftest expanded to 24 tests ([docs/memory.md](docs/memory.md)) | ✅ Done |
| **22** | `unlink()`/`rmdir()`: `fat16_unlink()`/`fat16_rmdir()` mark the dirent `0xE5` and free the cluster chain in every FAT copy, dirent first so a crash never leaves a live entry on freed clusters; refuse a file open in any process, a non-empty directory, the root, `.`/`..`, and a directory that is any process's cwd; `SYS_UNLINK`/`SYS_RMDIR` (35/36), libnos `nos_unlink()`/`nos_rmdir()`; `sys_kill()` now closes the killed process's fds too; selftest expanded to 31 tests ([docs/filesystem.md](docs/filesystem.md)) | ✅ Done |
| **23** | Process memory release: `process_exit()` now frees a process's page directory and page tables, not only its data pages. `vmm_destroy_directory()` loads the kernel directory first if the dying process runs on the one being freed, never touches the shared kernel tables behind PDE 0/1, and drops one reference per user page so pages still shared copy-on-write stay allocated; `fork()`/`exec()` failure paths free their half-built directory too; `sys_kill()` of the caller's own pid no longer returns to user mode; `pmm_free_page()` reports a double free on the serial port; selftest expanded to 34 tests ([docs/memory.md](docs/memory.md)) | ✅ Done |
| **24** | Networking: an Intel e1000 driver (`kernel/drivers/e1000.c`: uncached MMIO mapping, 16-descriptor RX/TX rings, polling, every wait with a timeout) and a minimal IPv4 stack in `kernel/net/` (ARP cache and responder, IPv4 receive checks, ICMP echo) that runs from the idle loop without locks; the guest answers ping and can ping 10.0.2.2 (`SYS_PING`, shell `ping <a.b.c.d>`); headless QEMU test harness `make test` with 10 cases, Safe Mode and the previous-release GRUB entry included, and CI on `nightly`; idle-loop lost-wakeup and `timer_poll_delay_ms()` fixes ([docs/network.md](docs/network.md), [docs/testing.md](docs/testing.md)) | ✅ Done |
| **25** | AHCI disk driver (`kernel/drivers/ahci.c`): a SATA disk behind an AHCI controller works as the boot disk, polling, static buffers, so Safe Mode and the boot config use it too; the HAL picks the IDE disk if there is one, else the AHCI disk; boots on QEMU `-machine q35`. Release gate `make test-stable` (the release zip itself: BIOS and UEFI boot, 300 boots, Safe Mode, previous release, release checklist), three branches `nightly` / `current` / `stable`, and a new license: GPL-3.0-or-later with a system call exception, LGPL-3.0-or-later for the libraries, MIT up to 0.24.2 ([docs/ahci.md](docs/ahci.md), [docs/testing.md](docs/testing.md), [LICENSE](LICENSE)) | ✅ Done |
| **26** | USB keyboard and mouse: an xHCI host controller driver (`kernel/drivers/xhci.c`: BIOS handoff, reset, command and event rings, port reset, device enumeration, the event ring drained from the timer interrupt) and HID boot keyboard and mouse support (`kernel/drivers/usb_hid.c`, host-side key repeat); Deflection, one input queue that the PS/2 and USB drivers feed and every reader uses (`kernel/input.c`); `lsusb`, `SYS_INPUT_EVENT` and the `inputmon` program; test case `usb_hid` ([docs/usb.md](docs/usb.md), [docs/input.md](docs/input.md)) | ✅ Done |
| **27** | Kernel memory and architecture split: a direct map of physical RAM at `0xC0000000`, a 64 MB kernel heap of its own and an MMIO window, so the PMM manages up to 512 MB and `exec()` takes programs up to 16 MB (it stopped at 192 KB); everything specific to x86 moved to `arch/x86/` behind neutral interfaces in `include/arch/`, checked by the `source_rules` case; selftest expanded to 41 tests, with a disk-full test that found and fixed a FAT16 rewrite bug; new cases `bigprog`, `heap`, `mem_sizes` and `input_queue`; `user/lib/` is MIT from this version ([docs/memory.md](docs/memory.md), [docs/arch.md](docs/arch.md), [LICENSE](LICENSE)) | ✅ Done |
| **28** | Framebuffer and a first GUI: Cathode, a framebuffer console that draws the 80x25 console with BooleOS's own font and the VGA palette (`kernel/drivers/cathode.c`); Raster, a launcher with tiles from `raster.apps` and `/apps.txt`, keys and the USB mouse, pages when the tiles do not fit; the default GRUB entry opens Raster, the Super key opens it over any program, and the menu has GUI debug (nightly builds), text mode and Safe Mode, whose Reboot submenu can ask for one GUI debug boot; `SYS_FB_INFO`, `SYS_FB_TAKE`, `SYS_FB_BLIT`; portability rules for programs (libnos only, fixed ABI structures checked at compile time, machine code only in `arch/`, an x86-64 build of libnos and every program in CI) and an ABI note in every program; selftest at 42 tests; new cases `framebuffer`, `raster`, `super_key`, `boot_menu`, `abi_note` and `portable_build`; CI runs the cases as three parallel jobs ([docs/graphics.md](docs/graphics.md), [docs/input.md](docs/input.md), [docs/compatibility.md](docs/compatibility.md)) | ✅ Done |
| **29** | Syscall compatibility: named error codes with Linux's numbers in every call (`kernel/nos_errno.h`); `SYS_CLOCK` (64-bit nanoseconds since boot) and `SYS_ICMP_ECHO` replace `SYS_UPTIME` and `SYS_PING`, which are obsolete until 1.0; every flag, mode, color and clock id checked; *since*/*status* for every call in `docs/syscalls.md`; the `compat` case, which runs programs of earlier releases on each new kernel, and `abicheck`, which every release stores; app directories `NAME.APP` with one ELF per architecture (`tools/mkapp.py`); selftest at 43 tests ([docs/syscalls.md](docs/syscalls.md), [docs/compatibility.md](docs/compatibility.md), [docs/sdk.md](docs/sdk.md)) | ✅ Done |
| **30** | Second pass of audit fixes: a crash in a program ends only that program, with a `[FAULT]` line, while the boot shell still takes the crash path into Safe Mode; FAT16 runs each operation whole under one sleeping, recursive lock, which closes the directory-sector race known since 0.22; the kernel's machine assumptions (page size, memory barriers on device rings, `uaddr_t` for user addresses) are explicit and every kernel C file passes the 64-bit checks of `portable_build`; a key pressed during the boot no longer leaves the PS/2 keyboard dead; selftest at 45 tests, new case `kbd_early` ([docs/scheduler.md](docs/scheduler.md), [docs/filesystem.md](docs/filesystem.md), [docs/compatibility.md](docs/compatibility.md)) | ✅ Done |
| **31** | General polish: floating point for programs (x87, and SSE where the CPU has it, saved per process); a program starts with zeroed registers and EFLAGS 0x202 and gets `argc`, `argv` and an empty `envp`; `SYS_SEEK` and `nos_seek()`; the shell commands `rm`, `rmdir`, `cp` and `mv`, several commands on one line with `;`, and error messages in one plain sentence; the boot time on serial; a PS/2 mouse driver next to the USB one; `exec()` no longer loses the pid of a program that exits at once; selftest at 48 tests, new cases `shell_files` and `ps2_mouse` ([docs/sdk.md](docs/sdk.md), [docs/shell.md](docs/shell.md), [docs/input.md](docs/input.md), [docs/scheduler.md](docs/scheduler.md)) | ✅ Done |
| **32** | FAT32 and an installer: the FAT driver mounts FAT16 and FAT32 (picked from the cluster count), with the root as a cluster chain, FSInfo and only the changed FAT sectors written; the volume is found at sector 0 or in the first FAT partition of an MBR; `run install` writes GRUB's `boot.img` and `core.img`, one FAT32 partition the kernel formats itself, the kernel, the ramfs and the GRUB menu, so the disk boots alone, and refuses a disk in use or with data; system calls 46 to 49 for disk information, raw I/O, formatting and the boot payload; selftest at 49 tests, new cases `fat32` and `installer` ([docs/filesystem.md](docs/filesystem.md), [docs/install.md](docs/install.md)) | ✅ Done |
| **33** | The test suite outside QEMU: a Bochs driver for the harness (`make test-bochs`, `--driver bochs`, a CI job on every branch, `make test-stable DRIVER=bochs` on `stable`) that reads the screen from the RFB display, types through it and reports what Bochs lacks as SKIP; case `driver_check` proves on each driver that a failure is seen as one; Bochs found two bugs, both fixed with a case: a spurious IRQ 7 or 15 crashed the kernel (case `spurious_irq`), and a VGA without VBE gave a black screen; VirtualBox waits for a host with hardware virtualization ([docs/testing.md](docs/testing.md), [docs/arch.md](docs/arch.md)) | ✅ Done |
| **34** | DOOM runs: the doomgeneric engine with a machine layer on libnos (`run doom`, you bring the WAD; no sound); a C library for programs (`FILE`, `malloc`, strings, `%f`); system calls 50 and 51 to reserve memory and to sleep; while a program has the screen it alone reads the keyboard; a ramfs over about 650 KB is no longer corrupted at boot; selftest at 51 tests, new case `doom` ([docs/doom.md](docs/doom.md), [docs/sdk.md](docs/sdk.md), [docs/memory.md](docs/memory.md)) | ✅ Done |

For the planned Phase 35, see **[ROADMAP.md](ROADMAP.md)**.

## Documentation

Detailed, per-system documentation lives under `docs/`:

- [docs/kernel.md](docs/kernel.md) — kernel base (boot, GDT/IDT/PIC/PIT, keyboard) and program loading (Multiboot2, ramfs, ELF loader, `exec()`)
- [docs/memory.md](docs/memory.md) — PMM (with the per-page reference count), VMM, kernel heap, copy-on-write `fork()`
- [docs/scheduler.md](docs/scheduler.md) — process table, scheduler, `fork()`, real `waitpid`
- [docs/syscalls.md](docs/syscalls.md) — full syscall table (number, signature, description)
- [docs/filesystem.md](docs/filesystem.md) — ATA PIO driver, FAT16 and FAT32, partitioned disks, VFS
- [docs/install.md](docs/install.md) — the installer: `run install` puts the system on a disk that boots without the ISO
- [docs/pipes.md](docs/pipes.md) — in-kernel pipes, `SYS_EXEC_PIPE`, the shell's `cmd1 | cmd2`
- [docs/hal.md](docs/hal.md) — hardware abstraction layer (console, input, block I/O, power, boot memory map)
- [docs/arch.md](docs/arch.md) — what is specific to x86 (`arch/x86/`), the neutral interfaces in `include/arch/`, and how a port is added
- [docs/compatibility.md](docs/compatibility.md) — long-term compatibility plan: what the ABI promises from 1.0, the rules that apply now, the ports, and what other systems ran into
- [docs/safemode.md](docs/safemode.md) — Safe Mode: boot failure counter, config sector, text UI, restricted shell, previous-release entry, and the crash handler
- [docs/security.md](docs/security.md) — userland pointer validation, Phase 14 bug history
- [docs/pci.md](docs/pci.md) — PCI bus enumeration
- [docs/network.md](docs/network.md) — e1000 driver, ARP, IPv4, ICMP and `ping`
- [docs/ahci.md](docs/ahci.md) — AHCI (SATA) disk driver, the HAL's choice between IDE and AHCI
- [docs/usb.md](docs/usb.md) — xHCI controller, USB keyboard and mouse
- [docs/input.md](docs/input.md) — Deflection, the input queue every keyboard and mouse feeds, and the Super key
- [docs/graphics.md](docs/graphics.md) — Cathode (the framebuffer console), the framebuffer syscalls and Raster, the launcher
- [docs/shell.md](docs/shell.md) — interactive shell and commands
- [docs/testing.md](docs/testing.md) — `run selftest`, the automated regression suite, and the headless QEMU harness (`make test`)
- [docs/quickstart.md](docs/quickstart.md) — just run a release in QEMU, without compiling anything
- [docs/doom.md](docs/doom.md) — the DOOM port: putting a WAD on the disk, keys, how it is built
- [docs/sdk.md](docs/sdk.md) — Anode, the SDK: writing your own BooleOS program (template, build, run without rebuilding the ISO, libnos and printf)
- [docs/setup.md](docs/setup.md) — building from source (developers): toolchain, Docker, make targets, debugging

[PROGRESS.md](PROGRESS.md) (not end-user documentation) carries cross-session working
memory: non-obvious architecture decisions and known technical debt.

## Structure

```
.github/workflows/test.yml   CI: `make test` on `nightly` and `current`, `make test-stable` on `stable`
arch/x86/             everything specific to x86 32-bit (Phase 27-B, see docs/arch.md)
  boot/boot.asm       Multiboot2 header + _start
  boot/linker.ld      Memory layout (kernel @ 0x100000)
  include/            arch_cpu.h, arch_io.h, arch_context.h: the x86 side of include/arch/
  gdt.c/h, gdt_flush.asm  Global Descriptor Table
  tss.c/h             Task State Segment
  idt.c/h             Interrupt Descriptor Table + exception handler
  isr.asm             Exception stubs, IRQ stubs and the syscall gate (isr128)
  pic.c/h             8259 PIC
  pit.c               PIT 100 Hz tick source
  interrupts.c        arch_irq_install() and the boot steps (GDT, PIC, IDT)
  context.c           kernel stacks for new and forked processes, user entry
  context_switch.asm  ESP context switch
  usermode.asm/h      jump_to_usermode
  vmm.c               paging: Virtual Memory Manager (vmm_cow_break(), vmm_share_user_cow())
  boot_info.c         Multiboot2 side of the HAL's boot information
  multiboot2.h        Multiboot2 tag parser
  cpu.c               cpu_force_reset()
  fpu.c               x87/SSE state per process (fxsave/fxrstor), docs/scheduler.md
include/arch/         architecture-neutral interfaces: cpu.h, io.h, interrupts.h, timer.h, context.h
kernel/
  main.c              kmain: initialization and the scheduler loop
  version.h           Single source of truth for the version string
  timer.c             tick count, sleeping and preemption (the PIT is in arch/x86)
  keyboard.c          PS/2 keyboard (scan codes to key codes)
  input.c/h           Deflection input queue (all keyboards and mice) — see docs/input.md
  input_event.h       input_event_t and key codes, shared with userland
  launcher.c/h        the Super key: opens Raster over whatever runs (docs/input.md)
  abi.h, abi_note.h   compile-time checks of ABI structures; the ABI version programs carry (docs/compatibility.md)
  fb_info.h           fb_info_t and fb_rect_t, shared with userland (docs/graphics.md)
  serial.c/h          Serial driver (mirrors VGA output)
  power.c/h           power_reboot() / power_shutdown()
  hal.c/h             Hardware abstraction layer (console/input/block/boot info) — see docs/hal.md
  bootcfg.c/h         boot config sector (LBA 1, key=value) — see docs/safemode.md
  crashdump.c/h       the crash path: save the crash record, reset — see docs/safemode.md
  messages.c/h        msg(ID): central table of kernel output text — see docs/hal.md
  pipe.c/h            Inter-process pipes (fixed pool)
  process.c/h         Process table + process_fork()
  scheduler.c/h       Round-robin scheduler, preempted by the timer (IRQ0)
  syscall.c/h         Syscall dispatcher
  ramfs.c/h           Flat ramfs (find by name)
  elf.c/h             ELF32 loader
  exec.c/h            exec(): ramfs → ELF → spawn
  drivers/
    vga.c             VGA text driver, and the console on the framebuffer through Cathode
    cathode.c/h       framebuffer drawing: pixels, rectangles, glyphs (docs/graphics.md)
    font.h, font_data.c  BooleOS 5x8 font (font_data.c is generated by tools/gen_font.py)
    ata.c/h           ATA PIO driver (LBA28, IRQ14/15-driven waits + exclusion gate)
    pci.c/h           PCI config space access (ports 0xCF8/0xCFC) + bus enumeration
    ahci.c/h          AHCI (SATA) disk driver: polling, static buffers — see docs/ahci.md
    e1000.c/h         Intel e1000 NIC: MMIO, RX/TX rings, polling — see docs/network.md
    xhci.c/h          xHCI USB controller: enumeration, event ring polled from the timer — see docs/usb.md
    usb_hid.c/h       USB boot keyboard and mouse reports to input events
    ps2_mouse.c/h     PS/2 mouse on the i8042 second port, IRQ 12 — see docs/input.md
  net/
    net.c/h           addressing, checksum, net_service() (runs from the idle loop)
    arp.c/h           ARP cache, who-has, responder
    ip.c/h            IPv4 receive checks, next hop, send
    icmp.c/h          echo reply, the ping state machine (SYS_PING)
  fs/
    fat16.c/h         FAT16 and FAT32 read/write over the HAL's block device
    fat_format.c/h    writes an empty FAT32 volume (the installer, docs/install.md)
    volume.c/h        where the FAT volume starts: sector 0 or an MBR partition
    vfs.c/h           ramfs + FAT16 dispatcher
  memory/
    pmm.c             Physical Memory Manager (per-page reference count)
    vmm.h             Virtual Memory Manager interface (the code is arch/x86/vmm.c)
    heap.c            kmalloc/kfree
user/
  lib/messages.c/h    msg(ID): userland output-text table (shell, edit, cat) — see docs/hal.md
  lib/nosstdio.c      printf family (printf/sprintf/snprintf/vsnprintf), linked only into programs that use it — see docs/sdk.md
  lib/arch/<arch>/    nos_arch.h: the machine code libnos needs (the syscall instruction), one directory per architecture
  lib/booleos.c/h      Syscall wrapper library (libnos, "nos_*") — one thin wrapper per syscall, see docs/kernel.md
  init.c              simple user process: nos_write + nos_exit
  spintest.c          process without yield: validates IRQ0 preemption
  shell.c             interactive shell (commands, pipes, redirection, `;`): see docs/shell.md
  edit.c              text editor: opens/creates/saves files on FAT16
  cat.c               prints a file, or copies stdin to stdout (pipe sink)
  inputmon.c          prints keyboard and mouse events until Esc (docs/input.md)
  raster.c, raster.apps  Raster, the graphical launcher, and its built-in tile list (docs/graphics.md)
  bigmem.c            helper of the selftest: a 12 MB program that runs above the 8 MB mark
  bigprog.c           a 5 MB program for the bigprog test case (not in the ramfs; tools/gen_bigprog_data.py makes its data)
  forktest.c          calls fork(), prints the parent/child paths and PIDs
  selftest.c          automated regression suite ("run selftest") — see docs/testing.md
  install.c           the installer: puts BooleOS on a blank disk with GRUB (docs/install.md)
  link.ld             user linker script (entry @ 0x01000000)
  Makefile            builds libnos and links every program above against it
tools/
  make_release.sh     builds the release zip (ISO + clean disk + README.txt) for `make test-stable` and the GitHub Release
  release_readme.txt  README.txt of the release zip (template)
  verify_release.sh   checks a published tag and Release (`tools/verify_release.sh vX.Y.Z`)
  ci_test.sh          the CI steps (apt packages, then `make test`, or `make test-stable` on `stable`), also runnable by hand in the cross-compiler image — see docs/testing.md
  prev/               snapshot of the previous release (kernel + ramfs) for the GRUB "previous release" entry, refreshed by `make snapshot`
  Makefile            Build system (i686-elf-gcc + NASM + grub2-mkrescue), `disk`, `run`, `run-net`, `run-reboot-test`, `inject`, `test` targets
  test/               headless QEMU test harness (`make test`): qemu_driver.py, netpkt.py, run.py, cases/ — see docs/testing.md
  grub.cfg.in         GRUB configuration template (version substituted at build time from kernel/version.h → build/grub.cfg)
  make_disk.sh        generates build/disk.img (FAT16, 32 MB) if it doesn't already exist
  font/, gen_font.py  the 5x8 font as text, and the script that turns it into kernel/drivers/font_data.c
  test_elf_load.c     host-side test of kernel/elf.c (make test-elf) — see docs/testing.md
  test_input_queue.c  host-side test of kernel/input.c (make test-input) — see docs/testing.md
user/doom/            DOOM: the doomgeneric engine and the BooleOS machine layer — see docs/doom.md
sdk/                  SDK for writing programs from outside the kernel tree: hello.c template + Makefile — see docs/sdk.md
build/                Build artifacts (git-ignored) — includes disk.img (persists across builds)
docs/                 Per-system technical documentation (see "Documentation" above)
```

## Build

```bash
cd tools
make          # generates build/booleos.iso and build/disk.img (only creates the disk if it doesn't exist)
make disk     # forces creation of build/disk.img on its own
make run      # launches in QEMU with the disk attached (-drive ...,if=ide); keeps -no-reboot (post-mortem state on a triple fault)
make run-reboot-test   # same, but without -no-reboot, so the shell's `reboot` really restarts the guest
make run-net    # `make run` plus an explicit e1000 on a user-mode backend and a packet dump in build/net.pcap
make test       # headless QEMU test harness (every case in tools/test/cases/), builds into build-test/ and never touches build/ (docs/testing.md)
make test-stable # the release gate: builds the release zip and tests it (BIOS and UEFI boot, 300 boots, Safe Mode, previous release, release checklist); docs/testing.md
make test-fast  # same with -icount: quick iteration only, not faithful, never a "done"
make test-elf   # host-side test of the kernel's ELF loader on every built user program
make snapshot   # records the current build in tools/prev/ as the "previous release" GRUB entry (run by hand after tagging a release)
make inject FILE=path/to/file [NAME=name.ext]   # copies a file (e.g. a .elf) into build/disk.img with mcopy, no ISO rebuild (host-side only; no ISO rebuild needed since `exec()` from FAT16 works, Phase 19)
make clean    # cleans build/ (⚠ also deletes disk.img — persisted data is lost)
```

**Dependencies:** `i686-elf-gcc`, `i686-elf-ld`, `nasm`, `grub2-mkrescue`, `qemu-system-x86_64`, `mkfs.vfat`/`mcopy` (`dosfstools`/`mtools` packages, used by `tools/make_disk.sh`)

**Just want to run it?** No compiler needed: download the zip from a [release](https://github.com/BooleSystems/BooleOS/releases) and follow [docs/quickstart.md](docs/quickstart.md).

**Want to build or contribute?** See [docs/setup.md](docs/setup.md) for the toolchain, Docker build and debugging.

## Technical specs

- Architecture: x86 32-bit (i686)
- Language: C99 + NASM
- Boot: Multiboot2 via GRUB2
- Toolchain: i686-elf-gcc, i686-elf-ld, NASM

## License

From 0.25.0 on: kernel and tools under **GPL-3.0-or-later**, with a system call exception (a program that only uses the syscalls does not have to be GPL), the libraries programs link against (`user/lib/`) under **MIT** (from 0.27.0; 0.25.0 and 0.26.0 had them under LGPL-3.0-or-later), and the SDK template (`sdk/`) under MIT. Up to and including 0.24.2 BooleOS was MIT, and those releases stay MIT. Overview in [LICENSE](LICENSE), full texts in `COPYING` and `LICENSES/`.
