// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/tools/test_input_queue.c - host-side test of Deflection, the
 * kernel's input queue (kernel/input.c, docs/input.md).
 *
 * Compiles the REAL kernel/input.c (it needs nothing but <stdint.h>) and
 * feeds it fake key, button and mouse events the way the PS/2 and USB
 * drivers do, then reads them back through the same functions the system
 * calls use. No QEMU and no USB device: the drivers themselves are covered
 * by the usb_hid test case; this checks the queue in between.
 *
 *   - a key press and release come back as two events, in order, with the
 *     device id and the modifiers held at the time;
 *   - the character queue gives ASCII with Shift, and 0x03 for Ctrl+C;
 *   - the legacy raw queue gives the PS/2 set-1 code with the Ctrl and
 *     Shift bits (what `edit` reads);
 *   - mouse motion and buttons are events only, never characters;
 *   - reading one queue leaves the others alone, flush empties them;
 *   - a full queue merges motion, never loses a release, and the
 *     indexes wrap correctly after many rounds.
 *
 * Prints one line per check and "ALL OK" at the end; exit status 1 on any
 * failure. Run by `make test-input` and the input_queue test case. */

#include <stdio.h>
#include <string.h>
#include "input.h"

static int g_fail = 0;

static void check(int ok, const char *what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) g_fail = 1;
}

static int events_pending(void) {
    int n = 0;
    input_event_t ev;
    while (input_read_event(&ev)) n++;
    return n;
}

int main(void) {
    input_event_t ev;

    /* 1. empty queues */
    check(input_read_event(&ev) == 0 && input_read_char() == -1 &&
          input_read_legacy_raw() == -1, "empty queues read as empty");

    /* 2. one key from a USB keyboard (device 16) */
    input_key(16, KEY_A, 1);
    input_key(16, KEY_A, 0);
    int ok = input_read_event(&ev) == 1 && ev.type == INPUT_EV_KEY_DOWN &&
             ev.code == KEY_A && ev.device_id == 16 && ev.modifiers == 0;
    ok = ok && input_read_event(&ev) == 1 && ev.type == INPUT_EV_KEY_UP && ev.code == KEY_A;
    ok = ok && input_read_event(&ev) == 0;
    check(ok, "key down and up come back as two events, in order, with the device id");
    check(input_read_char() == 'a' && input_read_char() == -1, "the key gives one character, 'a'");
    check(input_read_legacy_raw() == 0x1E && input_read_legacy_raw() == -1,
          "the legacy raw queue gives the set-1 code 0x1E");

    /* 3. Shift */
    input_key(1, KEY_LEFTSHIFT, 1);
    input_key(1, KEY_1, 1);
    input_key(1, KEY_1, 0);
    input_key(1, KEY_LEFTSHIFT, 0);
    int c = input_read_char();
    int raw = input_read_legacy_raw();
    check(c == '!' && input_read_char() == -1, "Shift+1 gives '!' and no character for Shift itself");
    check(raw == (0x02 | 0x200) && input_read_legacy_raw() == -1,
          "Shift+1 in the raw queue is 0x02 with the Shift bit");
    ok = input_read_event(&ev) == 1 && ev.code == KEY_LEFTSHIFT;
    ok = ok && input_read_event(&ev) == 1 && ev.code == KEY_1 &&
         (ev.modifiers & INPUT_MOD_SHIFT);
    check(ok && events_pending() == 2, "events carry the Shift modifier while it is held");

    /* 4. Ctrl+C */
    input_key(1, KEY_LEFTCTRL, 1);
    input_key(1, KEY_C, 1);
    input_key(1, KEY_C, 0);
    input_key(1, KEY_LEFTCTRL, 0);
    check(input_read_char() == 0x03, "Ctrl+C gives 0x03");
    check(input_read_legacy_raw() == (0x2E | 0x100), "Ctrl+C in the raw queue is 0x2E with the Ctrl bit");
    input_flush_all();

    /* 5. mouse */
    input_move(17, 5, -3);
    input_move(17, 0, 0);               /* no motion: no event */
    input_button(17, BTN_LEFT, 1);
    input_button(17, BTN_LEFT, 0);
    ok = input_read_event(&ev) == 1 && ev.type == INPUT_EV_MOVE && ev.dx == 5 && ev.dy == -3 &&
         ev.device_id == 17;
    ok = ok && input_read_event(&ev) == 1 && ev.type == INPUT_EV_BUTTON_DOWN && ev.code == BTN_LEFT;
    ok = ok && input_read_event(&ev) == 1 && ev.type == INPUT_EV_BUTTON_UP;
    ok = ok && input_read_event(&ev) == 0;
    check(ok, "mouse motion and buttons are events; a zero move is dropped");
    check(input_read_char() == -1 && input_read_legacy_raw() == -1,
          "the mouse puts nothing in the character or raw queues");

    /* 6. independent queues and flush */
    input_key(1, KEY_B, 1);
    input_key(1, KEY_B, 0);
    check(input_read_char() == 'b', "reading the character queue...");
    check(events_pending() == 2 && input_read_legacy_raw() == 0x30,
          "...leaves the event and raw queues as they were");
    input_key(1, KEY_D, 1);
    input_flush_text();
    check(input_read_char() == -1 && input_read_legacy_raw() == -1 && events_pending() == 1,
          "input_flush_text() empties the text queues only");
    input_key(1, KEY_D, 0);
    input_flush_events();
    check(input_read_event(&ev) == 0, "input_flush_events() empties the event queue");

    /* 7. full queue: the last 32 of the 255 slots are kept for releases, so 223
       motions are queued and the later ones are added to the last of them */
    uint32_t before = input_event_count();
    for (int i = 0; i < 300; i++) input_move(16, i + 1, 0);
    int n = 0, in_order = 1;
    while (input_read_event(&ev)) {
        n++;
        if (ev.dx != (n < 223 ? n : (223 + 300) * 78 / 2)) in_order = 0;
    }
    check(n == 223 && in_order, "a full queue merges further motion into the last entry");
    check(input_event_count() - before == 300, "every event pushed is counted, dropped ones too");

    /* releases get in even when nothing else does: past 255 the oldest goes */
    for (int i = 0; i < 300; i++) input_move(16, 1, 0);
    for (int i = 0; i < 40; i++) input_button(16, BTN_LEFT, 0);
    n = 0;
    int ups = 0;
    while (input_read_event(&ev)) { n++; if (ev.type == INPUT_EV_BUTTON_UP) ups++; }
    check(n == 255 && ups == 40, "a release is never dropped");

    /* 8. wrap-around: many rounds of push and read */
    ok = 1;
    for (int round = 0; round < 1000 && ok; round++) {
        input_key(1, (uint16_t)(KEY_A + round % 26), 1);
        ok = input_read_event(&ev) == 1 && ev.code == KEY_A + round % 26 &&
             input_read_char() == 'a' + round % 26;
        input_flush_all();
    }
    check(ok, "1000 rounds past the end of the ring read back correctly");

    /* 9. bad codes */
    input_key(1, KEY_NONE, 1);
    input_key(1, KEY_COUNT, 1);
    input_key(1, 0xFFFF, 1);
    check(input_read_event(&ev) == 0 && input_read_char() == -1,
          "unknown key codes are ignored");

    puts(g_fail ? "FAILED" : "ALL OK");
    return g_fail;
}
