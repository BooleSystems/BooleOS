// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/scheduler.c
#include "scheduler.h"
#include "timer.h"
#include "hal.h"
#include "messages.h"
#include "memory/vmm.h"
#include "arch/context.h"
#include <stdint.h>

static uint32_t scheduler_ready = 0;
static uint32_t current_index = PROCESS_MAX - 1;
static uint32_t scheduler_esp = 0;

static void switch_back_to_scheduler(process_t *process) {
    if (!process)
        return;
    context_switch(&process->esp, scheduler_esp, vmm_get_kernel_directory());
}

void scheduler_init(void) {
    process_init();
    scheduler_ready = 1;
    current_index = PROCESS_MAX - 1;
    scheduler_esp = 0;
}

/* Bootstrap for user processes: sets the kernel stack for traps and enters user mode.
   p->arg holds the user EIP; p->user_esp holds the user ESP. */
static void user_task_bootstrap(void) {
    process_t *p = process_current();
    if (!p) return;
    arch_set_kernel_stack((uintptr_t)p->stack + p->stack_size);
    arch_enter_user((uintptr_t)p->arg, p->user_esp);
    /* does not return */
}

process_t *scheduler_spawn_user(const char *name, uint32_t user_entry,
                                uint32_t user_esp, uint32_t cr3, uint32_t cwd_cluster,
                                int start_blocked, const char *arg) {
    if (!scheduler_ready) return 0;
    return process_spawn_user(name, user_entry, user_esp, cr3, cwd_cluster, start_blocked, arg, user_task_bootstrap);
}

void scheduler_tick(uint32_t tick) {
    if (!scheduler_ready)
        return;
    process_wake_sleepers(tick);
}

/* The one place that decides which process runs next: the first READY slot
   after the last one that ran (round-robin). Returns its index, or -1. Both
   scheduler_run_once() and scheduler_has_ready() go through it, so the idle
   loop's "is anything runnable?" can never disagree with what run_once()
   would pick. */
static int pick_next(void) {
    for (uint32_t scanned = 0; scanned < PROCESS_MAX; scanned++) {
        uint32_t index = (current_index + 1 + scanned) % PROCESS_MAX;
        process_t *process = process_at(index);
        if (process && process->state == PROCESS_READY && !process->doomed)
            return (int)index;
    }
    return -1;
}

int scheduler_has_ready(void) {
    return scheduler_ready && pick_next() >= 0;
}

void scheduler_run_once(void) {
    if (!scheduler_ready)
        return;
    int next = pick_next();
    if (next >= 0) {
        uint32_t index = (uint32_t)next;
        process_t *process = process_at(index);
        current_index = index;
        process_set_current(process);
        process->state = PROCESS_RUNNING;
        process->runs++;
        process->ticks_run = timer_get_ticks();
        arch_set_kernel_stack((uintptr_t)process->stack + process->stack_size);
        arch_fpu_restore(process->fpu);
        context_switch(&scheduler_esp, process->esp, process->cr3);
        /* Back in the scheduler: nothing has used the unit since the process
           stopped (the kernel is built without it), so it still holds the
           process's values. */
        arch_fpu_save(process->fpu);
        if (process->state == PROCESS_RUNNING)
            process->state = PROCESS_READY;
        process_set_current(0);
    }
}

void scheduler_yield(void) {
    process_t *process = process_current();
    if (!process)
        return;
    if (process->state == PROCESS_RUNNING)
        process->state = PROCESS_READY;
    switch_back_to_scheduler(process);
}

void scheduler_sleep_current(uint32_t ticks) {
    process_t *process = process_current();
    if (!process)
        return;
    if (ticks == 0) {
        scheduler_yield();
        return;
    }
    process_sleep(process, timer_get_ticks(), ticks);
    switch_back_to_scheduler(process);
}

/* Switches the current process away from the CPU without touching its
   state — the caller must have already set it to PROCESS_BLOCKED (or
   whatever state should keep scheduler_run_once() from picking it back
   up) before calling this, so nothing can incorrectly mark it READY as
   part of a plain yield. Whoever owns the event this process is
   waiting on (an IRQ handler, another process releasing a lock, ...)
   is responsible for flipping the state back to PROCESS_READY. */
void scheduler_block_current(void) {
    process_t *process = process_current();
    if (!process)
        return;
    switch_back_to_scheduler(process);
}

void scheduler_dump(void) {
    console_set_color(CONSOLE_CYAN, CONSOLE_BLACK);
    console_puts(msg(MSG_SCHED_TAG));
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
    console_puts(msg(MSG_SCHED_ROUND_ROBIN));
    process_dump();
}
