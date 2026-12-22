// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/input.c — Deflection, the kernel-wide input queue (Phase 26-F).
//
// One place turns key events into what programs read:
//   - the event queue (SYS_INPUT_EVENT): every event, as is;
//   - the character queue (SYS_READ fd 0, Safe Mode): ASCII from US QWERTY,
//     with Shift, and 0x03 for Ctrl+C;
//   - the legacy raw queue (SYS_READ_RAW, used by edit): the PS/2 set-1 make
//     code of the key plus the Ctrl (bit 8) and Shift (bit 9) bits, exactly
//     what the PS/2 driver produced before 26-F, so a program built for an
//     older release reads the same values from a USB keyboard.
// The three queues are independent: a program that reads one never sees the
// others drained. Writers run in IRQ context with interrupts off and never
// nest; a reader only moves its own tail.

#include "input.h"
#include "arch/cpu.h"

#define QSIZE 256u   /* power of two; the indexes wrap with & (QSIZE - 1) */

static char              g_chars[QSIZE];
static volatile uint32_t g_chars_head, g_chars_tail;
static uint16_t          g_raw[QSIZE];
static volatile uint32_t g_raw_head, g_raw_tail;
static input_event_t     g_events[QSIZE];
static volatile uint32_t g_ev_head, g_ev_tail;
static uint32_t          g_ev_total;

static uint8_t g_held[KEY_COUNT];   /* 1 while a key is down (any device) */

/* Super tap: Super went down with nothing else held, and no other key went
   down before it came up. */
static uint8_t g_super_alone;
static void  (*g_super_tap_hook)(void);

void input_set_super_tap_hook(void (*hook)(void)) { g_super_tap_hook = hook; }

static int is_super(uint16_t code) { return code == KEY_LEFTMETA || code == KEY_RIGHTMETA; }

static int other_key_held(uint16_t except) {
    for (uint32_t k = 1; k < KEY_COUNT; k++)
        if (k != except && g_held[k]) return 1;
    return 0;
}

/* US QWERTY, indexed by key code. 0 = no character. */
static const char g_ascii[KEY_COUNT] = {
    [KEY_A] = 'a', [KEY_B] = 'b', [KEY_C] = 'c', [KEY_D] = 'd', [KEY_E] = 'e',
    [KEY_F] = 'f', [KEY_G] = 'g', [KEY_H] = 'h', [KEY_I] = 'i', [KEY_J] = 'j',
    [KEY_K] = 'k', [KEY_L] = 'l', [KEY_M] = 'm', [KEY_N] = 'n', [KEY_O] = 'o',
    [KEY_P] = 'p', [KEY_Q] = 'q', [KEY_R] = 'r', [KEY_S] = 's', [KEY_T] = 't',
    [KEY_U] = 'u', [KEY_V] = 'v', [KEY_W] = 'w', [KEY_X] = 'x', [KEY_Y] = 'y',
    [KEY_Z] = 'z',
    [KEY_0] = '0', [KEY_1] = '1', [KEY_2] = '2', [KEY_3] = '3', [KEY_4] = '4',
    [KEY_5] = '5', [KEY_6] = '6', [KEY_7] = '7', [KEY_8] = '8', [KEY_9] = '9',
    [KEY_ENTER] = '\n', [KEY_ESC] = 27, [KEY_BACKSPACE] = '\b', [KEY_TAB] = '\t',
    [KEY_SPACE] = ' ', [KEY_MINUS] = '-', [KEY_EQUAL] = '=',
    [KEY_LEFTBRACKET] = '[', [KEY_RIGHTBRACKET] = ']', [KEY_BACKSLASH] = '\\',
    [KEY_SEMICOLON] = ';', [KEY_APOSTROPHE] = '\'', [KEY_GRAVE] = '`',
    [KEY_COMMA] = ',', [KEY_DOT] = '.', [KEY_SLASH] = '/', [KEY_KPASTERISK] = '*',
};

static const char g_ascii_shift[KEY_COUNT] = {
    [KEY_A] = 'A', [KEY_B] = 'B', [KEY_C] = 'C', [KEY_D] = 'D', [KEY_E] = 'E',
    [KEY_F] = 'F', [KEY_G] = 'G', [KEY_H] = 'H', [KEY_I] = 'I', [KEY_J] = 'J',
    [KEY_K] = 'K', [KEY_L] = 'L', [KEY_M] = 'M', [KEY_N] = 'N', [KEY_O] = 'O',
    [KEY_P] = 'P', [KEY_Q] = 'Q', [KEY_R] = 'R', [KEY_S] = 'S', [KEY_T] = 'T',
    [KEY_U] = 'U', [KEY_V] = 'V', [KEY_W] = 'W', [KEY_X] = 'X', [KEY_Y] = 'Y',
    [KEY_Z] = 'Z',
    [KEY_0] = ')', [KEY_1] = '!', [KEY_2] = '@', [KEY_3] = '#', [KEY_4] = '$',
    [KEY_5] = '%', [KEY_6] = '^', [KEY_7] = '&', [KEY_8] = '*', [KEY_9] = '(',
    [KEY_ENTER] = '\n', [KEY_ESC] = 27, [KEY_BACKSPACE] = '\b', [KEY_TAB] = '\t',
    [KEY_SPACE] = ' ', [KEY_MINUS] = '_', [KEY_EQUAL] = '+',
    [KEY_LEFTBRACKET] = '{', [KEY_RIGHTBRACKET] = '}', [KEY_BACKSLASH] = '|',
    [KEY_SEMICOLON] = ':', [KEY_APOSTROPHE] = '"', [KEY_GRAVE] = '~',
    [KEY_COMMA] = '<', [KEY_DOT] = '>', [KEY_SLASH] = '?', [KEY_KPASTERISK] = '*',
};

/* PS/2 set-1 make code of each key, without the 0xE0 prefix: the legacy raw
   value (edit.c reads 0x48/0x50/0x4B/0x4D for the arrows, 0x53 for Delete). */
static const uint8_t g_set1[KEY_COUNT] = {
    [KEY_A] = 0x1E, [KEY_B] = 0x30, [KEY_C] = 0x2E, [KEY_D] = 0x20, [KEY_E] = 0x12,
    [KEY_F] = 0x21, [KEY_G] = 0x22, [KEY_H] = 0x23, [KEY_I] = 0x17, [KEY_J] = 0x24,
    [KEY_K] = 0x25, [KEY_L] = 0x26, [KEY_M] = 0x32, [KEY_N] = 0x31, [KEY_O] = 0x18,
    [KEY_P] = 0x19, [KEY_Q] = 0x10, [KEY_R] = 0x13, [KEY_S] = 0x1F, [KEY_T] = 0x14,
    [KEY_U] = 0x16, [KEY_V] = 0x2F, [KEY_W] = 0x11, [KEY_X] = 0x2D, [KEY_Y] = 0x15,
    [KEY_Z] = 0x2C,
    [KEY_1] = 0x02, [KEY_2] = 0x03, [KEY_3] = 0x04, [KEY_4] = 0x05, [KEY_5] = 0x06,
    [KEY_6] = 0x07, [KEY_7] = 0x08, [KEY_8] = 0x09, [KEY_9] = 0x0A, [KEY_0] = 0x0B,
    [KEY_ENTER] = 0x1C, [KEY_ESC] = 0x01, [KEY_BACKSPACE] = 0x0E, [KEY_TAB] = 0x0F,
    [KEY_SPACE] = 0x39, [KEY_MINUS] = 0x0C, [KEY_EQUAL] = 0x0D,
    [KEY_LEFTBRACKET] = 0x1A, [KEY_RIGHTBRACKET] = 0x1B, [KEY_BACKSLASH] = 0x2B,
    [KEY_SEMICOLON] = 0x27, [KEY_APOSTROPHE] = 0x28, [KEY_GRAVE] = 0x29,
    [KEY_COMMA] = 0x33, [KEY_DOT] = 0x34, [KEY_SLASH] = 0x35, [KEY_CAPSLOCK] = 0x3A,
    [KEY_F1] = 0x3B, [KEY_F2] = 0x3C, [KEY_F3] = 0x3D, [KEY_F4] = 0x3E,
    [KEY_F5] = 0x3F, [KEY_F6] = 0x40, [KEY_F7] = 0x41, [KEY_F8] = 0x42,
    [KEY_F9] = 0x43, [KEY_F10] = 0x44, [KEY_F11] = 0x57, [KEY_F12] = 0x58,
    [KEY_INSERT] = 0x52, [KEY_HOME] = 0x47, [KEY_PAGEUP] = 0x49, [KEY_DELETE] = 0x53,
    [KEY_END] = 0x4F, [KEY_PAGEDOWN] = 0x51, [KEY_RIGHT] = 0x4D, [KEY_LEFT] = 0x4B,
    [KEY_DOWN] = 0x50, [KEY_UP] = 0x48,
    [KEY_LEFTALT] = 0x38, [KEY_RIGHTALT] = 0x38, [KEY_LEFTMETA] = 0x5B,
    [KEY_RIGHTMETA] = 0x5C, [KEY_KPASTERISK] = 0x37,
};

static uint32_t modifiers(void) {
    uint32_t m = 0;
    if (g_held[KEY_LEFTSHIFT] || g_held[KEY_RIGHTSHIFT]) m |= INPUT_MOD_SHIFT;
    if (g_held[KEY_LEFTCTRL]  || g_held[KEY_RIGHTCTRL])  m |= INPUT_MOD_CTRL;
    if (g_held[KEY_LEFTALT]   || g_held[KEY_RIGHTALT])   m |= INPUT_MOD_ALT;
    if (g_held[KEY_LEFTMETA]  || g_held[KEY_RIGHTMETA])  m |= INPUT_MOD_META;
    return m;
}

/* The last slots of the queue are kept for releases: a press or a motion is
   dropped before they are touched. */
#define EV_RESERVE 32u

/* A release is never lost (a program would see the key held for ever): in a
   completely full queue it takes the place of the oldest event. Motion that
   finds no room is added to the motion already at the end of the queue. */
static void push_event(uint16_t type, uint16_t code, int dx, int dy, uint32_t dev) {
    uint32_t flags = irq_save();
    uint32_t next = (g_ev_head + 1) & (QSIZE - 1);
    uint32_t used = (g_ev_head - g_ev_tail) & (QSIZE - 1);
    int release = type == INPUT_EV_KEY_UP || type == INPUT_EV_BUTTON_UP;
    g_ev_total++;
    if (!release && used >= QSIZE - 1 - EV_RESERVE) {
        if (type == INPUT_EV_MOVE && used) {
            input_event_t *last = &g_events[(g_ev_head - 1) & (QSIZE - 1)];
            if (last->type == INPUT_EV_MOVE && last->device_id == dev) {
                int x = last->dx + dx, y = last->dy + dy;
                last->dx = (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
                last->dy = (int16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y);
            }
        }
        irq_restore(flags);
        return;
    }
    if (next == g_ev_tail) g_ev_tail = (g_ev_tail + 1) & (QSIZE - 1);
    input_event_t *e = &g_events[g_ev_head];
    e->type = type;
    e->code = code;
    e->dx = (int16_t)dx;
    e->dy = (int16_t)dy;
    e->device_id = dev;
    e->modifiers = modifiers();
    g_ev_head = next;
    irq_restore(flags);
}

static void push_char(char c) {
    uint32_t next = (g_chars_head + 1) & (QSIZE - 1);
    if (next == g_chars_tail) return;
    g_chars[g_chars_head] = c;
    g_chars_head = next;
}

static void push_raw(uint16_t v) {
    uint32_t next = (g_raw_head + 1) & (QSIZE - 1);
    if (next == g_raw_tail) return;
    g_raw[g_raw_head] = v;
    g_raw_head = next;
}

void input_key(uint32_t device_id, uint16_t code, int down) {
    if (code == KEY_NONE || code >= KEY_COUNT) return;
    if (down) {
        if (is_super(code)) {
            if (!g_held[code]) g_super_alone = !other_key_held(code);
        } else {
            g_super_alone = 0;
        }
        g_held[code] = 1;
    } else {
        int was_held = g_held[code];
        g_held[code] = 0;
        push_event(INPUT_EV_KEY_UP, code, 0, 0, device_id);
        if (is_super(code) && was_held && g_super_alone) {
            g_super_alone = 0;
            if (g_super_tap_hook) g_super_tap_hook();
        }
        return;
    }
    push_event(INPUT_EV_KEY_DOWN, code, 0, 0, device_id);

    /* Shift and Ctrl only change what the other keys produce (the PS/2
       driver never queued them either); every other key, Alt included,
       goes to the raw queue even without a character. */
    if (code == KEY_LEFTSHIFT || code == KEY_RIGHTSHIFT ||
        code == KEY_LEFTCTRL  || code == KEY_RIGHTCTRL)
        return;

    uint32_t m = modifiers();
    int shift = (m & INPUT_MOD_SHIFT) != 0;
    int ctrl  = (m & INPUT_MOD_CTRL) != 0;
    if (g_set1[code])
        push_raw((uint16_t)(g_set1[code] | (ctrl ? 0x100 : 0) | (shift ? 0x200 : 0)));

    char c = (ctrl && code == KEY_C) ? 0x03 : (shift ? g_ascii_shift[code] : g_ascii[code]);
    if (c) push_char(c);
}

void input_move(uint32_t device_id, int dx, int dy) {
    if (dx || dy) push_event(INPUT_EV_MOVE, 0, dx, dy, device_id);
}

void input_button(uint32_t device_id, uint16_t button, int down) {
    push_event(down ? INPUT_EV_BUTTON_DOWN : INPUT_EV_BUTTON_UP, button, 0, 0, device_id);
}

/* The readers run with interrupts on and more than one process can read:
   each take is one interrupt-off step. */
int input_read_char(void) {
    uint32_t flags = irq_save();
    int r = -1;
    if (g_chars_head != g_chars_tail) {
        r = (unsigned char)g_chars[g_chars_tail];
        g_chars_tail = (g_chars_tail + 1) & (QSIZE - 1);
    }
    irq_restore(flags);
    return r;
}

int input_read_legacy_raw(void) {
    uint32_t flags = irq_save();
    int r = -1;
    if (g_raw_head != g_raw_tail) {
        r = g_raw[g_raw_tail];
        g_raw_tail = (g_raw_tail + 1) & (QSIZE - 1);
    }
    irq_restore(flags);
    return r;
}

int input_read_event(input_event_t *ev) {
    uint32_t flags = irq_save();
    int got = g_ev_head != g_ev_tail;
    if (got) {
        *ev = g_events[g_ev_tail];
        g_ev_tail = (g_ev_tail + 1) & (QSIZE - 1);
    }
    irq_restore(flags);
    return got;
}

void input_flush_all(void) {
    g_chars_tail = g_chars_head;
    g_raw_tail = g_raw_head;
    g_ev_tail = g_ev_head;
}

void input_flush_text(void) {
    g_chars_tail = g_chars_head;
    g_raw_tail = g_raw_head;
}

int input_take_ctrl_c(void) {
    int found = 0;
    for (uint32_t i = g_chars_tail; i != g_chars_head; i = (i + 1) & (QSIZE - 1))
        if (g_chars[i] == 0x03) { found = 1; break; }
    if (found) {
        g_chars_tail = g_chars_head;
        g_raw_tail = g_raw_head;
    }
    return found;
}

void input_flush_events(void) {
    g_ev_tail = g_ev_head;
}

uint32_t input_event_count(void) {
    return g_ev_total;
}
