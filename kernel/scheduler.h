// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/scheduler.h
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdint.h>
#include "process.h"

void scheduler_init(void);
process_t *scheduler_spawn_user(const char *name, uint32_t user_entry, uint32_t user_esp, uint32_t cr3, uint32_t cwd_cluster, int start_blocked, const char *arg);
void scheduler_tick(uint32_t tick);
void scheduler_run_once(void);
/* 1 if some process is READY (the same choice scheduler_run_once() makes).
   The idle loop calls it with interrupts off, right before "sti; hlt"
   (see docs/scheduler.md, "Idle loop"). */
int  scheduler_has_ready(void);
void scheduler_yield(void);
void scheduler_sleep_current(uint32_t ticks);
void scheduler_block_current(void);
void scheduler_dump(void);

#endif
