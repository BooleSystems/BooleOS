// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/process.h
#ifndef PROCESS_H
#define PROCESS_H

#include <stdint.h>
#include <arch/fpu.h>

#define PROCESS_MAX 16
#define PROCESS_EXIT_LOG 64   /* how the last 64 processes ended, for SYS_WAIT_STATUS */
#define PROCESS_NAME_MAX 24
#define PROCESS_ARG_MAX  256  /* the exec() argument string and its 0, SYS_GETARG (Phase 31; 64 before 0.35) */
#define PROCESS_STACK_SIZE 8192   /* kernel stack of a process; 4096 before 1.0.0-rc.2 */

typedef enum {
    PROCESS_UNUSED = 0,
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_SLEEPING,
    PROCESS_BLOCKED,   /* waiting on an external event (e.g. disk IRQ), not a timer */
    PROCESS_ZOMBIE
} process_state_t;

typedef void (*process_entry_t)(void *arg);

#define PROCESS_RESERVED_KERNEL 0xFFFFFFFFu   /* reserved_by of a slot the kernel is building for nobody */

typedef struct process {
    uint32_t pid;
    char name[PROCESS_NAME_MAX];
    process_state_t state;
    process_entry_t entry;
    void *arg;
    uint32_t esp;
    void *stack;
    uint32_t stack_size;
    uint32_t cr3;
    void *user_stack;
    uint32_t user_esp;
    uint32_t wake_tick;
    uint32_t ticks_run;
    uint32_t runs;
    uint32_t cwd_cluster;   /* current working directory on FAT16 (0 = root);
                               see fat16_resolve_dir()/SYS_CHDIR. Copied into
                               the child by process_fork() so "cd" survives
                               across fork(), same as any other process state. */
    int stdin_redirect;     /* -1 = no redirect (SYS_READ fd=0 uses the
                               keyboard, as always); otherwise this process's
                               own fd (>= FD_BASE, see syscall.c) that fd 0
                               actually reads from — set at exec() time for
                               a pipeline stage (SYS_EXEC_PIPE), never
                               changed afterward. Copied parent->child by
                               process_fork(), same as the rest of the fd
                               table it duplicates. */
    int stdout_redirect;    /* same as stdin_redirect, for fd 1 (and 2) —
                               SYS_WRITE uses this instead of VGA when set. */
    void *kbuf[2];          /* heap buffers a syscall of this process holds while it can block (0: sys_write_file's
                               copy of the user data, 1: exec()'s copy of a FAT16 program). A process killed
                               mid-syscall never runs again to free them, so process_exit() does. */
    uint32_t reserved_by;   /* A slot that is not published yet: the pid of the process that is building it
                               (fork, or a spawn with start_blocked=1 that has not called
                               process_make_ready()), or PROCESS_RESERVED_KERNEL when the kernel builds it
                               with nobody to own it; 0 once it is READY or when the slot is free. Nobody
                               but that creator can kill a slot like this (rc.5), so its files and stack are
                               never touched half built. If the creator dies first, the syscall layer reaps
                               it (reap_reserved_children()). */
    uint32_t focus_group;   /* 0, or the pid of the Raster the Super key opened that this process
                               belongs to (it or a program started from it); see launcher.h.
                               Inherited by exec() and fork() children. */
    uint32_t waiting_for_pid;  /* 0 = not waiting; set by sys_wait() right
                               before blocking, cleared by process_exit()
                               (or by the waiter itself right after waking)
                               — see docs/scheduler.md → "waitpid()". */
    uint32_t dying;         /* pid of who is killing it (starts no new file system operation); 0: nobody */
    uint32_t hold;          /* > 0: in a call that must finish before a kill takes effect (process_hold()) */
    uint32_t doomed;        /* its killer is taking it apart: never scheduled again */
    uint32_t pipe_wait;     /* 0, or 1 + pipe*2 + direction (0 read, 1 write) while blocked on a pipe;
                               pipe.c wakes every process with the key, process_exit() clears it */
    uint32_t end_how;       /* NOS_END_* (wait_status.h) set by the exit path right before
                               process_exit(); 0 there means killed. Reset when the slot is claimed. */
    int32_t end_code;       /* the value given to exit(), with end_how == NOS_END_EXIT */
    uint32_t input_tick;    /* timer tick of its last keyboard or input read (0: none);
                               NOS_WAIT_CTRL_C leaves a recent reader its Ctrl+C */
    char exec_arg[PROCESS_ARG_MAX];  /* the argument this program was started
                               with, for SYS_GETARG. Before 0.31 it was one
                               global that the next exec() overwrote, so a
                               program that asked late could get another
                               program's argument (Phase 31). */
    uint8_t fpu[ARCH_FPU_STATE_SIZE] __attribute__((aligned(ARCH_FPU_STATE_ALIGN)));
                            /* the program's floating point and vector registers while it
                               is not running (Phase 31): restored by the scheduler before
                               it runs, saved when it stops. A new process starts from
                               arch_fpu_fresh(); fork() copies the parent's. */
} process_t;

void process_init(void);
/* cwd_cluster is the new process's starting current directory (0 =
   root). Callers that exec() on behalf of another process (see
   exec()/SYS_EXEC in syscall.c) pass that process's own cwd_cluster,
   so a program launched via "run"/"edit" starts in the same directory
   the caller was in — mirroring how process_fork() already copies
   cwd_cluster from parent to child. Callers with no such "launcher"
   (the kernel spawning the very first process at boot) pass 0.

   start_blocked: 0 leaves the new process PROCESS_READY immediately
   (the plain exec() path, unchanged from before pipes existed). 1
   leaves it PROCESS_BLOCKED instead — reserved but not schedulable —
   for callers (SYS_EXEC_PIPE) that still need to seed one or two
   fd_table entries in the NEW process's own (otherwise empty) fd
   table before it's safe to run: fd_table lives in syscall.c, so
   process.c can't populate it itself, but that means there's a real
   window between this function returning and the caller finishing
   that seeding — if the process were already READY in that window, a
   preemptive timer tick could let the scheduler switch to it early,
   running with a stdin/stdout redirect index that doesn't point at
   anything yet. This is the exact same "reserved but not runnable
   yet" discipline process_fork() already uses for the same reason;
   see the comment on PROCESS_BLOCKED there. The caller MUST call
   process_make_ready() once the process is fully formed — a process
   left PROCESS_BLOCKED forever is a permanent leak of a process-table
   slot. */
process_t *process_spawn_user(const char *name, uint32_t user_entry, uint32_t user_esp, uint32_t cr3, uint32_t cwd_cluster, int start_blocked, const char *arg, void (*bootstrap)(void));

/* Flips a process from PROCESS_BLOCKED to PROCESS_READY — the
   counterpart to process_spawn_user()'s start_blocked=1. A no-op if
   the process isn't currently PROCESS_BLOCKED (defensive: calling it
   twice, or on a process that failed/exited in the meantime, must
   never resurrect or corrupt an unrelated later occupant of the same
   slot). */
void process_make_ready(process_t *p);

/* Registers (or, with 0, forgets) a heap buffer the CURRENT process holds across
   a call that can block, so process_exit() frees it if the process is killed
   there. slot is PROCESS_KBUF_WRITE or PROCESS_KBUF_EXEC. No current process
   (early boot): does nothing. */
#define PROCESS_KBUF_WRITE 0
#define PROCESS_KBUF_EXEC  1
void process_track_kbuf(int slot, void *buf);
process_t *process_at(uint32_t index);
process_t *process_current(void);
void process_set_current(process_t *process);
/* Brackets a system call that keeps kernel resources nobody else could free (a
   half-built child, an address space, a heap buffer) or takes a process apart:
   a kill of the caller waits until the matching process_unhold(). Nestable.
   No effect without a current process. */
void process_hold(void);
void process_unhold(void);

void process_exit(process_t *process);

/* Like process_exit(), but does nothing unless the slot still holds expect_pid
   (a kill that looked the pid up earlier, see sys_kill()). */
void process_exit_pid(process_t *process, uint32_t expect_pid);
/* How pid ended, from the last PROCESS_EXIT_LOG exits (SYS_WAIT_STATUS):
   1 with *how and *code filled, 0 if pid is not in the log. */
int  process_exit_record(uint32_t pid, uint32_t *how, int32_t *code);

/* The shell the kernel starts at boot (kernel/main.c). Nothing restarts it,
   so a CPU fault in it is treated like a kernel fault (crash dump, reset,
   Safe Mode) instead of ending only that process (Phase 30,
   docs/scheduler.md "Faults in programs"). */
void process_set_system_shell(uint32_t pid);
int  process_is_system_shell(const process_t *process);

/* Duplicates parent into a brand-new process: its address space is
   shared copy-on-write (same frames, read-only + VMM_COW in both, one
   more reference each; the first write copies — see vmm_cow_break()),
   file descriptors are duplicated by the caller (see sys_fork() in
   syscall.c), not here — and a fabricated kernel stack that resumes
   at the exact point the parent called fork(), with eax forced to 0.
   saved_frame must be the 13-word block captured from
   g_syscall_frame (8 pusha registers + the CPU's ring3->ring0 trap
   frame — eip/cs/eflags/user_esp/user_ss), already copied into a
   LOCAL buffer by the caller with its eax slot zeroed; see the
   g_syscall_frame comment in syscall.c and isr128_resume in isr.asm.
   Returns the new process_t*, or NULL if there's no free process
   slot or memory ran out partway through — in both cases no child and
   no leaked slot are left behind (the parent may keep some pages
   VMM_COW with a single reference; its next write takes each one back
   writable in place). */
process_t *process_fork(process_t *parent, const uint32_t *saved_frame);
void process_sleep(process_t *process, uint32_t now, uint32_t ticks);
void process_wake_sleepers(uint32_t now);
void process_dump(void);
const char *process_state_name(process_state_t state);

#endif
