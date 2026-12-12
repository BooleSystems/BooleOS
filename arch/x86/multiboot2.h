// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
#ifndef MULTIBOOT2_H
#define MULTIBOOT2_H

#include <stdint.h>

/* MBI fixed header (comes right after the magic/info_addr passed to kmain) */
typedef struct {
    uint32_t total_size;
    uint32_t reserved;
} __attribute__((packed)) mb2_header_t;

/* Every tag starts with these two fields */
typedef struct {
    uint32_t type;
    uint32_t size;
} __attribute__((packed)) mb2_tag_t;

/* Tag type 3 — module loaded by GRUB */
#define MB2_TAG_MODULE 3
#define MB2_TAG_END    0

typedef struct {
    uint32_t type;      /* = 3 */
    uint32_t size;
    uint32_t mod_start; /* physical address */
    uint32_t mod_end;   /* physical address (exclusive) */
    char     cmdline[]; /* null-terminated module name/args */
} __attribute__((packed)) mb2_tag_module_t;

/* Tag type 1 — boot command line (the text after the kernel path in the GRUB entry) */
#define MB2_TAG_CMDLINE 1

typedef struct {
    uint32_t type;      /* = 1 */
    uint32_t size;
    char     string[];  /* null-terminated */
} __attribute__((packed)) mb2_tag_cmdline_t;

/* Tag type 6 — memory map */
#define MB2_TAG_MMAP 6

typedef struct {
    uint64_t base_addr;
    uint64_t length;
    uint32_t type;      /* 1 = available, 2 = reserved, 3 = ACPI reclaimable, 4 = ACPI NVS, 5 = bad */
    uint32_t reserved;
} __attribute__((packed)) mb2_mmap_entry_t;

typedef struct {
    uint32_t type;      /* = 6 */
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
    /* mb2_mmap_entry_t entries[] follow */
} __attribute__((packed)) mb2_tag_mmap_t;

/*
 * multiboot2_find_mmap - scan MBI tags for the memory map tag.
 *
 * Returns a pointer to the tag, or 0 if the bootloader gave none.
 */
static inline mb2_tag_mmap_t *multiboot2_find_mmap(void *mbi)
{
    mb2_header_t *hdr = (mb2_header_t *)mbi;
    uint8_t      *p   = (uint8_t *)mbi + sizeof(mb2_header_t);
    uint8_t      *end = (uint8_t *)mbi + hdr->total_size;

    while (p < end) {
        mb2_tag_t *tag = (mb2_tag_t *)p;

        if (tag->type == MB2_TAG_END)
            break;
        if (tag->type == MB2_TAG_MMAP)
            return (mb2_tag_mmap_t *)p;

        uint32_t aligned = (tag->size + 7) & ~7u;
        p += aligned ? aligned : 8;
    }
    return 0;
}

/*
 * multiboot2_find_cmdline - scan MBI tags for the boot command line.
 *
 * Returns a pointer to the tag, or 0 if the bootloader gave none.
 */
static inline mb2_tag_cmdline_t *multiboot2_find_cmdline(void *mbi)
{
    mb2_header_t *hdr = (mb2_header_t *)mbi;
    uint8_t      *p   = (uint8_t *)mbi + sizeof(mb2_header_t);
    uint8_t      *end = (uint8_t *)mbi + hdr->total_size;

    while (p < end) {
        mb2_tag_t *tag = (mb2_tag_t *)p;

        if (tag->type == MB2_TAG_END)
            break;
        if (tag->type == MB2_TAG_CMDLINE)
            return (mb2_tag_cmdline_t *)p;

        uint32_t aligned = (tag->size + 7) & ~7u;
        p += aligned ? aligned : 8;
    }
    return 0;
}

/*
 * multiboot2_find_module - scan MBI tags for the first module.
 *
 * mbi       : value of multiboot_info_addr passed to kmain (physical addr)
 * mod_start : out — physical start address of the module
 * mod_end   : out — physical end address of the module (exclusive)
 *
 * Returns 1 if a module was found, 0 otherwise.
 */
static inline int multiboot2_find_module(void *mbi,
                                         uint32_t *mod_start,
                                         uint32_t *mod_end)
{
    mb2_header_t *hdr = (mb2_header_t *)mbi;
    uint8_t      *p   = (uint8_t *)mbi + sizeof(mb2_header_t);
    uint8_t      *end = (uint8_t *)mbi + hdr->total_size;

    while (p < end) {
        mb2_tag_t *tag = (mb2_tag_t *)p;

        if (tag->type == MB2_TAG_END)
            break;

        if (tag->type == MB2_TAG_MODULE) {
            mb2_tag_module_t *m = (mb2_tag_module_t *)p;
            *mod_start = m->mod_start;
            *mod_end   = m->mod_end;
            return 1;
        }

        /* Tags are aligned to 8 bytes */
        uint32_t aligned = (tag->size + 7) & ~7u;
        p += aligned ? aligned : 8;
    }

    return 0;
}

/* Tag type 8 — framebuffer info (Phase 28-A). Present when GRUB set a video
   mode; framebuffer_type 0 = indexed, 1 = direct RGB, 2 = EGA text. */
#define MB2_TAG_FRAMEBUFFER 8

typedef struct {
    uint32_t type;      /* = 8 */
    uint32_t size;
    uint64_t addr;      /* physical address of the first pixel */
    uint32_t pitch;     /* bytes per row */
    uint32_t width;     /* pixels (characters for EGA text) */
    uint32_t height;
    uint8_t  bpp;
    uint8_t  fb_type;
    uint16_t reserved;
    /* for fb_type 1: */
    uint8_t  red_pos, red_size, green_pos, green_size, blue_pos, blue_size;
} __attribute__((packed)) mb2_tag_framebuffer_t;

static inline mb2_tag_framebuffer_t *multiboot2_find_framebuffer(void *mbi) {
    uint8_t *p   = (uint8_t *)mbi + sizeof(mb2_header_t);
    uint8_t *end = (uint8_t *)mbi + ((mb2_header_t *)mbi)->total_size;
    while (p < end) {
        mb2_tag_t *tag = (mb2_tag_t *)p;
        if (tag->type == MB2_TAG_END) break;
        if (tag->type == MB2_TAG_FRAMEBUFFER && tag->size >= sizeof(mb2_tag_framebuffer_t) - 6)
            return (mb2_tag_framebuffer_t *)p;
        uint32_t aligned = (tag->size + 7) & ~7u;
        p += aligned ? aligned : 8;
    }
    return 0;
}

#endif /* MULTIBOOT2_H */
