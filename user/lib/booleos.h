// SPDX-License-Identifier: MIT
/* booleos/user/lib/booleos.h — thin syscall wrapper library ("libnos").
 *
 * One function per syscall in kernel/syscall.h, doing nothing but the
 * "int $0x80" and returning the kernel's result — no added behavior,
 * no invented conventions. This exists so every user program stops
 * encoding "int 0x80" + a raw syscall number directly: before v1.0.0
 * the syscall interface is still free to change, and after it,
 * changing how a syscall works underneath only means recompiling this
 * one file, not every program that happens to call it. See
 * docs/kernel.md → "User-space syscall library (libnos)" for the full
 * rationale, and docs/syscalls.md for what each syscall actually does
 * (this header only gives the C signature, not the semantics).
 *
 * Naming: "nos_" (BooleOS), chosen over "sys_" specifically to avoid
 * reading like the kernel's own internal sys_* handlers in
 * kernel/syscall.c (a different binary entirely — no actual linker
 * collision risk, just naming clarity).
 */
/* Errors (Phase 29, docs/syscalls.md "Errors"): a call that fails returns a
   negative code from nos_errno.h, -NOS_ENOENT, -NOS_EBADF and so on, never a
   bare -1. Test for failure with `< 0`. The old -1 still reads as an error
   to a `< 0` test (it is -NOS_EPERM), so a program written that way keeps
   working; one that tests `== -1` no longer sees most errors. SYS_UPTIME and
   SYS_PING are obsolete (removed at 1.0): use nos_clock and nos_icmp_echo.
   Since 0.35 every wrapper returns what the kernel returned (nos_exit aside):
   the ones that were void (nos_meminfo, nos_ps, nos_gotoxy, nos_clear,
   nos_kbd_flush, nos_wait, nos_readdir) now return 0 or the error, so a
   program can see it. A program that ignores the result still compiles. */

#ifndef BOOLEOS_LIB_H
#define BOOLEOS_LIB_H

#include <stdint.h>
#include <stddef.h>
#include "input_event.h"
#include "fb_info.h"
#include "clock_ping.h"
#include "file_seek.h"
#include "disk_api.h"
#include "mem_reserve.h"
#include "wait_status.h"
#include "file_info.h"
#include "spawn.h"
#include "sysinfo.h"
#include "abi_note.h"   /* NOS_APP_INFO() */
#include "nos_errno.h"

/* SYS_EXIT — never returns. */
void nos_exit(int code);

/* SYS_WRITE / SYS_READ — real signature includes fd, unlike the
   fd-hardcoded-to-1/0 local wrappers every program used to have. */
int nos_write(int fd, const char *buf, unsigned len);
int nos_read(int fd, char *buf, unsigned len);

int      nos_yield(void);
uint32_t nos_getpid(void);
uint32_t nos_uptime(void);
int      nos_meminfo(uint32_t *pmm_pages, uint32_t *heap_bytes, uint32_t *nprocs);
int      nos_ps(void);
int      nos_kill(uint32_t pid);

/* SYS_EXEC — arg may be NULL ("no argument"), replacing the old
   sys_exec(name)/sys_exec_arg(name,arg) split; this is the syscall's
   real 2-argument signature. */
int nos_exec(const char *name, const char *arg);

int      nos_open(const char *name);
int      nos_close(int fd);
unsigned nos_read_raw(void);
int      nos_gotoxy(unsigned col, unsigned row);
int      nos_clear(void);
int      nos_getarg(char *buf, unsigned len);
int      nos_kbd_flush(void);
/* Since 0.29 these two return 0, or -NOS_EINVAL for a color above 15 or
   a mode other than 0 and 1 (R5); they returned nothing before. */
int      nos_setcolor(unsigned fg, unsigned bg);
int      nos_set_raw_mode(unsigned enable);
int      nos_wait(int pid);
/* Waits for pid to end and fills st (set st->size = sizeof *st first):
   1 when it has ended, 0 with NOS_WAIT_NOHANG while it still runs.
   With NOS_WAIT_CTRL_C, Ctrl+C ends pid while waiting unless pid reads
   the keyboard itself (docs/syscalls.md, call 52).
   -ESRCH for a pid that never ran or ended more than 64 exits ago,
   -EINVAL for pid 0, the caller's own pid, a short size or unknown flags,
   -EFAULT for a bad st. */
int      nos_wait_status(int pid, nos_wait_status_t *st, uint32_t flags);
/* What path names (set st->size = sizeof *st first): 0, or -ENOENT,
   -EIO, -EINVAL (short size), -EFAULT, -ENAMETOOLONG. */
int      nos_stat(const char *path, nos_stat_t *st);
/* Entry number index of the directory path (NULL or "" = the current one),
   set ent->size = sizeof *ent first: 1 filled, 0 past the last entry, or
   -ENOENT, -ENOTDIR, -EIO, -EINVAL, -EFAULT. "/" lists the boot image's
   files (NOS_FILE_BOOT) before the disk's. */
int      nos_dir_read(const char *path, uint32_t index, nos_dirent_t *ent);
/* Starts a program as req says (kernel/spawn.h): its pid, or an error. */
int      nos_spawn(const nos_spawn_t *req);
/* nos_spawn() filled in: name with arg (NULL for none), reading in_fd and
   writing out_fd (-1 for the keyboard and the screen). */
int      nos_spawn_simple(const char *name, const char *arg, int in_fd, int out_fd);
/* Memory and processes (set info->size = sizeof *info first): 0, or
   -EINVAL for a short size, -EFAULT for a bad info. */
int      nos_sysinfo(nos_sysinfo_t *info);

/* SYS_READDIR — path may be NULL/empty for the caller's cwd. */
int  nos_readdir(const char *path);

int nos_write_file(int fd, const char *buf, unsigned len);
int nos_create(const char *name);
int nos_pci_list(void);
int nos_fork(void);
int nos_chdir(const char *path);
int nos_mkdir(const char *path);

/* SYS_PIPE (Phase 16) — creates a pipe; fds[0] becomes the read end,
   fds[1] the write end, both plain fds usable with nos_read()/
   nos_write() like any other. Returns 0, or a negative NOS_E* code. A write
   to a pipe with no read end left is -NOS_EPIPE. */
int nos_pipe(int fds[2]);

/* SYS_EXEC_PIPE (Phase 16) — like nos_exec(name, 0), except the new
   process's fd 0/1 are redirected to the caller's already-open
   stdin_fd/stdout_fd. Pass -1 for either to leave that stream
   un-redirected (default keyboard/VGA). Used by the shell's
   "cmd1 | cmd2" — see docs/pipes.md. */
int nos_exec_pipe(const char *name, int stdin_fd, int stdout_fd);

/* SYS_GETCWD — writes the caller's current directory as an absolute path
   ("/", "/FOO/BAR", 8.3 uppercase names) into buf. Returns the path length,
   or a negative NOS_E* code (-ERANGE: buf too small). */
int nos_getcwd(char *buf, unsigned len);

/* SYS_PCI_FIND — 1 if a PCI device with this vendor/device ID was found
   during enumeration, 0 if not (used by selftest to check a specific device). */
int nos_pci_find(unsigned vendor, unsigned device);

/* SYS_PAGEREF — reference count of the physical page behind addr in this
   process: 1 = private, N = shared copy-on-write by N processes (after
   fork(), until one of them writes to it). -NOS_EFAULT if addr is not mapped. For
   tests (selftest checks copy-on-write sharing with it). */
int nos_pageref(const void *addr);

/* SYS_UNLINK / SYS_RMDIR (Phase 22) — path is relative to the caller's cwd,
   like nos_create(). nos_unlink() deletes a file; it fails if the path
   doesn't exist, is a directory, or the file is open in any process.
   nos_rmdir() deletes an empty directory; it fails if the directory has
   entries, is a file, is the root, "." or "..", or is some process's cwd.
   Both return 0, or a negative NOS_E* code (docs/syscalls.md). */
int nos_unlink(const char *path);
int nos_rmdir(const char *path);

/* SYS_RENAME (0.35) — renames or moves a file or directory on the disk
   without copying its data (both paths relative to the caller's cwd, on the
   same disk). Returns 0, or -NOS_ENOENT, -NOS_EEXIST (the new name is taken;
   nothing is replaced), -NOS_EINVAL (a name the disk cannot hold, or a
   directory into itself), -NOS_EBUSY (the file is open), -NOS_ENOSPC,
   -NOS_ENODEV (no disk), -NOS_ENAMETOOLONG, -NOS_EFAULT. */
int nos_rename(const char *old_path, const char *new_path);

/* SYS_PING (Phase 24-C) — one ICMP echo request to ip (host order: 10.0.2.2
   is 0x0A000202) with sequence number seq; waits up to timeout_ticks for
   the reply (0 = 100 ticks, 1 s). Returns the round trip in ticks (10 ms
   each; 0 = under one tick), or -1 no network card, -2 the next hop did not
   answer ARP, -3 timeout, -4 another ping in flight, -5 send failed. */
int nos_ping(uint32_t ip, unsigned seq, unsigned timeout_ticks);

/* SYS_USB_LIST (Phase 26) — prints the USB devices found at boot on the
   console. Returns the device count, or -NOS_ENODEV if there is no running
   xHCI controller. */
int nos_usb_list(void);

/* SYS_INPUT_EVENT (Phase 26) — the next input event (kernel/input_event.h)
   into *ev. flags: INPUT_EV_BLOCK waits for one; INPUT_EV_FLUSH first drops
   the events queued before the call. Reading an event also drops the typed
   characters queued for nos_read(). Returns 1, 0 if none and not blocking,
   or a negative NOS_E* code (-EFAULT, -EINVAL for an unknown flag). See
   docs/input.md. */
int nos_input_event(input_event_t *ev, unsigned flags);

/* SYS_FB_INFO / SYS_FB_TAKE / SYS_FB_BLIT (Phase 28-B) — drawing on the
   framebuffer, see docs/graphics.md. nos_fb_info() fills *info and returns 0,
   or a negative NOS_E* code (-ENODEV in VGA text mode, no framebuffer). nos_fb_take(1) gives this process
   the screen (the console stops drawing, it keeps its text); nos_fb_take(0)
   gives it back and the console repaints. Exiting gives it back too. Returns
   0, or a negative NOS_E* code in text mode or when another process has
   the screen.
   nos_fb_blit() copies a block of 0x00RRGGBB pixels (fb_rect_t: x, y, w, h,
   pitch in pixels; pitch 0 repeats the first row, a fill), clipped to the
   screen. Only while this process has the screen. 0, or a negative NOS_E*
   code. */
int nos_fb_info(fb_info_t *info);
int nos_fb_take(int on);
int nos_fb_blit(const fb_rect_t *rect, const uint32_t *pixels);

/* SYS_CLOCK / SYS_ICMP_ECHO (Phase 29) — time in nanoseconds instead of
   timer ticks (docs/compatibility.md, R4). nos_clock(NOS_CLOCK_MONOTONIC, &ns)
   writes the nanoseconds since boot and returns 0. nos_icmp_echo() sends one
   ICMP echo request: fill size (sizeof(nos_echo_t)), ip, seq and timeout_ms
   (0 = 1 s); on 0 the round trip is in rtt_ns. Both return a negative NOS_E*
   code on failure (see each call in docs/syscalls.md). */
int nos_clock(int which, uint64_t *ns);
int nos_icmp_echo(nos_echo_t *req);

/* SYS_SEEK (Phase 31) — moves an open file's position. *offset is the
   request (from the start, the current position or the end, by whence:
   NOS_SEEK_SET, NOS_SEEK_CUR, NOS_SEEK_END) and receives the new position.
   0, or a negative NOS_E* code: -EINVAL for a position before 0 or past the
   end of the file, -ESPIPE for a pipe or the keyboard/screen. */
int nos_seek(int fd, int64_t *offset, int whence);

/* SYS_MEM_RESERVE / SYS_SLEEP (Phase 34-B). nos_mem_reserve() gives the
   program one block of zeroed memory, at most NOS_MEM_RESERVE_MAX bytes,
   once: its address, or a negative NOS_E* code (-EINVAL, -EEXIST for a
   second call, -ENOMEM). nos_sleep() stops the program for at least ms
   milliseconds (0 only gives up the CPU) and returns 0. */
intptr_t nos_mem_reserve(uint32_t bytes);
int      nos_sleep(uint32_t ms);

/* Disk calls (Phase 32-B, the installer; kernel/disk_api.h). Each takes a
   structure whose size field the caller sets. nos_disk_info() says what
   disk there is and whether a volume is mounted. nos_disk_io() reads or
   writes whole sectors and nos_disk_format() makes and mounts an empty
   FAT32 volume; both return -EBUSY while a volume is mounted. nos_boot_image()
   copies up to len bytes of the ramfs image the system booted with, from
   offset, and returns how many (0 at the end). Negative NOS_E* on failure. */
int nos_disk_info(nos_disk_info_t *info);
int nos_disk_io(nos_disk_io_t *req);
int nos_disk_format(nos_disk_format_t *req);
int nos_boot_image(uint32_t offset, void *buf, unsigned len);

/* SYS_REBOOT / SYS_SHUTDOWN — do not return on success; -NOS_EIO or
   -NOS_ENODEV if the request had no effect (the kernel prints why). */
int nos_reboot(void);
int nos_shutdown(void);

/* ── portability helpers (Phase 28, docs/compatibility.md) ────────
   A program never makes a system call or runs machine code of its own:
   everything goes through libnos, and the only machine code of libnos is
   user/lib/arch/<arch>/nos_arch.h. These two are for the tests that need
   a raw call or a CPU fault on purpose.
   nos_syscall() makes system call `num` with three register-width
   arguments and returns what the kernel returned (selftest's bad-number
   and bad-pointer cases; programs use the named wrappers above).
   nos_debug_fault() raises a CPU fault on purpose: NOS_FAULT_DIVIDE (#DE),
   NOS_FAULT_BAD_ADDRESS (#PF on an unmapped address) or NOS_FAULT_PROTECTION
   (#GP on x86). Does not return when the fault is taken: the kernel ends the
   program (the boot shell takes the crash path instead). The shell's
   `crash` debug command and selftest 44. */
#define NOS_FAULT_DIVIDE       0
#define NOS_FAULT_BAD_ADDRESS  1
#define NOS_FAULT_PROTECTION   2
int  nos_syscall(uint32_t num, uintptr_t a, uintptr_t b, uintptr_t c);
void nos_debug_fault(int kind);
/* nos_debug_flags() returns the CPU flags register as the program sees it
   (EFLAGS on x86): selftest 47 checks the flags a program starts with. */
uint32_t nos_debug_flags(void);

/* ── string / memory helpers ──────────────────────────────────────
   Standard libc names and signatures on purpose (not "nos_"-prefixed):
   GCC may itself emit calls to memcpy/memset/memmove (struct copies,
   zeroing loops) even with -ffreestanding, and only the standard names
   resolve those. Not syscall wrappers — plain user-space code, replacing
   the per-program copies that shell/forktest/selftest/edit each carried. */
void  *memcpy(void *dst, const void *src, size_t n);
void  *memset(void *dst, int c, size_t n);
void  *memmove(void *dst, const void *src, size_t n);
int    memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int    strcmp(const char *a, const char *b);
int    strncmp(const char *a, const char *b, size_t n);

/* Converts v to decimal, filling buf from the END; returns a pointer to
   the first digit (inside buf, NOT buf itself). bufsz includes the
   terminating '\0'. Prefixed because nothing implicit ever calls it. */
char *nos_uitoa(uint32_t v, char *buf, unsigned bufsz);

/* ── printf family (user/lib/nosstdio.c, object LIBSTDIO) ─────────
   Minimal, with the standard libc names. Supports %d %i %u %x %X %c %s %p
   %% and (since 0.34) %f, flags '-' '0' '+' ' ', width, precision, and
   h/hh/l; NO %e or %g, NO 64-bit (%lld) and NO '#' flag. Link with lib/nosstdio.o only when
   you use them. printf() writes to fd 1. snprintf() never writes more than
   `size` bytes (including the NUL) and returns the length the full output
   would have had; sprintf() is unbounded, prefer snprintf(). */
#include <stdarg.h>
int printf(const char *fmt, ...);
int vprintf(const char *fmt, va_list ap);
int sprintf(char *buf, const char *fmt, ...);
int snprintf(char *buf, size_t size, const char *fmt, ...);
int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);

#endif
