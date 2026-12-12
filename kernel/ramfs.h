// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
#ifndef RAMFS_H
#define RAMFS_H

#include <stdint.h>

typedef struct {
    char     name[32];
    uint32_t offset;  /* byte offset from start of image */
    uint32_t size;    /* byte size of file data */
} ramfs_entry_t;

/* Image layout:
 *   [uint32_t num_entries]
 *   [ramfs_entry_t entries[num_entries]]
 *   [file data...]                        <- offsets are relative to image start
 */

extern uint8_t *ramfs_base;  /* pointer to the start of the ramfs image */

void ramfs_init(void *data, uint32_t size);
int  ramfs_find(const char *name, uint32_t *out_offset, uint32_t *out_size);
uint32_t             ramfs_count(void);          /* 0 when there is no ramfs */
const ramfs_entry_t *ramfs_entry(uint32_t i);    /* NULL past the end */
uint32_t ramfs_image_size(void);                 /* bytes of the whole image (SYS_BOOT_IMAGE), 0 when none */

#endif
