// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/keyboard.h — PS/2 keyboard driver. It feeds Deflection
// (input.h); read input through the HAL (input_poll_key()/input_poll_raw()).
#ifndef KEYBOARD_H
#define KEYBOARD_H
void keyboard_init(void);
/* Bytes keyboard_init() found waiting in the PS/2 controller and dropped:
   keys pressed or released before the kernel set up its interrupts. */
int keyboard_dropped_at_init(void);
#endif
