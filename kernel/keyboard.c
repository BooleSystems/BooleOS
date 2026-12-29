// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/keyboard.c — PS/2 keyboard driver (scancode set 1).
//
// Since 26-F this driver only translates: each make/break code becomes a
// BooleOS key event for Deflection (kernel/input.c), which builds the
// character and raw queues programs read. The 0xE0 prefix marks the extended
// keys (arrows, Home/End, right Ctrl/Alt); without it the keypad's navigation
// keys give the same key codes, as with Num Lock off.

#include "keyboard.h"
#include "input.h"
#include "arch/interrupts.h"
#include "arch/io.h"
#include <stdint.h>

#define KB_DATA_PORT   0x60
#define KB_STATUS_PORT 0x64
#define KB_STATUS_AUX      0x20   /* the waiting byte is from the mouse */
#define KB_STATUS_OUT_FULL 0x01   /* a byte waits in the output buffer */
/* Bytes read at most while flushing: the controller holds one byte and the
   keyboard a short queue behind it. A machine with no PS/2 controller reads
   0xFF from port 0x64 forever, so the loop must stop on its own. */
#define KB_FLUSH_MAX 64

/* The i8042 and the keyboard behind it, for keyboard_setup(). */
#define KB_COMMAND_PORT    0x64
#define KB_STATUS_IN_FULL  0x02   /* the controller has not taken the last write */
#define CMD_READ_CONFIG    0x20
#define CMD_WRITE_CONFIG   0x60
#define CMD_DISABLE_KBD    0xAD
#define CMD_ENABLE_KBD     0xAE
#define CFG_KBD_IRQ        0x01   /* IRQ 1 for keyboard bytes */
#define CFG_KBD_CLOCK_OFF  0x10   /* set = the keyboard port is disabled */
#define CFG_TRANSLATE      0x40   /* the controller turns set 2 into set 1 */
#define KBD_ENABLE_SCAN    0xF4
#define KBD_ACK            0xFA
/* Status reads before giving up: about 0.1 s on real hardware. */
#define KB_WAIT_LOOPS      100000

/* Set-1 make code -> key code, no prefix. */
static const uint8_t g_plain[128] = {
    [0x01] = KEY_ESC, [0x02] = KEY_1, [0x03] = KEY_2, [0x04] = KEY_3, [0x05] = KEY_4,
    [0x06] = KEY_5, [0x07] = KEY_6, [0x08] = KEY_7, [0x09] = KEY_8, [0x0A] = KEY_9,
    [0x0B] = KEY_0, [0x0C] = KEY_MINUS, [0x0D] = KEY_EQUAL, [0x0E] = KEY_BACKSPACE,
    [0x0F] = KEY_TAB, [0x10] = KEY_Q, [0x11] = KEY_W, [0x12] = KEY_E, [0x13] = KEY_R,
    [0x14] = KEY_T, [0x15] = KEY_Y, [0x16] = KEY_U, [0x17] = KEY_I, [0x18] = KEY_O,
    [0x19] = KEY_P, [0x1A] = KEY_LEFTBRACKET, [0x1B] = KEY_RIGHTBRACKET,
    [0x1C] = KEY_ENTER, [0x1D] = KEY_LEFTCTRL, [0x1E] = KEY_A, [0x1F] = KEY_S,
    [0x20] = KEY_D, [0x21] = KEY_F, [0x22] = KEY_G, [0x23] = KEY_H, [0x24] = KEY_J,
    [0x25] = KEY_K, [0x26] = KEY_L, [0x27] = KEY_SEMICOLON, [0x28] = KEY_APOSTROPHE,
    [0x29] = KEY_GRAVE, [0x2A] = KEY_LEFTSHIFT, [0x2B] = KEY_BACKSLASH,
    [0x2C] = KEY_Z, [0x2D] = KEY_X, [0x2E] = KEY_C, [0x2F] = KEY_V, [0x30] = KEY_B,
    [0x31] = KEY_N, [0x32] = KEY_M, [0x33] = KEY_COMMA, [0x34] = KEY_DOT,
    [0x35] = KEY_SLASH, [0x36] = KEY_RIGHTSHIFT, [0x37] = KEY_KPASTERISK,
    [0x38] = KEY_LEFTALT, [0x39] = KEY_SPACE, [0x3A] = KEY_CAPSLOCK,
    [0x3B] = KEY_F1, [0x3C] = KEY_F2, [0x3D] = KEY_F3, [0x3E] = KEY_F4,
    [0x3F] = KEY_F5, [0x40] = KEY_F6, [0x41] = KEY_F7, [0x42] = KEY_F8,
    [0x43] = KEY_F9, [0x44] = KEY_F10, [0x57] = KEY_F11, [0x58] = KEY_F12,
    [0x47] = KEY_HOME, [0x48] = KEY_UP, [0x49] = KEY_PAGEUP, [0x4B] = KEY_LEFT,
    [0x4D] = KEY_RIGHT, [0x4F] = KEY_END, [0x50] = KEY_DOWN, [0x51] = KEY_PAGEDOWN,
    [0x52] = KEY_INSERT, [0x53] = KEY_DELETE,
};

/* After 0xE0. Only the codes that differ from the plain table. */
static uint8_t extended(uint8_t make) {
    switch (make) {
    case 0x1C: return KEY_ENTER;      /* keypad Enter */
    case 0x1D: return KEY_RIGHTCTRL;
    case 0x35: return KEY_SLASH;      /* keypad / */
    case 0x38: return KEY_RIGHTALT;
    case 0x5B: return KEY_LEFTMETA;
    case 0x5C: return KEY_RIGHTMETA;
    case 0x2A: case 0x36: return KEY_NONE;   /* fake shifts around PrtSc */
    /* The navigation block, whose codes are the keypad's own. */
    case 0x47: case 0x48: case 0x49: case 0x4B: case 0x4D:
    case 0x4F: case 0x50: case 0x51: case 0x52: case 0x53:
        return g_plain[make];
    /* Anything else (media and power keys, PrtSc, unknown) is not a key
       here: read as the plain code it would type a letter. */
    default:   return KEY_NONE;
    }
}

static int g_e0 = 0;
static int g_e1_skip = 0;
static int g_dropped = 0;

int keyboard_dropped_at_init(void) { return g_dropped; }

static void keyboard_callback(uint32_t int_no) {
    (void)int_no;
    /* An IRQ1 with nothing to read: the flush in keyboard_init read the
       byte this edge was for. Port 0x60 then still holds the last byte, and
       reading it would replay that key. */
    uint8_t st = inb(KB_STATUS_PORT);
    if (!(st & KB_STATUS_OUT_FULL))
        return;
    /* A byte from the PS/2 mouse (0.31): it belongs to IRQ 12
       (kernel/drivers/ps2_mouse.c). Taking it here would cut a packet. */
    if (st & KB_STATUS_AUX)
        return;
    uint8_t sc = inb(KB_DATA_PORT);

    if (sc == 0xE0) { g_e0 = 1; return; }
    /* Pause sends E1 1D 45, then E1 9D C5: not mapped, and the two bytes
       after each E1 must not read as Ctrl and Num Lock. */
    if (sc == 0xE1) { g_e0 = 0; g_e1_skip = 2; return; }
    if (g_e1_skip) { g_e1_skip--; return; }

    uint8_t make = sc & 0x7F;
    uint8_t code = g_e0 ? extended(make) : g_plain[make];
    g_e0 = 0;
    input_key(INPUT_DEV_PS2_KBD, code, !(sc & 0x80));
}

static void drain(void) {
    for (int i = 0; i < KB_FLUSH_MAX && (inb(KB_STATUS_PORT) & KB_STATUS_OUT_FULL); i++) {
        (void)inb(KB_DATA_PORT);
        g_dropped++;
    }
}

static int write_port(uint16_t port, uint8_t v) {
    for (int i = 0; i < KB_WAIT_LOOPS; i++) {
        if (!(inb(KB_STATUS_PORT) & KB_STATUS_IN_FULL)) {
            outb(port, v);
            return 0;
        }
    }
    return -1;
}

/* The next byte that is not from the mouse, or -1. */
static int read_byte(void) {
    for (int i = 0; i < KB_WAIT_LOOPS; i++) {
        uint8_t st = inb(KB_STATUS_PORT);
        if (!(st & KB_STATUS_OUT_FULL)) continue;
        uint8_t b = inb(KB_DATA_PORT);
        if (!(st & KB_STATUS_AUX)) return b;
    }
    return -1;
}

/* Firmware (fast boot above all) can hand over a controller with IRQ 1 or the
   translation to set 1 off, or a keyboard that is not scanning: nothing would
   ever arrive. Every wait is bounded, and a machine with no controller (0xFF
   on the status port) is left alone. */
static void keyboard_setup(void) {
    if (inb(KB_STATUS_PORT) == 0xFF) return;
    /* the port off and the buffer empty, or a scancode is read as the
       configuration and written back */
    if (write_port(KB_COMMAND_PORT, CMD_DISABLE_KBD) < 0) return;
    drain();
    if (write_port(KB_COMMAND_PORT, CMD_READ_CONFIG) == 0) {
        int cfg = read_byte();
        if (cfg >= 0 && write_port(KB_COMMAND_PORT, CMD_WRITE_CONFIG) == 0)
            (void)write_port(KB_DATA_PORT,
                             (uint8_t)((cfg | CFG_KBD_IRQ | CFG_TRANSLATE) & ~CFG_KBD_CLOCK_OFF));
    }
    if (write_port(KB_COMMAND_PORT, CMD_ENABLE_KBD) < 0) return;
    if (write_port(KB_DATA_PORT, KBD_ENABLE_SCAN) < 0) return;
    /* a key pressed meanwhile may come before the answer */
    for (int i = 0; i < 8; i++) {
        int b = read_byte();
        if (b < 0 || b == KBD_ACK) break;
    }
}

void keyboard_init(void) {
    arch_irq_install(1, keyboard_callback);   /* IRQ 1: the PS/2 keyboard */

    /* A key that arrived before the PIC was set up (Enter to leave the GRUB
       menu, released while the kernel boots) left its byte in the
       controller, and the PIC's reset dropped the IRQ1 edge for it. The
       controller raises IRQ1 again only after that byte is read, so without
       this the keyboard stays silent until a reboot. Interrupts are still
       off here (kmain enables them after keyboard_init), so the bytes are
       dropped, not handled: they are leftovers from before the kernel. */
    drain();
    keyboard_setup();
    g_e0 = 0;
}
