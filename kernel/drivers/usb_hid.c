// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/usb_hid.c — HID boot-protocol reports to Deflection
// events (Phase 26-D/E).
//
// Boot keyboard report: byte 0 modifier bits, byte 1 reserved, bytes 2-7 up
// to six pressed usage codes. Each report is the full state, so it is diffed
// against the previous one to produce key down/up events. Repeat is done on
// the host side (a held key repeats after 500 ms, every 40 ms) because the
// device was told SET_IDLE(0) and only reports changes.
//
// Boot mouse report: byte 0 buttons, bytes 1-2 signed dx/dy.

#include <stdint.h>
#include "usb_hid.h"
#include "../input.h"

#define REPEAT_DELAY_TICKS 50   /* 500 ms at 100 Hz */
#define REPEAT_RATE_TICKS  4    /* 40 ms */

typedef struct {
    uint8_t  used;
    uint8_t  slot;
    uint8_t  kind;
    uint8_t  mods;
    uint8_t  keys[6];
    uint8_t  buttons;
    uint16_t repeat_code;   /* BooleOS key code being repeated, 0 = none */
    uint32_t repeat_next;   /* tick count of the next repeat */
} hid_state_t;

static hid_state_t g_hid[XHCI_MAX_DEVICES];
static uint32_t g_ticks = 0;

/* HID usage page 7 (keyboard) to BooleOS key codes, 0x00..0x52. */
static const uint16_t g_usage[0x53] = {
    [0x04] = KEY_A, [0x05] = KEY_B, [0x06] = KEY_C, [0x07] = KEY_D,
    [0x08] = KEY_E, [0x09] = KEY_F, [0x0A] = KEY_G, [0x0B] = KEY_H,
    [0x0C] = KEY_I, [0x0D] = KEY_J, [0x0E] = KEY_K, [0x0F] = KEY_L,
    [0x10] = KEY_M, [0x11] = KEY_N, [0x12] = KEY_O, [0x13] = KEY_P,
    [0x14] = KEY_Q, [0x15] = KEY_R, [0x16] = KEY_S, [0x17] = KEY_T,
    [0x18] = KEY_U, [0x19] = KEY_V, [0x1A] = KEY_W, [0x1B] = KEY_X,
    [0x1C] = KEY_Y, [0x1D] = KEY_Z,
    [0x1E] = KEY_1, [0x1F] = KEY_2, [0x20] = KEY_3, [0x21] = KEY_4,
    [0x22] = KEY_5, [0x23] = KEY_6, [0x24] = KEY_7, [0x25] = KEY_8,
    [0x26] = KEY_9, [0x27] = KEY_0,
    [0x28] = KEY_ENTER, [0x29] = KEY_ESC, [0x2A] = KEY_BACKSPACE,
    [0x2B] = KEY_TAB, [0x2C] = KEY_SPACE,
    [0x2D] = KEY_MINUS, [0x2E] = KEY_EQUAL, [0x2F] = KEY_LEFTBRACKET,
    [0x30] = KEY_RIGHTBRACKET, [0x31] = KEY_BACKSLASH, [0x32] = KEY_BACKSLASH,
    [0x33] = KEY_SEMICOLON, [0x34] = KEY_APOSTROPHE, [0x35] = KEY_GRAVE,
    [0x36] = KEY_COMMA, [0x37] = KEY_DOT, [0x38] = KEY_SLASH,
    [0x39] = KEY_CAPSLOCK,
    [0x3A] = KEY_F1, [0x3B] = KEY_F2, [0x3C] = KEY_F3, [0x3D] = KEY_F4,
    [0x3E] = KEY_F5, [0x3F] = KEY_F6, [0x40] = KEY_F7, [0x41] = KEY_F8,
    [0x42] = KEY_F9, [0x43] = KEY_F10, [0x44] = KEY_F11, [0x45] = KEY_F12,
    [0x49] = KEY_INSERT, [0x4A] = KEY_HOME, [0x4B] = KEY_PAGEUP,
    [0x4C] = KEY_DELETE, [0x4D] = KEY_END, [0x4E] = KEY_PAGEDOWN,
    [0x4F] = KEY_RIGHT, [0x50] = KEY_LEFT, [0x51] = KEY_DOWN, [0x52] = KEY_UP,
};

/* Modifier bits 0..7 of byte 0. */
static const uint16_t g_modkey[8] = {
    KEY_LEFTCTRL, KEY_LEFTSHIFT, KEY_LEFTALT, KEY_LEFTMETA,
    KEY_RIGHTCTRL, KEY_RIGHTSHIFT, KEY_RIGHTALT, KEY_RIGHTMETA,
};

static uint16_t usage_to_key(uint8_t u) {
    return (u < sizeof g_usage / sizeof g_usage[0]) ? g_usage[u] : 0;
}

static hid_state_t *find(uint8_t slot) {
    for (int i = 0; i < XHCI_MAX_DEVICES; i++)
        if (g_hid[i].used && g_hid[i].slot == slot) return &g_hid[i];
    return 0;
}

void usb_hid_attach(const xhci_device_t *dev) {
    hid_state_t *s = find(dev->slot);
    for (int i = 0; !s && i < XHCI_MAX_DEVICES; i++)
        if (!g_hid[i].used) s = &g_hid[i];
    if (!s) return;
    uint8_t *p = (uint8_t *)s;
    for (uint32_t i = 0; i < sizeof *s; i++) p[i] = 0;
    s->used = 1;
    s->slot = dev->slot;
    s->kind = dev->kind;
}

static int contains(const uint8_t *keys, uint8_t u) {
    for (int i = 0; i < 6; i++) if (keys[i] == u) return 1;
    return 0;
}

static void keyboard_report(hid_state_t *s, uint32_t id, const uint8_t *r, uint32_t len) {
    if (len < 8) return;
    /* ErrorRollOver (too many keys): the device does not know the state, so
       keep the previous one. */
    if (r[2] == 0x01) return;

    uint8_t mods = r[0];
    for (int b = 0; b < 8; b++) {
        uint8_t bit = (uint8_t)(1u << b);
        if ((mods ^ s->mods) & bit) input_key(id, g_modkey[b], (mods & bit) != 0);
    }
    s->mods = mods;

    for (int i = 0; i < 6; i++) {                  /* released */
        uint8_t u = s->keys[i];
        if (u > 3 && !contains(r + 2, u)) {
            uint16_t k = usage_to_key(u);
            if (k) {
                input_key(id, k, 0);
                if (k == s->repeat_code) s->repeat_code = 0;
            }
        }
    }
    for (int i = 0; i < 6; i++) {                  /* pressed */
        uint8_t u = r[2 + i];
        if (u > 3 && !contains(s->keys, u)) {
            uint16_t k = usage_to_key(u);
            if (k) {
                input_key(id, k, 1);
                s->repeat_code = k;                /* the newest key repeats */
                s->repeat_next = g_ticks + REPEAT_DELAY_TICKS;
            }
        }
    }
    for (int i = 0; i < 6; i++) s->keys[i] = r[2 + i];
}

static void mouse_report(hid_state_t *s, uint32_t id, const uint8_t *r, uint32_t len) {
    if (len < 3) return;
    uint8_t b = r[0] & 7;
    for (int i = 0; i < 3; i++) {
        uint8_t bit = (uint8_t)(1u << i);
        if ((b ^ s->buttons) & bit) input_button(id, (uint16_t)(BTN_LEFT + i), (b & bit) != 0);
    }
    s->buttons = b;
    int dx = (int8_t)r[1], dy = (int8_t)r[2];
    if (dx || dy) input_move(id, dx, dy);
}

void usb_hid_report(const xhci_device_t *dev, const uint8_t *data, uint32_t len) {
    hid_state_t *s = find(dev->slot);
    if (!s) return;
    uint32_t id = INPUT_DEV_USB_BASE + dev->slot;
    if (s->kind == USB_KIND_KEYBOARD) keyboard_report(s, id, data, len);
    else if (s->kind == USB_KIND_MOUSE) mouse_report(s, id, data, len);
}

/* The device stopped reporting (unplugged, or a transfer error): what it held
   down is released, or a key would repeat for good. */
void usb_hid_detach(uint8_t slot) {
    static const uint8_t idle[8];   /* a report with nothing pressed */
    hid_state_t *s = find(slot);
    if (!s) return;
    uint32_t id = INPUT_DEV_USB_BASE + slot;
    if (s->kind == USB_KIND_KEYBOARD) keyboard_report(s, id, idle, sizeof idle);
    else if (s->kind == USB_KIND_MOUSE) mouse_report(s, id, idle, 3);
    s->repeat_code = 0;
    s->used = 0;
}

void usb_hid_tick(void) {
    g_ticks++;
    for (int i = 0; i < XHCI_MAX_DEVICES; i++) {
        hid_state_t *s = &g_hid[i];
        if (!s->used || s->kind != USB_KIND_KEYBOARD || !s->repeat_code) continue;
        if ((int32_t)(g_ticks - s->repeat_next) >= 0) {
            input_key(INPUT_DEV_USB_BASE + s->slot, s->repeat_code, 1);
            s->repeat_next = g_ticks + REPEAT_RATE_TICKS;
        }
    }
}
