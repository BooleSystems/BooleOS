// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/nos_errno.h - the error codes system calls return (Phase 29,
// docs/compatibility.md R6, docs/syscalls.md "Errors"). Shared with
// userland, like fb_info.h: part of the syscall interface.
//
// A call that fails returns minus one of these codes, so every result from
// -4095 to -1 (as a 32-bit value, 0xFFFFF001 to 0xFFFFFFFF) is an error and
// anything else is a result. libnos returns the same value as an int32_t, so
// a program tests `r < 0` and compares -r with the names below.
//
// The numbers are those Linux uses for the same meaning, so a port of a
// program that knows errno needs no table. They freeze with the rest of the
// ABI at 1.0: a code keeps its number and its meaning, new codes may be
// added, and a call may return a new code only for a new kind of failure.

#ifndef NOS_ERRNO_H
#define NOS_ERRNO_H

#include <stdint.h>

#define NOS_EPERM          1   /* not allowed for this caller */
#define NOS_ENOENT         2   /* no such file, directory or program */
#define NOS_ESRCH          3   /* no such process */
#define NOS_EIO            5   /* the device failed (disk read or write) */
#define NOS_E2BIG          7   /* the argument of exec() is too long */
#define NOS_ENOEXEC        8   /* not a program this kernel can run (bad ELF, newer ABI, size) */
#define NOS_EBADF          9   /* not an open file descriptor, or not one for this call */
#define NOS_EAGAIN        11   /* nothing yet, or the process table is full: try again */
#define NOS_ENOMEM        12   /* no memory for it */
#define NOS_EFAULT        14   /* a pointer argument is not mapped user memory */
#define NOS_EBUSY         16   /* in use: open, someone's cwd, the screen is taken, a ping is running */
#define NOS_EEXIST        17   /* already exists as something else (a file where a directory was asked) */
#define NOS_ENODEV        19   /* the hardware is not there (no disk, no network card, no framebuffer) */
#define NOS_ENOTDIR       20   /* a path component is not a directory */
#define NOS_EISDIR        21   /* a directory where a file was asked */
#define NOS_EINVAL        22   /* an argument is out of range, or a flag or reserved field is not known */
#define NOS_EMFILE        24   /* the process has no free file descriptor */
#define NOS_ENOSPC        28   /* the disk or the directory is full */
#define NOS_ESPIPE        29   /* not a file with a position (a pipe, the keyboard or the screen) */
#define NOS_EROFS         30   /* a boot image file: it can be read, never changed, renamed or deleted */
#define NOS_EPIPE         32   /* a pipe with no read end left */
#define NOS_ERANGE        34   /* the buffer is too small for the result */
#define NOS_ENAMETOOLONG  36   /* a path or program name is too long */
#define NOS_ENOSYS        38   /* no such system call */
#define NOS_ENOTEMPTY     39   /* the directory is not empty */
#define NOS_ETIMEDOUT    110   /* no answer in time */
#define NOS_EHOSTUNREACH 113   /* no route to the host (no ARP answer) */

#define NOS_ERRNO_MAX   4095

/* Kernel side: the 32-bit value a call returns for error e. */
#define NOS_ERR(e)   ((uint32_t)-(int32_t)(e))

/* Any side: 1 if r (a raw 32-bit result) is an error. */
#define NOS_IS_ERR(r) ((uint32_t)(r) >= (uint32_t)-(int32_t)NOS_ERRNO_MAX)

#endif
