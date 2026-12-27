# Kernel base and program loading

## Kernel base
- Boots via GRUB2 with a Multiboot2 header
- VGA text mode 80×25 with colors
- GDT with ring 0 and ring 3 segments (code + data)
- IDT with handlers for CPU exceptions (0–31), IRQs (32–33 timer/keyboard, 46–47 ATA primary/secondary), and the syscall gate (`int 0x80`, DPL=3)
- Remapped 8259 PIC (IRQs 0–15 → vectors 32–47)
- PIT configured at 100 Hz. If no IRQ 0 arrives after interrupts are on (a limit counted by the TSC), boot stops with a message instead of hanging at the first wait
- PS/2 keyboard driver (`kernel/keyboard.c`): translates scan code set 1, including the `E0` prefixed keys, to BooleOS key codes and pushes key down and key up events to the kernel input queue. Since Phase 26 the queue (`kernel/input.c`, [input.md](input.md)) tracks Ctrl, Shift and Caps Lock for every keyboard, builds the ASCII characters `SYS_READ` returns from two US-QWERTY tables, and keeps the PS/2-style raw codes `SYS_READ_RAW` returns, so a USB keyboard gives the same characters and raw codes.
- Serial driver (`kernel/serial.c/h`): `serial_init()` runs first in `kmain`, before VGA; `vga_putchar()` mirrors every character to serial automatically (see CLAUDE.md's debug-instrumentation rules — never write to serial manually after a call that already goes through `vga_puts()`/`vga_putchar()`, or output gets duplicated)
- Version string centralized in `kernel/version.h` (`BOOLEOS_VERSION`/`BOOLEOS_PHASE`/`BOOLEOS_PHASE_DESC`, plus the composed `BOOLEOS_BANNER`/`BOOLEOS_SHORT_BANNER`) — the boot banner (`kernel/main.c`), the userland shell's `fetch`/`uname` (`user/shell.c`, which includes this header directly since it's plain text macros with no kernel types), and the GRUB menu label (`tools/grub.cfg`, generated at build time from `tools/grub.cfg.in`) all read from this one place

## Program loading
- Multiboot2 tag parser (`multiboot2_find_module`)
- Flat ramfs: `[uint32_t n] [entry×n: name[32]+offset+size] [data...]`
- ELF32 loader `elf_load(cr3, data, size, &entry)`: validates the magic and header, then iterates `PT_LOAD`, allocates physical pages, maps them into the process's CR3 and copies the segments. The image comes from disk, so it is **not trusted**: the program header table and every segment's file data are checked against `size`, `p_filesz <= p_memsz`, segments must lie in `[0x00800000, 0x02000000)` (below is the kernel's identity map of the first 8 MB, above is where `exec()` puts the user stack), all in 64-bit arithmetic so a 32-bit field cannot wrap, and all headers are validated **before** anything is mapped
- `exec(name, cwd_cluster, start_blocked)`: finds the program with `vfs_open()` — the same lookup every file open uses (ramfs first, then FAT16 resolved against `cwd_cluster`; there is deliberately no second lookup loop in `exec()`) → for a ramfs program, loads straight from the image in memory; for a FAT16 program, reads the whole file from disk by its directory-entry size (at most `EXEC_MAX_FILE_SIZE`, 16 MB, which is also about what fits between the 16 MB link address and the user stack at 32 MB; the heap grows to hold the copy, see `docs/memory.md`) into a temporary `kmalloc` buffer, loads it and frees the buffer → checks the BooleOS ABI note with `elf_abi_check_req()` (since 0.28: a program built for a newer ABI, or since 0.35 one that needs a graphical screen or SSE2 the machine lacks, is refused before anything is mapped; one with no note or an older note runs with a serial-only warning until 1.0, see `docs/compatibility.md` R10) → creates a CR3 → `elf_load` → allocates a user stack → `scheduler_spawn_user`. So a program only has to be *on the disk*, not packed into the ISO: see [sdk.md](sdk.md). The system programs in the ramfs are looked up first, so a disk file cannot shadow one. A failed `exec()` frees the page directory and the pages it already mapped (`vmm_destroy_directory()`, Phase 23)
- `kmain` calls `exec("shell")` if GRUB passed a module; otherwise it boots without a user process

## User-space syscall library (libnos)

- **`user/lib/booleos.c/h`**: a small static library, one function per syscall in `kernel/syscall.h`, prefixed `nos_` (e.g. `nos_write`, `nos_open`, `nos_fork`, `nos_mkdir`). Every function is a thin wrapper — it does the `int $0x80` with the matching `SYS_*` number (included straight from `kernel/syscall.h`, not re-typed as magic numbers) and returns whatever the kernel put in `eax`. No added logic, no retries, no changed argument order — see the header comment in `booleos.h` and `docs/syscalls.md` for what each syscall actually does.
- **Why this exists:** before this library, every user program (`shell.c`, `edit.c`, `forktest.c`, `selftest.c`, `init.c`, `spintest.c`) had its own private copy of the same `int $0x80` wrapper functions, hand-written per file. Before v1.0.0 the syscall *interface* is still free to change (see ROADMAP.md's Phase 29, "syscall deprecation and compatibility strategy"), but changing how a syscall works *underneath* an unchanged interface used to still mean touching every program that called it. Now it means recompiling `lib/booleos.c` once — `user/Makefile` links every program against the same `$(BUILD)/lib/booleos.o`.
- **Two real (not purely cosmetic) differences from the wrappers this replaced**, found while unifying six independent copies:
  - `nos_write`/`nos_read` take an explicit `fd` argument. Every program's own `sys_write`/`sys_read` had `fd` hardcoded inline (`1` for write, `0` for read) even though the real `SYS_WRITE`/`SYS_READ` syscalls always took `(fd, buf, len)` — `edit.c`'s and `selftest.c`'s wrappers had already independently converged on exposing `fd` explicitly, so this standardizes on the form two of the four programs already used, not an invented one.
  - `nos_exec(name, arg)` replaces `shell.c`'s old two-function split (`sys_exec(name)` / `sys_exec_arg(name, arg)`) with the syscall's real 2-argument signature (`arg` may be `NULL`). This also fixes a latent bug: the old single-argument `sys_exec(name)` never constrained `ecx` in its inline asm, so the kernel's `sys_exec` read whatever garbage happened to be in `ecx` as the argument pointer — harmless in practice (an invalid address just makes `copy_user_str` fail silently), but not something a "thin wrapper" should have been doing.
- **Build wiring** (`user/Makefile`): `lib/booleos.c` compiles once to `$(BUILD)/lib/booleos.o`; every program's link line now includes that object alongside its own `.c` file (`link.ld`'s section rules are glob-based, so linking a second object needs no linker-script change).
- Adding a syscall wrapper for a *new* syscall means adding one function to `booleos.c`/`booleos.h` — no changes to any program that doesn't need the new syscall.

- **String/memory helpers** (`user/lib/booleos.c/h`): `memcpy`/`memset`/`memmove`/`memcmp`/`strlen`/`strcmp`/`strncmp` with the standard libc names and signatures on purpose, because GCC may itself emit calls to `memcpy`/`memset`/`memmove` (struct copies, loop-idiom recognition) and those calls must resolve; `memcpy`/`memset`/`memmove` use `rep movsb`/`rep stosb` rather than C loops so GCC can't turn the implementation into a call to itself. `nos_uitoa(value, buf, size)` formats an unsigned number. The per-program copies of `strlen`/`uitoa`/`strcmp` were removed.
- `nos_getcwd`, `nos_reboot`, `nos_shutdown`, `nos_pci_find` are the wrappers for `SYS_GETCWD` (30), `SYS_REBOOT` (31), `SYS_SHUTDOWN` (32), `SYS_PCI_FIND` (33).

## Exceptions: the crash handler (Phase 20)

An unhandled CPU exception is fatal (there is no per-process fault isolation yet). `exception_handler()` (`arch/x86/idt.c`) no longer just halts: with interrupts off it saves a crash record into the boot config sector through polling-only ATA I/O, prints the red screen, and resets the machine (8042 pulse, then a triple fault), after which Safe Mode shows the crash. If the record cannot be saved it halts with the screen readable instead. The full description, the record format and how to test it are in `docs/safemode.md`. Supporting pieces: `timer_poll_delay_ms()` (a delay that reads the PIT counter directly, usable with interrupts off) and `power_reboot_request()` (the reset pulse without the wait or the message).

## Power: reboot and shutdown (`kernel/power.c/h`)

- `power_reboot()`: waits (bounded) for the 8042 input buffer to empty, then writes `0xFE` to port `0x64` (pulses the CPU reset line). If the machine is still running afterwards it prints "reboot failed: keyboard-controller reset had no effect" and returns -1.
- `power_shutdown()`: finds the PIIX4 power-management function (8086:7113) with `pci_find_device()`, reads the PM I/O base from PCI config offset 0x40 (mask `0xFFC0`) and writes `0x2000` (SLP_EN, SLP_TYP 0 = S5 on QEMU) to `PM1a_CNT` (base + 4). Prints "shutdown not supported on this hardware" when the PIIX4 isn't in the PCI table.
- **Testing under QEMU:** `make run` passes `-no-reboot` and `-no-shutdown` (post-mortem state on a triple fault). `-no-reboot` turns a guest reset into a shutdown, so under `make run` `reboot` looks like `shutdown` (window "Stopped"). Use `make run-reboot-test` (no `-no-reboot`) to see a real reboot.

## Keyboard and console details (Phase 17)

- `SYS_READ_RAW` values carry a Shift bit (bit 9, next to Ctrl's bit 8), because the kernel consumes the Shift make/break scancodes itself; `user/edit.c` picks its own `sc_map_shift[]` table from it (deliberately a second copy of the kernel's shifted table — kernel and userland only share macros-only headers).
- Serial mirror of an erasing backspace: `vga_putchar('\b')` blanks the cell on screen, so its serial mirror sends `\b \b` (nothing if VGA erased nothing); a raw `\b` only moves a terminal's cursor left. `sys_read()` no longer echoes a backspace on an empty line, which used to blank the shell's own `> ` prompt.

## Using the ramfs

`tools/make_ramfs.py` (fully implemented, not a stub) builds the ramfs
image automatically as part of `make`/`make all` — nothing needs to be
done by hand at build time, and `grub.cfg.in` already has a permanent
`module2 /boot/ramfs.img` line for every boot entry.

To add a new user program to the ramfs (the same steps used to add
`user/selftest.c` — see `docs/testing.md`):

1. Write `user/<name>.c` (see `user/forktest.c` for a minimal example:
   `#include "lib/booleos.h"` for syscalls — no raw `int $0x80` needed —
   entry point `_start`).
2. Add a build rule for it to `user/Makefile` (a `$(BUILD)/<name>.bapp`
   target, and add that target to `all`'s dependency list).
3. In `tools/Makefile`: add a `<NAME>_ELF = $(BUILD)/user/<name>.bapp`
   variable, add it to `$(RAMFS_IMG)`'s prerequisite list, and add
   `<name>=$(<NAME>_ELF)` to the `make_ramfs.py` invocation's argument
   list.
4. `make clean && make` — the new program is now in `build/ramfs.img`
   and runnable from the shell via `run <name>`.

## Relevant files

```
arch/x86/             x86 32-bit code (boot, GDT/IDT/PIC/PIT/TSS, paging, context switch), see docs/arch.md
  boot/boot.asm       Multiboot2 header + _start
  boot/linker.ld      Memory layout (kernel @ 0x100000)
  idt.c, isr.asm      Interrupt Descriptor Table, exception handler, syscall gate (isr128)
  multiboot2.h        Multiboot2 tag parser
include/arch/         architecture-neutral interfaces the kernel includes instead
kernel/
  main.c              kmain: initialization and the scheduler loop
  version.h           Single source of truth for the version string
  serial.c/h          Serial driver (initialized before VGA; mirrored by vga_putchar())
  timer.c             tick count, sleeping and preemption
  keyboard.c          PS/2 keyboard (scan codes to key codes)
  input.c/h           Deflection input queue, see docs/input.md
  ramfs.c/h           Flat ramfs (find by name)
  elf.c/h             ELF32 loader, ABI note check (elf_abi_check)
  abi_note.h          BooleOS ABI note layout and loader policy
  exec.c/h            exec(): vfs_open() (ramfs, then FAT16) → ELF → spawn
  drivers/vga.c       VGA text driver
user/
  lib/booleos.c/h      Syscall wrapper library (libnos, "nos_*") — one thin wrapper per syscall
```

See also `docs/setup.md` (building from source: toolchain, Docker, make targets) and `docs/quickstart.md` (running a released build without compiling).
