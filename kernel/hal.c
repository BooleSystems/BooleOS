// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/hal.c — x86 implementation of the HAL (see hal.h).
//
// Thin forwarding layer: each function calls the driver that already
// existed. No behavior of its own, so what a caller sees is unchanged from
// calling the driver directly.

#include "hal.h"
#include "drivers/vga.h"
#include "drivers/ata.h"
#include "drivers/ahci.h"
#include "input.h"
#include "multiboot2.h"

#define MULTIBOOT2_BOOT_MAGIC 0x36d76289

// ── console ──────────────────────────────────────────────────────────
// console_color_t and vga_color_t share numeric values (see hal.h).

void console_putc(char c)                { vga_putchar(c); }
void console_puts(const char *str)       { vga_puts(str); }
void console_put_hex(uint32_t value)     { vga_puthex(value); }
void console_put_dec(uint32_t value)     { vga_putdec(value); }
void console_clear(void)                 { vga_clear(); }
void console_set_cursor(uint8_t col, uint8_t row) { vga_set_cursor(col, row); }

void console_set_color(console_color_t fg, console_color_t bg) {
    vga_set_color((vga_color_t)fg, (vga_color_t)bg);
}

// ── input ────────────────────────────────────────────────────────────

// Deflection (kernel/input.c) since 26-F: the PS/2 and USB drivers both feed it.
int  input_poll_key(void) { return input_read_char(); }
int  input_poll_raw(void) { return input_read_legacy_raw(); }
void input_flush(void)    { input_flush_all(); }

// ── block device ─────────────────────────────────────────────────────

// Two real backends since Phase 25: the legacy IDE disk (ATA PIO, IRQ-driven)
// and an AHCI SATA disk (polling). The IDE disk wins when both exist, so a
// machine that has always booted keeps its disk; AHCI is used when there is
// no IDE disk.
static enum { BLOCK_NONE, BLOCK_ATA, BLOCK_AHCI } g_block = BLOCK_NONE;

int block_init(void) {
    if (ata_init())  { g_block = BLOCK_ATA;  return 1; }
    if (ahci_init()) { g_block = BLOCK_AHCI; return 1; }
    g_block = BLOCK_NONE;
    return 0;
}

int block_vmm_ready(void) {
    return g_block == BLOCK_AHCI ? ahci_vmm_ready() : 0;
}

const char *block_backend_name(void) {
    return g_block == BLOCK_ATA ? "ATA" : g_block == BLOCK_AHCI ? "AHCI" : "none";
}

int block_read_sector(uint32_t lba, void *buf) {
    if (g_block == BLOCK_ATA)  return ata_read_sector(lba, buf);
    if (g_block == BLOCK_AHCI) return ahci_read_sector(lba, buf);
    return -1;
}
int block_write_sector(uint32_t lba, const void *buf) {
    if (g_block == BLOCK_ATA)  return ata_write_sector(lba, buf);
    if (g_block == BLOCK_AHCI) return ahci_write_sector(lba, buf);
    return -1;
}

int block_read_sector_polled(uint32_t lba, void *buf) {
    if (g_block == BLOCK_ATA)  return ata_crash_read_sector(lba, buf);
    if (g_block == BLOCK_AHCI) return ahci_read_sector(lba, buf);
    return -1;
}
int block_write_sector_polled(uint32_t lba, const void *buf) {
    if (g_block == BLOCK_ATA)  return ata_crash_write_sector(lba, buf);
    if (g_block == BLOCK_AHCI) return ahci_write_sector(lba, buf);
    return -1;
}

// ── boot information ─────────────────────────────────────────────────

static uintptr_t g_boot_info = 0;   // 0 = not initialized / invalid

int g_debug_boot = 0;

int hal_boot_init(uint32_t boot_magic, uintptr_t boot_info) {
    if (boot_magic != MULTIBOOT2_BOOT_MAGIC) {
        g_boot_info = 0;
        return -1;
    }
    g_boot_info = boot_info;
    g_debug_boot = boot_has_flag("debug");   // needs g_boot_info, set just above
    return 0;
}

int boot_get_module(uint32_t *start, uint32_t *end) {
    if (!g_boot_info || !start || !end) return 0;
    return multiboot2_find_module((void *)g_boot_info, start, end);
}

int boot_get_info_region(uint32_t *addr, uint32_t *size) {
    if (!g_boot_info || !addr || !size) return 0;
    *addr = (uint32_t)g_boot_info;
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

int boot_has_flag(const char *flag) {
    char cmd[128];
    if (!flag || !*flag) return 0;
    int len = boot_get_cmdline(cmd, (int)sizeof(cmd));
    if (len <= 0) return 0;

    int i = 0;
    while (i < len) {
        while (i < len && cmd[i] == ' ') i++;      // skip separators
        int start = i;
        while (i < len && cmd[i] != ' ') i++;      // one word
        int wlen = i - start;
        if (wlen <= 0) continue;

        int j = 0;
        while (j < wlen && flag[j] && cmd[start + j] == flag[j]) j++;
        if (j == wlen && flag[j] == '\0') return 1;   // whole word equals the whole flag
    }
    return 0;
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
