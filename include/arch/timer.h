// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/include/arch/timer.h - the periodic tick source (Phase 27-B).
//
// kernel/timer.c owns the tick count, sleeping and preemption; the
// architecture only provides the hardware that ticks (x86: the 8253/8254
// PIT, channel 0, on IRQ line 0).

#ifndef BOOLEOS_ARCH_TIMER_H
#define BOOLEOS_ARCH_TIMER_H

#include <stdint.h>
#include "arch/interrupts.h"

// Starts the tick at hz per second and installs handler for it.
void arch_timer_init(uint32_t hz, irq_handler_t handler);

// Busy-waits about ms milliseconds by reading the tick hardware itself, so
// it works with interrupts off (the crash path, early boot). Needs
// arch_timer_init() first.
void arch_timer_poll_delay_ms(uint32_t ms);

// 1 once *ticks changes, with interrupts on: the tick really arrives. 0 if it
// has not after a few billion CPU cycles (about a second or more), counted
// without the tick hardware, which is what is in doubt.
int arch_timer_wait_tick(const volatile uint32_t *ticks);

#endif // BOOLEOS_ARCH_TIMER_H
