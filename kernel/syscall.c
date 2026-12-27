// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/syscall.c
#include "syscall.h"
#include "nos_errno.h"
#include "fb_info.h"
#include "clock_ping.h"
#include "file_seek.h"
#include "disk_api.h"
#include "mem_reserve.h"
#include "fs/volume.h"
#include "fs/fat_format.h"
#include "drivers/cathode.h"
#include "drivers/vga.h"
#include "process.h"
#include "scheduler.h"
#include "timer.h"
#include "hal.h"
#include "bootcfg.h"
#include "crashdump.h"
#include "messages.h"
#include "memory/pmm.h"
#include "memory/heap.h"
#include "exec.h"
#include "memory/vmm.h"
#include "fs/vfs.h"
#include "fs/fat16.h"
#include "ramfs.h"
#include "drivers/pci.h"
#include "pipe.h"
#include "net/icmp.h"
#include "drivers/xhci.h"
#include "input.h"
#include "launcher.h"
#include "serial.h"
#include "arch/cpu.h"
#include "arch/context.h"
#include "wait_status.h"
#include "file_info.h"
#include "spawn.h"
#include "sysinfo.h"
#include <stdint.h>

/* An address in a program's own memory (R8, docs/compatibility.md).
   Programs pass pointers as plain numbers through the syscall registers.
   On i686 that number is 32 bits; on a 64-bit port it is 64. Keeping it
   as its own pointer-sized type means the copy helpers below never cut a
   64-bit user address down to 32 bits without anyone noticing. */
typedef uintptr_t uaddr_t;

/* ── file descriptor table ─────────────────────────────────── */

#define FD_PER_PROC  8
#define FD_BASE      3   /* 0=stdin,1=stdout,2=stderr reserved */

/* indexed by [process slot][local fd] */
static vfs_fd_t fd_table[PROCESS_MAX][FD_PER_PROC];

/* returns the current process's slot in the process table, or -1 */
static int proc_slot(void) {
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        if (process_at(i) == process_current())
            return (int)i;
    }
    return -1;
}

/* returns p's slot in the process table, or -1 */
static int slot_of(process_t *p) {
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        if (process_at(i) == p)
            return (int)i;
    }
    return -1;
}

/* Resolves a byte in cur's virtual address space to a kernel pointer to it
   (through the direct map, phys_to_virt()) — but ONLY if that byte's page is both mapped and
   user-accessible (VMM_USER) in cur's OWN directory, via
   vmm_get_user_phys_from_dir(). This is deliberately stricter than the
   plain vmm_get_phys_from_dir(): every process's directory clones the
   kernel's own PDE0/PDE1 (identity map of the first 8MB — kernel heap,
   page tables, IDT, ...), so that region always resolves as "present",
   but it's mapped VMM_KERNEL, not VMM_USER. Every caller in this file
   that touches a userland-supplied address — directly or through
   copy_from_user()/copy_to_user()/copy_user_str() below — goes through
   this, so none of them can be pointed at that shared kernel region.
   See PROGRESS.md for the full writeup (this used to only check
   "present", which is what let sys_write/sys_read/sys_write_file/
   sys_meminfo, and separately sys_open/sys_create/sys_exec/sys_getarg
   via copy_user_str(), treat that region as a legitimate buffer). */
static char *user_kptr(process_t *cur, uaddr_t uaddr) {
    uint32_t phys = vmm_get_user_phys_from_dir(cur->cr3, uaddr);
    if (!phys) return (char *)0;
    return (char *)phys_to_virt((phys & ~(PAGE_SIZE - 1)) | (uaddr & (PAGE_SIZE - 1)));
}

/* user_kptr() for a byte the kernel is about to WRITE. The kernel writes
   through the direct map, not through the process's
   page tables, so a read-only copy-on-write PTE would not stop it: it would
   write straight into a frame still shared with another process. Breaking
   the copy-on-write first gives this process its own frame (or takes the
   shared one back if nobody else has it). NULL if unmapped, not user, or no
   memory for the copy. */
static char *user_kptr_write(process_t *cur, uaddr_t uaddr) {
    if (vmm_cow_break(cur->cr3, uaddr) < 0) return (char *)0;
    return user_kptr(cur, uaddr);
}

/* ── user pointer validation / safe copy ─────────────────────────
   Central point every syscall that touches a userland pointer MUST go
   through before reading or writing it (or, for a bounded/whole-range
   check, calling user_kptr() one byte at a time — see copy_user_str()
   below — is an acceptable, already-existing alternative, since it
   goes through the same VMM_USER-checked resolution). Before this
   existed, sys_write, sys_read, sys_write_file and sys_meminfo all
   dereferenced a raw userland-supplied address directly — a process
   could pass a kernel address as its "buffer" and the kernel would
   happily read kernel memory out to it (info leak) or write into it
   (kernel memory corruption / trivial privilege escalation from ring
   3), or just crash the whole machine on any unmapped address, since
   exception_handler() halts unconditionally on a page fault. */
static int user_ptr_valid(process_t *cur, uaddr_t uaddr, uint32_t len) {
    if (!cur || len == 0) return 0;
    if (uaddr + len < uaddr) return 0;   /* reject address-space wraparound */

    uaddr_t page      = uaddr & ~(uaddr_t)(PAGE_SIZE - 1);
    uaddr_t last_page  = (uaddr + len - 1) & ~(uaddr_t)(PAGE_SIZE - 1);
    for (;;) {
        if (!vmm_get_user_phys_from_dir(cur->cr3, page)) return 0;
        if (page == last_page) break;
        page += PAGE_SIZE;
    }
    return 1;
}

/* Copies len bytes from cur's userland address usrc into the kernel
   buffer kdst. Validates the WHOLE range up front — nothing is copied
   if any byte of it turns out to be unmapped, so callers never see a
   partially-filled buffer on failure. */
static int copy_from_user(process_t *cur, void *kdst, uaddr_t usrc, uint32_t len) {
    if (!user_ptr_valid(cur, usrc, len)) return -1;
    uint8_t *dst = (uint8_t *)kdst;
    for (uint32_t i = 0; i < len; i++) {
        char *kp = user_kptr(cur, usrc + i);
        if (!kp) return -1;
        dst[i] = (uint8_t)*kp;
    }
    return 0;
}

/* The one size rule for a structure that carries its size first (ABI review
   A2, docs/compatibility.md R5): the size a program gives must be at least
   the size this kernel knows, and the bytes past it must be zero (a program
   that asks for fields this kernel does not have gets an error, not a half
   answer). 0, or the error to return. `known` is the kernel's size; 1.0 has
   no older size, so a smaller one is refused too. */
#define USER_STRUCT_MAX 4096u
/* R5: the size of each structure as ABI 1.0 first had it. A structure may
   grow at the end in a later 1.x; a program built before passes the old size,
   which stays accepted: only the first size bytes are read or written, and a
   field it does not have reads as 0. These numbers never change. */
#define SPAWN_SIZE_V1        40u
#define WAIT_STATUS_SIZE_V1  16u
#define STAT_SIZE_V1         24u
#define DIRENT_SIZE_V1       280u
#define SYSINFO_SIZE_V1      40u
#define DISK_INFO_SIZE_V1    40u
#define DISK_IO_SIZE_V1      32u
#define DISK_FORMAT_SIZE_V1  40u
#define ECHO_SIZE_V1         24u
_Static_assert(sizeof(nos_spawn_t) >= SPAWN_SIZE_V1 && sizeof(nos_wait_status_t) >= WAIT_STATUS_SIZE_V1
    && sizeof(nos_stat_t) >= STAT_SIZE_V1 && sizeof(nos_dirent_t) >= DIRENT_SIZE_V1
    && sizeof(nos_sysinfo_t) >= SYSINFO_SIZE_V1 && sizeof(nos_disk_info_t) >= DISK_INFO_SIZE_V1
    && sizeof(nos_echo_t) >= ECHO_SIZE_V1
    && sizeof(nos_disk_io_t) >= DISK_IO_SIZE_V1 && sizeof(nos_disk_format_t) >= DISK_FORMAT_SIZE_V1,
    "a 1.x structure only grows");

static uint32_t struct_len(uint32_t size, uint32_t known) { return size < known ? size : known; }

static int user_struct_extra(process_t *cur, uaddr_t u, uint32_t size, uint32_t v1, uint32_t known) {
    if (size < v1) return -NOS_EINVAL;
    if (size <= known) return 0;
    if (size > USER_STRUCT_MAX) return -NOS_EINVAL;
    if (!user_ptr_valid(cur, u, size)) return -NOS_EFAULT;
    for (uint32_t off = known; off < size; ) {
        uint8_t chunk[64];
        uint32_t n = size - off < sizeof chunk ? size - off : (uint32_t)sizeof chunk;
        if (copy_from_user(cur, chunk, u + off, n) != 0) return -NOS_EFAULT;
        for (uint32_t i = 0; i < n; i++) if (chunk[i]) return -NOS_EINVAL;
        off += n;
    }
    return 0;
}

/* Reads a program's structure of size bytes into dst (known bytes): the
   fields past size are 0. */
static int copy_struct_in(process_t *cur, void *dst, uint32_t known, uaddr_t u, uint32_t size) {
    uint8_t *d = dst;
    for (uint32_t i = 0; i < known; i++) d[i] = 0;
    return copy_from_user(cur, dst, u, struct_len(size, known));
}

/* Same as copy_from_user, opposite direction: writes len bytes from the
   kernel buffer ksrc into cur's userland address udst. */
static int copy_to_user(process_t *cur, uaddr_t udst, const void *ksrc, uint32_t len) {
    if (!user_ptr_valid(cur, udst, len)) return -1;
    const uint8_t *src = (const uint8_t *)ksrc;
    for (uint32_t i = 0; i < len; i++) {
        char *kp = user_kptr_write(cur, udst + i);
        if (!kp) return -1;
        *kp = (char)src[i];
    }
    return 0;
}

/* ── SYS_FORK support ──────────────────────────────────────────
   Set by isr128 (see isr.asm) right after 'pusha', to the ESP value
   at that point — a pointer to a 13-word block: the 8 pusha
   registers followed by the CPU's ring3->ring0 trap frame (eip, cs,
   eflags, user_esp, user_ss). That's everything needed to resume the
   interrupted ring-3 execution via 'popa; iret', which is exactly
   what process_fork() fabricates for a new child's first scheduling.

   IMPORTANT: this global is only valid synchronously, for the
   syscall currently being dispatched. isr128 enters with interrupts
   off (cli) and syscall_handler() reads it before turning them on, so
   no other process's syscall entry can overwrite it in between (the
   trap gate keeps IF, so before 1.0.0-rc.2 a tick could). The value
   goes down as a parameter; sys_fork() copies the frame into a LOCAL
   buffer as its very first action, because process_fork() is slow and
   preemptible, and nothing else should read g_syscall_frame. */
uintptr_t g_syscall_frame = 0;   /* written by isr128 (isr.asm) */

#define SYSCALL_FRAME_WORDS ARCH_SYSCALL_FRAME_WORDS   /* include/arch/context.h */
#define SYSCALL_FRAME_EAX   ARCH_SYSCALL_FRAME_RETVAL  /* the saved return-value register */

static uint32_t sys_fork(uintptr_t frame_ptr) {
    /* snapshot FIRST — see the comment on g_syscall_frame above */
    uint32_t frame[SYSCALL_FRAME_WORDS];
    const uint32_t *src = (const uint32_t *)frame_ptr;
    for (int i = 0; i < SYSCALL_FRAME_WORDS; i++) frame[i] = src[i];
    frame[SYSCALL_FRAME_EAX] = 0;   /* the child sees fork() return 0 */

    process_t *parent = process_current();
    if (!parent) return NOS_ERR(NOS_ESRCH);
    int parent_slot = proc_slot();
    if (parent_slot < 0) return NOS_ERR(NOS_ESRCH);

    process_t *child = process_fork(parent, frame);
    if (!child) return NOS_ERR(NOS_EAGAIN);   /* no free slot or no memory */

    /* duplicate the parent's open files into the child's own slot.
       For a pipe-backed fd, this raw struct copy makes the child a
       second real holder of that pipe end — vfs_dup() bumps its
       refcount to match; without it, closing just ONE of the two
       copies would decrement a refcount that was never incremented
       for this duplication, letting the pipe appear fully closed on
       that end while the other copy is still genuinely open (see
       docs/pipes.md). ramfs/FAT16 entries aren't refcounted, so
       vfs_dup() is a no-op for them, same as always. */
    /* Interrupts off until the child is ready: a parent killed between a
       copied entry and its vfs_dup() would leave a pipe's count wrong. */
    uint32_t flags = irq_save();
    int child_slot = slot_of(child);
    /* Still the slot this call claimed? Nobody but its creator can end a
       slot that is not published (sys_kill, rc.5), and the creator is here,
       so this holds; a row copied into a slot that is not ours would be
       another process's files (or fork() would return 0 to the parent). */
    if (child_slot < 0 || child->state != PROCESS_BLOCKED || child->reserved_by != parent->pid) {
        irq_restore(flags);
        return NOS_ERR(NOS_EAGAIN);
    }
    for (uint32_t j = 0; j < FD_PER_PROC; j++) {
        fd_table[child_slot][j] = fd_table[parent_slot][j];
        vfs_dup(&fd_table[child_slot][j]);
    }

    uint32_t child_pid = child->pid;   /* read before it can run and exit */
    child->reserved_by = 0;
    process_make_ready(child);
    irq_restore(flags);
    return child_pid;
}

/* Writes are staged through a small kernel buffer and copied in with
   copy_from_user() in chunks, same discipline as SYS_READ_CHUNK below
   and sys_write_file()'s kmalloc'd buffer — never hands vfs_write() a
   raw userland pointer. Used by the fd>=FD_BASE path: pipes and FAT16
   files (a stream write at fd->pos, see vfs_write() — consecutive chunks
   accumulate; SYS_WRITE_FILE is the separate whole-file "save" path). */
#define SYS_WRITE_CHUNK 128

static uint32_t sys_write(uint32_t fd, const char *buf, uint32_t len) {
    if (len == 0) return 0;
    if (!buf) return NOS_ERR(NOS_EFAULT);

    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (!user_ptr_valid(cur, (uaddr_t)buf, len)) return NOS_ERR(NOS_EFAULT);

    /* fd 1/2 (stdout/stderr) redirected to an already-open fd (Phase
       16: SYS_EXEC_PIPE) — resolve to the real target before anything
       else, so the rest of this function never needs to know the
       write was redirected. */
    if ((fd == 1 || fd == 2) && cur->stdout_redirect >= 0)
        fd = (uint32_t)cur->stdout_redirect;

    if (fd >= FD_BASE) {
        int slot = proc_slot();
        if (slot < 0) return NOS_ERR(NOS_ESRCH);
        uint32_t idx = fd - FD_BASE;
        if (idx >= FD_PER_PROC) return NOS_ERR(NOS_EBADF);
        vfs_fd_t *f = &fd_table[slot][idx];
        if (!f->used) return NOS_ERR(NOS_EBADF);

        uint32_t total = 0;
        while (total < len) {
            char     kchunk[SYS_WRITE_CHUNK];
            uint32_t want = len - total;
            if (want > SYS_WRITE_CHUNK) want = SYS_WRITE_CHUNK;

            if (copy_from_user(cur, kchunk, (uaddr_t)buf + total, want) < 0)
                return (total > 0) ? total : NOS_ERR(NOS_EFAULT);

            int r = vfs_write(f, kchunk, want);
            if (r < 0) return (total > 0) ? total : (r < -1 ? (uint32_t)r : NOS_ERR(NOS_EIO));

            total += (uint32_t)r;
            /* A short write (the disk filled up or failed part way) returns
               the count so far; the next write reports why (ENOSPC, EIO). */
            if ((uint32_t)r < want) break;
        }
        return total;
    }

    /* A program that owns the framebuffer draws with pixels: its text goes
       to the serial log only, so it does not land in the console behind the
       picture and show up when the console comes back (Phase 28). */
    if (vga_fb_owner() == (int)cur->pid) {
        for (uint32_t i = 0; i < len; i++) {
            char *kp = user_kptr(cur, (uaddr_t)buf + i);
            serial_putchar(*kp);
        }
        return len;
    }

    /* fd 0/1/2 with no active redirect: stdout/stderr go to VGA,
       exactly as before pipes existed. */
    for (uint32_t i = 0; i < len; i++) {
        char *kp = user_kptr(cur, (uaddr_t)buf + i);
        console_putc(*kp);
    }
    return len;
}

static void close_all_fds(int slot) {
    if (slot < 0) return;
    for (uint32_t j = 0; j < FD_PER_PROC; j++)
        if (fd_table[slot][j].used)
            vfs_close(&fd_table[slot][j]);
}

/* Closes the files of the process in slot, as long as that slot still holds
   pid: the process may have exited by itself (its own exit closes its files)
   and the slot been reused. */
static void close_all_fds_of(int slot, uint32_t pid) {
    if (slot < 0) return;
    /* vfs_close() does not sleep, so the check and the closes are one
       interrupt-off section: the slot cannot change owner in between. */
    uint32_t flags = irq_save();
    process_t *p = process_at((uint32_t)slot);
    if (p && p->pid == pid && p->state != PROCESS_UNUSED && p->state != PROCESS_ZOMBIE)
        for (uint32_t j = 0; j < FD_PER_PROC; j++)
            if (fd_table[slot][j].used)
                vfs_close(&fd_table[slot][j]);
    irq_restore(flags);
}

/* A child reserved by SYS_EXEC_PIPE (spawned PROCESS_BLOCKED, made ready only
   after its fds are set up) stays blocked forever, with its slot and address
   space, if the parent dies in that window. Called before a process exits:
   reaps every child it still has reserved. */
static void reap_reserved_children(uint32_t parent_pid) {
    if (!parent_pid) return;
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        process_t *c = process_at(i);
        if (c && c->state == PROCESS_BLOCKED && c->reserved_by == parent_pid) {
            close_all_fds((int)i);
            process_exit(c);
        }
    }
}

static uint32_t sys_exit(uint32_t code) {
    process_t *p = process_current();
    process_hold();   /* never released: a kill cannot stop the exit half way */
    if (p) { p->end_how = NOS_END_EXIT; p->end_code = (int32_t)code; }
    close_all_fds(proc_slot());
    if (p) reap_reserved_children(p->pid);
    if (p) process_exit(p);
    scheduler_yield();
    for (;;) cpu_wait();
    return 0;
}

/* A CPU fault in ring 3 (Phase 30): the program that caused it ends, like
   sys_exit(), and the rest of the system goes on. Called by the
   architecture's exception handler on the faulting process's kernel stack,
   with interrupts off; `what` is the exception's name, `addr` the faulting
   address of a page fault. Returns 0 without doing anything when the fault
   must take the crash path instead: no current process, or the boot shell,
   which nothing would restart. Otherwise does not return. */
int syscall_fault_exit(const char *what, uint32_t eip, int has_addr, uint32_t addr) {
    process_t *p = process_current();
    if (!p || process_is_system_shell(p))
        return 0;
    char name[PROCESS_NAME_MAX];
    uint32_t i = 0;
    for (; i + 1 < PROCESS_NAME_MAX && p->name[i]; i++) name[i] = p->name[i];
    name[i] = 0;
    uint32_t pid = p->pid;

    /* The program left ring 3 at a fault, never in the middle of a kernel
       operation, so nothing is locked: run the exit path as sys_exit()
       does, with interrupts on. */
    cpu_irq_enable();
    process_hold();   /* as in sys_exit() */
    p->end_how = NOS_END_FAULT;
    close_all_fds(proc_slot());
    reap_reserved_children(pid);
    process_exit(p);     /* gives the screen back if the program had taken it */

    console_set_color(CONSOLE_LIGHT_RED, CONSOLE_BLACK);
    console_puts(msg(MSG_FAULT_STOPPED));
    console_puts(name);
    console_puts(msg(MSG_FAULT_PID));
    console_put_dec(pid);
    console_puts(msg(MSG_FAULT_AT));
    console_puts(what);
    console_puts(msg(MSG_FAULT_EIP));
    console_put_hex(eip);
    if (has_addr) {
        console_puts(msg(MSG_FAULT_ADDRESS));
        console_put_hex(addr);
    }
    console_puts("\n");
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);

    scheduler_yield();
    for (;;) cpu_wait();
    return 0;
}

static uint32_t sys_yield(void) {
    scheduler_yield();
    return 0;
}

static uint32_t sys_getpid(void) {
    process_t *p = process_current();
    return p ? p->pid : 0;
}

/* PID of the process in raw mode (no keyboard echo); -1 = none */
static int raw_mode_pid = -1;

/* file reads are staged through a small kernel buffer and copied out
   with copy_to_user() in chunks, instead of ever handing the VFS/FAT16
   backends the raw userland pointer directly — see the comment on
   user_ptr_valid() above for why. */
#define SYS_READ_CHUNK 128

static int g_boot_considered_up = 0;   /* set on the first input read; see boot_mark_up() */

/* The first interactive read of the system's lifetime (a keyboard read on
   fd 0, or an input event read, which is how Raster waits for keys since
   the default boot opens it before the shell's prompt) means a program has
   reached its prompt or its screen: the boot is considered successful, so
   the failure counter (docs/safemode.md) goes back to 0. Once only. */
static void boot_mark_up(void) {
    if (g_boot_considered_up) return;
    g_boot_considered_up = 1;
    if (bootcfg_is_available()) {
        bootcfg_set_u32(BOOTCFG_KEY_FAIL_COUNT, 0);
        crash_record_clear_if_acknowledged();   /* a crash record seen in Safe Mode is done with */
        bootcfg_write();
    }
}

static uint32_t sys_read(uint32_t fd, char *buf, uint32_t len) {
    if (len == 0) return 0;
    if (!buf) return NOS_ERR(NOS_EFAULT);

    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (!user_ptr_valid(cur, (uaddr_t)buf, len)) return NOS_ERR(NOS_EFAULT);

    /* fd 0 (stdin) redirected to an already-open fd (Phase 16:
       SYS_EXEC_PIPE) — resolve before anything else. */
    if (fd == 0 && cur->stdin_redirect >= 0)
        fd = (uint32_t)cur->stdin_redirect;

    /* fd >= FD_BASE: file read via VFS */
    if (fd >= FD_BASE) {
        int slot = proc_slot();
        if (slot < 0) return NOS_ERR(NOS_ESRCH);
        uint32_t idx = fd - FD_BASE;
        if (idx >= FD_PER_PROC) return NOS_ERR(NOS_EBADF);
        vfs_fd_t *f = &fd_table[slot][idx];
        if (!f->used) return NOS_ERR(NOS_EBADF);

        uint32_t total = 0;
        while (total < len) {
            char     kchunk[SYS_READ_CHUNK];
            uint32_t want = len - total;
            if (want > SYS_READ_CHUNK) want = SYS_READ_CHUNK;

            int r = vfs_read(f, kchunk, want);
            if (r < 0) return (total > 0) ? total : (r < -1 ? (uint32_t)r : NOS_ERR(NOS_EIO));
            if (r == 0) break;   /* EOF */

            if (copy_to_user(cur, (uaddr_t)buf + total, kchunk, (uint32_t)r) < 0)
                return (total > 0) ? total : NOS_ERR(NOS_EFAULT);

            total += (uint32_t)r;
            if ((uint32_t)r < want) break;   /* short read: EOF mid-chunk */
            /* A pipe returns what it has: asking it for the rest would block
               a reader that already holds data (a read of more than one chunk
               when exactly one chunk was written). */
            if (f->backend == VFS_PIPE_READ) break;
        }
        return total;
    }

    /* fd == 0: keyboard */
    if (fd != 0) return NOS_ERR(NOS_EBADF);

    /* The first interactive read of the process lifetime means a program has
       reached its prompt: the boot is considered successful, so the failure
       counter (docs/safemode.md) goes back to 0. Once only, never per read.
       (fd 0 redirected to a file/pipe was resolved above and does not count.) */
    boot_mark_up();

    uint32_t n = 0;
    while (n < len) {
        int c;
        /* Waits, without taking a key, while a Raster opened with the
           Super key is on top (kernel/launcher.h). */
        cur->input_tick = timer_get_ticks();
        while (!launcher_may_read(cur) || (c = input_poll_key()) == -1) {
            scheduler_sleep_current(1);
            cur->input_tick = timer_get_ticks();
        }

        if (c == 0x03) {
            console_puts(msg(MSG_SYS_CTRL_C));
            char ctrlc = 0x03;
            if (copy_to_user(cur, (uaddr_t)buf, &ctrlc, 1) < 0) return NOS_ERR(NOS_EFAULT);
            return 1;
        }

        int in_raw = (raw_mode_pid >= 0 &&
                      process_current() &&
                      (int)process_current()->pid == raw_mode_pid);
        /* echo — except a backspace with nothing to erase: console_putc('\b')
           would blank the character to the left of the cursor, i.e. eat the
           shell's own "> " prompt. */
        if (!in_raw && !(c == '\b' && n == 0))
            console_putc((char)c);

        if (c == '\b') {
            if (n > 0) n--;     /* backspace: discards the last char */
            continue;
        }

        char ch = (char)c;
        if (copy_to_user(cur, (uaddr_t)buf + n, &ch, 1) < 0) return NOS_ERR(NOS_EFAULT);
        n++;

        if (c == '\n')
            break;
    }
    return n;
}

static uint32_t sys_ps(void) {
    process_dump();
    return 0;
}

/* Paths and program names from a program: up to 255 bytes and the NUL
   (64 before 0.35, when the disk took only 8.3 names). */
#define USER_STR_MAX (FAT16_PATH_MAX + 1)

/* copies a string from the user's virtual address into a kernel buf.
   Returns 0, -NOS_EFAULT, or -NOS_ENAMETOOLONG when it does not fit: a name
   is never cut short, or the call would act on another file. */
static int copy_user_str(process_t *cur, uaddr_t uaddr, char *buf, uint32_t maxlen) {
    uint32_t i;
    for (i = 0; i < maxlen - 1; i++) {
        char *kp = user_kptr(cur, uaddr + i);
        if (!kp) return -NOS_EFAULT;
        char c = *kp;
        buf[i] = c;
        if (c == '\0') return 0;
    }
    buf[0] = '\0';
    return -NOS_ENAMETOOLONG;
}

/* Creates a pipe and writes {read_fd, write_fd} into the caller's
   user_fds[2] (both real fds, >= FD_BASE, usable with plain
   nos_read()/nos_write() like any other fd — no pipe-specific
   syscalls beyond this one and SYS_EXEC_PIPE). See docs/pipes.md for
   the buffer/refcounting design pipe_create() implements. */
static uint32_t sys_pipe(uint32_t user_fds) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    int slot = proc_slot();
    if (slot < 0) return NOS_ERR(NOS_ESRCH);

    uint32_t pipe_idx;
    if (pipe_create(&pipe_idx) < 0) return NOS_ERR(NOS_EAGAIN);   /* every pipe is in use */

    int read_j = -1;
    for (uint32_t j = 0; j < FD_PER_PROC; j++) {
        if (!fd_table[slot][j].used) { read_j = (int)j; break; }
    }
    if (read_j < 0) {
        pipe_release_read(pipe_idx);
        pipe_release_write(pipe_idx);
        return NOS_ERR(NOS_EMFILE);
    }
    fd_table[slot][read_j].used    = 1;
    fd_table[slot][read_j].backend = VFS_PIPE_READ;
    fd_table[slot][read_j].first   = pipe_idx;
    fd_table[slot][read_j].size    = 0;
    fd_table[slot][read_j].pos     = 0;

    int write_j = -1;
    for (uint32_t j = 0; j < FD_PER_PROC; j++) {
        if ((int)j != read_j && !fd_table[slot][j].used) { write_j = (int)j; break; }
    }
    if (write_j < 0) {
        vfs_close(&fd_table[slot][read_j]);
        pipe_release_write(pipe_idx);
        return NOS_ERR(NOS_EMFILE);
    }
    fd_table[slot][write_j].used    = 1;
    fd_table[slot][write_j].backend = VFS_PIPE_WRITE;
    fd_table[slot][write_j].first   = pipe_idx;
    fd_table[slot][write_j].size    = 0;
    fd_table[slot][write_j].pos     = 0;

    int32_t fds[2] = { (int32_t)(FD_BASE + (uint32_t)read_j), (int32_t)(FD_BASE + (uint32_t)write_j) };
    if (copy_to_user(cur, user_fds, fds, sizeof(fds)) < 0) {
        vfs_close(&fd_table[slot][read_j]);
        vfs_close(&fd_table[slot][write_j]);
        return NOS_ERR(NOS_EFAULT);
    }
    return 0;
}

static uint32_t sys_open(const char *user_name) {
    if (!user_name) return NOS_ERR(NOS_EFAULT);
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    int slot = proc_slot();
    if (slot < 0) return NOS_ERR(NOS_ESRCH);

    char kname[USER_STR_MAX];
    int bad = copy_user_str(cur, (uaddr_t)user_name, kname, USER_STR_MAX);
    if (bad) return (uint32_t)bad;

    /* find a free slot */
    for (uint32_t j = 0; j < FD_PER_PROC; j++) {
        if (!fd_table[slot][j].used) {
            int r = vfs_open(cur->cwd_cluster, kname, &fd_table[slot][j]);
            if (r < 0) return (uint32_t)r;
            return FD_BASE + j;
        }
    }
    return NOS_ERR(NOS_EMFILE);  /* no free slots */
}

static uint32_t sys_create(const char *user_name) {
    if (!user_name) return NOS_ERR(NOS_EFAULT);
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    int slot = proc_slot();
    if (slot < 0) return NOS_ERR(NOS_ESRCH);

    char kname[USER_STR_MAX];
    int bad = copy_user_str(cur, (uaddr_t)user_name, kname, USER_STR_MAX);
    if (bad) return (uint32_t)bad;

    for (uint32_t j = 0; j < FD_PER_PROC; j++) {
        if (!fd_table[slot][j].used) {
            int r = vfs_create(cur->cwd_cluster, kname, &fd_table[slot][j]);
            if (r < 0) return (uint32_t)r;
            return FD_BASE + j;
        }
    }
    return NOS_ERR(NOS_EMFILE);  /* no free slots */
}

static uint32_t sys_close(uint32_t fd) {
    if (fd < FD_BASE) return NOS_ERR(NOS_EBADF);
    int slot = proc_slot();
    if (slot < 0) return NOS_ERR(NOS_ESRCH);
    uint32_t idx = fd - FD_BASE;
    if (idx >= FD_PER_PROC) return NOS_ERR(NOS_EBADF);
    if (!fd_table[slot][idx].used) return NOS_ERR(NOS_EBADF);
    vfs_close(&fd_table[slot][idx]);
    return 0;
}

static uint32_t sys_exec(const char *user_name, uint32_t user_arg) {
    if (!user_name) return NOS_ERR(NOS_EFAULT);
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);

    char kname[USER_STR_MAX];
    int bad = copy_user_str(cur, (uaddr_t)user_name, kname, USER_STR_MAX);
    if (bad) return (uint32_t)bad;

    /* copies the optional argument (e.g. filename for the editor). It lives
       on this call's own stack and goes down to the new process as a
       parameter: a global would be overwritten by another exec()/spawn()
       while this one waits on the disk for the program file. */
    char arg[PROCESS_ARG_MAX];
    arg[0] = '\0';
    if (user_arg) {
        int e = copy_user_str(cur, user_arg, arg, sizeof arg);
        if (e) return NOS_ERR(e == -NOS_ENAMETOOLONG ? NOS_E2BIG : NOS_EFAULT);
    }

    /* Spawned blocked: a short program could otherwise run, exit and free
       its slot (pid 0, no zombie state) before this reads p->pid or sets
       its focus group, so exec() would report a failure for a program that
       ran, and the write would land on whatever reused the slot. */
    int err = 0;
    process_t *p = exec_err(kname, cur->cwd_cluster, 1 /* start_blocked */, arg, &err);
    if (!p) return err ? (uint32_t)err : NOS_ERR(NOS_ENOEXEC);
    p->focus_group = cur->focus_group;   /* a program started from a Raster the Super key opened */
    uint32_t pid = p->pid;
    process_make_ready(p);
    return pid;
}

/* Launches a program exactly like sys_exec(), except the NEW process's
   fd 0/1 are redirected to the caller's OWN already-open stdin_fd/
   stdout_fd (each (uint32_t)-1 means "don't redirect that one" — the
   new process keeps the default keyboard/VGA behavior for it). Used
   only by the shell's "cmd1 | cmd2" pipeline launch (see
   docs/pipes.md); plain "run"/"edit" keep using SYS_EXEC unchanged.

   Spawns the new process PROCESS_BLOCKED (exec()'s start_blocked=1 —
   see process_spawn_user()'s doc comment in process.h for exactly
   why) and only flips it to PROCESS_READY via process_make_ready()
   once its fd_table row has been fully seeded below — otherwise a
   preemptive timer tick landing in between could let the scheduler
   run it with a stdin/stdout redirect index that doesn't point at
   anything yet. */
static uint32_t spawn_with_fds(const char *kname, const char *arg, uint32_t stdin_fd, uint32_t stdout_fd);

static uint32_t sys_exec_pipe(const char *user_name, uint32_t stdin_fd, uint32_t stdout_fd) {
    if (!user_name) return NOS_ERR(NOS_EFAULT);
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);

    char kname[USER_STR_MAX];
    int bad = copy_user_str(cur, (uaddr_t)user_name, kname, USER_STR_MAX);
    if (bad) return (uint32_t)bad;

    /* SYS_EXEC_PIPE carries no argument: the new process gets an empty one. */
    return spawn_with_fds(kname, "", stdin_fd, stdout_fd);
}

/* spawn(req) (0.35, ABI review A6): exec() with an argument and the
   standard fds in one call, through a sized structure (wait_status.h's
   sibling, kernel/spawn.h). Pointers travel as 64 bits so the structure
   stays the same on a 64-bit port; here the high half must be 0. */
static uint32_t sys_spawn(uint32_t ureq) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    uint32_t size;
    if (copy_from_user(cur, &size, ureq, sizeof size) != 0) return NOS_ERR(NOS_EFAULT);
    int sbad = user_struct_extra(cur, ureq, size, SPAWN_SIZE_V1, sizeof(nos_spawn_t));
    if (sbad) return (uint32_t)sbad;
    nos_spawn_t rq;
    if (copy_struct_in(cur, &rq, sizeof rq, ureq, size) != 0) return NOS_ERR(NOS_EFAULT);
    if (rq.flags || rq.reserved) return NOS_ERR(NOS_EINVAL);
    if (!rq.name || (rq.name >> 32) || (rq.arg >> 32)) return NOS_ERR(NOS_EFAULT);
    if (rq.stdin_fd < -1 || rq.stdout_fd < -1) return NOS_ERR(NOS_EBADF);
    if (rq.stderr_fd != -1 && rq.stderr_fd != rq.stdout_fd) return NOS_ERR(NOS_EINVAL);

    char kname[USER_STR_MAX];
    int bad = copy_user_str(cur, (uaddr_t)rq.name, kname, USER_STR_MAX);
    if (bad) return (uint32_t)bad;
    char arg[PROCESS_ARG_MAX];
    arg[0] = '\0';
    if (rq.arg) {
        int e = copy_user_str(cur, (uaddr_t)rq.arg, arg, sizeof arg);
        if (e) return NOS_ERR(e == -NOS_ENAMETOOLONG ? NOS_E2BIG : NOS_EFAULT);
    }
    return spawn_with_fds(kname, arg, (uint32_t)rq.stdin_fd, (uint32_t)rq.stdout_fd);
}

/* Starts kname with the argument arg, fd 0 and fd 1/2 read
   from and written to the caller's own fds stdin_fd and stdout_fd
   ((uint32_t)-1: the keyboard and the screen, as usual). The pid, or an
   error. Shared by SYS_EXEC_PIPE and SYS_SPAWN. */
static uint32_t spawn_with_fds(const char *kname, const char *arg, uint32_t stdin_fd, uint32_t stdout_fd) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    int slot = proc_slot();
    if (slot < 0) return NOS_ERR(NOS_ESRCH);

    int want_stdin  = (stdin_fd  != (uint32_t)-1);
    int want_stdout = (stdout_fd != (uint32_t)-1);

    vfs_fd_t *stdin_src = 0, *stdout_src = 0;
    if (want_stdin) {
        if (stdin_fd < FD_BASE) return NOS_ERR(NOS_EBADF);
        uint32_t idx = stdin_fd - FD_BASE;
        if (idx >= FD_PER_PROC || !fd_table[slot][idx].used) return NOS_ERR(NOS_EBADF);
        stdin_src = &fd_table[slot][idx];
    }
    if (want_stdout) {
        if (stdout_fd < FD_BASE) return NOS_ERR(NOS_EBADF);
        uint32_t idx = stdout_fd - FD_BASE;
        if (idx >= FD_PER_PROC || !fd_table[slot][idx].used) return NOS_ERR(NOS_EBADF);
        stdout_src = &fd_table[slot][idx];
    }

    int err = 0;
    process_t *p = exec_err(kname, cur->cwd_cluster, 1 /* start_blocked */, arg, &err);
    if (!p) return err ? (uint32_t)err : NOS_ERR(NOS_ENOEXEC);
    p->focus_group = cur->focus_group;

    int new_slot = slot_of(p);
    if (new_slot < 0 || p->state != PROCESS_BLOCKED || p->reserved_by != cur->pid) {
        /* shouldn't happen (nobody else can end a reserved slot) — stay safe */
        if (new_slot >= 0 && p->reserved_by == cur->pid) process_exit(p);
        return NOS_ERR(NOS_EAGAIN);
    }

    if (want_stdin) {
        int placed = 0;
        for (uint32_t j = 0; j < FD_PER_PROC; j++) {
            if (!fd_table[new_slot][j].used) {
                fd_table[new_slot][j] = *stdin_src;
                vfs_dup(&fd_table[new_slot][j]);
                p->stdin_redirect = (int)(FD_BASE + j);
                placed = 1;
                break;
            }
        }
        if (!placed) { close_all_fds(new_slot); process_exit(p); return NOS_ERR(NOS_EMFILE); }
    }
    if (want_stdout) {
        int placed = 0;
        for (uint32_t j = 0; j < FD_PER_PROC; j++) {
            if (!fd_table[new_slot][j].used) {
                fd_table[new_slot][j] = *stdout_src;
                vfs_dup(&fd_table[new_slot][j]);
                p->stdout_redirect = (int)(FD_BASE + j);
                placed = 1;
                break;
            }
        }
        if (!placed) { close_all_fds(new_slot); process_exit(p); return NOS_ERR(NOS_EMFILE); }
    }

    uint32_t pid = p->pid;   /* read before it can run and exit (see sys_exec) */
    process_make_ready(p);
    return pid;
}

/* Copies the whole argument and its final 0, or nothing: a buffer too small
   for both is ERANGE (the argument is never cut, ABI review B5), and a
   buffer that is not writable user memory, final byte included, is EFAULT. */
static uint32_t sys_getarg(char *user_buf, uint32_t len) {
    if (!user_buf) return NOS_ERR(NOS_EFAULT);
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    uint32_t n = 0;
    while (n < PROCESS_ARG_MAX - 1 && cur->exec_arg[n]) n++;
    if (len < n + 1) return NOS_ERR(NOS_ERANGE);
    if (!user_ptr_valid(cur, (uaddr_t)user_buf, n + 1)) return NOS_ERR(NOS_EFAULT);
    for (uint32_t i = 0; i <= n; i++) {
        char *kp = user_kptr_write(cur, (uaddr_t)user_buf + i);
        if (!kp) return NOS_ERR(NOS_EFAULT);
        *kp = (i < n) ? cur->exec_arg[i] : '\0';
    }
    return n;
}

static void puts_padded(const char *s, int width) {
    int n = 0;
    while (s[n]) { console_putc(s[n++]); }
    while (n++ < width) console_putc(' ');
}

/* user_path may be NULL/empty, meaning "list the caller's cwd". When a
   non-empty path is given, it's resolved via fat16_resolve_dir() (the
   same function SYS_CHDIR uses) BEFORE anything is printed — an
   unresolvable/non-directory path is reported and nothing is listed,
   instead of silently falling back to the cwd. */
static uint32_t sys_readdir(const char *user_path) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);

    uint32_t list_cluster = cur->cwd_cluster;

    if (user_path) {
        char kpath[USER_STR_MAX];
        int bad = copy_user_str(cur, (uaddr_t)user_path, kpath, USER_STR_MAX);
        if (bad) return (uint32_t)bad;
        if (kpath[0]) {
            if (!fat16_available()) return NOS_ERR(NOS_ENODEV);
            int r = fat16_resolve_dir(cur->cwd_cluster, kpath, &list_cluster);
            if (r != 1) {
                console_puts(msg(MSG_SYS_LS_NO_SUCH_DIRECTORY));
                console_puts(kpath);
                console_puts("\n");
                return r == -2 ? NOS_ERR(NOS_ENOTDIR) : (r == 0 ? NOS_ERR(NOS_ENOENT) : NOS_ERR(NOS_EIO));
            }
        }
    }

    int any = 0;
    int listing_root = (list_cluster == 0);

    /* ramfs is always flat — only shown when listing the actual root,
       since it never gained subdirectories in this phase */
    if (listing_root && ramfs_base) {
        console_puts(msg(MSG_SYS_RAMFS));
        uint32_t n = ramfs_count();
        for (uint32_t i = 0; i < n; i++) {
            const ramfs_entry_t *e = ramfs_entry(i);
            console_puts("  ");
            puts_padded(e->name, 20);
            console_put_dec(e->size);
            console_puts(msg(MSG_SYS_BYTES_NL));
        }
        any = 1;
    }

    /* FAT16 */
    if (fat16_available()) {
        console_puts(msg(MSG_SYS_FAT16));
        /* From the heap: a long name takes 256 bytes, on top of kpath on
           the 8 KB kernel stack. */
        char *name = kmalloc(FAT16_NAME_MAX + 1);
        if (!name) return NOS_ERR(NOS_ENOMEM);
        process_track_kbuf(PROCESS_KBUF_WRITE, name);   /* freed by process_exit() if killed inside the disk calls */
        uint32_t size;
        uint8_t is_dir;
        for (uint32_t idx = 0; fat16_readdir(list_cluster, idx, name, FAT16_NAME_MAX + 1, &size, &is_dir); idx++) {
            console_puts("  ");
            puts_padded(name, 20);
            if (is_dir) {
                console_puts(msg(MSG_SYS_DIR_ENTRY));
            } else {
                console_put_dec(size);
                console_puts(msg(MSG_SYS_BYTES_NL));
            }
            any = 1;
        }
        process_track_kbuf(PROCESS_KBUF_WRITE, 0);
        kfree(name);
    }

    if (!any) console_puts(msg(MSG_SYS_NO_FILES));
    return 0;
}

static uint32_t sys_mkdir(const char *user_name) {
    if (!user_name) return NOS_ERR(NOS_EFAULT);
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);

    char kname[USER_STR_MAX];
    int bad = copy_user_str(cur, (uaddr_t)user_name, kname, USER_STR_MAX);
    if (bad) return (uint32_t)bad;

    if (!fat16_available()) return NOS_ERR(NOS_ENODEV);
    int r = fat16_mkdir(cur->cwd_cluster, kname);
    return r < 0 ? (uint32_t)r : 0;
}

/* fat16_busy_fn for unlink/rmdir, called with interrupts off. A file is in
   use if any live process has an FAT16 fd on it (same parent directory, same
   8.3 name); a directory is in use if it is any live process's cwd. */
static int fat16_entry_busy(uint32_t parent_cluster, const uint8_t name83[11],
                            uint32_t first_cluster, int is_dir) {
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        process_t *p = process_at(i);
        if (!p || p->state == PROCESS_UNUSED) continue;
        if (is_dir) {
            if (p->cwd_cluster == first_cluster) return 1;
            continue;
        }
        for (uint32_t j = 0; j < FD_PER_PROC; j++) {
            vfs_fd_t *f = &fd_table[i][j];
            if (!f->used || f->backend != VFS_FAT16 || f->parent_cluster != parent_cluster)
                continue;
            uint8_t n[11];
            fat16_name83(f->name, n);
            int same = 1;
            for (int k = 0; k < 11; k++) if (n[k] != name83[k]) { same = 0; break; }
            if (same) return 1;
        }
    }
    return 0;
}

/* True when name is a file of the boot image (the read-only ramfs). */
static int boot_image_has(const char *name) {
    uint32_t off, sz;
    return ramfs_base && ramfs_find(name, &off, &sz);
}

static uint32_t sys_unlink_rmdir(const char *user_name, int is_dir) {
    if (!user_name) return NOS_ERR(NOS_EFAULT);
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);

    char kname[USER_STR_MAX];
    int bad = copy_user_str(cur, (uaddr_t)user_name, kname, USER_STR_MAX);
    if (bad) return (uint32_t)bad;

    if (!fat16_available()) return NOS_ERR(NOS_ENODEV);
    int r = is_dir ? fat16_rmdir(cur->cwd_cluster, kname, fat16_entry_busy)
                   : fat16_unlink(cur->cwd_cluster, kname, fat16_entry_busy);
    /* A name that is not on the disk but is a boot image file: read-only, not
       missing (ABI review A1) */
    if (r == -NOS_ENOENT && boot_image_has(kname)) r = -NOS_EROFS;
    return r < 0 ? (uint32_t)r : 0;
}

/* rename(old, new) on the disk (0.35, fat16_rename()). The two paths come
   from the heap: 2 x 256 bytes is too much for the 8 KB kernel stack. */
static uint32_t sys_rename(const char *user_old, const char *user_new) {
    if (!user_old || !user_new) return NOS_ERR(NOS_EFAULT);
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);

    char *kold = kmalloc(2 * USER_STR_MAX);
    if (!kold) return NOS_ERR(NOS_ENOMEM);
    process_track_kbuf(PROCESS_KBUF_WRITE, kold);
    char *knew = kold + USER_STR_MAX;
    int r = copy_user_str(cur, (uaddr_t)user_old, kold, USER_STR_MAX);
    if (!r) r = copy_user_str(cur, (uaddr_t)user_new, knew, USER_STR_MAX);
    if (!r) r = fat16_available() ? fat16_rename(cur->cwd_cluster, kold, knew, fat16_entry_busy)
                                  : -NOS_ENODEV;
    if (r == -NOS_ENOENT && boot_image_has(kold)) r = -NOS_EROFS;   /* A1 */
    process_track_kbuf(PROCESS_KBUF_WRITE, 0);
    kfree(kold);
    return r < 0 ? (uint32_t)r : 0;
}

/* Only ever mutates cur->cwd_cluster on confirmed success (fat16_resolve_dir
   returning 1) — every failure path (path doesn't exist, names a file
   instead of a directory, or an I/O error) returns early without
   touching it, same discipline fat16_create already uses for I/O
   errors: never guess, never leave the process in a half-changed state. */
static uint32_t sys_chdir(const char *user_path) {
    if (!user_path) return NOS_ERR(NOS_EFAULT);
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);

    char kpath[USER_STR_MAX];
    int bad = copy_user_str(cur, (uaddr_t)user_path, kpath, USER_STR_MAX);
    if (bad) return (uint32_t)bad;

    if (!fat16_available()) return NOS_ERR(NOS_ENODEV);

    int r = fat16_chdir(&cur->cwd_cluster, kpath);
    if (r != 1) return r == -2 ? NOS_ERR(NOS_ENOTDIR) : (r == 0 ? NOS_ERR(NOS_ENOENT) : NOS_ERR(NOS_EIO));
    return 0;
}

/* Writes the caller's cwd as an absolute path. fat16_get_path() builds it
   by walking up through ".." (a process only stores its cwd's cluster,
   never a path string). Returns the path length (excluding the NUL) or -1
   if buf is too small, the path can't be reconstructed, or on I/O error. */
#define GETCWD_MAX (FAT16_PATH_MAX + 1)

static uint32_t sys_getcwd(char *user_buf, uint32_t len) {
    if (!user_buf || len == 0) return NOS_ERR(NOS_EINVAL);
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (!user_ptr_valid(cur, (uaddr_t)user_buf, len)) return NOS_ERR(NOS_EFAULT);

    char kbuf[GETCWD_MAX];
    int n = fat16_get_path(cur->cwd_cluster, kbuf, sizeof(kbuf));
    if (n < 0) return NOS_ERR(NOS_EIO);
    if ((uint32_t)n + 1 > len) return NOS_ERR(NOS_ERANGE);

    if (copy_to_user(cur, (uaddr_t)user_buf, kbuf, (uint32_t)n + 1) < 0)
        return NOS_ERR(NOS_EFAULT);
    return (uint32_t)n;
}

/* Both only return when they fail: the reset had no effect, or the machine
   has no power-management device to switch it off with. */
static uint32_t sys_reboot(void)   { return power_reboot()   < 0 ? NOS_ERR(NOS_EIO) : 0; }
static uint32_t sys_shutdown(void) { return power_shutdown() < 0 ? NOS_ERR(NOS_ENODEV) : 0; }

static uint32_t sys_set_raw_mode(uint32_t enable) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (enable > 1) return NOS_ERR(NOS_EINVAL);   /* R5: only 0 and 1 mean something */
    if (enable)
        raw_mode_pid = (int)cur->pid;
    else if (raw_mode_pid == (int)cur->pid)
        raw_mode_pid = -1;
    return 0;
}

/* Real blocking wait for one SPECIFIC pid (Phase 16) — replaces the
   original polling implementation (scheduler_sleep_current(10),
   rechecking every 100ms) with the same check-then-block-atomically
   pattern ata_wait_irq() uses: the "is it still alive?" scan and the
   transition to PROCESS_BLOCKED happen inside one cli/sti section, so
   an exit that happens between the check and the block can never be
   missed. process_exit() (process.c) is what actually wakes a
   process out of this wait, matching waiting_for_pid to the exiting
   pid specifically — not a generic "some child exited" signal, so a
   process waiting on one specific child is never woken by a
   different one. The syscall's own interface (a specific pid, not
   "any child") never changed; only the implementation went from
   polling to real blocking, so nos_wait()/every existing caller is
   unaffected. */
static uint32_t sys_wait(uint32_t pid) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (pid == cur->pid) return NOS_ERR(NOS_EINVAL);   /* waiting for yourself never ends */

    for (;;) {
        cpu_irq_disable();
        int alive = 0;
        for (uint32_t i = 0; i < PROCESS_MAX; i++) {
            process_t *p = process_at(i);
            if (p && p->pid == pid && p->state != PROCESS_UNUSED) {
                alive = 1;
                break;
            }
        }
        if (!alive) { cpu_irq_enable(); return 0; }

        cur->waiting_for_pid = pid;
        cur->state = PROCESS_BLOCKED;
        cpu_irq_enable();

        scheduler_block_current();   /* resumes once process_exit() wakes us for this pid */
        cur->waiting_for_pid = 0;
    }
}

/* wait_status(pid, st, flags) (0.35, ABI review A3/A4): like sys_wait(), but
   tells how pid ended, and a pid that never ran, or ended too long ago for
   the exit log, is -ESRCH instead of 0. Returns 1 with *st filled once pid
   has ended, 0 at once with NOS_WAIT_NOHANG while it still runs. */
/* Ticks after its last input read during which a process still counts as
   reading the keyboard (100 ms at 100 Hz): a game polls once a frame. */
#define WAIT_INPUT_QUIET 10

static void end_process_slot(uint32_t i, uint32_t pid);

static uint32_t sys_wait_status(uint32_t pid, uint32_t ust, uint32_t flags) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (flags & ~(NOS_WAIT_NOHANG | NOS_WAIT_CTRL_C)) return NOS_ERR(NOS_EINVAL);
    if (pid == 0 || pid == cur->pid) return NOS_ERR(NOS_EINVAL);
    uint32_t size;
    if (copy_from_user(cur, &size, ust, sizeof size) != 0) return NOS_ERR(NOS_EFAULT);
    if (size < WAIT_STATUS_SIZE_V1 || size > USER_STRUCT_MAX) return NOS_ERR(NOS_EINVAL);
    if (!user_ptr_valid(cur, ust, struct_len(size, sizeof(nos_wait_status_t)))) return NOS_ERR(NOS_EFAULT);

    for (;;) {
        cpu_irq_disable();
        int alive = 0;
        uint32_t slot = 0;
        for (uint32_t i = 0; i < PROCESS_MAX; i++) {
            process_t *p = process_at(i);
            if (p && p->pid == pid && p->state != PROCESS_UNUSED) { alive = 1; slot = i; break; }
        }
        if (!alive) {
            cpu_irq_enable();
            nos_wait_status_t st = { sizeof(nos_wait_status_t), pid, 0, 0 };
            if (!process_exit_record(pid, &st.how, &st.code)) return NOS_ERR(NOS_ESRCH);
            if (copy_to_user(cur, ust, &st, struct_len(size, sizeof st)) != 0) return NOS_ERR(NOS_EFAULT);
            return 1;
        }
        if (flags & NOS_WAIT_NOHANG) { cpu_irq_enable(); return 0; }

        if (flags & NOS_WAIT_CTRL_C) {
            /* Polled once a tick, not woken: a Ctrl+C is a key in the text
               queue, not an event that wakes anyone. A process that read
               input within the last WAIT_INPUT_QUIET ticks, or holds raw
               mode, gets its Ctrl+C itself (SYS_READ returns 0x03). */
            process_t *p = process_at(slot);
            uint32_t now = timer_get_ticks();
            int reader = process_is_system_shell(p) || (p->input_tick && now - p->input_tick <= WAIT_INPUT_QUIET) ||
                         raw_mode_pid == (int)p->pid || !launcher_may_read(p);
            if (!reader && input_take_ctrl_c()) {
                cpu_irq_enable();
                console_puts(msg(MSG_SYS_CTRL_C));
                end_process_slot(slot, pid);
                continue;   /* the next pass finds its exit record */
            }
            cpu_irq_enable();
            scheduler_sleep_current(1);
            continue;
        }

        cur->waiting_for_pid = pid;
        cur->state = PROCESS_BLOCKED;
        cpu_irq_enable();
        scheduler_block_current();   /* process_exit() wakes us for this pid */
        cur->waiting_for_pid = 0;
    }
}

/* Reads the size field a program put first in a structure and checks the
   whole structure is writable: 0, or the error to return. */
static int user_struct_check(process_t *cur, uaddr_t u, uint32_t v1, uint32_t known, uint32_t *psize) {
    uint32_t size;
    if (copy_from_user(cur, &size, u, sizeof size) != 0) return -NOS_EFAULT;
    if (size < v1) return -NOS_EINVAL;
    if (!user_ptr_valid(cur, u, struct_len(size, known))) return -NOS_EFAULT;
    *psize = size;
    return user_struct_extra(cur, u, size, v1, known);
}

/* The same for a structure the kernel only FILLS (stat, dir_read, sysinfo,
   wait_status; rc.5, ABI review B1): a program built for a later 1.x that
   passes its bigger structure gets the part this kernel knows, and nothing
   about the bytes past it is asked: they are the caller's to ignore, so
   garbage there must not fail the call. The `size` field the kernel writes
   back is the number of bytes it wrote. */
static int user_out_check(process_t *cur, uaddr_t u, uint32_t v1, uint32_t known, uint32_t *psize) {
    uint32_t size;
    if (copy_from_user(cur, &size, u, sizeof size) != 0) return -NOS_EFAULT;
    if (size < v1) return -NOS_EINVAL;
    if (size > USER_STRUCT_MAX) return -NOS_EINVAL;
    if (!user_ptr_valid(cur, u, struct_len(size, known))) return -NOS_EFAULT;
    *psize = size;
    return 0;
}

/* stat(path, st) (0.35, ABI review A5): what path names, in the same order
   open() looks: the boot image first, then the disk. A directory is found
   too, which open() does not do. */
static uint32_t sys_stat(uint32_t upath, uint32_t ust) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (!upath) return NOS_ERR(NOS_EFAULT);
    uint32_t size = 0;
    int bad = user_out_check(cur, ust, STAT_SIZE_V1, sizeof(nos_stat_t), &size);
    if (bad) return (uint32_t)bad;
    char kpath[USER_STR_MAX];
    bad = copy_user_str(cur, (uaddr_t)upath, kpath, USER_STR_MAX);
    if (bad) return (uint32_t)bad;
    if (!kpath[0]) return NOS_ERR(NOS_ENOENT);

    nos_stat_t st = { sizeof(nos_stat_t), 0, 0, 0, 0 };
    uint32_t off, sz;
    if (kpath[0] == '/' && kpath[1] == 0) {
        st.type = NOS_FILE_DIR;   /* the root exists with or without a disk: dir_read lists it too */
    } else if (ramfs_base && ramfs_find(kpath, &off, &sz)) {
        st.type = NOS_FILE_REGULAR; st.flags = NOS_FILE_BOOT; st.bytes = sz;
    } else {
        if (!fat16_available()) return NOS_ERR(NOS_ENOENT);
        uint32_t cluster = 0, size = 0, dir = 0;
        int r = fat16_find(cur->cwd_cluster, kpath, &cluster, &size, 0, 0);
        if (r < 0) return NOS_ERR(NOS_EIO);
        if (r == 1) {
            st.type = NOS_FILE_REGULAR; st.bytes = size;
        } else {
            r = fat16_resolve_dir(cur->cwd_cluster, kpath, &dir);
            if (r == 1) st.type = NOS_FILE_DIR;
            else if (r == -1) return NOS_ERR(NOS_EIO);
            else return NOS_ERR(NOS_ENOENT);
        }
    }
    if (copy_to_user(cur, ust, &st, struct_len(size, sizeof st)) != 0) return NOS_ERR(NOS_EFAULT);
    return 0;
}

/* Fills head and name (NOS_NAME_MAX + 1 bytes) with entry number index of
   directory dir for SYS_DIR_READ: the boot image's files first in "/".
   1, or 0 past the last entry. */
static uint32_t dir_read_fill(uint32_t dir, uint32_t index, nos_stat_t *head, char *name) {
    uint32_t len = 0;
    uint32_t n_boot = (dir == 0 && ramfs_base) ? ramfs_count() : 0;
    if (index < n_boot) {
        const ramfs_entry_t *e = ramfs_entry(index);
        if (!e) return 0;
        head->type = NOS_FILE_REGULAR; head->flags = NOS_FILE_BOOT; head->bytes = e->size;
        for (; len < sizeof e->name && len < NOS_NAME_MAX && e->name[len]; len++) name[len] = e->name[len];
        name[len] = 0;
        return 1;
    }
    if (!fat16_available()) return 0;
    uint32_t size;
    uint8_t is_dir;
    if (!fat16_readdir(dir, index - n_boot, name, NOS_NAME_MAX + 1, &size, &is_dir)) return 0;
    head->type  = is_dir ? NOS_FILE_DIR : NOS_FILE_REGULAR;
    head->bytes = is_dir ? 0 : size;
    return 1;
}

/* Writes head, then name (len bytes and the NUL) padded with zeros to the
   whole name field, into the program's nos_dirent_t at uent. */
static uint32_t dir_read_copy(process_t *cur, uaddr_t uent, const nos_stat_t *head,
                              const char *name, uint32_t len) {
    static const char zeros[32];
    uaddr_t uname = uent + (uint32_t)offsetof(nos_dirent_t, name);
    if (copy_to_user(cur, uent, head, sizeof *head) != 0) return NOS_ERR(NOS_EFAULT);
    if (copy_to_user(cur, uname, name, len + 1) != 0) return NOS_ERR(NOS_EFAULT);
    for (uint32_t done = len + 1; done < NOS_NAME_MAX + 1; ) {
        uint32_t n = NOS_NAME_MAX + 1 - done;
        if (n > sizeof zeros) n = sizeof zeros;
        if (copy_to_user(cur, uname + done, zeros, n) != 0) return NOS_ERR(NOS_EFAULT);
        done += n;
    }
    return 1;
}

/* dir_read(path, index, ent) (0.35, ABI review A5): entry number index of
   the directory path (null or "" is the current one), as data instead of
   the printed listing of SYS_READDIR. "/" lists the boot image's files
   first, then the disk's, like `ls`. 1 = filled, 0 = past the last one. */
static uint32_t sys_dir_read(uint32_t upath, uint32_t index, uint32_t uent) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    uint32_t esize = 0;   /* the name is inside V1: what a 1.x adds comes after it */
    int bad = user_out_check(cur, uent, DIRENT_SIZE_V1, sizeof(nos_dirent_t), &esize);
    if (bad) return (uint32_t)bad;

    uint32_t dir = cur->cwd_cluster;
    if (upath) {
        char kpath[USER_STR_MAX];
        bad = copy_user_str(cur, (uaddr_t)upath, kpath, USER_STR_MAX);
        if (bad) return (uint32_t)bad;
        if (kpath[0]) {
            if (!fat16_available()) {
                if (!(kpath[0] == '/' && kpath[1] == 0)) return NOS_ERR(NOS_ENOENT);
                dir = 0;
            } else {
                int r = fat16_resolve_dir(cur->cwd_cluster, kpath, &dir);
                if (r != 1) return r == -2 ? NOS_ERR(NOS_ENOTDIR) : (r == 0 ? NOS_ERR(NOS_ENOENT) : NOS_ERR(NOS_EIO));
            }
        }
    }

    /* The entry is built as its 24-byte head and the name, which comes
       from the heap: a whole nos_dirent_t (280 bytes) would sit on the 4 KB
       kernel stack under the FAT calls. */
    nos_stat_t head = { sizeof(nos_dirent_t), 0, 0, 0, 0 };
    char *name = kmalloc(NOS_NAME_MAX + 1);
    if (!name) return NOS_ERR(NOS_ENOMEM);
    process_track_kbuf(PROCESS_KBUF_WRITE, name);
    uint32_t r = dir_read_fill(dir, index, &head, name);
    if (r != 1) { process_track_kbuf(PROCESS_KBUF_WRITE, 0); kfree(name); return r; }
    uint32_t len = 0;
    while (name[len]) len++;
    r = dir_read_copy(cur, uent, &head, name, len);
    process_track_kbuf(PROCESS_KBUF_WRITE, 0);
    kfree(name);
    return r;
}

/* sysinfo(info) (0.35, ABI review A7): what meminfo() gives, in bytes and
   64 bits, with the page size and the process limit, in a structure that
   can grow. */
static uint32_t sys_sysinfo(uint32_t uinfo) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    uint32_t size = 0;
    int bad = user_out_check(cur, uinfo, SYSINFO_SIZE_V1, sizeof(nos_sysinfo_t), &size);
    if (bad) return (uint32_t)bad;
    nos_sysinfo_t si = { sizeof(nos_sysinfo_t), 0, PROCESS_MAX, PAGE_SIZE, 0, 0, 0 };
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        process_t *p = process_at(i);
        if (p && p->state != PROCESS_UNUSED) si.procs++;
    }
    si.mem_total = (uint64_t)pmm_total_pages() * PAGE_SIZE;
    si.mem_free = (uint64_t)pmm_free_pages() * PAGE_SIZE;
    si.kheap_free = heap_free_bytes();
    if (copy_to_user(cur, uinfo, &si, struct_len(size, sizeof si)) != 0) return NOS_ERR(NOS_EFAULT);
    return 0;
}

/* Ends process slot i as kill does: its files closed, the children it
   reserved reaped. Never the caller (sys_kill handles that case itself). */
/* A slot that is still being built (fork, exec, spawn: reserved_by is set
   until it is published) can only be ended by the process that is building
   it, which does so by failing the call or by dying (reap_reserved_children).
   Anyone else would free a half-made address space and leave the creator
   copying its files into a dead row (ABI review rc.4, A1). */
static int slot_unpublished_for(const process_t *p, const process_t *killer) {
    return p->reserved_by != 0 && !(killer && p->reserved_by == killer->pid);
}

static void end_process_slot(uint32_t i, uint32_t pid) {
    process_t *p = process_at(i);
    process_t *me = process_current();
    if (!p || p->pid != pid) return;
    if (slot_unpublished_for(p, me)) return;
    if (p == me) {
        process_hold();   /* never released */
    } else {
        /* The victim finishes a held call or a file system operation first:
           ending it half way would leak what the call holds, or leave a
           rename or a write half done. Then, in one section, it stops being
           scheduled and the caller becomes unkillable: a teardown that is cut
           short leaves the slot ZOMBIE for good. The caller holds nothing
           while it waits, so two processes killing each other cannot
           deadlock. */
        for (;;) {
            uint32_t f = irq_save();
            if (p->pid != pid || p->state == PROCESS_UNUSED || p->state == PROCESS_ZOMBIE || p->doomed) {
                irq_restore(f);
                return;   /* gone, or someone else is ending it */
            }
            /* The killer's pid, cleared if it dies first (process_exit_pid()),
               so the victim is not left unable to take a lock for good. Set on
               each turn: another killer's death may have cleared it. */
            p->dying = me ? me->pid : PROCESS_RESERVED_KERNEL;
            if (!p->hold && !fat16_held_by(p)) {
                p->doomed = 1;
                if (me) me->hold++;
                irq_restore(f);
                break;
            }
            irq_restore(f);
            scheduler_sleep_current(1);
        }
    }
    close_all_fds_of((int)i, pid);   /* else its files stay "open" and pipe ends never close */
    reap_reserved_children(pid);
    process_exit_pid(p, pid);        /* a no-op if it exited, or the slot was reused, meanwhile */
    if (p != me) process_unhold();
}

static uint32_t sys_kill(uint32_t pid) {
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        process_t *p = process_at(i);
        if (p && p->pid == pid && p->state != PROCESS_UNUSED) {
            if (slot_unpublished_for(p, process_current())) return NOS_ERR(NOS_ESRCH);   /* not born yet */
            /* The system shell is the one process the machine cannot do without:
               only it can end itself (rc.5, ABI review B9). */
            if (process_is_system_shell(p) && p != process_current()) return NOS_ERR(NOS_EPERM);
            end_process_slot(i, pid);
            /* Killing itself: process_exit() just freed the address space
               this syscall would return into (and loaded the kernel
               directory), so there is no user code left to return to.
               Leave the CPU like sys_exit() does. */
            if (p == process_current()) {
                scheduler_yield();
                for (;;) cpu_wait();
            }
            return 0;
        }
    }
    return NOS_ERR(NOS_ESRCH);
}

/* Caps a single write_file() call well above anything a real file this
   OS deals with needs (edit.c's whole buffer is 4096 bytes) and well
   below the heap's total capacity, so one write can't hog the entire
   kernel heap. This is on top of, not instead of, the kmalloc() overflow
   fix in heap.c — that fix stops a huge len from ever under-allocating,
   this one stops a large-but-not-overflowing len from being handed to
   kmalloc at all. */
#define SYS_WRITE_FILE_MAX_LEN (64u * 1024u)

static uint32_t sys_write_file(uint32_t fd, uint32_t user_buf, uint32_t len) {
    if (fd < FD_BASE) return NOS_ERR(NOS_EBADF);
    int slot = proc_slot();
    if (slot < 0) return NOS_ERR(NOS_ESRCH);
    uint32_t idx = fd - FD_BASE;
    if (idx >= FD_PER_PROC) return NOS_ERR(NOS_EBADF);
    vfs_fd_t *f = &fd_table[slot][idx];
    if (!f->used || f->backend != VFS_FAT16) return NOS_ERR(NOS_EBADF);

    if (len == 0) {
        int r0 = vfs_write_all(f, (const char *)0, 0);   /* truncate */
        return (r0 < 0) ? (r0 < -1 ? (uint32_t)r0 : NOS_ERR(NOS_EIO)) : 0;
    }
    if (len > SYS_WRITE_FILE_MAX_LEN) return NOS_ERR(NOS_EINVAL);

    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);

    /* copies buf from userland into the kernel (heap), validated */
    char *kbuf = (char *)kmalloc(len);
    if (!kbuf) return NOS_ERR(NOS_ENOMEM);

    if (copy_from_user(cur, kbuf, user_buf, len) < 0) {
        kfree(kbuf);
        return NOS_ERR(NOS_EFAULT);
    }

    /* vfs_write_all() blocks on the disk; if this process is killed there
       it never gets to kfree(): process_exit() frees what is registered. */
    process_track_kbuf(PROCESS_KBUF_WRITE, kbuf);
    int r = vfs_write_all(f, kbuf, len);
    process_track_kbuf(PROCESS_KBUF_WRITE, 0);
    kfree(kbuf);
    return (r < 0) ? (r < -1 ? (uint32_t)r : NOS_ERR(NOS_EIO)) : 0;
}

/* Reference count of the physical page behind the caller's address uaddr:
   1 for a private page, N for a page shared copy-on-write by N processes.
   Read-only, for tests; no physical address is returned. -1 if uaddr is not
   a mapped user address. */
static uint32_t sys_pageref(uint32_t uaddr) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    uint32_t phys = vmm_get_user_phys_from_dir(cur->cr3, uaddr);
    if (!phys) return NOS_ERR(NOS_EFAULT);
    return pmm_page_refcount(phys);
}

/* Phase 26: the next Deflection event. A program that reads events owns
   the keyboard while it does, so the character queues are emptied each time:
   otherwise every key it read would also reach the shell after it exits
   (docs/input.md). */
static uint32_t sys_input_event(uint32_t uev, uint32_t flags) {
    process_t *cur = process_current();
    if (!cur || !user_ptr_valid(cur, uev, sizeof(input_event_t))) return NOS_ERR(NOS_EFAULT);
    /* Unknown bits fail, so they can be given a meaning later
       (docs/compatibility.md, R5). */
    if (flags & ~(uint32_t)(INPUT_EV_BLOCK | INPUT_EV_FLUSH)) return NOS_ERR(NOS_EINVAL);
    /* Only a process that may read flushes: one without the focus must not
       throw away the events of the one that has it. */
    if ((flags & INPUT_EV_FLUSH) && launcher_may_read(cur)) input_flush_events();
    boot_mark_up();
    input_event_t ev;
    cur->input_tick = timer_get_ticks();
    /* A Raster opened with the Super key and its programs have the input
       while it is open: everyone else reads nothing (kernel/launcher.h). */
    while (!launcher_may_read(cur) || !input_read_event(&ev)) {
        if (!(flags & INPUT_EV_BLOCK)) return 0;
        scheduler_sleep_current(1);
        cur->input_tick = timer_get_ticks();
    }
    input_flush_text();
    if (copy_to_user(cur, uev, &ev, sizeof ev) < 0) return NOS_ERR(NOS_EFAULT);
    return 1;
}

static void serial_puts_s(const char *t) { while (*t) serial_putchar(*t++); }

static void serial_put_dec_s(uint32_t v) {
    char b[11];
    int n = 0;
    do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) serial_putchar(b[--n]);
}

/* Only the first few are logged: a program can call an unknown number in a
   loop, and the serial port is slow (minor item, rc.2). */
#define UNKNOWN_SYSCALL_LOG_MAX 32
static uint32_t g_unknown_syscalls;

static void serial_log_unknown_syscall(uint32_t num) {
    process_t *cur = process_current();
    if (g_unknown_syscalls >= UNKNOWN_SYSCALL_LOG_MAX) return;
    g_unknown_syscalls++;
    serial_puts_s(msg(MSG_SYS_UNKNOWN_SYSCALL));
    serial_put_dec_s(num);
    serial_puts_s(" (pid ");
    serial_put_dec_s(cur ? (uint32_t)cur->pid : 0);
    serial_puts_s(")\n");
}

/* ── Framebuffer (Phase 28-B, docs/graphics.md) ─────────────────── */

static uint32_t sys_fb_info(uint32_t uinfo) {
    process_t *cur = process_current();
    const cathode_info_t *fi = cathode_info();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (!fi || !vga_framebuffer_mode()) return NOS_ERR(NOS_ENODEV);
    fb_info_t info = { fi->width, fi->height, fi->bpp, (uint32_t)vga_fb_owner() };
    return copy_to_user(cur, uinfo, &info, sizeof info) < 0 ? NOS_ERR(NOS_EFAULT) : 0;
}

static uint32_t sys_fb_take(uint32_t on) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (on > 1) return NOS_ERR(NOS_EINVAL);
    if (!vga_framebuffer_mode()) return NOS_ERR(NOS_ENODEV);
    if (on) return vga_fb_take((int)cur->pid) == 0 ? 0 : NOS_ERR(NOS_EBUSY);
    if (vga_fb_owner() != (int)cur->pid) return NOS_ERR(NOS_EPERM);
    vga_fb_release((int)cur->pid);
    return 0;
}

/* Copies len bytes from user space a page at a time (copy_from_user()
   looks the page up for every byte, too slow for a screen of pixels).
   The whole range is checked first, like copy_from_user(). */
static int copy_from_user_pages(process_t *cur, void *kdst, uaddr_t usrc, uint32_t len) {
    if (!user_ptr_valid(cur, usrc, len)) return -1;
    uint8_t *dst = (uint8_t *)kdst;
    while (len) {
        uint32_t chunk = PAGE_SIZE - (usrc & (PAGE_SIZE - 1));
        if (chunk > len) chunk = len;
        const uint8_t *src = (const uint8_t *)user_kptr(cur, usrc);
        if (!src) return -1;
        for (uint32_t i = 0; i < chunk; i++) dst[i] = src[i];
        dst += chunk; usrc += chunk; len -= chunk;
    }
    return 0;
}

static uint32_t g_blit_row[FB_BLIT_MAX_W];   /* only the screen's owner blits */

static uint32_t sys_fb_blit(uint32_t urect, uint32_t upixels) {
    process_t *cur = process_current();
    fb_rect_t r;
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (vga_fb_owner() != (int)cur->pid) return NOS_ERR(NOS_EPERM);
    if (copy_from_user(cur, &r, urect, sizeof r) < 0) return NOS_ERR(NOS_EFAULT);
    if (r.reserved != 0) return NOS_ERR(NOS_EINVAL);   /* docs/compatibility.md, R5 */
    if (r.w == 0 || r.h == 0) return 0;
    if (r.w > FB_BLIT_MAX_W || r.h > FB_BLIT_MAX_H || r.pitch > FB_BLIT_MAX_W
        || (r.pitch != 0 && r.pitch < r.w))
        return NOS_ERR(NOS_EINVAL);
    if (r.pitch == 0) {   /* one row, repeated h times: a fill */
        if (copy_from_user_pages(cur, g_blit_row, upixels, r.w * 4) < 0) return NOS_ERR(NOS_EFAULT);
        for (uint32_t row = 0; row < r.h; row++)
            cathode_blit_row(r.x, r.y + (int32_t)row, g_blit_row, (int)r.w);
        return 0;
    }
    for (uint32_t row = 0; row < r.h; row++) {
        uint32_t src = upixels + row * r.pitch * 4;
        if (src < upixels) return NOS_ERR(NOS_EFAULT);   /* wrapped */
        if (copy_from_user_pages(cur, g_blit_row, src, r.w * 4) < 0) return NOS_ERR(NOS_EFAULT);
        cathode_blit_row(r.x, r.y + (int32_t)row, g_blit_row, (int)r.w);
    }
    return 0;
}

/* SYS_CLOCK (Phase 29, R4): time in nanoseconds, so a program never counts
   timer ticks. The tick length divides a second exactly (100 Hz: 10 ms), so
   this is one 64-bit multiplication and no 64-bit division in the kernel. */
static uint32_t sys_clock(uint32_t which, uint32_t uns) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (which == NOS_CLOCK_REALTIME) return NOS_ERR(NOS_ENODEV);
    if (which != NOS_CLOCK_MONOTONIC) return NOS_ERR(NOS_EINVAL);
    uint32_t hz = timer_freq();
    if (hz == 0) return NOS_ERR(NOS_ENODEV);
    uint64_t ns = timer_get_ticks64() * (uint64_t)(1000000000u / hz);
    return copy_to_user(cur, uns, &ns, sizeof ns) < 0 ? NOS_ERR(NOS_EFAULT) : 0;
}

/* SYS_SEEK (Phase 31): moves a file's position. The offset travels through
   an int64_t in user memory so the call never needs a 64-bit successor
   (R8). The new position must lie in [0, size]: seeking past the end and
   writing there (a hole) is not supported by FAT16 here, so it is refused
   instead of half-working. A fork() child has its own copy of the fd, so
   the two positions move separately. */
static uint32_t sys_seek(uint32_t fd, uint32_t uoff, uint32_t whence) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    int64_t off;
    if (copy_from_user(cur, &off, uoff, sizeof off) < 0) return NOS_ERR(NOS_EFAULT);
    if (fd == 0 && cur->stdin_redirect >= 0)  fd = (uint32_t)cur->stdin_redirect;
    else if (fd == 1 && cur->stdout_redirect >= 0) fd = (uint32_t)cur->stdout_redirect;
    if (fd < FD_BASE) return (fd <= 2) ? NOS_ERR(NOS_ESPIPE) : NOS_ERR(NOS_EBADF);
    int slot = proc_slot();
    if (slot < 0) return NOS_ERR(NOS_ESRCH);
    uint32_t idx = fd - FD_BASE;
    if (idx >= FD_PER_PROC) return NOS_ERR(NOS_EBADF);
    vfs_fd_t *f = &fd_table[slot][idx];
    if (!f->used) return NOS_ERR(NOS_EBADF);
    if (f->backend != VFS_RAMFS && f->backend != VFS_FAT16) return NOS_ERR(NOS_ESPIPE);
    int rf = vfs_refresh(f);
    if (rf < 0) return (uint32_t)rf;

    int64_t base;
    if (whence == NOS_SEEK_SET)      base = 0;
    else if (whence == NOS_SEEK_CUR) base = (int64_t)f->pos;
    else if (whence == NOS_SEEK_END) base = (int64_t)f->size;
    else return NOS_ERR(NOS_EINVAL);
    /* base is below 4 GB and off is capped at ±2^40, so the sum cannot overflow */
    if (off > ((int64_t)1 << 40) || off < -((int64_t)1 << 40)) return NOS_ERR(NOS_EINVAL);
    int64_t np = base + off;
    if (np < 0 || np > (int64_t)f->size) return NOS_ERR(NOS_EINVAL);
    f->pos = (uint32_t)np;
    return copy_to_user(cur, uoff, &np, sizeof np) < 0 ? NOS_ERR(NOS_EFAULT) : 0;
}

/* ── Disk calls for the installer (Phase 32-B, kernel/disk_api.h) ──────
   SYS_DISK_IO and SYS_DISK_FORMAT work only while no volume is mounted:
   the FAT driver keeps the FAT and directory sectors it is using in memory
   and serializes its own disk access under its lock, and raw sectors
   moving under it would corrupt the volume. With nothing mounted, the two
   calls take turns through g_disk_busy, so two processes never drive the
   controller at the same time. */
static volatile int g_disk_busy = 0;
static process_t   *g_disk_owner = 0;   /* who holds it, so a process killed inside the call lets go */

static int disk_claim(void) {
    uint32_t f = irq_save();
    int ok = !g_disk_busy;
    if (ok) { g_disk_busy = 1; g_disk_owner = process_current(); }
    irq_restore(f);
    return ok;
}

static void disk_release(void) {
    uint32_t f = irq_save();   /* disk_claim() and a process's exit read and write both */
    g_disk_busy = 0;
    g_disk_owner = 0;
    irq_restore(f);
}

/* Called by process_exit() before the slot is free again: a program killed
   (Ctrl+C in the installer) in the middle of a disk call used to keep
   g_disk_busy set until reboot. */
void syscall_process_exited(process_t *dead) {
    uint32_t f = irq_save();
    if (g_disk_busy && g_disk_owner == dead) { g_disk_busy = 0; g_disk_owner = 0; }
    /* Its open files are closed here too, with the slot already ZOMBIE: a
       victim killed while READY can run between the kill's own close and the
       exit and open something new, and the next process of the slot would
       inherit it (ABI review rc.4, A2). vfs_close() does not sleep, and a
       row that was closed is not used any more, so this is a no-op for an
       ordinary exit. */
    int slot = slot_of(dead);
    if (slot >= 0) close_all_fds(slot);
    irq_restore(f);
}

void syscall_slot_claimed(int slot) {
    if (slot < 0 || slot >= (int)PROCESS_MAX) return;
    for (uint32_t j = 0; j < FD_PER_PROC; j++) fd_table[slot][j].used = 0;
}

static uint32_t sys_disk_info(uint32_t uinfo) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    nos_disk_info_t info;
    uint32_t size = 0;
    int sbad = user_struct_check(cur, uinfo, DISK_INFO_SIZE_V1, sizeof info, &size);
    if (sbad) return (uint32_t)sbad;
    if (copy_struct_in(cur, &info, sizeof info, uinfo, size) < 0) return NOS_ERR(NOS_EFAULT);
    if (info.reserved != 0) return NOS_ERR(NOS_EINVAL);
    const char *name = block_backend_name();
    uint32_t n = block_sector_count();
    info.flags = 0;
    if (name[0] != 'n') info.flags |= NOS_DISK_PRESENT;
    if (fat16_available()) info.flags |= NOS_DISK_MOUNTED;
    info.sectors = n;
    info.volume_start = fat16_available() ? volume_base() : 0;
    info.fat_type = (uint32_t)fat16_type();
    int i = 0;
    for (; i < 7 && name[i]; i++) info.backend[i] = name[i];
    for (; i < 8; i++) info.backend[i] = 0;
    return copy_to_user(cur, uinfo, &info, struct_len(size, sizeof info)) < 0 ? NOS_ERR(NOS_EFAULT) : 0;
}

static uint8_t g_disk_sec[512];

static uint32_t sys_disk_io(uint32_t ureq) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    nos_disk_io_t req;
    uint32_t size = 0;
    int sbad = user_struct_check(cur, ureq, DISK_IO_SIZE_V1, sizeof req, &size);
    if (sbad) return (uint32_t)sbad;
    if (copy_struct_in(cur, &req, sizeof req, ureq, size) < 0) return NOS_ERR(NOS_EFAULT);
    if (req.reserved != 0) return NOS_ERR(NOS_EINVAL);
    if (req.op != NOS_DISK_READ && req.op != NOS_DISK_WRITE) return NOS_ERR(NOS_EINVAL);
    if (req.count == 0 || req.count > NOS_DISK_IO_MAX) return NOS_ERR(NOS_EINVAL);
    uint64_t total = block_sector_count();
    if (block_backend_name()[0] == 'n') return NOS_ERR(NOS_ENODEV);
    if (req.lba >= total || req.count > total - req.lba) return NOS_ERR(NOS_EINVAL);
    if (req.buf > 0xFFFFFFFFull) return NOS_ERR(NOS_EFAULT);
    uaddr_t ubuf = (uaddr_t)req.buf;
    if (!user_ptr_valid(cur, ubuf, req.count * 512u)) return NOS_ERR(NOS_EFAULT);
    if (fat16_available()) return NOS_ERR(NOS_EBUSY);
    if (!disk_claim()) return NOS_ERR(NOS_EBUSY);
    /* Checked again with the disk held: a format can have mounted a volume
       between the check above and the claim. */
    if (fat16_available()) { disk_release(); return NOS_ERR(NOS_EBUSY); }
    uint32_t ret = 0;
    for (uint32_t i = 0; i < req.count && ret == 0; i++) {
        uint32_t lba = (uint32_t)req.lba + i;
        uaddr_t u = ubuf + i * 512u;
        if (req.op == NOS_DISK_READ) {
            if (block_read_sector(lba, g_disk_sec) < 0) ret = NOS_ERR(NOS_EIO);
            else if (copy_to_user(cur, u, g_disk_sec, 512) < 0) ret = NOS_ERR(NOS_EFAULT);
        } else {
            if (copy_from_user(cur, g_disk_sec, u, 512) < 0) ret = NOS_ERR(NOS_EFAULT);
            else if (block_write_sector(lba, g_disk_sec) < 0) ret = NOS_ERR(NOS_EIO);
        }
    }
    /* A raw write is what an installer does: it is on the medium before
       the call says so. */
    if (req.op == NOS_DISK_WRITE && ret == 0 && block_flush() < 0) ret = NOS_ERR(NOS_EIO);
    disk_release();
    return ret;
}

static uint32_t sys_disk_format(uint32_t ureq) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    nos_disk_format_t req;
    uint32_t size = 0;
    int sbad = user_struct_check(cur, ureq, DISK_FORMAT_SIZE_V1, sizeof req, &size);
    if (sbad) return (uint32_t)sbad;
    if (copy_struct_in(cur, &req, sizeof req, ureq, size) < 0) return NOS_ERR(NOS_EFAULT);
    if (req.flags != 0 || req.reserved != 0) return NOS_ERR(NOS_EINVAL);
    if (block_backend_name()[0] == 'n') return NOS_ERR(NOS_ENODEV);
    uint64_t total = block_sector_count();
    if (req.sectors == 0 || req.start >= total || req.sectors > total - req.start)
        return NOS_ERR(NOS_EINVAL);
    req.label[11] = 0;
    if (fat16_available()) return NOS_ERR(NOS_EBUSY);
    if (!disk_claim()) return NOS_ERR(NOS_EBUSY);
    if (fat16_available()) { disk_release(); return NOS_ERR(NOS_EBUSY); }
    int e = fat_format32((uint32_t)req.start, (uint32_t)req.sectors, req.label);
    if (e == 0 && block_flush() < 0) e = NOS_EIO;
    if (e == 0 && !fat16_remount()) e = NOS_EIO;
    disk_release();
    return e ? NOS_ERR(e) : 0;
}

/* SYS_BOOT_IMAGE: the installer copies the ramfs image to the new disk; the
   ramfs cannot hold a copy of itself, so the bytes come from the module the
   bootloader loaded. */
static uint32_t sys_boot_image(uint32_t off, uint32_t ubuf, uint32_t len) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (len == 0) return 0;   /* like read() and write(): nothing asked, nothing done (A4) */
    uint32_t size = ramfs_image_size();
    if (!size) return NOS_ERR(NOS_ENOENT);
    if (off >= size) return 0;
    if (len > size - off) len = size - off;
    if (len > 65536u) len = 65536u;
    return copy_to_user(cur, ubuf, ramfs_base + off, len) < 0 ? NOS_ERR(NOS_EFAULT) : len;
}

/* SYS_ICMP_ECHO (Phase 29, R4): SYS_PING with milliseconds in and
   nanoseconds out, a size field (R5) and errno codes. */
static uint32_t sys_icmp_echo(uint32_t ureq) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    nos_echo_t req;
    uint32_t size = 0;
    int sbad = user_struct_check(cur, ureq, ECHO_SIZE_V1, sizeof req, &size);
    if (sbad) return (uint32_t)sbad;
    if (copy_struct_in(cur, &req, sizeof req, ureq, size) < 0) return NOS_ERR(NOS_EFAULT);
    if (req.seq > 0xFFFFu) return NOS_ERR(NOS_EINVAL);
    uint32_t hz = timer_freq();
    if (hz == 0) return NOS_ERR(NOS_ENODEV);
    uint32_t ms = req.timeout_ms ? req.timeout_ms : 1000u;
    if (ms > 10000u) ms = 10000u;
    uint32_t ticks = (ms * hz + 999u) / 1000u;   /* round up: never wait less than asked */
    if (ticks == 0) ticks = 1;
    int r = icmp_ping(req.ip, (uint16_t)req.seq, ticks);
    switch (r) {
        case PING_ERR_NO_CARD: return NOS_ERR(NOS_ENODEV);
        case PING_ERR_NO_ARP:  return NOS_ERR(NOS_EHOSTUNREACH);
        case PING_ERR_TIMEOUT: return NOS_ERR(NOS_ETIMEDOUT);
        case PING_ERR_BUSY:    return NOS_ERR(NOS_EBUSY);
        default: break;
    }
    if (r < 0) return NOS_ERR(NOS_EIO);
    req.rtt_ns = (uint64_t)(uint32_t)r * (uint64_t)(1000000000u / hz);
    return copy_to_user(cur, ureq, &req, struct_len(size, sizeof req)) < 0 ? NOS_ERR(NOS_EFAULT) : 0;
}

/* SYS_MEM_RESERVE (Phase 34-B). The block sits at a fixed address far above
   the program image and its stack (both below 32 MB), so its first page
   being mapped also tells whether this program has its block already. A
   margin of physical memory stays free so fork() and exec() keep working. */
#define MEM_RESERVE_BASE        0x10000000u
#define MEM_RESERVE_KEEP_PAGES  1024u   /* 4 MB */

static uint32_t sys_mem_reserve(uint32_t bytes) {
    process_t *cur = process_current();
    if (!cur) return NOS_ERR(NOS_ESRCH);
    if (bytes == 0 || bytes > NOS_MEM_RESERVE_MAX) return NOS_ERR(NOS_EINVAL);
    if (vmm_get_user_phys_from_dir(cur->cr3, MEM_RESERVE_BASE)) return NOS_ERR(NOS_EEXIST);

    uint32_t pages = (bytes + PAGE_SIZE - 1) / PAGE_SIZE;
    uint32_t tables = pages / 1024 + 1;
    if (pages + tables + MEM_RESERVE_KEEP_PAGES > pmm_free_pages()) return NOS_ERR(NOS_ENOMEM);

    for (uint32_t i = 0; i < pages; i++) {
        uint32_t phys = pmm_alloc_page();
        if (phys) {
            uint32_t *p = (uint32_t *)phys_to_virt(phys);
            for (uint32_t w = 0; w < PAGE_SIZE / 4; w++) p[w] = 0;
            if (vmm_map_user_page(cur->cr3, MEM_RESERVE_BASE + i * PAGE_SIZE, phys) == 0)
                continue;
            pmm_free_page(phys);
        }
        while (i > 0)
            vmm_unmap_user_page(cur->cr3, MEM_RESERVE_BASE + --i * PAGE_SIZE);
        return NOS_ERR(NOS_ENOMEM);
    }
    return MEM_RESERVE_BASE;
}

/* SYS_SLEEP (Phase 34-B): at least ms milliseconds. The timer counts whole
   ticks and the current one is already running, hence the extra tick. */
static uint32_t sys_sleep(uint32_t ms) {
    uint32_t hz = timer_freq();
    if (hz == 0) return NOS_ERR(NOS_ENODEV);
    if (ms == 0) {
        scheduler_yield();
        return 0;
    }
    scheduler_sleep_current(ms / 1000u * hz + (ms % 1000u * hz + 999u) / 1000u + 1u);
    return 0;
}

/* The calls a kill waits for (process_hold()): they keep a half-built child, an
   address space or a heap buffer that only the call itself frees. None of them
   waits for input or for another program. */
static int syscall_holds(uint32_t num) {
    switch (num) {
        case SYS_EXEC: case SYS_EXEC_PIPE: case SYS_SPAWN: case SYS_FORK:
        case SYS_WRITE_FILE: case SYS_READDIR: case SYS_DIR_READ: case SYS_RENAME:
        case SYS_PIPE: case SYS_MEM_RESERVE:
            return 1;
        default:
            return 0;
    }
}

static uint32_t syscall_dispatch(uint32_t num, uint32_t arg1, uint32_t arg2, uint32_t arg3,
                                 uintptr_t frame_ptr);

uint32_t syscall_handler(uint32_t num, uint32_t arg1, uint32_t arg2, uint32_t arg3) {
    /* isr128 entered with interrupts off (cli) so g_syscall_frame is still this
       call's: take it now, then let the timer in again, as the trap gate meant. */
    uintptr_t frame_ptr = g_syscall_frame;
    cpu_irq_enable();
    int hold = syscall_holds(num);
    if (hold) process_hold();
    uint32_t r = syscall_dispatch(num, arg1, arg2, arg3, frame_ptr);
    if (hold) process_unhold();
    return r;
}

static uint32_t syscall_dispatch(uint32_t num, uint32_t arg1, uint32_t arg2, uint32_t arg3,
                                 uintptr_t frame_ptr) {
    switch (num) {
        case SYS_WRITE:   return sys_write(arg1, (const char *)(uintptr_t)arg2, arg3);
        case SYS_EXIT:    return sys_exit(arg1);
        case SYS_YIELD:   return sys_yield();
        case SYS_GETPID:  return sys_getpid();
        case SYS_READ:    return sys_read(arg1, (char *)(uintptr_t)arg2, arg3);
        case SYS_PS:      return sys_ps();
        case SYS_KILL:    return sys_kill(arg1);
        case SYS_EXEC:    return sys_exec((const char *)(uintptr_t)arg1, arg2);
        case SYS_OPEN:     return sys_open((const char *)(uintptr_t)arg1);
        case SYS_CLOSE:    return sys_close(arg1);
        case SYS_READ_RAW: {
            int r;
            process_t *me = process_current();
            if (me) me->input_tick = timer_get_ticks();
            while (!launcher_may_read(me) || (r = input_poll_raw()) == -1) {
                scheduler_sleep_current(1);
                if (me) me->input_tick = timer_get_ticks();
            }
            return (uint32_t)r;
        }
        case SYS_GOTOXY:
            if (arg1 >= VGA_COLS || arg2 >= VGA_ROWS) return NOS_ERR(NOS_EINVAL);   /* R5 */
            console_set_cursor((uint8_t)arg1, (uint8_t)arg2);
            return 0;
        case SYS_CLEAR:     console_clear(); return 0;
        case SYS_GETARG:    return sys_getarg((char *)(uintptr_t)arg1, arg2);
        case SYS_KBD_FLUSH: input_flush(); return 0;
        case SYS_SETCOLOR:
            if (arg1 > 15 || arg2 > 15) return NOS_ERR(NOS_EINVAL);   /* R5: 16 colors */
            console_set_color((console_color_t)arg1, (console_color_t)arg2);
            return 0;
        case SYS_SET_RAW_MODE: return sys_set_raw_mode(arg1);
        case SYS_WAIT:         return sys_wait(arg1);
        case SYS_READDIR:      return sys_readdir((const char *)(uintptr_t)arg1);
        case SYS_WRITE_FILE:   return sys_write_file(arg1, arg2, arg3);
        case SYS_CREATE:       return sys_create((const char *)(uintptr_t)arg1);
        case SYS_PCI_LIST:     pci_print_list(); return (uint32_t)pci_device_count();
        case SYS_FORK:         return sys_fork(frame_ptr);
        case SYS_CHDIR:        return sys_chdir((const char *)(uintptr_t)arg1);
        case SYS_MKDIR:        return sys_mkdir((const char *)(uintptr_t)arg1);
        case SYS_PIPE:         return sys_pipe(arg1);
        case SYS_EXEC_PIPE:    return sys_exec_pipe((const char *)(uintptr_t)arg1, arg2, arg3);
        case SYS_GETCWD:       return sys_getcwd((char *)(uintptr_t)arg1, arg2);
        case SYS_REBOOT:       return sys_reboot();
        case SYS_SHUTDOWN:     return sys_shutdown();
        case SYS_PCI_FIND:
            if (arg1 > 0xFFFFu || arg2 > 0xFFFFu) return NOS_ERR(NOS_EINVAL);   /* R5 */
            return (uint32_t)pci_find_device((uint16_t)arg1, (uint16_t)arg2, 0, 0, 0);
        case SYS_PAGEREF:      return sys_pageref(arg1);
        case SYS_UNLINK:       return sys_unlink_rmdir((const char *)(uintptr_t)arg1, 0);
        case SYS_RMDIR:        return sys_unlink_rmdir((const char *)(uintptr_t)arg1, 1);
        case SYS_USB_LIST:
            if (!xhci_ready()) { xhci_print_list(); return NOS_ERR(NOS_ENODEV); }
            xhci_print_list();
            return (uint32_t)xhci_device_count();
        case SYS_INPUT_EVENT:  return sys_input_event(arg1, arg2);
        case SYS_FB_INFO:      return sys_fb_info(arg1);
        case SYS_FB_TAKE:      return sys_fb_take(arg1);
        case SYS_FB_BLIT:      return sys_fb_blit(arg1, arg2);
        case SYS_CLOCK:        return sys_clock(arg1, arg2);
        case SYS_ICMP_ECHO:    return sys_icmp_echo(arg1);
        case SYS_SEEK:         return sys_seek(arg1, arg2, arg3);
        case SYS_DISK_INFO:    return sys_disk_info(arg1);
        case SYS_DISK_IO:      return sys_disk_io(arg1);
        case SYS_DISK_FORMAT:  return sys_disk_format(arg1);
        case SYS_BOOT_IMAGE:   return sys_boot_image(arg1, arg2, arg3);
        case SYS_MEM_RESERVE:  return sys_mem_reserve(arg1);
        case SYS_SLEEP:        return sys_sleep(arg1);
        case SYS_WAIT_STATUS:  return sys_wait_status(arg1, arg2, arg3);
        case SYS_STAT:         return sys_stat(arg1, arg2);
        case SYS_DIR_READ:     return sys_dir_read(arg1, arg2, arg3);
        case SYS_SPAWN:        return sys_spawn(arg1);
        case SYS_SYSINFO:      return sys_sysinfo(arg1);
        case SYS_RENAME:       return sys_rename((const char *)(uintptr_t)arg1,
                                                 (const char *)(uintptr_t)arg2);
        default:
            /* Serial only: a program must not be able to write to the
               screen through a bad call (docs/compatibility.md, R5). */
            serial_log_unknown_syscall(num);
            return NOS_ERR(NOS_ENOSYS);
    }
}
