# Processes, scheduler, and fork()

## Multitasking
- Process table with up to 16 entries
- Round-robin scheduler with preemption via IRQ0 (10-tick slice = 100ms at 100Hz)
- Context switch in assembly (saves/restores callee-saved registers via ESP)
- TSS configured for a per-process kernel stack (SS0:ESP0)
- Processes that never call yield are preempted by the timer automatically
- The timer preempts only when the tick interrupted the current process itself, that is, when `timer_callback()` runs on that process's kernel stack (`on_own_stack()` in `kernel/timer.c`). `scheduler_run_once()` sets the current process and `PROCESS_RUNNING` before `context_switch()` saves the scheduler's ESP, so a tick in between runs on the boot stack. Yielding from there used a scheduler ESP that was not saved yet, 0 on the very first switch, which ended in a triple fault right after "Shell started!" (fixed in 0.26.0). QEMU can deliver several late ticks in a row when the host is busy, which is how a whole time slice could pass in those few instructions.
- Idle loop that halts only when nothing is READY (see "Idle loop" below)

## Idle loop: `cli`, check the queue, `sti; hlt`

When no process can run, `kmain` sits in its idle loop (`kernel/main.c`):

```c
for (;;) {
    scheduler_run_once();
    cli;
    if (scheduler_has_ready()) sti;
    else                       sti; hlt;   /* one asm statement */
}
```

The rule, for this loop and for any other loop that halts until an
interrupt changes something: **check the condition with interrupts off, and
halt with `sti; hlt` emitted as one asm statement with nothing in between.**
`sti` only lets interrupts in after the next instruction, so an IRQ that
became pending during the check is taken by the `hlt` itself and wakes it.
Checked with interrupts on, an IRQ landing between the check and the `hlt`
does its work (marks a process READY) and the CPU halts anyway, until the
next interrupt, normally the next PIT tick 10 ms later.

`scheduler_has_ready()` uses `pick_next()`, the same function that
`scheduler_run_once()` uses to choose the next process, so the two never
disagree. Nothing new is locked: interrupts off is enough on one CPU.

Why it matters: `context_switch()` does not save EFLAGS, so after a process
blocks with interrupts on (`ata_wait_irq()`, a pipe, `waitpid`) the
scheduler resumes with IF=1 and returns to this loop. Until 0.24.0 the loop
was `scheduler_run_once(); sti; hlt;`: a disk IRQ arriving in that window
(nearly every flush in QEMU, which completes in microseconds) left the
process READY behind a halted CPU, and the loop also halted after running
one process while others were READY. Every disk wait cost 1-2 ticks: ~11 000
waits made the selftest take ~120 s headless. With the check it takes ~6 s
(measured with `make test`, docs/testing.md). The same check-then-`hlt`
window was closed in the Safe Mode `read_key()`s, the keyboard read (then `keyboard_getchar()`, gone since Phase 26) and
`timer_sleep()`.

## Program execution and foreground control
- `SYS_EXEC (10)`: receives a user virtual pointer to the program name; `sys_exec` copies the string byte by byte from user space via `vmm_get_phys_from_dir(cur->cr3, vaddr)` (identity-map), calls the kernel's `exec()`, and returns the new process's PID or -1
- The shell stores the returned PID in `foreground_pid`; typing another command resets `foreground_pid`
- **Ctrl+C**: IRQ1 detects scancode `0x1D` (Ctrl press/release) and `0x2E` (C); injects `0x03` into the ringbuffer; `SYS_READ` returns immediately with `buf[0]=0x03` and echoes `^C\n`; the shell calls `sys_kill(foreground_pid)` and resets the PID

## Current working directory (`cwd_cluster`)

- `process_t.cwd_cluster` (`process.h`): the FAT16 cluster of the process's current directory (0 = root). Every path-taking syscall (`SYS_OPEN`, `SYS_CREATE`, `SYS_READDIR`, `SYS_MKDIR`) resolves a relative path (one that doesn't start with `/`) against it — see `docs/filesystem.md` for the resolution itself.
- `SYS_CHDIR (26)` is the only thing that changes it, and only ever on confirmed success (`fat16_resolve_dir()` returning 1 — path exists and is a directory) — every failure path (doesn't exist, names a file, I/O error) returns early without touching it, so a failed `cd` never leaves the process half-moved.
- `process_fork()` copies `cwd_cluster` from parent to child alongside the other scalar fields (`user_esp`, etc.) — so `cd`'s effect on a process survives a subsequent `fork()`, the same as any other process state.
- **`exec()`/`SYS_EXEC` (`run`/`edit` in the shell) also inherit `cwd_cluster` from the calling process** — not just `fork()`. This was a real gap found and fixed during Phase 15's own manual testing: `exec()` spawns a **brand-new** process (`process_spawn_user()`), not a fork of the caller, so cwd inheritance had to be wired in separately from `process_fork()`'s. `SYS_EXEC` (`sys_exec` in `syscall.c`) passes `process_current()->cwd_cluster` down through `exec()` → `scheduler_spawn_user()` → `process_spawn_user()`, which now takes `cwd_cluster` as an explicit parameter instead of hardcoding `0`. This matches the intuitive "run a program from where I am" expectation, even though it makes BooleOS's `exec()` more `posix_spawn()`-like than POSIX `exec()` (which replaces the calling process's own image rather than spawning an unrelated one) — a deliberate design choice, not an oversight.
- The only processes that still always start at the root (`cwd_cluster = 0`) are ones with **no calling process to inherit from**: the very first shell, spawned directly by `kmain` at boot (`exec("shell", 0)` in `kernel/main.c`).

## `fork()`

- Copy-on-write since Phase 21 (see [memory.md](memory.md)): a fresh page directory whose user pages are the parent's own frames, shared read-only with a reference count, and a duplicated fd table entry for every open file
- `process_fork()` (`process.c`) does the heavy lifting:
  1. Atomically claims a free process-table slot under `cli`/`sti` (assigns the pid and sets `PROCESS_BLOCKED` — reserved but not runnable — in one uninterruptible step), so two `fork()`s interleaved by the preemptive timer can't pick the same slot
  2. Walks the parent's page directory beyond the two shared kernel PDEs (`vmm_share_user_cow()`, `arch/x86/vmm.c`), with interrupts off: for every present mapping it takes a reference on the frame, maps the same frame into the child read-only with `VMM_COW`, and does the same to the parent's PTE with an immediate `invlpg`
  3. Fabricates the child's kernel stack (`arch_stack_for_fork()`, `arch/x86/context.c`): the 13-word frame captured from the parent's syscall entry (8 `pusha` registers + the CPU's ring3→ring0 trap frame), with `eax` forced to 0, preceded by the same 4-dummy-words-plus-return-address prologue `build_initial_stack()` uses for brand-new processes — except the return address is `isr128_resume` (a new label in `isr.asm`, right before the existing `popa`/`iret`) instead of a bootstrap function
  4. Only then flips the child to `PROCESS_READY`
- The first time the scheduler runs the child, `context_switch()`'s `ret` lands on `isr128_resume`, which does `popa; iret` off that fabricated frame — resuming in ring 3 at the exact instruction after the parent's `fork()` call, with `eax=0`
- `g_syscall_frame` (`syscall.c`): set by `isr128` right after `pusha` to a pointer at the 13-word frame above; `sys_fork()` copies it into a **local** buffer as its very first action, before anything that could be preempted, and nothing else ever reads the global again for that call — otherwise a different process's syscall entry could overwrite it mid-copy and corrupt the child being built
- `SYS_FORK (25)`: after `process_fork()` succeeds, duplicates `fd_table[parent_slot]` into `fd_table[child_slot]` — each fd then tracks its own read/write position independently, not POSIX's shared-offset semantics. Since Phase 16 (pipes), this raw struct copy is followed by `vfs_dup()` on every duplicated entry: `vfs_fd_t` used to be plain data with nothing to refcount, but a pipe end now is — see `docs/pipes.md` for why skipping this would let one process's `close()` drop a pipe's refcount to 0 while the other (the fork duplicate) is still genuinely using it. `vfs_dup()` stays a no-op for ramfs/FAT16 entries, unchanged.
- `process_t.stdin_redirect`/`stdout_redirect` (Phase 16, both default `-1` = "no redirect") are copied parent→child by `process_fork()` too, for the same reason the rest of the fd table is duplicated — see `docs/pipes.md` for what they do and how `SYS_EXEC_PIPE` sets them on a freshly spawned process instead.
- Slot exhaustion or a failed mapping mid-walk both return -1 to the parent with no process left behind; the child's references are dropped by walking its own (partially built) directory, since `process_fork()` runs on the caller's small fixed-size kernel stack and can't afford a separate tracking array
- `process_exit()` frees the whole address space through `vmm_destroy_directory()` (Phase 23-B): one reference per user page (a page is freed when the last process mapping it lets go), the process's page tables and its page directory. See [memory.md](memory.md), "Freeing a process's address space", for the rules and edge cases. The copy that a write triggers assumes physical pages fall in the identity-mapped first 8MB, the same assumption `elf_load()` already makes
- `exec()`, `elf.c`, and `scheduler_yield()`/`scheduler_block_current()` are unchanged — `fork()` reuses the existing scheduler rather than adding a parallel path
- `user/forktest.c`: calls `fork()` and prints "I'm the parent, child=PID" or "I'm the child, pid=PID" depending on the return value

## Exit and the CR3 in use (Phase 23-B)

- A process that exits itself runs `process_exit()` on its own directory. `vmm_destroy_directory()` loads the kernel directory before freeing it, inside the same interrupt-off section that marks the slot `PROCESS_UNUSED`. The kernel directory maps the same kernel half (docs/memory.md, "Address space"), so the exit path keeps running on the slot's static kernel stack until `scheduler_yield()`.
- From `PROCESS_UNUSED` on, `timer_callback()` no longer preempts it and `scheduler_run_once()` never picks it, so it never resumes. `switch_back_to_scheduler()` loads the kernel directory anyway.
- `sys_kill()` of the caller's own pid now ends like `sys_exit()` (`scheduler_yield()`, never returns). Returning to user mode would land in an address space that no longer exists.
- No zombie state: `PROCESS_ZOMBIE` is only a name in `process_state_name()`, and `sys_wait()` only waits for the slot to stop being in use.

## Faults in programs (Phase 30)

A CPU fault raised in ring 3 (divide error, page fault, protection fault,
invalid opcode and the rest) ends the program that raised it, and the rest of
the system keeps running. Before 0.30 every fault took the crash path: dump,
reset, Safe Mode.

- The exception stub passes the faulting `CS` to `exception_handler()`
  (`arch/x86/isr.asm`, `arch/x86/idt.c`). A copy-on-write write fault is
  still resolved first and the program continues. Any other fault with
  `CS & 3 == 3` goes to `syscall_fault_exit()` (`kernel/syscall.c`).
- `syscall_fault_exit()` runs the same exit path as `sys_exit()` (open files
  and pipe ends closed, children it reserved reaped, `process_exit()`, which
  also gives the screen back) on the process's own kernel stack, then prints
  one line on the console and the serial port and switches away:
  `[FAULT] stopped NAME (pid N): #PF Page Fault at 0x..., address 0x...`. A parent
  in `wait()` wakes as for a normal exit.
- The program left ring 3 at the fault, so it held no kernel lock and was in
  the middle of no kernel operation: ending it there is as safe as `exit()`.
- Two cases still take the crash path: a fault in the kernel (ring 0), and a
  fault in the boot shell, which nothing restarts (`process_set_system_shell()`
  in `kernel/main.c`). The shell's `crash` command faults in the boot shell on
  purpose, so it still tests the crash dump and Safe Mode. NMI, machine check
  and double fault are never treated as the program's doing.
- Selftest 44 forks three children that each raise one kind of fault, and
  the `selftest` case checks the three `[FAULT]` lines and that the crash
  path never ran.

## Floating point (Phase 31)

Every process has its own x87 and SSE registers. Before 0.31 the kernel did
not save them, so programs had to be built without floating point
([compatibility.md](compatibility.md) R11).

- `arch_fpu_init()` (`arch/x86/fpu.c`, called from `kmain` right after the
  CPU tables) turns the unit on: CR0.EM and CR0.TS cleared, CR0.MP and CR0.NE
  set, and on a CPU with `fxsave` CR4.OSFXSR (plus CR4.OSXMMEXCPT with SSE).
  It then runs `fninit`, sets MXCSR to 0x1F80 where SSE exists, and keeps that
  state as the clean state every new program starts from.
- Each `process_t` has a 512-byte, 16-byte-aligned `fpu` area
  (`ARCH_FPU_STATE_SIZE`, `ARCH_FPU_STATE_ALIGN` in `arch_fpu.h`).
  `scheduler_run_once()` loads it (`fxrstor`, or `frstor` on a CPU without
  `fxsave`) just before switching to the process and saves it (`fxsave` or
  `fnsave`) as soon as the switch comes back. The kernel is built without the
  unit (`-mno-sse -mno-mmx -mno-80387`), so between those two points nothing
  else touches the registers, interrupt handlers included.
- The save is eager, on every switch, not lazy on first use with CR0.TS.
  Lazy saving is faster when few programs use floating point, but it is the
  pattern behind the 2018 "LazyFP" leak (CVE-2018-3665), and 512 bytes per
  switch is small next to the rest of a switch.
- `process_spawn_user()` gives a new program the clean state. `fork()`
  saves the parent's live registers straight into the child, so the child
  continues with the same values, as it does with its general registers.
- A floating point exception that a program unmasks raises `#MF` or `#XM`
  in ring 3, which ends that program like any other fault (see above).
- Selftest 46 runs x87 loops, and SSE loops where the CPU has SSE2, in the
  parent and two children at once, long enough for the timer to switch in
  the middle, and checks that each result is bit for bit what the parent
  got alone.

## `waitpid` — real blocking (Phase 16)

- `SYS_WAIT (20)`'s **interface never changed** — it already took a specific pid, not a generic "any child" — only its implementation did. Before Phase 16, `sys_wait()` polled: `scheduler_sleep_current(10)`, rechecking every 100ms whether the target pid was still alive. It now blocks for real, the same `PROCESS_BLOCKED`/`scheduler_block_current()` machinery `fork()` and the ATA IRQ wait already use.
- `process_t.waiting_for_pid` (0 = not waiting): `sys_wait(pid)` sets it right before blocking and clears it right after waking — matching `ata_wait_irq()`'s discipline exactly, the "is it still alive?" scan and the `PROCESS_BLOCKED` transition happen inside one `cli`/`sti` section, so a target process that exits between the check and the block can never be missed. Not inherited by `process_fork()` (it's per-syscall-in-progress state, not process identity — a fresh/forked process always starts at 0).
- `process_exit()` (`process.c`) is what wakes a waiter: after marking the exiting process `PROCESS_UNUSED`, it scans the table for any `PROCESS_BLOCKED` process whose `waiting_for_pid` matches the pid that just exited, and flips only those to `PROCESS_READY` — a process waiting on one specific child is never woken by an unrelated sibling's exit. No `cli`/`sti` guard around this scan, matching `process_wake_sleepers()` right below it in the same file (also an unprotected full-table scan) — `process_exit()` only ever runs synchronously inside `sys_exit()`/`sys_kill()`, never from IRQ context, so there's no concurrent mutator to race against here.
- `SYS_WAIT_STATUS (52)`, since 0.35, waits the same way and also says how the process ended (`exit(code)`, killed, or a CPU fault, `kernel/wait_status.h`). There is still no zombie state: `process_exit()` writes the pid, how it ended and its code into a ring of the last 64 exits (`PROCESS_EXIT_LOG`), and the call reads it from there. pids are never reused, so a pid finds at most one entry. A pid that never ran, or ended more than 64 exits ago, is `-ESRCH`; plain `SYS_WAIT` keeps returning 0 for both, so programs built before 0.35 see no change.
- `nos_wait()` (libnos) and every existing caller (the shell waiting on `edit`, `selftest.c` reaping a forked child) are unaffected — same syscall number, same blocking-until-that-pid-exits behavior, just without the 100ms polling latency and busy-wakes.

## Atomic slot reservation and pids (Phase 17)

- `alloc_pid()` (`process.c`) hands out pids; it saves and restores EFLAGS (`irq_save()`/`irq_restore()`) instead of a bare `cli`/`sti`, because `process_fork()` calls it from inside its own `cli` section and a bare `sti` would re-enable interrupts too early.
- `process_spawn_user()` reserves its slot atomically like `fork()`: under saved-EFLAGS `cli` it picks a free slot, marks it `PROCESS_BLOCKED`, assigns the pid and resets `waiting_for_pid`; it then fills in every field and only publishes `PROCESS_READY` last (or leaves it `PROCESS_BLOCKED` for `start_blocked`). This closes two races: two spawns picking the same free slot, and the scheduler running a slot whose `esp`/`cr3` weren't built yet.
- The old kernel-task path `process_spawn()`/`scheduler_spawn()` (and `scheduler_task_bootstrap()`) was dead code and was removed.

## Spawning a process "not ready yet" (`process_make_ready`, Phase 16)

- `process_spawn_user()` gained a `start_blocked` parameter, threaded through `scheduler_spawn_user()`/`exec()` from their sole callers (mirroring exactly how `cwd_cluster` was threaded through in Phase 15). `0` (used by plain `SYS_EXEC`, and by `kmain`'s boot-time `exec("shell", 0, 0)`) is the original behavior: the new process is `PROCESS_READY` immediately.
- `1` (used only by `SYS_EXEC_PIPE`, see `docs/pipes.md`) leaves the new process `PROCESS_BLOCKED` — reserved but not schedulable — because `SYS_EXEC_PIPE` still needs to seed one or two `fd_table` entries in the new process's own (otherwise empty) row, and `fd_table` lives in `syscall.c`, not `process.c`. If the process were already `PROCESS_READY` in the gap between `process_spawn_user()` returning and that seeding finishing, a preemptive timer tick could let the scheduler run it with a `stdin_redirect`/`stdout_redirect` index that doesn't point at anything yet — the exact same class of premature-scheduling bug `process_fork()` already avoids by keeping a child `PROCESS_BLOCKED` until it's fully formed (see `fork()`'s own step 1, above).
- `process_make_ready(p)` is the explicit, single-purpose counterpart: flips a `PROCESS_BLOCKED` process to `PROCESS_READY`, and does nothing otherwise (so calling it twice, or on a process that already failed/exited, can't resurrect an unrelated later occupant of the same table slot). `SYS_EXEC_PIPE` calls it once, after its `fd_table` seeding is fully done — see `docs/pipes.md`.

## A parent that dies with a child still reserved (0.24.2)

A child spawned with `start_blocked` (`SYS_EXEC_PIPE`) is `PROCESS_BLOCKED` until the parent has seeded its fd table and calls `process_make_ready()`. `process_t.reserved_by` holds the parent's pid for that window (0 once the child is ready, and for `fork()` children, which are made READY inside `process_fork()`). If the parent is killed or exits inside the window, `reap_reserved_children()` in `kernel/syscall.c` closes the child's fds and calls `process_exit()` on it, before the parent's own exit. Before, the child stayed blocked forever with its slot and address space. The window is a few instructions long (a timer tick has to land in it and something has to kill the parent), so no harness case reaches it on purpose; the fix is covered by reading, not by a test.

## Relevant files

```
kernel/
  process.c/h         Process table + process_fork()
  scheduler.c/h       Cooperative round-robin
include/arch/
  context.h           context_switch(), arch_set_kernel_stack(), arch_enter_user(), arch_stack_for_new/fork()
  cpu.h               irq_save()/irq_restore(), cpu_irq_enable_and_wait() (the idle loop's "sti; hlt")
  fpu.h               arch_fpu_init/save/restore/fresh() (Phase 31)
arch/x86/
  context.c           the x86 kernel stack layouts behind arch_stack_for_new/fork()
  context_switch.asm  ESP context switch
  fpu.c               x87/SSE setup and the per-process save area
  usermode.asm        jump_to_usermode
  tss.c               Task State Segment
kernel/
  pipe.c/h            In-kernel pipes (Phase 16) — see docs/pipes.md
user/
  forktest.c          calls fork(), prints the parent/child paths and PIDs
```
