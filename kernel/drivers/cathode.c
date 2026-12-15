// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/cathode.c - Cathode, the framebuffer driver
// (Phase 28-A). See cathode.h and docs/graphics.md.

#include "cathode.h"
#include "font.h"
#include "../hal.h"
#include "../memory/vmm.h"
#include <stddef.h>

static cathode_info_t g_fb;
static int      g_present   = 0;
static int      g_suspended = 0;
static uint8_t *g_base      = 0;     // where pixels are written: phys before paging, then the MMIO mapping
static uint8_t  g_rpos, g_gpos, g_bpos;

int cathode_init(void) {
    boot_fb_t b;
    if (!boot_get_framebuffer(&b)) return 0;
    /* A mode the driver cannot draw into (or whose size overflows 32 bits)
       counts as no framebuffer at all: the text console stays. */
    if ((b.bpp != 24 && b.bpp != 32) || b.width == 0 || b.height == 0
        || (uint64_t)b.pitch < (uint64_t)b.width * (b.bpp / 8)
        || (uint64_t)b.pitch * b.height > 0x10000000ull)
        return 0;
    g_fb.width  = b.width;
    g_fb.height = b.height;
    g_fb.pitch  = b.pitch;
    g_fb.bpp    = b.bpp;
    g_fb.phys   = b.phys;
    g_rpos = b.red_pos; g_gpos = b.green_pos; g_bpos = b.blue_pos;
    /* Paging is still off: the physical address works below 4 GB. Above it
       (UEFI on recent Intel laptops) nothing is drawn until cathode_map(). */
    g_base = (b.phys >> 32) ? 0 : (uint8_t *)(uintptr_t)b.phys;
    g_present = 1;
    g_suspended = 0;
    return 1;
}

int cathode_present(void) { return g_present; }
const cathode_info_t *cathode_info(void) { return g_present ? &g_fb : 0; }

void cathode_suspend(void) { g_suspended = 1; }

int cathode_map(void) {
    if (!g_present) return 0;
    void *v = vmm_map_mmio64(g_fb.phys, g_fb.pitch * g_fb.height);
    if (!v) return 0;
    g_base = (uint8_t *)v;
    g_suspended = 0;
    return 1;
}

int cathode_active(void) { return g_present && !g_suspended && g_base; }

static inline uint32_t to_native(uint32_t rgb) {
    return (((rgb >> 16) & 0xFF) << g_rpos) | (((rgb >> 8) & 0xFF) << g_gpos) | ((rgb & 0xFF) << g_bpos);
}

static inline void store(uint8_t *p, uint32_t native) {
    if (g_fb.bpp == 32) {
        /* 32-bit pixels: the buffer is page-aligned and the pitch a
           multiple of 4, so every pixel is 4-byte aligned. */
        *(volatile uint32_t *)(void *)p = native;
    } else {
        p[0] = (uint8_t)native;
        p[1] = (uint8_t)(native >> 8);
        p[2] = (uint8_t)(native >> 16);
    }
}

void cathode_put_pixel(int x, int y, uint32_t rgb) {
    if (!cathode_active()) return;
    if (x < 0 || y < 0 || (uint32_t)x >= g_fb.width || (uint32_t)y >= g_fb.height) return;
    store(g_base + (uint32_t)y * g_fb.pitch + (uint32_t)x * (g_fb.bpp / 8), to_native(rgb));
}

void cathode_fill_rect(int x, int y, int w, int h, uint32_t rgb) {
    if (!cathode_active() || w <= 0 || h <= 0) return;
    /* 64-bit arithmetic: x + w must not wrap, and a rectangle that ends left
       of or above the screen is empty (checked before w/h are trusted). */
    int64_t x1 = (int64_t)x + w, y1 = (int64_t)y + h;
    if (x1 <= 0 || y1 <= 0) return;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if ((uint32_t)x >= g_fb.width || (uint32_t)y >= g_fb.height) return;
    if (x1 > (int64_t)g_fb.width)  x1 = g_fb.width;
    if (y1 > (int64_t)g_fb.height) y1 = g_fb.height;
    w = (int)(x1 - x);
    h = (int)(y1 - y);
    if (w <= 0 || h <= 0) return;
    uint32_t n = to_native(rgb), bpp = g_fb.bpp / 8;
    for (int r = 0; r < h; r++) {
        uint8_t *p = g_base + (uint32_t)(y + r) * g_fb.pitch + (uint32_t)x * bpp;
        if (bpp == 4) {
            volatile uint32_t *q = (volatile uint32_t *)(void *)p;   /* aligned, see store() */
            for (int c = 0; c < w; c++) q[c] = n;
        } else {
            for (int c = 0; c < w; c++, p += 3) store(p, n);
        }
    }
}

void cathode_draw_glyph(int x, int y, unsigned char ch, int scale, uint32_t fg, uint32_t bg) {
    if (!cathode_active() || scale < 1) return;
    const uint8_t *g = font_glyph(ch);
    for (int r = 0; r < FONT_H; r++) {
        for (int c = 0; c < FONT_W; c++) {
            uint32_t col = (g[r] >> (FONT_W - 1 - c)) & 1 ? fg : bg;
            if (scale == 1) cathode_put_pixel(x + c, y + r, col);
            else cathode_fill_rect(x + c * scale, y + r * scale, scale, scale, col);
        }
    }
}

void cathode_blit_row(int x, int y, const uint32_t *src, int w) {
    if (!cathode_active() || !src || w <= 0) return;
    if (y < 0 || (uint32_t)y >= g_fb.height) return;
    /* A row that ends left of the screen is empty: leave before w is trusted
       (x < -w used to leave w negative, which then widened to a full row
       read from past the end of src). 64-bit so x + w cannot wrap. */
    int64_t x1 = (int64_t)x + w;
    if (x1 <= 0) return;
    if (x < 0) { src += -(int64_t)x; x = 0; }
    if ((uint32_t)x >= g_fb.width) return;
    if (x1 > (int64_t)g_fb.width) x1 = g_fb.width;
    w = (int)(x1 - x);
    if (w <= 0) return;
    uint32_t bpp = g_fb.bpp / 8;
    uint8_t *p = g_base + (uint32_t)y * g_fb.pitch + (uint32_t)x * bpp;
    int plain = bpp == 4 && g_rpos == 16 && g_gpos == 8 && g_bpos == 0;
    for (int c = 0; c < w; c++, p += bpp)
        store(p, plain ? (src[c] & 0xFFFFFF) : to_native(src[c]));
}
