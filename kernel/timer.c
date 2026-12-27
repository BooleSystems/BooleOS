// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/timer.c
#include "timer.h"
#include "arch/cpu.h"
#include "arch/timer.h"
#include "scheduler.h"
#include "process.h"
#include "drivers/xhci.h"
#include <stdint.h>

#define PREEMPT_TICKS  10       /* time slice: 10 ticks = 100ms at 100Hz */

static volatile uint32_t ticks = 0;
static volatile uint32_t ticks_hi = 0;   /* bumped when ticks wraps (about 497 days at 100 Hz) */
static uint32_t tick_freq = 0;

/* Is this code running on p's kernel stack? */
static int on_own_stack(const process_t *p) {
    uintptr_t sp = cpu_stack_pointer();
    uintptr_t lo = (uintptr_t)p->stack;
    return sp >= lo && sp < lo + p->stack_size;
}

static void timer_callback(uint32_t int_no) {
    (void)int_no;
    ticks++;
    if (ticks == 0) ticks_hi++;
    xhci_poll();   /* USB input: no-op until the boot enumeration is done */
    scheduler_tick(ticks);

    /* Preemption: forces a yield if the current process has used up its
       time slice. irq0 has already saved the full context (pusha + CPU
       frame via TSS), so context_switch here is safe — irq0's iret will
       restore the process correctly whenever it gets rescheduled.

       Only when the tick interrupted the process itself, which means this
       handler runs on that process's kernel stack (the CPU switched to it
       from ring 3 through the TSS, or the process was already in the kernel
       on it). scheduler_run_once() marks the process current and RUNNING a
       few instructions BEFORE context_switch() saves the scheduler's ESP;
       a tick landing there runs on the boot stack, and yielding from it
       switched to a scheduler ESP that was not saved yet (0 on the first
       switch: a triple fault right after "Shell started!", 1 boot in 200
       under load, when QEMU delivers a burst of late ticks). */
    process_t *p = process_current();
    if (p && p->state == PROCESS_RUNNING &&
        (ticks - p->ticks_run) >= PREEMPT_TICKS && on_own_stack(p)) {
        scheduler_yield();
    }
}

void timer_init(uint32_t freq_hz) {
    tick_freq = freq_hz;
    arch_timer_init(freq_hz, timer_callback);
}

int timer_ticking(void) {
    return arch_timer_wait_tick(&ticks);
}

uint32_t timer_get_ticks(void) {
    return ticks;
}

/* Both halves read with interrupts off, so a tick cannot land between them. */
uint64_t timer_get_ticks64(void) {
    uint32_t flags = irq_save();
    uint64_t t = ((uint64_t)ticks_hi << 32) | ticks;
    irq_restore(flags);
    return t;
}

uint32_t timer_freq(void) {
    return tick_freq;
}

/* Check with interrupts off, then enable them and wait as one step, so the tick
   that ends the sleep cannot land between the check and the hlt and add a
   whole extra tick (docs/scheduler.md, "Idle loop"). */
void timer_sleep(uint32_t ms) {
    uint32_t end = ticks + (ms * tick_freq / 1000);
    for (;;) {
        cpu_irq_disable();
        if (ticks >= end) break;
        cpu_irq_enable_and_wait();
    }
    cpu_irq_enable();
}

void timer_poll_delay_ms(uint32_t ms) {
    arch_timer_poll_delay_ms(ms);
}
