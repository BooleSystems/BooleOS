// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/disk_api.h - what the disk calls exchange with a program
// (Phase 32-B, the installer). Shared with userland, like clock_ping.h:
// fixed-size types only, part of the syscall interface.
//
// SYS_DISK_INFO(info)    what disk there is and whether a volume is mounted
// SYS_DISK_IO(req)       reads or writes whole 512-byte sectors of the disk
// SYS_DISK_FORMAT(req)   makes a FAT32 volume and mounts it
// SYS_BOOT_IMAGE(off, buf, len)  reads the ramfs image the system booted with
//
// Sector numbers are 64-bit from the start (docs/compatibility.md R8), even
// though the block layer takes 32-bit LBAs today; a request past 2^32 - 1
// is refused with -EINVAL. Every structure starts with size (R5) and has a
// reserved field that must be 0.

#ifndef DISK_API_H
#define DISK_API_H

#include <stdint.h>
#include "abi.h"

/* nos_disk_info_t.flags */
#define NOS_DISK_PRESENT  0x1u   /* there is a disk (IDE or AHCI) */
#define NOS_DISK_MOUNTED  0x2u   /* a FAT volume on it is mounted: writes through SYS_DISK_IO are refused */

typedef struct {
    uint32_t size;          /* in: sizeof(nos_disk_info_t) */
    uint32_t flags;         /* out: NOS_DISK_* */
    uint64_t sectors;       /* out: 512-byte sectors on the disk, 0 if unknown */
    uint64_t volume_start;  /* out: first sector of the mounted volume (0 on a disk with no partition table) */
    uint32_t fat_type;      /* out: 16 or 32 while mounted, else 0 */
    char     backend[8];    /* out: "ATA", "AHCI" or "none", 0-terminated */
    uint32_t reserved;      /* must be 0 */
} nos_disk_info_t;
ABI_SIZE(nos_disk_info_t, 40);
ABI_OFFSET(nos_disk_info_t, size, 0);
ABI_OFFSET(nos_disk_info_t, flags, 4);
ABI_OFFSET(nos_disk_info_t, sectors, 8);
ABI_OFFSET(nos_disk_info_t, volume_start, 16);
ABI_OFFSET(nos_disk_info_t, fat_type, 24);
ABI_OFFSET(nos_disk_info_t, backend, 28);
ABI_OFFSET(nos_disk_info_t, reserved, 36);

/* nos_disk_io_t.op */
#define NOS_DISK_READ   0u
#define NOS_DISK_WRITE  1u

#define NOS_DISK_IO_MAX 64u      /* sectors per call */

typedef struct {
    uint32_t size;      /* sizeof(nos_disk_io_t) */
    uint32_t op;        /* NOS_DISK_READ or NOS_DISK_WRITE */
    uint64_t lba;       /* first sector */
    uint64_t buf;       /* user address of count * 512 bytes */
    uint32_t count;     /* 1..NOS_DISK_IO_MAX */
    uint32_t reserved;  /* must be 0 */
} nos_disk_io_t;
ABI_SIZE(nos_disk_io_t, 32);
ABI_OFFSET(nos_disk_io_t, size, 0);
ABI_OFFSET(nos_disk_io_t, op, 4);
ABI_OFFSET(nos_disk_io_t, lba, 8);
ABI_OFFSET(nos_disk_io_t, buf, 16);
ABI_OFFSET(nos_disk_io_t, count, 24);
ABI_OFFSET(nos_disk_io_t, reserved, 28);

typedef struct {
    uint32_t size;      /* sizeof(nos_disk_format_t) */
    uint32_t flags;     /* must be 0 */
    uint64_t start;     /* first sector of the volume (the partition's start) */
    uint64_t sectors;   /* sectors in the volume */
    char     label[12]; /* volume label, up to 11 characters, 0-terminated; "" gives "BOOLEOS" */
    uint32_t reserved;  /* must be 0 */
} nos_disk_format_t;
ABI_SIZE(nos_disk_format_t, 40);
ABI_OFFSET(nos_disk_format_t, size, 0);
ABI_OFFSET(nos_disk_format_t, flags, 4);
ABI_OFFSET(nos_disk_format_t, start, 8);
ABI_OFFSET(nos_disk_format_t, sectors, 16);
ABI_OFFSET(nos_disk_format_t, label, 24);
ABI_OFFSET(nos_disk_format_t, reserved, 36);

#endif
