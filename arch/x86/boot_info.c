// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/arch/x86/boot_info.c — the boot-information half of the HAL (hal.h)
// on x86: what GRUB passes through Multiboot2 (magic, info block, module,
// command line, memory map).

#include "hal.h"
#include "multiboot2.h"

#define MULTIBOOT2_BOOT_MAGIC 0x36d76289

/* PSE-36 (CPUID.1:EDX bit 17): a 4 MB page can point at a physical address
   up to 40 bits, without PAE. vmm_map_mmio64() maps a framebuffer above 4 GB
   with such pages. */
static int cpu_has_pse36(void) {
    uint32_t a = 1, b, c = 0, d;
    __asm__ volatile ("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    return (d >> 17) & 1u;
}

static uintptr_t g_boot_info = 0;   // 0 = not initialized / invalid
static uintptr_t g_info_addr = 0;   // where the bootloader left the block

/* GRUB puts its block wherever there is room: after a large ramfs module it
   can be above the 0-8 MB identity map, and the command line is still read
   after paging is on. So the block is copied here while paging is off. One
   that does not fit (none seen) is read in place. */
static uint64_t g_info_copy[32768 / sizeof(uint64_t)];   // 8-byte aligned

int hal_boot_init(uint32_t boot_magic, uintptr_t boot_info) {
    if (boot_magic != MULTIBOOT2_BOOT_MAGIC) {
        g_boot_info = 0;
        return -1;
    }
    g_boot_info = boot_info;
    g_info_addr = boot_info;
    uint32_t total = ((const mb2_header_t *)boot_info)->total_size;
    if (total <= sizeof(g_info_copy)) {
        const uint8_t *from = (const uint8_t *)boot_info;
        uint8_t *to = (uint8_t *)g_info_copy;
        for (uint32_t i = 0; i < total; i++) to[i] = from[i];
        g_boot_info = (uintptr_t)g_info_copy;
    }
    g_debug_boot = boot_has_flag("debug");   // needs g_boot_info, set just above
    return 0;
}

int boot_get_module(uint32_t *start, uint32_t *end) {
    if (!g_boot_info || !start || !end) return 0;
    return multiboot2_find_module((void *)g_boot_info, start, end);
}

int boot_get_info_region(uint32_t *addr, uint32_t *size) {
    if (!g_boot_info || !addr || !size) return 0;
    *addr = (uint32_t)g_info_addr;
    *size = ((const mb2_header_t *)g_boot_info)->total_size;
    return 1;
}

int boot_get_cmdline(char *out, int max) {
    if (!g_boot_info || !out || max <= 0) return -1;

    mb2_tag_cmdline_t *tag = multiboot2_find_cmdline((void *)g_boot_info);
    if (!tag || tag->size <= sizeof(mb2_tag_t)) return -1;

    int room = (int)(tag->size - sizeof(mb2_tag_t));   // bytes of string in the tag
    int n = 0;
    while (n < room && n < max - 1 && tag->string[n]) {
        out[n] = tag->string[n];
        n++;
    }
    out[n] = '\0';
    return n;
}

int boot_get_memory_map(boot_mem_region_t *out, int max) {
    if (!g_boot_info || !out || max <= 0) return -1;

    mb2_tag_mmap_t *tag = multiboot2_find_mmap((void *)g_boot_info);
    if (!tag || tag->entry_size < sizeof(mb2_mmap_entry_t)) return -1;

    uint8_t *p   = (uint8_t *)tag + sizeof(mb2_tag_mmap_t);
    uint8_t *end = (uint8_t *)tag + tag->size;
    int n = 0;

    while (p + tag->entry_size <= end && n < max) {
        const mb2_mmap_entry_t *e = (const mb2_mmap_entry_t *)p;
        out[n].base   = e->base_addr;
        out[n].length = e->length;
        out[n].type   = e->type;
        n++;
        p += tag->entry_size;
    }
    return n;
}

int boot_get_framebuffer(boot_fb_t *fb) {
    if (!g_boot_info || !fb) return 0;
    mb2_tag_framebuffer_t *t = multiboot2_find_framebuffer((void *)g_boot_info);
    if (!t || t->fb_type != 1) return 0;               /* text or indexed */
    if (t->bpp != 32 && t->bpp != 24) return 0;
    if (t->width == 0 || t->height == 0 || t->pitch < t->width * (t->bpp / 8)) return 0;
    if (t->addr == 0) return 0;
    uint64_t end = t->addr + (uint64_t)t->pitch * t->height;
    if (end > 0x100000000ull) {
        /* Above 4 GB (or crossing it): only through PSE-36 4 MB pages. */
        if (!cpu_has_pse36() || end > (1ull << 40)) return 0;
    }
    fb->phys   = t->addr;
    fb->pitch  = t->pitch;
    fb->width  = t->width;
    fb->height = t->height;
    fb->bpp    = t->bpp;
    fb->red_pos = t->red_pos; fb->green_pos = t->green_pos; fb->blue_pos = t->blue_pos;
    return 1;
}
