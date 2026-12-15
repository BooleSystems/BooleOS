# BooleOS documentation

BooleOS is a 32-bit x86 (i686) kernel and userland in C99 and NASM. It boots through GRUB (Multiboot2), runs programs in ring 3 with their own address spaces and preempts them on a timer. Programs call the kernel through `int 0x80`.

To build it, see [setup.md](setup.md). To only run it, see [quickstart.md](quickstart.md). Version history is in [CHANGELOG.md](../CHANGELOG.md), and [PROGRESS.md](../PROGRESS.md) holds working notes on design decisions and known debt.

## By system

- [kernel.md](kernel.md) — kernel base (boot, GDT/IDT/PIC/PIT, keyboard) and program loading (Multiboot2, ramfs, ELF loader, `exec()`)
- [memory.md](memory.md) — PMM (with the per-page reference count), VMM, kernel heap, copy-on-write `fork()`
- [scheduler.md](scheduler.md) — process table, scheduler, `fork()`, real `waitpid`
- [syscalls.md](syscalls.md) — full syscall table (number, signature, description)
- [filesystem.md](filesystem.md) — ATA PIO driver, FAT16 and FAT32, partitioned disks, VFS
- [install.md](install.md) — the installer: `run install` puts the system on a disk that boots without the ISO
- [pipes.md](pipes.md) — in-kernel pipes, `SYS_EXEC_PIPE`, the shell's `cmd1 | cmd2`
- [hal.md](hal.md) — hardware abstraction layer (console, input, block I/O, power, boot memory map)
- [arch.md](arch.md) — what is specific to x86 (`arch/x86/`), the neutral interfaces in `include/arch/`, and how a port is added
- [compatibility.md](compatibility.md) — long-term compatibility plan: what the ABI promises from 1.0, the rules that apply now, the ports, and what other systems ran into
- [abi-review-1.0.md](abi-review-1.0.md) — the review of the ABI before the 1.0 freeze
- [safemode.md](safemode.md) — Safe Mode: boot failure counter, config sector, text UI, restricted shell, previous-release entry, and the crash handler
- [security.md](security.md) — userland pointer validation, Phase 14 bug history
- [pci.md](pci.md) — PCI bus enumeration
- [network.md](network.md) — e1000 driver, ARP, IPv4, ICMP and `ping`
- [ahci.md](ahci.md) — AHCI (SATA) disk driver, the HAL's choice between IDE and AHCI
- [usb.md](usb.md) — xHCI controller, USB keyboard and mouse
- [input.md](input.md) — Deflection, the input queue every keyboard and mouse feeds, and the Super key
- [graphics.md](graphics.md) — Cathode (the framebuffer console), the framebuffer syscalls and Raster, the launcher
- [shell.md](shell.md) — interactive shell and commands
- [testing.md](testing.md) — `run selftest`, the automated regression suite, and the headless QEMU harness (`make test`)
- [quickstart.md](quickstart.md) — just run a release in QEMU, without compiling anything
- [doom.md](doom.md) — the DOOM port: putting a WAD on the disk, keys, how it is built
- [app-guide.md](app-guide.md) — writing a BooleOS app: setup, a first program, which calls to use, shipping it, and what 1.0 promises
- [demo.md](demo.md) — the demo for the site's Try It: how it is made and how the page boots it
- [sdk.md](sdk.md) — Anode, the SDK: writing your own BooleOS program (template, build, run without rebuilding the ISO, libnos and printf)
- [setup.md](setup.md) — building from source (developers): toolchain, Docker, make targets, debugging

## Source layout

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
    icmp.c/h          echo reply, the ping state machine (SYS_ICMP_ECHO)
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
docs/                 per-system technical documentation (this folder)
```

