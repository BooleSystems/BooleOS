// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/timer.h
#ifndef TIMER_H
#define TIMER_H
#include <stdint.h>
void timer_init(uint32_t freq_hz);
/* 1 if a tick arrives (interrupts on); 0 if the timer's IRQ never comes. */
int timer_ticking(void);
uint32_t timer_get_ticks(void);
uint64_t timer_get_ticks64(void);   /* ticks since boot, does not wrap */
uint32_t timer_freq(void);          /* ticks per second (100) */
void timer_sleep(uint32_t ms);

/* Busy-waits about `ms` milliseconds by reading the PIT's counter DIRECTLY
   (counting its wrap-arounds), with no IRQ and no tick counter — it works with
   interrupts off, e.g. inside an exception handler. Rounded up to whole timer
   periods; bounded, so a dead PIT cannot hang it for ever. */
void timer_poll_delay_ms(uint32_t ms);
#endif
