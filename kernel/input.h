// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/input.h — Deflection, the kernel-wide input queue (Phase 26-F).
//
// Drivers call input_key()/input_move()/input_button() with BooleOS key codes
// (input_event.h); everything that reads input (SYS_READ, SYS_READ_RAW,
// SYS_INPUT_EVENT, Safe Mode) reads from here. The producers run in interrupt
// context (IRQ1 and IRQ12 for PS/2, the timer IRQ for USB), never nested, so the queues
// have one writer at a time. See docs/input.md.

#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>
#include "input_event.h"

#define INPUT_DEV_PS2_KBD  1u    /* fixed id of the PS/2 keyboard */
#define INPUT_DEV_PS2_MOUSE 2u   /* fixed id of the PS/2 mouse (0.31) */
#define INPUT_DEV_USB_BASE 16u   /* USB devices: 16 + xHCI slot id */

/* Producers (driver side). */
void input_key(uint32_t device_id, uint16_t code, int down);
void input_move(uint32_t device_id, int dx, int dy);
void input_button(uint32_t device_id, uint16_t button, int down);

/* Consumers. Non-blocking: -1 / 0 when empty. */
int  input_read_char(void);              /* next character (ASCII, 0x03 = Ctrl+C) */
int  input_read_legacy_raw(void);        /* PS/2 set-1 make code | bit 8 Ctrl | bit 9 Shift */
int  input_read_event(input_event_t *ev);/* 1 and *ev filled, or 0 */
void input_flush_all(void);              /* drops everything buffered */
void input_flush_text(void);             /* drops the character and legacy raw queues */
int  input_take_ctrl_c(void);            /* 1 if a Ctrl+C (0x03) is waiting: then drops both
                                            text queues, what was typed before it included.
                                            Call with interrupts off. */
void input_flush_events(void);           /* drops the event queue */
uint32_t input_event_count(void);        /* events pushed since boot (diagnostics) */

/* The Super key pressed and released alone, with no other key down in
   between (Phase 28, docs/input.md "Super key"): input_key() calls the hook,
   in IRQ context. 0 = no hook (the host test of this file sets none). The
   key events themselves are queued as always. */
void input_set_super_tap_hook(void (*hook)(void));

#endif
