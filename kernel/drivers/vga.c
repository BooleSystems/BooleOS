// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/vga.c
// The 80x25 console. Each cell = 2 bytes: [attribute | char], kept in
// console_cells[]. In VGA text mode the cells are also written to the VGA
// buffer at 0xB8000; when the bootloader left a linear framebuffer (Phase
// 28-A) they are drawn on it with Cathode instead (docs/graphics.md).

#include "vga.h"
#include "../serial.h"
#include "cathode.h"
#include "font.h"
#include "arch/cpu.h"
#include "arch/io.h"
#include <stdint.h>
#include <stddef.h>

// VGA text mode framebuffer address
#define VGA_BUFFER ((volatile uint16_t *)0xB8000)

// VGA controller I/O ports (to move the hardware cursor)
#define VGA_CTRL_PORT   0x3D4
#define VGA_DATA_PORT   0x3D5
#define VGA_CURSOR_HIGH 0x0E
#define VGA_CURSOR_LOW  0x0F

// Internal terminal state
static uint8_t  term_col   = 0;
static uint8_t  term_row   = 0;
static uint8_t  term_color = 0;

// The console's cells, whatever draws them. Not static: on the framebuffer
// the test harness reads the screen from here (tools/test/qemu_driver.py
// checks magic and on_framebuffer first; in text mode it reads 0xB8000).
// Initialized, so it is in .data and the magic is there as soon as GRUB
// has loaded the kernel.
#define CONSOLE_SCREEN_MAGIC 0x4C4C4543u   /* "CELL" */
struct console_screen {
    uint32_t magic;
    uint32_t on_framebuffer;
    uint16_t cells[VGA_COLS * VGA_ROWS];
};
volatile struct console_screen console_screen = { CONSOLE_SCREEN_MAGIC, 0, { 0 } };
#define console_cells console_screen.cells

// Framebuffer console (Phase 28-A). fb_drawn[] is what is on the screen, so
// a cell is drawn only when it changed. fb_owner is the pid of a program
// that took the screen (SYS_FB_TAKE); while it has it, cells are kept but
// not drawn, and the whole console is drawn again when it gives it back.
static int      fb_mode  = 0;
static int      fb_scale = 1, fb_cw = 6, fb_ch = 10, fb_x0 = 0, fb_y0 = 0;
static int      fb_owner = 0;
static uint16_t fb_drawn[VGA_COLS * VGA_ROWS];
static int      fb_cursor_drawn = -1;   // cell index the cursor bar is drawn under, -1 none

static const uint32_t vga_palette[16] = {
    0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
    0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF,
};

static int fb_drawing(void) { return fb_mode && !fb_owner && cathode_active(); }

static void fb_draw_cell(int i, uint16_t e) {
    int x = fb_x0 + (i % VGA_COLS) * fb_cw, y = fb_y0 + (i / VGA_COLS) * fb_ch;
    uint32_t fg = vga_palette[(e >> 8) & 0x0F], bg = vga_palette[(e >> 12) & 0x0F];
    cathode_fill_rect(x, y, fb_cw, fb_ch, bg);
    cathode_draw_glyph(x + fb_scale / 2, y + fb_scale, (unsigned char)(e & 0xFF), fb_scale, fg, bg);
    fb_drawn[i] = e;
    if (i == fb_cursor_drawn) fb_cursor_drawn = -1;   // the bar was drawn over
}

static void fb_draw_cursor(void) {
    if (!fb_drawing()) return;
    int i = term_row * VGA_COLS + term_col;
    if (i == fb_cursor_drawn) return;
    if (fb_cursor_drawn >= 0) fb_draw_cell(fb_cursor_drawn, console_cells[fb_cursor_drawn]);
    int x = fb_x0 + term_col * fb_cw, y = fb_y0 + term_row * fb_ch;
    cathode_fill_rect(x, y + fb_ch - fb_scale, fb_cw, fb_scale,
                      vga_palette[(console_cells[i] >> 8) & 0x0F]);
    fb_cursor_drawn = i;
}

// Sets one cell and puts it on whatever shows the console.
static void cell_put(int i, uint16_t e) {
    console_cells[i] = e;
    if (!fb_mode) {
        VGA_BUFFER[i] = e;
    } else if (fb_drawing() && (fb_drawn[i] != e || i == fb_cursor_drawn)) {
        fb_draw_cell(i, e);
    }
}

// ============================================================
// Internal functions
// ============================================================

// Builds the VGA attribute byte: [bg(4) | fg(4)]
static inline uint8_t vga_make_attr(vga_color_t fg, vga_color_t bg) {
    return (uint8_t)((bg << 4) | (fg & 0x0F));
}

// Builds a VGA entry: [attribute(8) | char(8)]
static inline uint16_t vga_make_entry(char c, uint8_t attr) {
    return (uint16_t)((uint16_t)attr << 8) | (uint8_t)c;
}

// Updates the hardware cursor to the current position
static void vga_update_cursor(void) {
    if (fb_mode) { fb_draw_cursor(); return; }
    uint16_t pos = (uint16_t)(term_row * VGA_COLS + term_col);
    outb(VGA_CTRL_PORT, VGA_CURSOR_HIGH);
    outb(VGA_DATA_PORT, (uint8_t)(pos >> 8));
    outb(VGA_CTRL_PORT, VGA_CURSOR_LOW);
    outb(VGA_DATA_PORT, (uint8_t)(pos & 0xFF));
}

// Scrolls the terminal up by one line
static void vga_scroll(void) {
    // Move every line up by one
    // (on the framebuffer only the cells that changed are drawn again)
    for (int row = 1; row < VGA_ROWS; row++) {
        for (int col = 0; col < VGA_COLS; col++) {
            cell_put((row - 1) * VGA_COLS + col, console_cells[row * VGA_COLS + col]);
        }
    }
    // Clear the last line
    uint16_t blank = vga_make_entry(' ', term_color);
    for (int col = 0; col < VGA_COLS; col++) {
        cell_put((VGA_ROWS - 1) * VGA_COLS + col, blank);
    }
    term_row = VGA_ROWS - 1;
}

// ============================================================
// Public API
// ============================================================

void vga_init(void) {
    if (cathode_present()) {
        const cathode_info_t *fi = cathode_info();
        fb_mode  = 1;
        console_screen.on_framebuffer = 1;
        fb_scale = (fi->width >= VGA_COLS * 12 && fi->height >= VGA_ROWS * 20) ? 2 : 1;
        fb_cw    = (FONT_W + 1) * fb_scale;
        fb_ch    = (FONT_H + 2) * fb_scale;
        fb_x0    = ((int)fi->width  - VGA_COLS * fb_cw) / 2;
        fb_y0    = ((int)fi->height - VGA_ROWS * fb_ch) / 2;
        if (fb_x0 < 0) fb_x0 = 0;
        if (fb_y0 < 0) fb_y0 = 0;
        cathode_fill_rect(0, 0, (int)fi->width, (int)fi->height, 0x000000);
        for (int i = 0; i < VGA_COLS * VGA_ROWS; i++) fb_drawn[i] = 0;   // black, as just filled
    }
    term_color = vga_make_attr(VGA_LIGHT_GREY, VGA_BLACK);
    term_col   = 0;
    term_row   = 0;
    vga_clear();
}

void vga_set_color(vga_color_t fg, vga_color_t bg) {
    term_color = vga_make_attr(fg, bg);
}

/* Every function here that touches term_col/term_row/VGA_BUFFER runs with
   interrupts off for its whole body (see the comment on vga_putchar() for
   why: any process can call these through SYS_WRITE/SYS_CLEAR/SYS_GOTOXY,
   and a preemption mid-write would corrupt this shared, unprotected state).
   None of it blocks (no ATA-style IRQ wait), so holding cli the whole time
   is safe: unlike fat16.c's disk I/O, there is nothing here to wait on. */
void vga_clear(void) {
    uint32_t flags = irq_save();
    uint16_t blank = vga_make_entry(' ', term_color);
    for (int i = 0; i < VGA_ROWS * VGA_COLS; i++) {
        cell_put(i, blank);
    }
    term_col = 0;
    term_row = 0;
    vga_update_cursor();
    irq_restore(flags);
}

void vga_set_cursor(uint8_t col, uint8_t row) {
    uint32_t flags = irq_save();
    if (col < VGA_COLS && row < VGA_ROWS) {
        term_col = col;
        term_row = row;
        vga_update_cursor();
    }
    irq_restore(flags);
}

/* Every process shares this one console: SYS_WRITE (echo included, since
   SYS_READ's fd 0 echo goes through the same call) can run from any of
   them, and the scheduler preempts on a timer tick regardless of what
   instruction is running. Without protection, a preempted vga_putchar()
   (mid character write, or worse, mid vga_scroll()'s ~2000-cell copy loop)
   left term_col/term_row/VGA_BUFFER half-updated for whoever runs next to
   read or overwrite. Found as real, reproducible screen corruption while
   validating Phase 22 (typing at the shell while `run selftest` was still
   printing): a torn scroll can duplicate or drop whole lines, which is
   what looked like "a command running again by itself"; a torn single
   write, more mundane garbled/duplicated characters. Nothing below blocks
   on an IRQ (serial_putchar() only polls a status port, not an IRQ wait
   like ata_wait_irq()), so holding cli for the whole body is safe. This
   does NOT stop two processes' output from interleaving character-by-
   character when both are legitimately scheduled to print at once. That
   is normal shared-terminal behavior, not something this fixes. */
void vga_putchar(char c) {
    uint32_t flags = irq_save();
    int erased = 0;   /* a '\b' that really blanked a cell (see the serial mirror below) */
    if (c == '\n') {
        term_col = 0;
        term_row++;
    } else if (c == '\r') {
        term_col = 0;
    } else if (c == '\t') {
        // Tab = next column that's a multiple of 4
        term_col = (uint8_t)((term_col + 4) & ~3);
        if (term_col >= VGA_COLS) {
            term_col = 0;
            term_row++;
        }
    } else if (c == '\b') {
        if (term_col > 0) {
            term_col--;
            cell_put(term_row * VGA_COLS + term_col, vga_make_entry(' ', term_color));
            erased = 1;
        }
    } else {
        cell_put(term_row * VGA_COLS + term_col, vga_make_entry(c, term_color));
        term_col++;
        if (term_col >= VGA_COLS) {
            term_col = 0;
            term_row++;
        }
    }

    // Scroll if we went past the last line
    if (term_row >= VGA_ROWS) {
        vga_scroll();
    }

    /* Mirror to the serial console. A raw '\b' only moves a terminal's cursor
       left without erasing, so the next characters typed over a longer,
       already-echoed word leave its tail behind ("shutdown" retyped as
       "reboot" showed as "rebootdows"). VGA blanks the cell itself; the
       serial side needs the classic "\b \b" to do the same. A '\b' that
       erased nothing (column 0) sends nothing, matching what VGA did. */
    if (c == '\b') {
        if (erased) {
            serial_putchar('\b');
            serial_putchar(' ');
            serial_putchar('\b');
        }
    } else {
        serial_putchar(c);
    }
    vga_update_cursor();
    irq_restore(flags);
}

/* Draws the whole console again from console_cells[]: after paging moved
   the framebuffer (cathode_map()) and when a program gives the screen
   back. Clears the screen first, so nothing a program drew is left
   around the console. */
static void fb_repaint_locked(void) {
    if (!fb_drawing()) return;
    const cathode_info_t *fi = cathode_info();
    cathode_fill_rect(0, 0, (int)fi->width, (int)fi->height, 0x000000);
    fb_cursor_drawn = -1;
    for (int i = 0; i < VGA_COLS * VGA_ROWS; i++) fb_draw_cell(i, console_cells[i]);
    fb_draw_cursor();
}

void vga_repaint(void) {
    uint32_t flags = irq_save();
    fb_repaint_locked();
    irq_restore(flags);
}

int vga_framebuffer_mode(void) { return fb_mode; }
int vga_font_scale(void) { return fb_scale; }

int vga_fb_take(int pid) {
    uint32_t flags = irq_save();
    int r = -1;
    if (fb_mode && pid > 0 && (fb_owner == 0 || fb_owner == pid)) {
        fb_owner = pid;
        r = 0;
    }
    irq_restore(flags);
    return r;
}

int vga_fb_owner(void) { return fb_owner; }

void vga_fb_release(int pid) {
    uint32_t flags = irq_save();
    if (fb_owner && fb_owner == pid) {
        fb_owner = 0;
        fb_repaint_locked();
    }
    irq_restore(flags);
}

void vga_fb_reclaim(void) {
    uint32_t flags = irq_save();
    if (fb_owner) {
        fb_owner = 0;
        fb_repaint_locked();
    }
    irq_restore(flags);
}

void vga_puts(const char *str) {
    if (!str) return;
    while (*str) {
        vga_putchar(*str++);
    }
}

void vga_puthex(uint32_t value) {
    const char *hex = "0123456789ABCDEF";
    vga_puts("0x");
    for (int i = 28; i >= 0; i -= 4) {
        vga_putchar(hex[(value >> i) & 0xF]);
    }
}

void vga_putdec(uint32_t value) {
    if (value == 0) {
        vga_putchar('0');
        return;
    }
    char buf[12];
    int  idx = 0;
    while (value > 0) {
        buf[idx++] = '0' + (value % 10);
        value /= 10;
    }
    // Print in reverse
    for (int i = idx - 1; i >= 0; i--) {
        vga_putchar(buf[i]);
    }
}
