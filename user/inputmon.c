// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/user/inputmon.c — prints every input event (Phase 26) until Esc.
   One line per event, e.g. "ev key_down code=1 dev=17 mods=0": code is the
   BooleOS key code (kernel/input_event.h), dev is 1 for the PS/2 keyboard
   and 16 + slot for a USB device. A tool for checking a keyboard or mouse,
   and what the usb_hid test case reads. */
#include "lib/booleos.h"
#include "lib/messages.h"

static void out(const char *s) {
    nos_write(1, s, (unsigned)strlen(s));
}

static void out_int(int v) {
    char b[12];
    int i = 11;
    unsigned u = v < 0 ? (unsigned)(-v) : (unsigned)v;
    b[i] = 0;
    do { b[--i] = (char)('0' + u % 10); u /= 10; } while (u);
    if (v < 0) b[--i] = '-';
    out(b + i);
}

void _start(void) {
    input_event_t ev;
    out(msg(UMSG_IM_BANNER));
    unsigned flags = INPUT_EV_BLOCK | INPUT_EV_FLUSH;   /* drop the Enter that started us */
    for (;;) {
        if (nos_input_event(&ev, flags) != 1) break;
        flags = INPUT_EV_BLOCK;
        switch (ev.type) {
        case INPUT_EV_KEY_DOWN:    out(msg(UMSG_IM_KEY_DOWN)); out_int(ev.code); break;
        case INPUT_EV_KEY_UP:      out(msg(UMSG_IM_KEY_UP)); out_int(ev.code); break;
        case INPUT_EV_BUTTON_DOWN: out(msg(UMSG_IM_BUTTON_DOWN)); out_int(ev.code); break;
        case INPUT_EV_BUTTON_UP:   out(msg(UMSG_IM_BUTTON_UP)); out_int(ev.code); break;
        case INPUT_EV_MOVE:
            out(msg(UMSG_IM_MOVE)); out_int(ev.dx);
            out(" dy="); out_int(ev.dy);
            break;
        default:                   out(msg(UMSG_IM_UNKNOWN)); out_int(ev.type); break;
        }
        out(msg(UMSG_IM_DEV)); out_int((int)ev.device_id);
        out(msg(UMSG_IM_MODS)); out_int((int)ev.modifiers);
        out("\n");
        if (ev.type == INPUT_EV_KEY_DOWN && ev.code == KEY_ESC) break;
    }
    out(msg(UMSG_IM_BYE));
    nos_exit(0);
}
