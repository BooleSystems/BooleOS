// SPDX-License-Identifier: GPL-2.0-or-later
/* booleos/user/doom/dg_booleos.c - the machine layer of the DOOM port
   (Phase 34-A, docs/doom.md): the six DG_ functions doomgeneric asks of a
   platform, and the program's entry point, written against libnos and the
   framebuffer calls only. No assembly and nothing x86: the same file builds
   for x86-64. */
#include "booleos.h"
#include <stdlib.h>

/* BooleOS's key codes, copied before doomkeys.h, whose macros reuse the
   names (KEY_ENTER, KEY_TAB, KEY_F1...) for DOOM's own values. */
enum {
    B_A = KEY_A, B_Z = KEY_Z, B_0 = KEY_0, B_1 = KEY_1, B_9 = KEY_9,
    B_ENTER = KEY_ENTER, B_ESC = KEY_ESC, B_BACKSPACE = KEY_BACKSPACE,
    B_TAB = KEY_TAB, B_SPACE = KEY_SPACE, B_MINUS = KEY_MINUS, B_EQUAL = KEY_EQUAL,
    B_LBRACKET = KEY_LEFTBRACKET, B_SLASH = KEY_SLASH,
    B_F1 = KEY_F1, B_F10 = KEY_F10, B_F11 = KEY_F11, B_F12 = KEY_F12,
    B_RIGHT = KEY_RIGHT, B_LEFT = KEY_LEFT, B_DOWN = KEY_DOWN, B_UP = KEY_UP,
    B_LSHIFT = KEY_LEFTSHIFT, B_RSHIFT = KEY_RIGHTSHIFT,
    B_LCTRL = KEY_LEFTCTRL, B_RCTRL = KEY_RIGHTCTRL,
    B_LALT = KEY_LEFTALT, B_RALT = KEY_RIGHTALT,
};

#include "doomgeneric.h"
#include "doomkeys.h"

NOS_APP_INFO("DOOM", "1.10", NOS_REQ_SCREEN);

#include <stdio.h>
#include <string.h>
#include "drivers/font.h"

static fb_info_t screen;
static unsigned  zoom = 1;
static uint64_t  start_ns;
static int       loading_up;    /* the loading screen is showing */

/* One row of the zoomed picture. */
static uint32_t line[FB_BLIT_MAX_W];

static unsigned char doom_key(unsigned code) {
    static const char punct[] = "-=[]\\;'`,./";   /* B_MINUS .. B_SLASH */
    if (code >= B_A && code <= B_Z) return (unsigned char)('a' + (code - B_A));
    if (code >= B_1 && code <= B_9) return (unsigned char)('1' + (code - B_1));
    if (code == B_0) return '0';
    if (code >= B_MINUS && code <= B_SLASH) return (unsigned char)punct[code - B_MINUS];
    if (code >= B_F1 && code <= B_F10) return (unsigned char)(KEY_F1 + (code - B_F1));
    switch (code) {
    case B_F11:       return KEY_F11;
    case B_F12:       return KEY_F12;
    case B_ENTER:     return KEY_ENTER;
    case B_ESC:       return KEY_ESCAPE;
    case B_BACKSPACE: return KEY_BACKSPACE;
    case B_TAB:       return KEY_TAB;
    case B_SPACE:     return KEY_USE;
    case B_RIGHT:     return KEY_RIGHTARROW;
    case B_LEFT:      return KEY_LEFTARROW;
    case B_UP:        return KEY_UPARROW;
    case B_DOWN:      return KEY_DOWNARROW;
    case B_LSHIFT:
    case B_RSHIFT:    return KEY_RSHIFT;
    case B_LCTRL:
    case B_RCTRL:     return KEY_FIRE;
    case B_LALT:
    case B_RALT:      return KEY_LALT;
    default:          return 0;
    }
}

static void clear_screen(void) {
    fb_rect_t all = { 0, 0, screen.width, screen.height, 0, 0 };
    memset(line, 0, sizeof line);
    nos_fb_blit(&all, line);
}

void DG_Init(void) {
    if (nos_fb_info(&screen) != 0) {
        printf("doom: no framebuffer (VGA text mode)\n");
        exit(1);
    }
    if (nos_fb_take(1) != 0) {
        printf("doom: another program has the screen\n");
        exit(1);
    }
    while ((zoom + 1) * DOOMGENERIC_RESX <= screen.width
           && (zoom + 1) * DOOMGENERIC_RESY <= screen.height
           && (zoom + 1) * DOOMGENERIC_RESX <= FB_BLIT_MAX_W)
        zoom++;
    /* doomgeneric calls DG_Init before it reads the WAD, so a loading
       screen stays up until the first frame (DG_DrawFrame clears it). */
    if (!loading_up) clear_screen();
    nos_clock(NOS_CLOCK_MONOTONIC, &start_ns);
    input_event_t old;
    nos_input_event(&old, INPUT_EV_FLUSH);
}

void DG_DrawFrame(void) {
    const uint32_t *src = DG_ScreenBuffer;
    if (loading_up) {
        loading_up = 0;
        clear_screen();
    }
    unsigned w = DOOMGENERIC_RESX * zoom;
    int x = ((int)screen.width - (int)w) / 2;
    int y = ((int)screen.height - (int)(DOOMGENERIC_RESY * zoom)) / 2;
    if (zoom == 1) {
        fb_rect_t r = { x, y, DOOMGENERIC_RESX, DOOMGENERIC_RESY, DOOMGENERIC_RESX, 0 };
        nos_fb_blit(&r, src);
        return;
    }
    for (unsigned row = 0; row < DOOMGENERIC_RESY; row++, src += DOOMGENERIC_RESX) {
        uint32_t *out = line;
        for (unsigned i = 0; i < DOOMGENERIC_RESX; i++)
            for (unsigned k = 0; k < zoom; k++) *out++ = src[i];
        /* pitch 0: the one row fills all zoom rows */
        fb_rect_t r = { x, y + (int)(row * zoom), w, zoom, 0, 0 };
        nos_fb_blit(&r, line);
    }
}

void DG_SleepMs(uint32_t ms) {
    nos_sleep(ms);
}

uint32_t DG_GetTicksMs(void) {
    uint64_t now = 0;
    nos_clock(NOS_CLOCK_MONOTONIC, &now);
    return (uint32_t)((now - start_ns) / 1000000u);
}

int DG_GetKey(int *pressed, unsigned char *key) {
    input_event_t ev;
    while (nos_input_event(&ev, 0) == 1) {
        if (ev.type != INPUT_EV_KEY_DOWN && ev.type != INPUT_EV_KEY_UP) continue;
        unsigned char k = doom_key(ev.code);
        if (!k) continue;
        *pressed = ev.type == INPUT_EV_KEY_DOWN;
        *key = k;
        return 1;
    }
    return 0;
}

void DG_SetWindowTitle(const char *title) {
    (void)title;
}

/* The loading screen (1.0.0-rc.1, docs/doom.md). DOOM draws nothing until
   the whole WAD is read, which takes a while on a slow disk, so this shows
   the name and the keys meanwhile. It is drawn only when a game file is
   there (the engine's own names, or -iwad), so a missing WAD still shows
   the engine's message on the console. The first frame clears it. The
   engine has no hook for progress, so the screen holds still. */
#define LOAD_BG    0x00101010u
#define LOAD_TITLE 0x00c00000u
#define LOAD_TEXT  0x00c0c0c0u
#define LOAD_KEY   0x00ffd040u

static const char *const load_keys[][2] = {
    { "arrows",       "move and turn" },
    { "Ctrl",         "fire" },
    { "space",        "open, use" },
    { "Shift",        "run" },
    { "Alt + arrows", "strafe" },
    { "Esc",          "menu" },
    { "F2, F3",       "save, load" },
    { "F10, then Y",  "quit" },
};

/* Draws s from x (its left edge, or centred when x < 0) with each font
   pixel scale x scale, one screen row per blit. */
static void load_text(int x, int y, const char *s, int scale, uint32_t fg) {
    int w = (int)strlen(s) * (FONT_W + 1) * scale;
    if (x < 0) x = ((int)screen.width - w) / 2;
    if (w <= 0 || x < 0 || x + w > (int)screen.width || w > FB_BLIT_MAX_W) return;
    for (int py = 0; py < FONT_H * scale; py++) {
        uint32_t *out = line;
        for (const char *c = s; *c; c++) {
            uint8_t bits = font_glyph((unsigned char)*c)[py / scale];
            for (int col = 0; col <= FONT_W; col++) {
                uint32_t px = (col < FONT_W && (bits & (0x10 >> col))) ? fg : LOAD_BG;
                for (int k = 0; k < scale; k++) *out++ = px;
            }
        }
        fb_rect_t r = { x, y + py, (unsigned)w, 1, 0, 0 };
        nos_fb_blit(&r, line);
    }
}

static int has_game_file(int argc, char **argv) {
    static const char *const names[] = {
        "doom2.wad", "plutonia.wad", "tnt.wad", "doom.wad", "doom1.wad",
        "chex.wad", "hacx.wad", "freedm.wad", "freedoom2.wad", "freedoom1.wad",
    };
    for (int i = 1; i < argc; i++)
        if (strcmp(argv[i], "-iwad") == 0) return 1;
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++) {
        FILE *f = fopen(names[i], "rb");
        if (f) { fclose(f); return 1; }
    }
    return 0;
}

static void loading_screen(void) {
    if (nos_fb_info(&screen) != 0 || nos_fb_take(1) != 0) return;
    int small = screen.height >= 960 ? 3 : 2;
    int big = small * 4;
    int lh = (FONT_H + 3) * small;               /* one line of the table */
    int rows = (int)(sizeof load_keys / sizeof load_keys[0]);
    int total = FONT_H * big + 2 * lh + lh + 2 * lh + rows * lh;
    int y = ((int)screen.height - total) / 2;
    if (y < 0) y = 0;

    for (unsigned i = 0; i < screen.width && i < FB_BLIT_MAX_W; i++) line[i] = LOAD_BG;
    fb_rect_t all = { 0, 0, screen.width, screen.height, 0, 0 };
    nos_fb_blit(&all, line);

    loading_up = 1;
    /* For the log, and for the doom test: a small WAD from the boot image
       can load before a screenshot catches this screen. */
    printf("doom: loading screen up\n");
    load_text(-1, y, "DOOM", big, LOAD_TITLE);
    y += FONT_H * big + 2 * lh;
    load_text(-1, y, "Loading the game file...", small, LOAD_TEXT);
    y += 3 * lh;
    /* Two columns: the key, then what it does, as in docs/doom.md. */
    int cw = (FONT_W + 1) * small;
    int left = ((int)screen.width - 30 * cw) / 2;
    if (left < 0) left = 0;
    for (int i = 0; i < rows; i++, y += lh) {
        load_text(left, y, load_keys[i][0], small, LOAD_KEY);
        load_text(left + 15 * cw, y, load_keys[i][1], small, LOAD_TEXT);
    }
}

void _start(int argc, char **argv) {
    if (has_game_file(argc, argv)) loading_screen();
    doomgeneric_Create(argc, argv);
    for (;;) doomgeneric_Tick();
}
