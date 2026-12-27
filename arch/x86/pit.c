// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/arch/x86/pit.c - the 8253/8254 PIT as the tick source (include/arch/timer.h).

#include "arch/timer.h"
#include "arch/io.h"

#define PIT_CMD     0x43
#define PIT_CH0     0x40
#define PIT_BASE_HZ 1193182
#define PIT_IRQ     0

static uint32_t tick_freq = 0;

void arch_timer_init(uint32_t hz, irq_handler_t handler) {
    tick_freq = hz;
    uint32_t divisor = PIT_BASE_HZ / hz;
    outb(PIT_CMD, 0x36);
    outb(PIT_CH0, (uint8_t)(divisor & 0xFF));
    outb(PIT_CH0, (uint8_t)((divisor >> 8) & 0xFF));
    arch_irq_install(PIT_IRQ, handler);
}

static uint64_t cycles(void) {
    uint32_t lo, hi;
    __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

/* The limit is in TSC cycles: 4e9 is 0.8 s at 5 GHz and 4 s at 1 GHz, far
   past the 10 ms a tick takes. */
int arch_timer_wait_tick(const volatile uint32_t *t) {
    uint32_t first = *t;
    uint64_t start = cycles();
    while (*t == first) {
        if (cycles() - start <= 4000000000ull) continue;
        /* The CPU itself may have been stopped (a paused host, a long SMI):
           a tick that is waiting gets in now. */
        for (volatile uint32_t i = 0; i < 1000000; i++) { }
        return *t != first;
    }
    return 1;
}

/* Latches and reads channel 0's current count. */
static uint32_t pit_read_count(void) {
    outb(PIT_CMD, 0x00);
    uint32_t lo = inb(PIT_CH0);
    uint32_t hi = inb(PIT_CH0);
    return lo | (hi << 8);
}

void arch_timer_poll_delay_ms(uint32_t ms) {
    uint32_t period_ms = tick_freq ? 1000u / tick_freq : 10u;   /* 10 ms at 100 Hz */
    if (period_ms == 0) period_ms = 1;
    /* arch_timer_init() programs channel 0 in mode 3 (square wave, command
       0x36). In mode 3 the counter runs down from the reload value TWICE per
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
