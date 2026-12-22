// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/fs/volume.c — where the FAT volume starts (see volume.h).

#include "volume.h"
#include "../hal.h"

static uint8_t  g_sec[512];
static int      g_known = 0;
static uint32_t g_base  = 0;
static uint32_t g_count = 0;   /* sectors the volume may use, 0 = unknown */

static uint32_t le16(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* A FAT boot sector, not an MBR: a jump at byte 0 and BPB fields that make
   sense. An MBR (GRUB's boot.img too) has zeros where the BPB would be, so
   its "bytes per sector" is 0. */
static int is_fat_boot_sector(const uint8_t *s) {
    if (s[0] != 0xEB && s[0] != 0xE9) return 0;
    if (le16(&s[11]) != 512) return 0;
    uint8_t spc = s[13];
    if (spc == 0 || (spc & (spc - 1)) != 0) return 0;
    if (le16(&s[14]) == 0) return 0;          /* reserved sectors */
    if (s[16] == 0 || s[16] > 2) return 0;     /* number of FATs */
    return 1;
}

int volume_is_fat_type(uint8_t type) {
    return type == 0x04 || type == 0x06 || type == 0x0E || type == 0x0B || type == 0x0C;
}

uint32_t volume_base(void) {
    if (g_known) return g_base;
    if (block_read_sector(0, g_sec) < 0) return 0;   /* not cached: try again later */
    g_base = 0;
    g_count = 0;
    if (!is_fat_boot_sector(g_sec) && g_sec[510] == 0x55 && g_sec[511] == 0xAA) {
        uint32_t starts[4], counts[4];
        int n = 0;
        for (int i = 0; i < 4; i++) {
            const uint8_t *e = &g_sec[446 + i * 16];
            uint32_t start = le32(&e[8]), count = le32(&e[12]);
            /* A partition that runs past the end of the disk (64-bit: the
               sum can pass 32 bits) is not used. 0 = disk size unknown. */
            uint64_t end = (uint64_t)start + count;
            uint32_t disk = block_sector_count();
            if (volume_is_fat_type(e[4]) && start != 0 && count != 0
                && end <= 0xFFFFFFFFull && (disk == 0 || end <= disk)) { counts[n] = count; starts[n++] = start; }
        }
        for (int i = 0; i < n; i++) {
            if (block_read_sector(starts[i], g_sec) < 0) continue;
            if (is_fat_boot_sector(g_sec)) { g_base = starts[i]; g_count = counts[i]; break; }
        }
    }
    g_known = 1;
    return g_base;
}

/* A partition ends where its table entry says; a whole-disk volume ends
   with the disk (0 when the disk size is unknown). */
uint32_t volume_sectors(void) {
    uint32_t base = volume_base();
    if (g_count) return g_count;
    uint32_t disk = block_sector_count();
    return disk > base ? disk - base : 0;
}

void volume_rescan(void) { g_known = 0; g_base = 0; g_count = 0; }
