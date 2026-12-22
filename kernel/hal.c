// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/hal.c — the HAL (see hal.h), on top of the PC drivers.
//
// Thin forwarding layer: each function calls the driver that already
// existed. No behavior of its own, so what a caller sees is unchanged from
// calling the driver directly.

#include "hal.h"
#include "drivers/vga.h"
#include "drivers/ata.h"
#include "drivers/ahci.h"
#include "input.h"

// ── console ──────────────────────────────────────────────────────────
// console_color_t and vga_color_t share numeric values (see hal.h).

void console_putc(char c)                { vga_putchar(c); }
void console_puts(const char *str)       { vga_puts(str); }
void console_put_hex(uint32_t value)     { vga_puthex(value); }
void console_put_dec(uint32_t value)     { vga_putdec(value); }
void console_clear(void)                 { vga_clear(); }
void console_set_cursor(uint8_t col, uint8_t row) { vga_set_cursor(col, row); }
void console_reclaim_screen(void)        { vga_fb_reclaim(); }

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

uint32_t block_sector_count(void) {
    if (g_block == BLOCK_ATA)  return ata_sector_count();
    if (g_block == BLOCK_AHCI) return ahci_sector_count();
    return 0;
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

int block_flush(void) {
    if (g_block == BLOCK_ATA)  return ata_flush();
    if (g_block == BLOCK_AHCI) return ahci_flush();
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
// Reading the bootloader's structures is the architecture's part
// (arch/x86/boot_info.c: hal_boot_init, boot_get_*); the word search on the
// command line below is plain C on top of boot_get_cmdline().

int g_debug_boot = 0;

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
