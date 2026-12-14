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

static fb_info_t screen;
static unsigned  zoom = 1;
static uint64_t  start_ns;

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
    fb_rect_t all = { 0, 0, screen.width, screen.height, 0, 0 };
    memset(line, 0, sizeof line);
    nos_fb_blit(&all, line);
    nos_clock(NOS_CLOCK_MONOTONIC, &start_ns);
    input_event_t old;
    nos_input_event(&old, INPUT_EV_FLUSH);
}

void DG_DrawFrame(void) {
    const uint32_t *src = DG_ScreenBuffer;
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

void _start(int argc, char **argv) {
    doomgeneric_Create(argc, argv);
    for (;;) doomgeneric_Tick();
}
