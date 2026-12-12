// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/font.h - the 5x8 console font (Phase 28-A).
// Glyph data is generated from tools/font/booleos-5x8.txt.

#ifndef CONSOLE_FONT_H
#define CONSOLE_FONT_H

#include <stdint.h>

#define FONT_W       5      // columns of a glyph; bit 4 of a row is the leftmost
#define FONT_H       8      // rows; row 7 is for descenders
#define FONT_FIRST   0x20
#define FONT_GLYPHS  96     // 0x20-0x7F; 0x7F is the box drawn for any other code

extern const uint8_t font_5x8[FONT_GLYPHS][FONT_H];

// The rows of the glyph for c (the box for codes outside 0x20-0x7E).
static inline const uint8_t *font_glyph(unsigned char c) {
    if (c < FONT_FIRST || c > 0x7E) c = 0x7F;
    return font_5x8[c - FONT_FIRST];
}

#endif // CONSOLE_FONT_H
