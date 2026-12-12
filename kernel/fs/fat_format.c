// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/fs/fat_format.c - makes an empty FAT32 volume (see fat_format.h).
//
// The layout is the one mkfs.vfat and the Microsoft FAT specification give
// (32 reserved sectors, FSInfo at 1, the backup boot sector at 6, two FATs,
// the root directory in cluster 2), so other systems and fsck.vfat read the
// result. The FAT size uses the specification's formula, which may give a
// FAT a little larger than needed and never a smaller one.
#include "fat_format.h"
#include "../hal.h"
#include "../nos_errno.h"
#include "../timer.h"

#define RESERVED   32u
#define NUM_FATS   2u
#define FSINFO_LBA 1u
#define BACKUP_LBA 6u
#define MIN_CLUSTERS 65525u
#define MAX_SECTORS  (32u * 1024u * 1024u * 2u)   /* 32 GB */

static uint8_t g_buf[512];
static uint8_t g_label[11];       /* the volume label, for the root entry */

static void zero(void) { for (int i = 0; i < 512; i++) g_buf[i] = 0; }
static void put16(uint32_t off, uint32_t v) { g_buf[off] = (uint8_t)v; g_buf[off + 1] = (uint8_t)(v >> 8); }
static void put32(uint32_t off, uint32_t v) {
    put16(off, v & 0xFFFFu);
    put16(off + 2, v >> 16);
}

static uint32_t cluster_sectors(uint32_t sectors) {
    if (sectors <= 532480u)    return 1;    /* 260 MB: 512-byte clusters */
    if (sectors <= 16777216u)  return 8;    /* 8 GB: 4 KB */
    if (sectors <= 33554432u)  return 16;   /* 16 GB: 8 KB */
    return 32;                               /* 32 GB: 16 KB */
}

static void boot_sector(uint32_t start, uint32_t sectors, uint32_t spc,
                        uint32_t fat_size, const char *label) {
    zero();
    g_buf[0] = 0xEB; g_buf[1] = 0x58; g_buf[2] = 0x90;
    const char *oem = "BOOLEOS ";
    for (int i = 0; i < 8; i++) g_buf[3 + i] = (uint8_t)oem[i];
    put16(11, 512);
    g_buf[13] = (uint8_t)spc;
    put16(14, RESERVED);
    g_buf[16] = NUM_FATS;
    /* 17: root entries 0, 19: total16 0, 22: fat16 size 0 on FAT32 */
    g_buf[21] = 0xF8;                     /* fixed disk */
    put16(24, 63);                        /* sectors per track, heads: */
    put16(26, 255);                       /* only for old BIOS geometry */
    put32(28, start);                     /* hidden sectors before the volume */
    put32(32, sectors);
    put32(36, fat_size);
    /* 40: ext flags 0 (FATs mirrored), 42: version 0.0 */
    put32(44, 2);                         /* root directory cluster */
    put16(48, FSINFO_LBA);
    put16(50, BACKUP_LBA);
    g_buf[64] = 0x80;                     /* drive number */
    g_buf[66] = 0x29;                     /* extended boot signature */
    put32(67, 0xB0010000u ^ timer_get_ticks() ^ start);  /* volume id */
    int i = 0;
    for (; i < 11 && label && label[i]; i++) {
        char c = label[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        g_buf[71 + i] = (uint8_t)c;
    }
    if (i == 0) {
        const char *def = "BOOLEOS";
        for (; def[i]; i++) g_buf[71 + i] = (uint8_t)def[i];
    }
    for (; i < 11; i++) g_buf[71 + i] = ' ';
    for (int k = 0; k < 11; k++) g_label[k] = g_buf[71 + k];
    const char *fs = "FAT32   ";
    for (int k = 0; k < 8; k++) g_buf[82 + k] = (uint8_t)fs[k];
    /* No boot code: a BIOS that boots the volume itself gets a loop that
       halts instead of running zeros (the MBR's code boots GRUB). */
    g_buf[90] = 0xFA; g_buf[91] = 0xF4; g_buf[92] = 0xEB; g_buf[93] = 0xFD;  /* cli; hlt; jmp $-1 */
    g_buf[510] = 0x55; g_buf[511] = 0xAA;
}

static void fsinfo_sector(uint32_t free_clusters) {
    zero();
    put32(0, 0x41615252u);
    put32(484, 0x61417272u);
    put32(488, free_clusters);
    put32(492, 3);                        /* next free: cluster 2 is the root */
    put32(508, 0xAA550000u);
}

int fat_format32(uint32_t start, uint32_t sectors, const char *label) {
    if (sectors > MAX_SECTORS) return NOS_EINVAL;
    uint32_t spc = cluster_sectors(sectors);
    if (sectors <= RESERVED + 2) return NOS_EINVAL;
    /* Microsoft's FAT32 size formula: TmpVal2 = (256 * spc + NumFATs) / 2. */
    uint32_t tmp1 = sectors - RESERVED;
    uint32_t tmp2 = (256u * spc + NUM_FATS) / 2u;
    uint32_t fat_size = (tmp1 + tmp2 - 1u) / tmp2;
    uint32_t meta = RESERVED + NUM_FATS * fat_size;
    if (sectors <= meta + spc) return NOS_EINVAL;
    uint32_t clusters = (sectors - meta) / spc;
    if (clusters < MIN_CLUSTERS) return NOS_EINVAL;
    if (start > 0xFFFFFFFFu - sectors) return NOS_EINVAL;

    /* reserved area: zero, then boot sector + FSInfo and their backups */
    zero();
    for (uint32_t s = 0; s < RESERVED; s++)
        if (block_write_sector(start + s, g_buf) < 0) return NOS_EIO;
    boot_sector(start, sectors, spc, fat_size, label);
    if (block_write_sector(start, g_buf) < 0) return NOS_EIO;
    if (block_write_sector(start + BACKUP_LBA, g_buf) < 0) return NOS_EIO;
    fsinfo_sector(clusters - 1);
    if (block_write_sector(start + FSINFO_LBA, g_buf) < 0) return NOS_EIO;
    if (block_write_sector(start + BACKUP_LBA + 1, g_buf) < 0) return NOS_EIO;

    /* both FATs: entries 0 and 1 reserved, 2 = end of the root's chain */
    for (uint32_t f = 0; f < NUM_FATS; f++) {
        uint32_t base = start + RESERVED + f * fat_size;
        for (uint32_t s = 0; s < fat_size; s++) {
            zero();
            if (s == 0) {
                put32(0, 0x0FFFFFF8u);
                put32(4, 0x0FFFFFFFu);
                put32(8, 0x0FFFFFFFu);
            }
            if (block_write_sector(base + s, g_buf) < 0) return NOS_EIO;
        }
    }

    /* the root directory: one cluster holding only the volume label entry
       (attribute 0x08), the same name as the boot sector's, as mkfs.vfat
       writes it; fsck.vfat reports a boot sector label with no root entry */
    zero();
    for (int k = 0; k < 11; k++) g_buf[k] = g_label[k];
    g_buf[11] = 0x08;
    for (uint32_t s = 0; s < spc; s++) {
        if (block_write_sector(start + meta + s, g_buf) < 0) return NOS_EIO;
        if (s == 0) zero();
    }
    return 0;
}
