// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/ps2_mouse.h — PS/2 mouse (i8042 aux port, IRQ 12). 0.31.

#ifndef PS2_MOUSE_H
#define PS2_MOUSE_H

#include <stdint.h>

/* Turns the aux port on and starts the mouse. 0 = a mouse answered and IRQ
   12 is installed; -1 = no mouse (nothing else changes). Call after
   keyboard_init(), with interrupts still off. */
int ps2_mouse_init(void);

int ps2_mouse_present(void);

/* Bytes dropped while finding the start of a packet (diagnostics). */
uint32_t ps2_mouse_dropped(void);

/* One byte from the mouse. The IRQ handler calls it; exposed for tests. */
void ps2_mouse_byte(uint8_t b);

#endif
