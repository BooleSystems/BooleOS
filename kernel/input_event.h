// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/input_event.h — Deflection: the canonical input event
// (Phase 26-F). Shared with userland (user/lib includes it, like syscall.h):
// only fixed-size types and constants, no kernel types or functions.
//
// Every input driver (PS/2 keyboard, USB HID keyboard and mouse) turns its own
// raw format into this event; nothing above the drivers sees a PS/2 scancode
// or a USB usage code. The key codes below are BooleOS's own and are part of
// the syscall interface (SYS_INPUT_EVENT): never renumber one, only add.

#ifndef INPUT_EVENT_H
#define INPUT_EVENT_H

#include <stdint.h>
#include "abi.h"

/* 16 bytes, no implicit padding. */
typedef struct {
    uint16_t type;       /* INPUT_EV_* */
    uint16_t code;       /* KEY_* for key events, BTN_* for buttons, 0 for moves */
    int16_t  dx;         /* INPUT_EV_MOVE: relative motion; 0 otherwise */
    int16_t  dy;
    uint32_t device_id;  /* which device sent it: 1 = PS/2 keyboard, USB from 16 up */
    uint32_t modifiers;  /* INPUT_MOD_* held when the event happened */
} input_event_t;
ABI_SIZE(input_event_t, 16);
ABI_OFFSET(input_event_t, type, 0);
ABI_OFFSET(input_event_t, code, 2);
ABI_OFFSET(input_event_t, dx, 4);
ABI_OFFSET(input_event_t, dy, 6);
ABI_OFFSET(input_event_t, device_id, 8);
ABI_OFFSET(input_event_t, modifiers, 12);

#define INPUT_EV_KEY_DOWN    1
#define INPUT_EV_KEY_UP      2
#define INPUT_EV_MOVE        3   /* mouse motion, dx/dy */
#define INPUT_EV_BUTTON_DOWN 4
#define INPUT_EV_BUTTON_UP   5

/* flags of SYS_INPUT_EVENT */
#define INPUT_EV_BLOCK 1u
#define INPUT_EV_FLUSH 2u

#define INPUT_MOD_SHIFT  0x01u
#define INPUT_MOD_CTRL   0x02u
#define INPUT_MOD_ALT    0x04u
#define INPUT_MOD_META   0x08u

#define BTN_LEFT    1
#define BTN_RIGHT   2
#define BTN_MIDDLE  3

/* Key codes. Letters and digits are contiguous so a program can do
   KEY_A + n; nothing else should be assumed about the order. */
enum {
    KEY_NONE = 0,
    KEY_A = 1, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I, KEY_J,
    KEY_K, KEY_L, KEY_M, KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T,
    KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z,                       /* 26 */
    KEY_0 = 27, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9, /* 36 */
    KEY_ENTER = 37, KEY_ESC, KEY_BACKSPACE, KEY_TAB, KEY_SPACE,      /* 41 */
    KEY_MINUS = 42, KEY_EQUAL, KEY_LEFTBRACKET, KEY_RIGHTBRACKET, KEY_BACKSLASH,
    KEY_SEMICOLON, KEY_APOSTROPHE, KEY_GRAVE, KEY_COMMA, KEY_DOT, KEY_SLASH, /* 52 */
    KEY_CAPSLOCK = 53,
    KEY_F1 = 54, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8,
    KEY_F9, KEY_F10, KEY_F11, KEY_F12,                              /* 65 */
    KEY_INSERT = 66, KEY_HOME, KEY_PAGEUP, KEY_DELETE, KEY_END, KEY_PAGEDOWN,
    KEY_RIGHT = 72, KEY_LEFT, KEY_DOWN, KEY_UP,                     /* 75 */
    KEY_LEFTSHIFT = 76, KEY_RIGHTSHIFT, KEY_LEFTCTRL, KEY_RIGHTCTRL,
    KEY_LEFTALT, KEY_RIGHTALT, KEY_LEFTMETA, KEY_RIGHTMETA,          /* 83 */
    KEY_KPASTERISK = 84,
    KEY_COUNT = 85
};

#endif
