// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
#ifndef FAT_FORMAT_H
#define FAT_FORMAT_H

#include <stdint.h>

/* Writes an empty FAT32 volume on sectors [start, start + sectors) of the
   disk (Phase 32-B, docs/filesystem.md "Formatting"): boot sector, FSInfo
   and their backups at 6 and 7, two FATs, an empty root directory in
   cluster 2. The other reserved sectors are zeroed, so sector 2 is free for
   the boot config. The cluster size follows the usual FAT32 table (512 bytes
   up to 260 MB, 4 KB up to 8 GB, 8 KB up to 16 GB, 16 KB up to 32 GB).
   label: up to 11 characters, uppercased; NULL or "" gives "BOOLEOS".
   Returns 0, or a positive NOS_E* code: NOS_EINVAL when the volume is too
   small for FAT32 (fewer than 65525 clusters) or bigger than 32 GB, NOS_EIO
   when a write failed. Does not mount anything; the caller does. */
int fat_format32(uint32_t start, uint32_t sectors, const char *label);

#endif
