// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/vga.h
// The 80x25 console (VGA text mode or framebuffer) — public interface

#ifndef VGA_H
#define VGA_H

#include <stdint.h>
#include <stddef.h>

// Standard VGA terminal dimensions
#define VGA_COLS 80
#define VGA_ROWS 25

// VGA colors (4 bits — foreground and background)
typedef enum {
    VGA_BLACK         = 0,
    VGA_BLUE          = 1,
    VGA_GREEN         = 2,
    VGA_CYAN          = 3,
    VGA_RED           = 4,
    VGA_MAGENTA       = 5,
    VGA_BROWN         = 6,
    VGA_LIGHT_GREY    = 7,
    VGA_DARK_GREY     = 8,
    VGA_LIGHT_BLUE    = 9,
    VGA_LIGHT_GREEN   = 10,
    VGA_LIGHT_CYAN    = 11,
    VGA_LIGHT_RED     = 12,
    VGA_LIGHT_MAGENTA = 13,
    VGA_YELLOW        = 14,
    VGA_WHITE         = 15,
} vga_color_t;

// Initializes and clears the terminal
void vga_init(void);

// Sets the current color (fg = foreground, bg = background)
void vga_set_color(vga_color_t fg, vga_color_t bg);

// Prints a character at the current cursor position
void vga_putchar(char c);

// Prints a null-terminated string
void vga_puts(const char *str);

// Clears the screen
void vga_clear(void);

// Moves the cursor to (col, row)
void vga_set_cursor(uint8_t col, uint8_t row);

// Prints an integer in hex (e.g. 0xDEADBEEF)
void vga_puthex(uint32_t value);

// Prints an integer in decimal
void vga_putdec(uint32_t value);

// ── Framebuffer console (Phase 28-A, docs/graphics.md) ──

// 1 when the console is drawn on a framebuffer (Cathode), 0 in text mode.
int  vga_framebuffer_mode(void);
int  vga_font_scale(void);    // how many screen pixels per font pixel (framebuffer only)

// Draws the whole console again from its cells.
void vga_repaint(void);

// A program takes the screen (SYS_FB_TAKE): the console keeps its cells but
// stops drawing until vga_fb_release() with the same pid, which draws it
// again. 0 on success, -1 in text mode or when another pid has it.
int  vga_fb_take(int pid);
void vga_fb_release(int pid);
int  vga_fb_owner(void);   // 0 when the console has the screen
// Takes the screen back from whatever program has it and draws the console
// again (the crash path: the error must be on screen, not under a picture).
void vga_fb_reclaim(void);

#endif // VGA_H
