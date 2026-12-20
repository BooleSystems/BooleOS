// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/spawn.h - what a program gives SYS_SPAWN (0.35, ABI review
// A6). Shared with userland: fixed-size types only, part of the syscall
// interface.
//
// SYS_EXEC takes a name and one argument, SYS_EXEC_PIPE a name and two fds:
// three registers do not hold more. SYS_SPAWN takes one structure that can
// grow (R5) and holds both.

#ifndef BOOLEOS_SPAWN_H
#define BOOLEOS_SPAWN_H

#include <stdint.h>
#include "abi.h"

/* 40 bytes. size must be at least sizeof(nos_spawn_t); a larger one (a
   later program) is accepted and the rest ignored. Addresses are 64 bits
   so the structure is the same on a 64-bit port; on i686 the high half
   must be 0 (-EFAULT otherwise). */
typedef struct {
    uint32_t size;       /* sizeof(nos_spawn_t) */
    uint32_t flags;      /* must be 0 */
    uint64_t name;       /* user address of the program's name, as exec() takes it */
    uint64_t arg;        /* user address of its argument (getarg), or 0 for none; at most 255 bytes (USER_STR_MAX is 256 with the 0) */
    int32_t  stdin_fd;   /* one of the caller's fds the program reads as fd 0, or -1 for the keyboard */
    int32_t  stdout_fd;  /* one of the caller's fds the program writes as fd 1, or -1 for the screen */
    int32_t  stderr_fd;  /* -1, or the same as stdout_fd: fd 2 always goes where fd 1 goes today */
    uint32_t reserved;   /* must be 0 */
} nos_spawn_t;
ABI_SIZE(nos_spawn_t, 40);
ABI_OFFSET(nos_spawn_t, size, 0);
ABI_OFFSET(nos_spawn_t, flags, 4);
ABI_OFFSET(nos_spawn_t, name, 8);
ABI_OFFSET(nos_spawn_t, arg, 16);
ABI_OFFSET(nos_spawn_t, stdin_fd, 24);
ABI_OFFSET(nos_spawn_t, stdout_fd, 28);
ABI_OFFSET(nos_spawn_t, stderr_fd, 32);
ABI_OFFSET(nos_spawn_t, reserved, 36);

#endif
