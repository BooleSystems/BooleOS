// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/ps2_mouse.c — PS/2 mouse on the i8042's second port (0.31).
//
// The mouse sits on the auxiliary port of the same controller as the PS/2
// keyboard (ports 0x60/0x64) and interrupts on IRQ 12. It sends packets of 3
// bytes: buttons and sign/overflow bits, then X and Y movement. The driver
// feeds Deflection (kernel/input.h) like the USB mouse does, so Raster and
// SYS_INPUT_EVENT see the same events from either. v86 (the site's Try It)
// and many older PCs have only a PS/2 mouse. See docs/input.md.
//
// Only the standard 3-byte protocol is used: no wheel (IntelliMouse's
// 4-byte packets need a magic sample-rate sequence, and nothing reads a
// wheel yet).

#include "ps2_mouse.h"
#include "../input.h"
#include "../timer.h"
#include "arch/io.h"
#include "arch/interrupts.h"
#include "arch/cpu.h"
#include <stdint.h>

#define PS2_DATA    0x60
#define PS2_STATUS  0x64   /* read */
#define PS2_COMMAND 0x64   /* write */

#define ST_OUT_FULL 0x01   /* a byte waits in the output buffer */
#define ST_IN_FULL  0x02   /* the controller has not taken the last write yet */
#define ST_AUX      0x20   /* the waiting byte came from the mouse */

#define CMD_READ_CONFIG  0x20
#define CMD_WRITE_CONFIG 0x60
#define CMD_DISABLE_AUX  0xA7
#define CMD_ENABLE_AUX   0xA8
#define CMD_DISABLE_KBD  0xAD
#define CMD_ENABLE_KBD   0xAE
#define CMD_WRITE_AUX    0xD4   /* the next byte written to 0x60 goes to the mouse */

#define CFG_AUX_IRQ      0x02   /* IRQ 12 for mouse bytes */
#define CFG_KBD_CLOCK_OFF 0x10  /* set = the keyboard port is disabled */
#define CFG_AUX_CLOCK_OFF 0x20  /* set = the mouse port is disabled */

#define MOUSE_SET_DEFAULTS 0xF6
#define MOUSE_ENABLE       0xF4   /* start sending packets */
#define MOUSE_DISABLE      0xF5   /* stop sending packets */
#define MOUSE_ACK          0xFA

/* Polls on the status port. Each inb() is roughly a microsecond on real
   hardware, so this is tens of milliseconds at most, and only at boot. A
   machine with no mouse port simply never answers. */
#define WAIT_LOOPS 100000

#define PKT_ALWAYS_1  0x08   /* bit 3 of the first byte: always set, used to resync */
#define PKT_X_SIGN    0x10
#define PKT_Y_SIGN    0x20
#define PKT_X_OVER    0x40
#define PKT_Y_OVER    0x80

static int g_present;
static uint8_t g_pkt[3];
static int g_have;
static uint8_t g_buttons;
static uint32_t g_dropped;

static int wait_write(void) {
    for (int i = 0; i < WAIT_LOOPS; i++)
        if (!(inb(PS2_STATUS) & ST_IN_FULL)) return 0;
    return -1;
}

/* The next byte from the mouse. A keyboard byte that shows up while the
   driver waits (a key pressed during these few milliseconds of boot) is
   read and dropped, as the keyboard's own init drops what came before it:
   left in place it would block the mouse's answer behind it. */
static int read_aux(void) {
    for (int i = 0; i < WAIT_LOOPS; i++) {
        uint8_t st = inb(PS2_STATUS);
        if (!(st & ST_OUT_FULL)) continue;
        uint8_t b = inb(PS2_DATA);
        if (st & ST_AUX) return b;
    }
    return -1;
}

static int controller_cmd(uint8_t cmd) {
    if (wait_write() < 0) return -1;
    outb(PS2_COMMAND, cmd);
    return 0;
}

static int mouse_cmd(uint8_t cmd) {
    if (controller_cmd(CMD_WRITE_AUX) < 0) return -1;
    if (wait_write() < 0) return -1;
    outb(PS2_DATA, cmd);
    return read_aux() == MOUSE_ACK ? 0 : -1;
}

/* Exposed for the host test (tools/test/host): one byte from the port, the
   whole packet logic, no I/O. */
void ps2_mouse_byte(uint8_t b) {
    if (g_have == 0 && !(b & PKT_ALWAYS_1)) {
        g_dropped++;          /* out of step: wait for a byte that can start a packet */
        return;
    }
    g_pkt[g_have++] = b;
    if (g_have < 3) return;
    g_have = 0;

    uint8_t flags = g_pkt[0];
    uint8_t buttons = flags & 7;   /* bit 0 left, bit 1 right, bit 2 middle */
    for (int i = 0; i < 3; i++) {
        uint8_t bit = (uint8_t)(1u << i);
        if ((buttons ^ g_buttons) & bit)
            input_button(INPUT_DEV_PS2_MOUSE, (uint16_t)(BTN_LEFT + i), (buttons & bit) != 0);
    }
    g_buttons = buttons;

    if (flags & (PKT_X_OVER | PKT_Y_OVER)) return;   /* the counts are garbage */
    int dx = (int)g_pkt[1] - ((flags & PKT_X_SIGN) ? 256 : 0);
    int dy = (int)g_pkt[2] - ((flags & PKT_Y_SIGN) ? 256 : 0);
    /* PS/2 counts Y up; Deflection, like USB HID, counts it down. */
    if (dx || dy) input_move(INPUT_DEV_PS2_MOUSE, dx, -dy);
}

static void mouse_irq(uint32_t int_no) {
    (void)int_no;
    uint8_t st = inb(PS2_STATUS);
    if (!(st & ST_OUT_FULL)) return;
    /* A keyboard byte: IRQ1 reads it. Reading it here would take a key away
       from the keyboard driver. */
    if (!(st & ST_AUX)) return;
    /* The three bytes of a packet come together. After a 50 ms gap the rest
       of a half-received one is not coming: start over, or every packet from
       here on would be read one byte out of step. */
    static uint32_t last;
    uint32_t now = timer_get_ticks();
    if (g_have && now - last > timer_freq() / 20) { g_have = 0; g_dropped++; }
    last = now;
    ps2_mouse_byte(inb(PS2_DATA));
}

/* Drops whatever waits in the output buffer. */
static void drain(void) {
    for (int i = 0; i < 16 && (inb(PS2_STATUS) & ST_OUT_FULL); i++) (void)inb(PS2_DATA);
}

/* The controller's configuration byte, or -1. The keyboard port is disabled
   and the buffer drained first: a scancode read as the configuration and
   written back can turn the keyboard off. */
static int read_config(void) {
    drain();
    if (controller_cmd(CMD_READ_CONFIG) < 0) return -1;
    for (int i = 0; i < WAIT_LOOPS; i++) {
        uint8_t st = inb(PS2_STATUS);
        if (st & ST_OUT_FULL) {
            uint8_t b = inb(PS2_DATA);
            if (!(st & ST_AUX)) return b;
        }
    }
    return -1;
}

int ps2_mouse_init(void) {
    uint32_t flags = irq_save();
    int ok = -1;

    if (controller_cmd(CMD_DISABLE_KBD) == 0 &&
        controller_cmd(CMD_ENABLE_AUX) == 0 &&
        mouse_cmd(MOUSE_SET_DEFAULTS) == 0 &&
        mouse_cmd(MOUSE_ENABLE) == 0) {
        /* Only now let mouse bytes raise IRQ 12: the answers above were
           polled. */
        int cfg = read_config();
        if (cfg >= 0 && controller_cmd(CMD_WRITE_CONFIG) == 0 && wait_write() == 0) {
            outb(PS2_DATA, (uint8_t)((cfg | CFG_AUX_IRQ) & ~(CFG_AUX_CLOCK_OFF | CFG_KBD_CLOCK_OFF)));
            ok = 0;
        }
    }
    if (ok != 0) {
        /* A half set up mouse must not keep sending: its bytes would sit in
           the output buffer the keyboard shares. */
        (void)mouse_cmd(MOUSE_DISABLE);
        (void)controller_cmd(CMD_DISABLE_AUX);
        drain();
    }
    (void)controller_cmd(CMD_ENABLE_KBD);

    if (ok == 0) {
        g_have = 0;
        g_buttons = 0;
        g_present = 1;
        arch_irq_install(12, mouse_irq);   /* IRQ 12: the PS/2 mouse */
    }
    irq_restore(flags);
    return ok;
}

int ps2_mouse_present(void) { return g_present; }
uint32_t ps2_mouse_dropped(void) { return g_dropped; }
