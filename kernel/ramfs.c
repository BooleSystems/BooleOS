// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
#include "ramfs.h"

uint8_t               *ramfs_base    = 0;
static uint32_t        ramfs_size    = 0;
static uint32_t        ramfs_nfiles  = 0;
static ramfs_entry_t  *ramfs_entries = 0;

void ramfs_init(void *data, uint32_t size) {
    if (!data || size < sizeof(uint32_t))
        return;

    /* The table is read in place, so it has to sit where a uint32_t may
       sit. GRUB loads modules page-aligned; anything else is a broken
       image, and we keep no ramfs rather than read it crooked (R8). */
    if (((uintptr_t)data & (sizeof(uint32_t) - 1)) != 0)
        return;

    const uint8_t *b = (const uint8_t *)data;
    uint32_t n = (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
                 ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
    if (n > (size - sizeof(uint32_t)) / sizeof(ramfs_entry_t))
        return;   /* table runs past the image */

    ramfs_base    = (uint8_t *)data;
    ramfs_size    = size;
    ramfs_nfiles  = n;
    ramfs_entries = (ramfs_entry_t *)(void *)(ramfs_base + sizeof(uint32_t));
}

uint32_t ramfs_count(void) { return ramfs_base ? ramfs_nfiles : 0; }

const ramfs_entry_t *ramfs_entry(uint32_t i) {
    return (ramfs_base && i < ramfs_nfiles) ? &ramfs_entries[i] : (const ramfs_entry_t *)0;
}

int ramfs_find(const char *name, uint32_t *out_offset, uint32_t *out_size) {
    if (!ramfs_base || !name)
        return 0;

    for (uint32_t i = 0; i < ramfs_nfiles; i++) {
        ramfs_entry_t *e = &ramfs_entries[i];

        /* strcmp without libc */
        const char *a = name, *b = e->name;
        while (*a && *a == *b) { a++; b++; }
        if (*a != *b)
            continue;

        if (e->offset > ramfs_size || e->size > ramfs_size - e->offset)   /* not offset + size: it wraps */
            return 0;  /* corrupted entry */

        if (out_offset) *out_offset = e->offset;
        if (out_size)   *out_size   = e->size;
        return 1;
    }

    return 0;
}

uint32_t ramfs_image_size(void) { return ramfs_base ? ramfs_size : 0; }
