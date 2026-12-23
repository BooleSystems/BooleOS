// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/file_info.h - what SYS_STAT and SYS_DIR_READ tell a program
// about a file (0.35, ABI review A5). Shared with userland: fixed-size types
// only, part of the syscall interface.
//
// SYS_READDIR only prints a listing; these two give a program the same facts
// as data. The name field holds 255 bytes, so the long names the disk driver
// keeps since 0.35 fit whole.

#ifndef BOOLEOS_FILE_INFO_H
#define BOOLEOS_FILE_INFO_H

#include <stdint.h>
#include "abi.h"

/* nos_stat_t.type */
#define NOS_FILE_REGULAR 1
#define NOS_FILE_DIR     2

/* nos_stat_t.flags */
#define NOS_FILE_BOOT    1u   /* in the image the system booted from: read only, listed in "/" */

/* SYS_STAT(path, st). The program sets size; the kernel fills the rest.
   24 bytes. A size smaller than this structure is -EINVAL; a larger one is
   accepted, whatever it holds past the end, and only these fields are
   written; `size` comes back as the number of bytes written (R5, an output
   structure). */
typedef struct {
    uint32_t size;      /* in: sizeof(nos_stat_t) */
    uint32_t type;      /* out: NOS_FILE_REGULAR or NOS_FILE_DIR */
    uint32_t flags;     /* out: NOS_FILE_BOOT or 0 */
    uint32_t reserved;  /* out: 0 */
    uint64_t bytes;     /* out: file size in bytes; 0 for a directory */
} nos_stat_t;
ABI_SIZE(nos_stat_t, 24);
ABI_OFFSET(nos_stat_t, size, 0);
ABI_OFFSET(nos_stat_t, type, 4);
ABI_OFFSET(nos_stat_t, flags, 8);
ABI_OFFSET(nos_stat_t, bytes, 16);

#define NOS_NAME_MAX 255

/* SYS_DIR_READ(path, index, ent): the same fields as nos_stat_t, then the
   entry's name, NUL-terminated. 280 bytes. Same rule for size. */
typedef struct {
    uint32_t size;      /* in: sizeof(nos_dirent_t) */
    uint32_t type;
    uint32_t flags;
    uint32_t reserved;
    uint64_t bytes;
    char     name[NOS_NAME_MAX + 1];
} nos_dirent_t;
ABI_SIZE(nos_dirent_t, 280);
ABI_OFFSET(nos_dirent_t, bytes, 16);
ABI_OFFSET(nos_dirent_t, name, 24);

#endif
