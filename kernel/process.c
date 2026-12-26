// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/process.c
#include "process.h"
#include "scheduler.h"
#include "syscall.h"
#include "fs/fat16.h"
#include "hal.h"
#include "messages.h"
#include "memory/vmm.h"
#include "memory/pmm.h"
#include "arch/cpu.h"
#include "arch/context.h"
#include "memory/heap.h"
#include "drivers/ata.h"
#include "drivers/vga.h"
#include "pipe.h"
#include "serial.h"
#include "wait_status.h"
#include <stdint.h>

static process_t process_table[PROCESS_MAX];
static uint8_t process_stacks[PROCESS_MAX][PROCESS_STACK_SIZE] __attribute__((aligned(16)));

/* The lowest word of a kernel stack holds a mark; a stack that grew down to it
   has overwritten the mark (and the process_stacks[] array before it), which
   process_exit() reports on the serial log. There is no guard page under a
   kernel stack: it is plain kernel memory (docs/security.md). */
#define STACK_MARK 0x57AC4B1Du
static void stack_mark_set(int slot) { volatile uint32_t *w = (volatile uint32_t *)(void *)process_stacks[slot]; *w = STACK_MARK; }
static int  stack_mark_ok(int slot)  { volatile uint32_t *w = (volatile uint32_t *)(void *)process_stacks[slot]; return *w == STACK_MARK; }
static process_t *current_process = 0;
static uint32_t next_pid = 1;

/* How the last PROCESS_EXIT_LOG processes ended (SYS_WAIT_STATUS). There is
   no zombie state (see process_exit()), so this ring is the only place the
   exit code survives the slot. pids are never reused, so a pid finds at most
   one entry; the oldest entry is overwritten first. Written only inside
   process_exit()'s interrupt-off section. */
static struct { uint32_t pid; uint32_t how; int32_t code; } exit_log[PROCESS_EXIT_LOG];
static uint32_t exit_log_next;

int process_exit_record(uint32_t pid, uint32_t *how, int32_t *code) {
    if (!pid) return 0;
    uint32_t flags = irq_save();
    for (uint32_t i = 0; i < PROCESS_EXIT_LOG; i++) {
        if (exit_log[i].pid == pid) {
            *how = exit_log[i].how;
            *code = exit_log[i].code;
            irq_restore(flags);
            return 1;
        }
    }
    irq_restore(flags);
    return 0;
}

/* Atomic "return the next pid and increment". The increment is a
   read-modify-write, so a timer tick landing in the middle of it could
   hand the same pid to two processes. */
static uint32_t alloc_pid(void) {
    uint32_t flags = irq_save();
    uint32_t pid = next_pid++;
    irq_restore(flags);
    return pid;
}

static void copy_name(char *dst, const char *src) {
    uint32_t i = 0;

    if (!src || !src[0])
        src = "kernel-task";

    while (i < PROCESS_NAME_MAX - 1 && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

void process_init(void) {
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        process_table[i].pid = 0;
        process_table[i].name[0] = '\0';
        process_table[i].state = PROCESS_UNUSED;
        process_table[i].entry = 0;
        process_table[i].arg = 0;
        process_table[i].esp = 0;
        process_table[i].stack = 0;
        process_table[i].stack_size = 0;
        process_table[i].wake_tick = 0;
        process_table[i].ticks_run = 0;
        process_table[i].runs = 0;
        process_table[i].cwd_cluster = 0;
        process_table[i].stdin_redirect = -1;
        process_table[i].stdout_redirect = -1;
        process_table[i].reserved_by = 0;
        process_table[i].hold = 0;
        process_table[i].doomed = 0;
        process_table[i].kbuf[0] = 0;
        process_table[i].kbuf[1] = 0;
        process_table[i].waiting_for_pid = 0;
        process_table[i].cr3 = 0;
    }

    current_process = 0;
    next_pid = 1;
}

process_t *process_spawn_user(const char *name, uint32_t user_entry,
                              uint32_t user_esp, uint32_t cr3,
                              uint32_t cwd_cluster, int start_blocked,
                              const char *arg, void (*bootstrap)(void)) {
    if (!bootstrap) return 0;

    /* ── 1. atomically reserve a free slot ────────────────────────
       Same discipline as process_fork(): the scan and the claim happen
       inside one interrupt-off section, so two spawns interleaved by
       the preemptive timer can't both pick the same PROCESS_UNUSED
       slot, and the slot leaves PROCESS_UNUSED already marked
       PROCESS_BLOCKED ("reserved, not runnable"). pid and
       waiting_for_pid are also set here, while interrupts are still
       off: a reserved-but-unfilled slot still carries the previous
       occupant's stale values, and a stale pid would make sys_wait()'s
       liveness scan think a long-dead pid is alive, while a stale
       waiting_for_pid could let process_exit() wake this half-built
       slot to READY. */
    int slot = -1;
    uint32_t flags = irq_save();
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        if (process_table[i].state == PROCESS_UNUSED) {
            slot = (int)i;
            process_table[i].state = PROCESS_BLOCKED;
            process_table[i].pid = alloc_pid();
            process_table[i].waiting_for_pid = 0;
            /* With the claim, so the creator's death cannot leave a blocked
               slot that nobody reaps. */
            process_table[i].reserved_by = (start_blocked && process_current()) ? process_current()->pid
                                                                                 : PROCESS_RESERVED_KERNEL;
            syscall_slot_claimed((int)i);
            process_table[i].focus_group = 0;
            process_table[i].end_how = 0;
            process_table[i].pipe_wait = 0;
            process_table[i].dying = 0;
            process_table[i].hold = 0;
            process_table[i].doomed = 0;
            process_table[i].end_code = 0;
            process_table[i].input_tick = 0;
            process_table[i].cr3 = 0;   /* no address space yet: see process_exit() */
            break;
        }
    }
    irq_restore(flags);
    if (slot < 0) return 0;

    /* ── 2. fill in every field while the slot is unschedulable ─── */
    process_t *p = &process_table[slot];
    copy_name(p->name, name);
    p->entry      = 0;                   /* unused: entry is ring 3 */
    p->arg        = (void *)(uintptr_t)user_entry;  /* user process's EIP */
    stack_mark_set(slot);
    p->stack      = process_stacks[slot];
    p->stack_size = PROCESS_STACK_SIZE;
    p->esp        = arch_stack_for_new((uint8_t *)p->stack + p->stack_size, bootstrap);
    p->cr3        = cr3;
    p->user_esp   = user_esp;
    p->user_stack = 0;
    p->wake_tick  = 0;
    p->ticks_run  = 0;
    p->runs       = 0;
    p->cwd_cluster = cwd_cluster;
    p->stdin_redirect  = -1;
    p->stdout_redirect = -1;
    arch_fpu_fresh(p->fpu);              /* a new program starts with a clean unit (R11) */
    {
        const char *a = arg;  /* this program's own copy (Phase 31), passed down by the caller */
        uint32_t n = 0;
        while (a && a[n] && n < PROCESS_ARG_MAX - 1) { p->exec_arg[n] = a[n]; n++; }
        p->exec_arg[n] = '\0';
    }
    {
        process_t *creator = start_blocked ? process_current() : 0;
        p->reserved_by = creator ? creator->pid : PROCESS_RESERVED_KERNEL;
        p->kbuf[0] = 0;
        p->kbuf[1] = 0;
    }

    /* ── 3. only now publish the real state ───────────────────────
       PROCESS_BLOCKED here (start_blocked=1) means "reserved but not
       runnable yet" — see the start_blocked parameter doc in
       process.h. Setting it last is what keeps the scheduler from
       ever switching to a slot whose esp/cr3 aren't built yet. */
    if (!start_blocked) {
        p->reserved_by = 0;
        p->state = PROCESS_READY;
    }
    return p;
}

void process_track_kbuf(int slot, void *buf) {
    process_t *cur = process_current();
    if (cur && slot >= 0 && slot < 2)
        cur->kbuf[slot] = buf;
}

void process_hold(void) {
    process_t *p = process_current();
    if (!p) return;
    for (;;) {
        uint32_t f = irq_save();
        /* A process being killed starts no new held section, so its killer
           is not kept waiting by one call after another. */
        if (p->hold || !p->dying) {
            p->hold++;
            irq_restore(f);
            return;
        }
        irq_restore(f);
        scheduler_sleep_current(1);
    }
}

void process_unhold(void) {
    process_t *p = process_current();
    if (!p) return;
    uint32_t f = irq_save();
    if (p->hold) p->hold--;
    irq_restore(f);
}

void process_make_ready(process_t *p) {
    if (p && p->state == PROCESS_BLOCKED) {
        p->reserved_by = 0;
        p->state = PROCESS_READY;
    }
}

process_t *process_fork(process_t *parent, const uint32_t *saved_frame) {
    if (!parent || !saved_frame)
        return 0;

    /* ── 1. atomically claim a free process slot ──────────────────
       Protected by cli/sti so two fork()s interleaved by the
       preemptive timer can't both pick the same slot —
       process_spawn_user() claims its slot the same way. */
    int slot = -1;
    cpu_irq_disable();
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        if (process_table[i].state == PROCESS_UNUSED) {
            slot = (int)i;
            process_table[i].pid = alloc_pid();
            /* PROCESS_BLOCKED: reserved but not runnable yet — cr3 and
               the kernel stack below aren't built. Only flipped to
               PROCESS_READY once the child is fully formed, so
               scheduler_run_once() can't pick it up half-built. */
            process_table[i].state = PROCESS_BLOCKED;
            process_table[i].reserved_by = parent->pid;
            syscall_slot_claimed((int)i);
            process_table[i].end_how = 0;
            process_table[i].pipe_wait = 0;
            process_table[i].dying = 0;
            process_table[i].hold = 0;
            process_table[i].doomed = 0;
            process_table[i].end_code = 0;
            process_table[i].input_tick = 0;
            process_table[i].cr3 = 0;   /* no address space yet: see process_exit() */
            break;
        }
    }
    cpu_irq_enable();
    if (slot < 0)
        return 0;   /* table full — nothing allocated yet, nothing to undo */

    process_t *child = &process_table[slot];
    copy_name(child->name, parent->name);
    child->entry      = 0;    /* unused: the child resumes from its syscall frame, not a bootstrap */
    child->arg        = 0;
    stack_mark_set(slot);
    child->stack       = process_stacks[slot];
    child->stack_size  = PROCESS_STACK_SIZE;
    child->wake_tick   = 0;
    child->ticks_run   = 0;
    child->runs        = 0;
    child->user_stack  = 0;
    child->user_esp    = parent->user_esp;
    child->cwd_cluster = parent->cwd_cluster;   /* "cd" survives fork() */
    /* fd 0/1 redirects are part of the fd table fork() already
       duplicates in full (sys_fork(), which copies fd_table row by
       row) — a child must see the same fd 0/1 its parent did at
       fork time. */
    child->stdin_redirect  = parent->stdin_redirect;
    child->stdout_redirect = parent->stdout_redirect;
    child->kbuf[0] = 0;
    child->kbuf[1] = 0;
    child->focus_group = parent->focus_group;
    /* The parent is the process running this syscall, so its live registers
       are in the unit, not in parent->fpu: save them straight into the child. */
    arch_fpu_save(child->fpu);
    for (uint32_t i = 0; i < PROCESS_ARG_MAX; i++) child->exec_arg[i] = parent->exec_arg[i];
    child->reserved_by = parent->pid;   /* sys_fork() makes it READY once its fds are copied; if the parent dies first, the exit path reaps it */
    /* per-syscall-in-progress state, not identity — never inherited */
    child->waiting_for_pid = 0;

    /* ── 2. share the address space copy-on-write ─────────────────
       Walks every present user PTE beyond the shared kernel mapping
       (PDE 0/1), so it covers whatever the parent has mapped — code,
       data, stack — not a fixed list of regions. Each page is mapped
       into the child at the SAME frame, its refcount goes up by one,
       and a writable page becomes read-only + VMM_COW in both
       directories; the first write by either side copies it
       (vmm_cow_break()). A page that was already read-only without
       VMM_COW stays that way in both, and one already VMM_COW (a
       process forking again) just gains another sharer.

       The whole pass runs with interrupts off: a timer tick in the
       middle would let the parent (or a sharer of one of its pages)
       run with some PTEs converted and others not, or with a refcount
       one short of its mappings. Nothing in the pass blocks. */
    uint32_t child_cr3 = vmm_create_directory();
    if (!child_cr3) {
        child->state = PROCESS_UNUSED;
        child->pid   = 0;
        return 0;
    }

    uint32_t flags = irq_save();
    int failed = vmm_share_user_cow(parent->cr3, child_cr3) != 0;

    if (failed) {
        /* Drops the child's references and frees its page tables and
           directory. Pages the parent already turned read-only stay
           VMM_COW with a count of 1, so its next write takes them back
           writable in place (vmm_cow_break()). */
        vmm_destroy_directory(child_cr3);
        irq_restore(flags);
        child->state = PROCESS_UNUSED;
        child->pid   = 0;
        return 0;
    }
    child->cr3 = child_cr3;
    irq_restore(flags);

    /* ── 3. fabricate the child's kernel stack ─────────────────────
       The first time the scheduler runs this process it returns to user
       mode exactly where the parent's fork() syscall was, with the return
       value already zeroed by the caller (sys_fork() in syscall.c). The
       stack layout that makes this happen belongs to the architecture
       (arch_stack_for_fork(), include/arch/context.h). */
    child->esp = arch_stack_for_fork((uint8_t *)child->stack + child->stack_size, saved_frame);

    /* Still PROCESS_BLOCKED: the caller makes it READY (process_make_ready()) when the rest of the
       child is built. It used to be READY here, so the timer could run the child before sys_fork()
       copied the fds, with a table row left by the slot's last owner. */
    return child;
}

process_t *process_at(uint32_t index) {
    if (index >= PROCESS_MAX)
        return 0;
    return &process_table[index];
}

process_t *process_current(void) {
    return current_process;
}

void process_set_current(process_t *process) {
    current_process = process;
}

static uint32_t g_system_shell_pid;   /* 0: none started yet */

void process_set_system_shell(uint32_t pid) { g_system_shell_pid = pid; }

int process_is_system_shell(const process_t *process) {
    return process && g_system_shell_pid && process->pid == g_system_shell_pid;
}

void process_exit(process_t *process) { process_exit_pid(process, 0); }

/* expect_pid != 0: only if the slot still holds that pid. A kill() looks the
   slot up, then closes the victim's files (which can sleep on the disk); in
   that time the victim may have exited and its slot gone to a new process,
   which this must not end. The check is made with interrupts off, together
   with the state change that follows. */
void process_exit_pid(process_t *process, uint32_t expect_pid) {
    if (expect_pid) {
        uint32_t f = irq_save();
        int same = process && process->pid == expect_pid &&
                   process->state != PROCESS_UNUSED && process->state != PROCESS_ZOMBIE;
        irq_restore(f);
        if (!same) return;
    }
    /* Frees the whole address space right here (Phase 23-B): the process's
       reference to each user page (a page still shared copy-on-write with
       another process stays allocated), its page tables and its directory,
       through vmm_destroy_directory(). There is no zombie state and no
       deferred reaper, because nothing needs one:
       - the kernel stack is a static per-slot array (process_stacks[]),
         reused by the slot's next occupant, never allocated or freed;
       - when the process exits itself (sys_exit(), or sys_kill() of its own
         pid) it is running on the directory being freed, and
         vmm_destroy_directory() loads the kernel directory first. That
         directory has the same 0-8MB identity map, so the rest of the exit
         path (kernel code, this kernel stack) keeps running; the only thing
         it loses is the user mapping, which it never touches again. The
         CR3 switch, the frees and PROCESS_UNUSED happen in one
         interrupt-off section, and once the state is PROCESS_UNUSED the
         timer no longer preempts it (timer_callback() only preempts a
         RUNNING process), so it reaches scheduler_yield() and never runs
         again;
       - a process killed by another one (Ctrl+C, `kill`) is not running:
         it is READY, SLEEPING or BLOCKED (on sys_wait(), a pipe, or an ATA
         command), and it is never scheduled again once its slot is
         PROCESS_UNUSED, so nothing will walk its directory. The ATA IRQ
         handler and the gate keep only a process_t pointer and check
         state == PROCESS_BLOCKED before waking it; they never touch the
         address space.
       cr3 == 0 is a slot claimed by fork()/spawn but not built yet (killed
       in that window), which owns nothing. The kernel directory is never
       freed (vmm_destroy_directory() refuses it): the shell and every
       other process run on their own directory, so a process exiting can
       only free its own.
       One interrupt-off section from the state check to PROCESS_UNUSED: a
       tick between clearing cr3 and leaving the READY/RUNNING states would
       let the scheduler switch to this process with CR3 = 0, and two exits
       of the same process must not both free its directory (the second
       sees PROCESS_UNUSED and returns). */
    uint32_t flags = irq_save();
    if (!process || process->state == PROCESS_UNUSED || process->state == PROCESS_ZOMBIE ||
        (expect_pid && process->pid != expect_pid)) {
        irq_restore(flags);   /* gone, another exit of it is already finishing, or the slot was reused */
        return;
    }
    /* A program that took the screen (SYS_FB_TAKE) gives it back when it
       exits, however it exits, so the console is drawn again. In the same
       section as the state change, so it cannot take it again. */
    if (vga_fb_owner() == (int)process->pid)
        vga_fb_release((int)process->pid);
    uint32_t cr3 = process->cr3;
    process->cr3 = 0;   /* no stored copy of the freed directory survives */
    if (cr3 && cr3 != vmm_get_kernel_directory())
        vmm_destroy_directory(cr3);

    uint32_t exited_pid = process->pid;
    if (process->stack && !stack_mark_ok((int)(process - process_table)))
    {
        const char *t = "[PROC] kernel stack overflow: the mark under a process is gone\n";
        while (*t) serial_putchar(*t++);
    }
    exit_log[exit_log_next].pid  = exited_pid;
    exit_log[exit_log_next].how  = process->end_how ? process->end_how : NOS_END_KILLED;
    exit_log[exit_log_next].code = process->end_how == NOS_END_EXIT ? process->end_code : 0;
    exit_log_next = (exit_log_next + 1) % PROCESS_EXIT_LOG;
    void *kbuf0 = process->kbuf[0], *kbuf1 = process->kbuf[1];
    process->kbuf[0] = 0;
    process->kbuf[1] = 0;

    /* PROCESS_ZOMBIE only means "leaving": the slot is not free and not
       schedulable until the owners below are dropped. Marking it UNUSED first
       let a spawn or fork reuse the slot (and so the same process_t pointer)
       before ata_process_exited()/fat16_process_exited() compared it, and
       they would then clear a NEW process's gate, waiter or file-system lock. */
    process->state = PROCESS_ZOMBIE;
    irq_restore(flags);

    /* The ATA driver keeps process pointers (IRQ waiter, gate waiters, gate
       owner); drop this one before the slot can be reused. */
    ata_process_exited(process);
    /* Same for the file system lock, if it was killed inside a FAT16 call. */
    fat16_process_exited(process);
    /* And the pipes: a waiter slot that names a dead process. */
    pipe_process_exited(process);
    syscall_process_exited(process);

    /* Heap buffers a syscall of the dead process still held (killed while
       blocked in disk I/O): nothing else will ever free them. */
    if (kbuf0) kfree(kbuf0);
    if (kbuf1) kfree(kbuf1);

    flags = irq_save();
    process->pid   = 0;
    process->state = PROCESS_UNUSED;
    irq_restore(flags);

    /* Wakes every process specifically waiting (via sys_wait(), Phase
       16) for THIS pid — not a generic "some child exited" signal, so
       a process with several children waiting on one specific pid is
       never woken by an unrelated sibling's exit. No cli/sti guard
       here, matching process_wake_sleepers() right below (also a full
       table scan with no protection) — process_exit() only ever runs
       synchronously inside sys_exit()/sys_kill(), never from IRQ
       context, so there's no concurrent mutator to race against here,
       unlike ata_wait_irq()'s real async-IRQ case. */
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        process_t *p = &process_table[i];
        if (p->state == PROCESS_BLOCKED && p->waiting_for_pid == exited_pid) {
            p->waiting_for_pid = 0;
            p->state = PROCESS_READY;
        }
    }
}

void process_sleep(process_t *process, uint32_t now, uint32_t ticks) {
    if (!process || process->state == PROCESS_UNUSED)
        return;

    process->wake_tick = now + ticks;
    process->state = PROCESS_SLEEPING;
}

void process_wake_sleepers(uint32_t now) {
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        process_t *process = &process_table[i];
        if (process->state == PROCESS_SLEEPING && now >= process->wake_tick)
            process->state = PROCESS_READY;
    }
}

const char *process_state_name(process_state_t state) {
    switch (state) {
        case PROCESS_UNUSED:   return msg(MSG_PROC_STATE_UNUSED);
        case PROCESS_READY:    return msg(MSG_PROC_STATE_READY);
        case PROCESS_RUNNING:  return msg(MSG_PROC_STATE_RUNNING);
        case PROCESS_SLEEPING: return msg(MSG_PROC_STATE_SLEEP);
        case PROCESS_BLOCKED:  return msg(MSG_PROC_STATE_BLOCKED);
        case PROCESS_ZOMBIE:   return msg(MSG_PROC_STATE_ZOMBIE);
        default:               return msg(MSG_PROC_STATE_UNKNOWN);
    }
}

void process_dump(void) {
    console_set_color(CONSOLE_CYAN, CONSOLE_BLACK);
    console_puts(msg(MSG_PROC_TAG));
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
    console_puts(msg(MSG_PROC_TABLE_HEADER));

    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        process_t *process = &process_table[i];
        if (process->state == PROCESS_UNUSED)
            continue;

        console_puts("       ");
        console_put_dec(process->pid);
        console_puts("    ");
        console_puts(process_state_name(process->state));
        console_puts("    ");
        console_put_dec(process->runs);
        console_puts("    ");
        console_put_hex(process->esp);
        console_puts("    ");
        console_puts(process->name);
        console_puts("\n");
    }
}
