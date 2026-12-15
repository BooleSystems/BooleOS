# Writing a BooleOS app

This guide is for someone who wants to write a program for BooleOS 1.x and
have it keep working. It walks through the setup, a first program, what a
program may use, how to ship it, and what BooleOS promises in return. The
reference for each library function is [sdk.md](sdk.md), and for each system
call [syscalls.md](syscalls.md).

## The promise

The interface between programs and the kernel was reviewed and set to ABI
1.0 ([abi-review-1.0.md](abi-review-1.0.md)). **During the release
candidates (`v1.0.0-rc.N`) it is a candidate:** if testing them shows a
problem, it may still change, and a program built against a release candidate
may need to be rebuilt. It is frozen for good at `v1.0.0`. From then on:

- **A program built for BooleOS 1.x (from `v1.0.0`) runs, unchanged, on
  every later 1.x release** of the same architecture (32-bit x86 today). Only a 2.0 may
  break that ([compatibility.md](compatibility.md), section 1).
- The promise covers what is written down: the system calls as
  [syscalls.md](syscalls.md) describes them (numbers, arguments, results,
  error codes, structure layouts), the program format the loader accepts,
  and the behavior a program can see that a `docs/*.md` file describes.
  Anything not written down is not promised.
- From `v1.0.0` a call is never changed in place. When one needs to change, it gets a new
  number and the old one keeps working, marked `obsolete` in the table.
- Every program carries a small note with the ABI version it was built for
  (you do nothing for it, libnos adds it). A program built for a newer ABI
  than the system's is refused ("needs a newer BooleOS"). A program built
  before 1.0 is refused with "recompile it": rebuilding it with the 1.0 SDK
  is all it needs.
- The programs stored in `tools/compat/` are run against every kernel in
  CI, so a break shows up before a release, not after.

## Set up

You need the BooleOS repository, the `i686-elf-gcc` cross-compiler, QEMU and
`mtools`. [setup.md](setup.md) installs them on Linux and Windows (WSL). Then
build the system once:

```
cd tools
make
```

From here you can change and run a program without rebuilding the ISO.

## A first program

`sdk/hello.c` is the template:

```c
#include "booleos.h"

void _start(int argc, char **argv, char **envp) {
    printf("Hello from BooleOS!\n");
    for (int i = 1; i < argc; i++) printf("  argument: %s\n", argv[i]);
    nos_exit(0);
}
```

Build it, put it on the disk and start BooleOS:

```
cd sdk
make                    # build/hello.bapp
make inject PROG=hello  # copies it to the disk as hello.bapp
cd ../tools
make run
```

At the prompt, `run hello.bapp one two`. The prompt comes back when the
program ends, and Ctrl+C ends it early unless the program reads the keyboard
itself. Close QEMU before injecting again.

Programs are `.bapp` files (an ELF executable inside). The entry point is
`_start`, and a program ends with `nos_exit()` or `exit()`: `_start` has
nowhere to return to. "Starting a program" in [sdk.md](sdk.md) lists the
exact start state.

## Name, version and needs

One line in any source file names the program and says what it needs:

```c
NOS_APP_INFO("Notes", "1.2", NOS_REQ_SCREEN);
```

`NOS_REQ_SCREEN` asks for a graphical screen and `NOS_REQ_SSE2` for SSE2.
Without them a program starts anywhere; with them, `run` refuses it with a
clear line on a machine that lacks them, instead of letting it fail halfway.

## What a program may use

A program reaches the kernel only through libnos (`booleos.h`) and the small
C library on top of it (`<stdio.h>`, `<stdlib.h>`, `<string.h>` and a few
more, listed in [sdk.md](sdk.md), "The C library"). There is no assembly in
a program and no raw system call: that is what lets the same source build
for the ports that come after 1.0.

For each job, the calls to use:

| To | Use |
|---|---|
| print and read text | `printf`, `nos_write`, `nos_read` (fd 1 is the screen, fd 0 the keyboard) |
| read keys and the mouse as events | `nos_input_event` ([input.md](input.md)) |
| draw | `nos_fb_info`, `nos_fb_take`, `nos_fb_blit` ([graphics.md](graphics.md)) |
| files | `fopen` and friends, or `nos_open`, `nos_create`, `nos_read`, `nos_write`, `nos_seek`, `nos_close` |
| directories | `nos_dir_read`, `nos_stat`, `nos_mkdir`, `nos_rmdir`, `nos_chdir`, `nos_getcwd` |
| delete or rename | `nos_unlink`, `nos_rename` (`remove`, `rename` in C) |
| start another program | `nos_spawn` (arguments and standard fds), then `nos_wait_status` for how it ended |
| memory | `malloc` and `free`, which share one block from `nos_mem_reserve` |
| time | `nos_clock` (nanoseconds, 64-bit) and `nos_sleep` (milliseconds) |
| the machine | `nos_sysinfo` (memory and processes) |

Some calls exist but a new program should not use them:

- **Obsolete:** `nos_meminfo` (use `nos_sysinfo`). An obsolete call keeps
  working; it only has a better replacement.
- **For people, not programs:** `nos_ps`, `nos_readdir`, `nos_pci_list` and
  `nos_usb_list` print a listing on the screen. Their text may change; read
  `nos_dir_read` instead of parsing `nos_readdir`.
- **For tests:** `nos_pageref`, `nos_syscall` and `nos_debug_fault` are
  outside the promise.
- **Removed at 1.0:** `nos_uptime` and `nos_ping` are gone. Use `nos_clock`
  and `nos_icmp_echo`.

A call that fails returns a negative code from `nos_errno.h`
(`-NOS_ENOENT`, `-NOS_EBUSY`, ...). Test with `< 0`. The C functions set
`errno` the usual way.

## Write it so it ports

The promise is per architecture. A program built for 32-bit x86 keeps
running there, and its source builds for a later port if it follows a few
rules ([compatibility.md](compatibility.md), section 3):

- no assembly and no `int 0x80` of your own;
- fixed-width types (`uint32_t`, `uint64_t`) in anything written to a file
  or shared with another program, never `long` or a pointer stored in an
  integer;
- times, sizes and file positions in 64 bits;
- nothing that depends on `char` being signed.

## Ship it

A single `.bapp` is enough for one architecture. To ship one download that
can carry the builds of later ports too, make an app directory:

```
python3 tools/mkapp.py out notes 1.2 i686=sdk/build/notes.bapp
```

writes `out/NOTES.APP/` (the name is up to 8 characters) with `I686.BAPP` and a `MANIFEST` (name, version,
architectures, ABI). `run notes.app` loads the build for the machine it runs
on. The layout is in [compatibility.md](compatibility.md), "Apps with more
than one architecture".

To show it in Raster, the graphical launcher, add a line to `/apps.txt` on
the disk: `notes.app|Notes|my notes`. [graphics.md](graphics.md), section
Raster, has the format.

## Before you publish

- Built with the current SDK, so its note says ABI 1.0 or later.
- `NOS_APP_INFO` names it and lists what it needs.
- It uses no obsolete, printing-only or test call for its own logic.
- It ends with `nos_exit()` or `exit()`, and flushes files it wrote.
- It runs on a text screen too, or says `NOS_REQ_SCREEN`.
