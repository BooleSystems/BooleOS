# Writing programs for BooleOS

The SDK is called **Anode**: the other pole of Cathode in the picture-tube names the project's parts use (Cathode draws the screen, Raster is the launcher, Deflection routes input, Balun runs BooleOS programs on another system), the side that receives what a program makes. It lives in this repository (`sdk/`, `user/lib/` and this guide). The ABI it targets is the 1.0 candidate, frozen for good at `v1.0.0`, so it can become a package of its own after 1.0 (see ROADMAP, "After 1.0: Anode"). For a walk through writing, shipping and keeping an app working, read [app-guide.md](app-guide.md) first.

This guide is for **writing a BooleOS program from the outside**: you do not need to know how the kernel works, only what a program looks like, how to build it, how to get it onto a disk and run it, and what the small user library offers. (For how the system itself is built, see [kernel.md](kernel.md), [syscalls.md](syscalls.md) and the other technical documents.)

## What you need

- The BooleOS repository and the `i686-elf-gcc` cross-compiler (see [setup.md](setup.md)), plus QEMU and `mtools` to run and to copy files into the disk image.
- A BooleOS ISO built once (`make` in `tools/`): after that you can iterate on a program **without rebuilding the ISO**.

## A program in 10 lines

`sdk/hello.c` is the template:

```c
#include "booleos.h"

void _start(void) {
    printf("Hello from BooleOS!\n");
    printf("  my pid is %u\n", nos_getpid());
    nos_exit(0);
}
```

The rules:

- The entry point is **`_start`**. There is no `main()` and no C runtime. From 0.31 `_start` can take `int argc, char **argv, char **envp` (see "Starting a program" below); `void _start(void)` keeps working.
- There is no full libc. Use the library that ships with the system (below): system-call wrappers (`nos_*`), a minimal `printf`, and from 0.34 a small C library with the usual headers ("The C library").
- The program **must end with `nos_exit()`**: `_start` has nowhere to return to.
- Memory comes from `malloc` and `free` in the C library (from 0.34), or fixed-size arrays. The stack is small (8 KB), so keep big buffers `static` or allocated.
- Programs are 32-bit x86 ELF executables linked at `0x01000000`; the `sdk/Makefile` produces exactly that, so you never deal with the format yourself.
- Every program built with libnos carries a small note with the BooleOS ABI version it was built for (since 0.28, `kernel/abi_note.h`). You do nothing for it: linking libnos adds it. A program built for a newer BooleOS is refused with "needs a newer BooleOS (ABI X.Y)"; from 1.0, a program built before 1.0 is refused with "recompile it" (docs/compatibility.md R10).
- A program that needs a graphical screen or SSE2 says so with one line in one of its source files, `NOS_APP_INFO("Name", "1.0", NOS_REQ_SCREEN);` (name up to 31 characters, version up to 15). It also gives the program's name and version. Without it a program on a text screen starts and its `fb_info` call fails; with it, `run` refuses it with "this program needs a graphical screen".

## Starting a program

From 0.31 (Phase 31, [compatibility.md](compatibility.md) R11) a program
starts in a defined state, and nothing else about it is promised:

- The kernel lays out the stack as if `_start(int argc, char **argv, char **envp)`
  had been called: `esp` points at a return address of 0, then `argc`, `argv`
  and `envp`, with `esp + 4` on a 16-byte boundary. `argv[0]` is the name the
  program was started by. The argument string given to `nos_exec()` is split
  at spaces and tabs, with no quoting, into `argv[1]` and on; at most 32
  arguments. `argv[argc]` is `NULL`. There is no environment yet: `envp[0]`
  is `NULL`.
- `nos_getarg()` still returns the whole argument string, unsplit. Each
  program has its own copy, so asking late no longer risks getting the
  argument of a program started after it.
- EFLAGS has only the interrupt flag set (the direction flag is clear), and
  `eax`, `ebx`, `ecx`, `edx`, `esi`, `edi` and `ebp` are zero.
- The x87 unit is in its `fninit` state and MXCSR is 0x1F80 (all SSE
  exceptions masked, round to nearest). Each program has its own floating
  point registers ([scheduler.md](scheduler.md) "Floating point").

```c
void _start(int argc, char **argv, char **envp) {
    for (int i = 0; i < argc; i++) printf("argv[%d] = %s\n", i, argv[i]);
    nos_exit(0);
}
```

## Build it

```
cd sdk
make                 # builds every *.c in this directory to build/<name>.bapp
make hello.bapp      # or just one
```

To write your own program, add `myprog.c` next to `hello.c` and run `make` again. The Makefile reuses the same compiler flags, linker script and library sources as the programs shipped with the system, so nothing needs to be copied or configured.

Write programs in plain C. They reach the kernel only through the functions of
`booleos.h`; there is no assembly in a program, so the same source will build
for every architecture BooleOS supports. The one file that knows the machine is
`user/lib/arch/<arch>/nos_arch.h` (the Makefile's `ARCH`, `x86` today), used by
libnos itself. The rules are in CLAUDE.md, "Portability rules".

## Run it without rebuilding the ISO

Put the program on the BooleOS disk (`build/disk.img` at the repository root) and run it from the shell:

```
cd sdk
make inject PROG=hello          # copies build/hello.bapp to the disk as hello.bapp
cd ../tools
make run                        # boots BooleOS with that disk (the ISO is not rebuilt)
```

then, at the BooleOS prompt:

```
> run hello.bapp
```

The edit-run loop is: change the `.c` file, `make inject PROG=...`, start QEMU, `run ...`. Notes:

- **Close QEMU before injecting**: do not modify the disk image while QEMU has it open.
- The disk keeps the file until you delete `build/disk.img` (`make clean` in `tools/` does), so you inject once per change, not once per run.
- File names can be long since 0.35 (up to 255 characters, docs/filesystem.md "Long names"): `my_long_program.bapp` is fine. Names are case-insensitive and keep the case they were made with. Before 0.35 only 8.3 names worked (8 characters, a dot, 3).
- A program on the disk can be run from any directory with a path (`run docs/hello.bapp`), relative to your current directory, like any file. Programs that ship inside the ISO (`shell`, `cat`, `edit`, ...) are looked up first and cannot be replaced by a file with the same name on the disk.
- `run` starts the program and waits for it to end before the prompt comes back (since 0.35); Ctrl+C ends it early unless the program reads the keyboard itself (docs/shell.md). `run prog &` starts it in the background and returns at once.
- `run prog a b` passes everything after the name as the program's arguments, split into `argv` (since 0.31). A program starts another one with `nos_spawn` (arguments and standard fds) and learns how it ended with `nos_wait_status`.
- A program file can be at most 16 MB, and code, data and `.bss` together must fit below the user stack at 32 MB (programs are linked at 16 MB). The kernel reads the whole file into its heap before loading it.

If the shell says `[EXEC] not found: name`, the file is not on the disk (or the name is wrong). `[EXEC] elf_load failed: name` means the file is not a valid BooleOS program (for example it was built with the wrong compiler or flags, or it is cut short).

## Ship it as an app

A single `.bapp` file is enough for a program that runs on 32-bit x86 only. To
ship one download that will also carry the builds of later ports, make an app
directory:

```
python3 tools/mkapp.py out hello 1.0 i686=sdk/build/hello.bapp
```

writes `out/HELLO.APP/` with `I686.BAPP` and a `MANIFEST`. Copy the directory to
the disk (`mcopy -s -i build/disk.img out/HELLO.APP ::/`) and `run hello.app`
loads the build for the machine it runs on. The layout is in
`docs/compatibility.md`, "Apps with more than one architecture".

## Put it in Raster

Raster, the graphical launcher, shows one tile per line of `/apps.txt` on
the disk, after its own list. Add a line with your program, a short label
and a description:

```
hello|hello|my first program
```

A fourth field gives the program arguments; `{.ext}` in it lets the user pick a file of the disk first ([graphics.md](graphics.md), Raster).

The next `raster` shows it. The format and the paging are in
`docs/graphics.md`, section Raster.

## The library (`sdk` programs include `booleos.h`)

The header `user/lib/booleos.h` is the reference; what each system call does is described in [syscalls.md](syscalls.md). In short:

**Process and time:** `nos_exit(code)`, `nos_getpid()`, `nos_yield()`, `nos_clock(NOS_CLOCK_MONOTONIC, &ns)` (nanoseconds since boot in a `uint64_t`, 0.29+; `nos_uptime()` was removed at 1.0), `nos_sleep(ms)`, `nos_fork()`, `nos_wait(pid)`, `nos_kill(pid)`, `nos_ps()`, `nos_sysinfo(&info)` (`nos_meminfo()` is obsolete since 1.0).

**Running other programs:** `nos_spawn(&req)` and `nos_spawn_simple(name, arg, in_fd, out_fd)` (arguments and standard fds), `nos_wait_status(pid, &status, flags)` (how it ended), `nos_exec(name, arg)`, `nos_exec_pipe(name, stdin_fd, stdout_fd)`, `nos_pipe(fds)`.

**Input and output:** `nos_write(fd, buf, len)` and `nos_read(fd, buf, len)` (fd 1 is the screen, fd 0 the keyboard), `nos_read_raw()`, `nos_set_raw_mode()`, `nos_kbd_flush()`, `nos_clear()`, `nos_gotoxy(col, row)`, `nos_setcolor(fg, bg)`.

**Files and directories:** `nos_open(name)`, `nos_create(name)`, `nos_close(fd)`, `nos_read`/`nos_write` on file descriptors, `nos_write_file(fd, buf, len)` (replace the whole file), `nos_readdir(path)` (prints a listing), `nos_chdir(path)`, `nos_mkdir(path)`, `nos_unlink(path)` (delete a file; fails if it is open anywhere), `nos_rmdir(path)` (delete an empty directory; fails if it is some process's cwd), `nos_getcwd(buf, len)`, `nos_stat(path, &st)` (whether a name is a file or a directory, and its size), `nos_dir_read(path, index, &ent)` (one directory entry at a time, for programs; `nos_readdir` prints for people), `nos_rename(old, new)` (move or rename a file or directory, 0.35; never replaces an existing name).

**Disk (0.32, for installers):** `nos_disk_info(&info)`, `nos_disk_io(&req)` (whole sectors by LBA, only while no volume is mounted), `nos_disk_format(&req)` (an empty FAT32 volume, then mounted), `nos_boot_image(offset, buf, len)` (the ramfs image the system booted with); the structures are in `kernel/disk_api.h`. `user/install.c` is the example.

**System:** `nos_getarg(buf, len)`, `nos_pci_list()`, `nos_pci_find(vendor, device)`, `nos_reboot()`, `nos_shutdown()`.

**Network:** `nos_icmp_echo(&req)` (one ping; `nos_echo_t` in `kernel/clock_ping.h`, 0.29+).

**Errors:** a call that fails returns a negative code from `nos_errno.h` (`-NOS_ENOENT`, `-NOS_EBADF`, ...), listed in [syscalls.md](syscalls.md#errors). Test with `< 0`, not `== -1`.

**64-bit math:** programs link libgcc (`-lgcc`, last on the link line, as `sdk/Makefile` does), so dividing a `uint64_t`, like the nanoseconds from `nos_clock()`, works. Floating point works from 0.31: `float` and `double` use the x87 unit by default, and the kernel saves it per process. Add `-msse2 -mfpmath=sse` to use SSE instead, on CPUs that have it ([compatibility.md](compatibility.md) R11). `printf` has `%f` from 0.34.

**Screen (framebuffer, 0.28+):** `nos_fb_info(&info)`, `nos_fb_take(1)` / `nos_fb_take(0)`, `nos_fb_blit(&rect, pixels)`. See [graphics.md](graphics.md).

**Tests only:** `nos_syscall(num, a, b, c)` (a raw system call with chosen arguments) and `nos_debug_fault(NOS_FAULT_DIVIDE | NOS_FAULT_BAD_ADDRESS | NOS_FAULT_PROTECTION)` (a CPU exception on purpose, for the crash handler) and `nos_debug_flags()` (the CPU flags register, for the start-state test) and `nos_debug_syscall_dirty(num, a, b, c)` (a raw call made with a null DS/ES and the direction flag set, for the entry-code test).

**Strings and memory** (standard names): `memcpy`, `memset`, `memmove`, `memcmp`, `strlen`, `strcmp`, `strncmp`, plus `nos_uitoa(value, buf, size)`.

### `printf` and friends

`printf`, `vprintf`, `sprintf`, `snprintf` and `vsnprintf` have the standard names and signatures, so code written for an ordinary libc usually compiles unchanged. `printf` writes to the screen (fd 1). Supported:

| Conversion | Meaning |
|---|---|
| `%d` `%i` | signed decimal |
| `%u` | unsigned decimal |
| `%x` `%X` | hexadecimal (lower / upper case) |
| `%c` | one character |
| `%s` | string (`(null)` for a null pointer) |
| `%p` | pointer, as `0x` and hex |
| `%%` | a literal `%` |

plus the flags `-` (left-justify), `0` (zero-pad), `+` and space (sign), a field width (digits or `*`), a precision (`.N` or `.*`: minimum digits for numbers, maximum characters for `%s`), and the length modifiers `h`, `hh` and `l`.

**Floating point:** `%f` from 0.34 (fixed notation, 6 decimals unless the precision says otherwise, 9 at most). **Not supported:** `%e`, `%g`, 64-bit integers (`%lld`), and the `#` flag. An unsupported conversion is printed literally instead of crashing. `snprintf` never writes more than `size` bytes (including the final NUL) and returns the length the full output would have had, as in C99. `sprintf` cannot know the size of your buffer; prefer `snprintf`. The library object is linked separately (the SDK Makefile does it for you), so a program that does not use `printf` does not pay for it.

## The C library

From 0.34 a program can be written against the usual headers: `<stdio.h>`, `<stdlib.h>`, `<string.h>`, `<strings.h>`, `<ctype.h>`, `<errno.h>`, `<math.h>` (`fabs` only), `<assert.h>` and `<sys/stat.h>` (`mkdir`). They live in `user/lib/include/`, the code in `user/lib/nos*.c` (MIT), built into `libnosc.a`; the SDK Makefile links it, and a program carries only the parts it uses. It has what porting the DOOM engine needs, not all of C.

- **Memory.** `malloc` divides the program's one block of `SYS_MEM_RESERVE`, taken at the first call: 16 MB, or half of it again and again on a small machine. `nos_heap_size()` changes the size before that. A program that uses `malloc` must not call `nos_mem_reserve()` itself.
- **Files.** `FILE` sits on the file system calls, with a 4 KB buffer per open file and at most 8 open. File names are what the FAT driver takes (long names since 0.35). Data still in the buffer is written by `fflush`, `fclose` and `exit`; `nos_exit()` and returning without them lose it.
- **`rename`** moves or renames a file or directory with `nos_rename`, without copying it, and replaces an existing file at the new name as C expects (`nos_rename` alone never replaces one).
- **`sscanf`** takes `%d %i %u %x %o %c %s` and a width, nothing else.
- **`system`** always returns -1.
