// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/timer.c
#include "timer.h"
#include "idt.h"
#include "pic.h"
#include "scheduler.h"
#include "process.h"
#include "drivers/xhci.h"
#include <stdint.h>

#define PIT_CMD     0x43
#define PIT_CH0     0x40
#define PIT_BASE_HZ    1193182
#define PREEMPT_TICKS  10       /* time slice: 10 ticks = 100ms at 100Hz */

static volatile uint32_t ticks = 0;
static uint32_t tick_freq = 0;

static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

/* Is this code running on p's kernel stack? */
static int on_own_stack(const process_t *p) {
    uint32_t esp;
    __asm__ volatile ("mov %%esp, %0" : "=r"(esp));
    uint32_t lo = (uint32_t)p->stack;
    return esp >= lo && esp < lo + p->stack_size;
}

static void timer_callback(uint32_t int_no) {
    (void)int_no;
    ticks++;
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
    uint32_t divisor = PIT_BASE_HZ / freq_hz;
    outb(PIT_CMD, 0x36);
    outb(PIT_CH0, (uint8_t)(divisor & 0xFF));
    outb(PIT_CH0, (uint8_t)((divisor >> 8) & 0xFF));
    idt_register_handler(32, timer_callback);
    pic_unmask_irq(0);
}

uint32_t timer_get_ticks(void) {
    return ticks;
}

/* Check with interrupts off, then "sti; hlt" as one statement, so the tick
   that ends the sleep cannot land between the check and the hlt and add a
   whole extra tick (docs/scheduler.md, "Idle loop"). */
void timer_sleep(uint32_t ms) {
    uint32_t end = ticks + (ms * tick_freq / 1000);
    for (;;) {
        __asm__ volatile ("cli" ::: "memory");
        if (ticks >= end) break;
        __asm__ volatile ("sti; hlt" ::: "memory");
    }
    __asm__ volatile ("sti" ::: "memory");
}

static inline uint8_t pit_inb(uint16_t port) {
    uint8_t v;
    __asm__ volatile ("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}

/* Latches and reads channel 0's current count. */
static uint32_t pit_read_count(void) {
    outb(PIT_CMD, 0x00);
    uint32_t lo = pit_inb(PIT_CH0);
    uint32_t hi = pit_inb(PIT_CH0);
    return lo | (hi << 8);
}

void timer_poll_delay_ms(uint32_t ms) {
    uint32_t period_ms = tick_freq ? 1000u / tick_freq : 10u;   /* 10 ms at 100 Hz */
    if (period_ms == 0) period_ms = 1;
    /* timer_init() programs channel 0 in mode 3 (square wave, command 0x36).
       In mode 3 the counter runs down from the reload value TWICE per
       period (once per output half-cycle, decrementing by 2), so one period
       is two wraps. Counting one wrap per period made every delay half as
       long as asked (found in 24-B: arp_resolve()'s ~500 ms retry fired
       after ~250 ms). */
    uint32_t wraps = 2u * ((ms + period_ms - 1) / period_ms);
    uint32_t guard = wraps * 30000u + 100000u;                  /* reads per half period, generously */
    uint32_t prev = pit_read_count();

    /* The counter counts DOWN and reloads at the end of each half period: a
       value larger than the previous one is one wrap. */
    while (wraps && guard--) {
        uint32_t cur = pit_read_count();
        if (cur > prev) wraps--;
        prev = cur;
    }
}
