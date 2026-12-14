// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/cathode.h - Cathode, the framebuffer driver and
// drawing primitives (Phase 28-A, docs/graphics.md).
//
// Cathode draws on the linear framebuffer the bootloader set up
// (boot_get_framebuffer()). Colors are 0x00RRGGBB whatever the mode's
// channel layout is; Cathode converts them. Nothing here allocates memory.
// Every function returns without drawing when there is no framebuffer or
// while drawing is suspended, so callers do not need to check.

#ifndef CATHODE_H
#define CATHODE_H

#include <stdint.h>

typedef struct {
    uint32_t width, height;   // pixels
    uint32_t pitch;           // bytes per row
    uint32_t bpp;             // 32 or 24
    uint64_t phys;            // physical address of the first pixel (may be above 4 GB)
} cathode_info_t;

// Takes the framebuffer the bootloader left, if any. Runs before paging:
// draws through the physical address until cathode_map() is called. A
// framebuffer above 4 GB cannot be reached before paging: nothing is drawn
// until cathode_map(), and the console is repainted then (its cells are kept).
// Returns 1 if there is a framebuffer Cathode can draw on, 0 otherwise.
int  cathode_init(void);

// 1 once cathode_init() found a usable framebuffer.
int  cathode_present(void);
const cathode_info_t *cathode_info(void);

// Stops drawing (calls become no-ops) while paging is being switched on,
// and maps the framebuffer into the kernel's device window afterwards.
void cathode_suspend(void);
int  cathode_map(void);        // 1 on success; 0 leaves drawing suspended
int  cathode_active(void);     // present, mapped (or before paging) and not suspended

void cathode_fill_rect(int x, int y, int w, int h, uint32_t rgb);
void cathode_put_pixel(int x, int y, uint32_t rgb);

// Draws the font glyph for c at (x, y), each font pixel as a scale x scale
// square, in fg on bg (the whole FONT_W*scale x FONT_H*scale box).
void cathode_draw_glyph(int x, int y, unsigned char c, int scale, uint32_t fg, uint32_t bg);

// Copies one row of w 0x00RRGGBB pixels to (x, y), clipped to the screen.
// SYS_FB_BLIT calls it once per row, with a kernel copy of that row.
void cathode_blit_row(int x, int y, const uint32_t *src, int w);

#endif // CATHODE_H
