// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/wait_status.h - what SYS_WAIT_STATUS tells a program about
// a process that ended (0.35, ABI review A3). Shared with userland: fixed-size
// types only, part of the syscall interface.

#ifndef BOOLEOS_WAIT_STATUS_H
#define BOOLEOS_WAIT_STATUS_H

#include <stdint.h>
#include "abi.h"

/* How a process ended (nos_wait_status_t.how). */
#define NOS_END_EXIT    1   /* it called exit(code) */
#define NOS_END_KILLED  2   /* kill(), Ctrl+C, or its parent ended while it was being set up */
#define NOS_END_FAULT   3   /* a CPU fault (a bad pointer, a division by zero) stopped it */

/* SYS_WAIT_STATUS flags */
#define NOS_WAIT_NOHANG 1u  /* return 0 at once if the process is still running */
#define NOS_WAIT_CTRL_C 2u  /* while waiting, Ctrl+C on the keyboard ends the
                               process, unless it reads the keyboard itself
                               (then the Ctrl+C is its own to handle) */

/* The program sets size; the kernel fills the rest. 16 bytes. A size
   smaller than this structure is -EINVAL; a larger one (a later program)
   is accepted, whatever it holds past the end, and only these fields are
   written; `size` comes back as the number of bytes written (R5, an output
   structure). */
typedef struct {
    uint32_t size;   /* in: sizeof(nos_wait_status_t) */
    uint32_t pid;    /* out: the process that ended */
    uint32_t how;    /* out: NOS_END_EXIT, NOS_END_KILLED or NOS_END_FAULT */
    int32_t  code;   /* out: the value it gave exit(); 0 for any other end */
} nos_wait_status_t;
ABI_SIZE(nos_wait_status_t, 16);
ABI_OFFSET(nos_wait_status_t, size, 0);
ABI_OFFSET(nos_wait_status_t, pid, 4);
ABI_OFFSET(nos_wait_status_t, how, 8);
ABI_OFFSET(nos_wait_status_t, code, 12);

#endif
