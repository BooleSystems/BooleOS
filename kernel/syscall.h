// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
#ifndef SYSCALL_H
#define SYSCALL_H

#include <stdint.h>

/* Every call that can fail returns a negative code from nos_errno.h
   (NOS_ERR(e) as a uint32_t; "an error" below). docs/syscalls.md lists the
   codes of each call. The one exception is the obsolete SYS_PING, which
   keeps its own -1 to -5. */

#define SYS_WRITE   1  /* write(fd, buf, len)               → bytes, or an error */
#define SYS_EXIT    2  /* exit(code)                        → does not return */
#define SYS_YIELD   3  /* yield()                           → 0             */
#define SYS_GETPID  4  /* getpid()                          → pid           */
#define SYS_READ    5  /* read(fd, buf, len)                → bytes read, or an error */
#define SYS_UPTIME  6  /* uptime()                          → ticks         */
#define SYS_MEMINFO 7  /* meminfo(*pmm_pages, *heap_bytes, *nprocs) → 0     */
#define SYS_PS      8  /* ps()   — prints process table via VGA → 0        */
#define SYS_KILL    9  /* kill(pid)                         → 0, or an error */
#define SYS_EXEC   10  /* exec(name, arg)                   → pid, or an error */
#define SYS_OPEN     11  /* open(name)                      → fd, or an error */
#define SYS_CLOSE    12  /* close(fd)                       → 0, or an error */
#define SYS_READ_RAW  13  /* read_raw() → scancode|ctrl<<8 (blocking)       */
#define SYS_GOTOXY    14  /* gotoxy(col, row)               → 0             */
#define SYS_CLEAR     15  /* clear()                        → 0             */
#define SYS_GETARG    16  /* getarg(buf, len)               → length, or an error;
                                  the whole argument and its 0, never cut (-ERANGE) */
#define SYS_KBD_FLUSH  17  /* kbd_flush() — flushes keyboard buffers → 0    */
#define SYS_SETCOLOR      18  /* set_color(fg, bg)              → 0             */
#define SYS_SET_RAW_MODE  19  /* set_raw_mode(1/0) — disables SYS_READ echo    */
#define SYS_WAIT          20  /* wait(pid) — blocks until pid terminates → 0   */
#define SYS_READDIR       21  /* readdir(path) — lists files (ramfs + FAT16) via VGA;
                                  path may be NULL/empty for the caller's cwd */
#define SYS_WRITE_FILE    22  /* write_file(fd, buf, len) — saves to FAT16 → 0, or an error */
#define SYS_CREATE        23  /* create(name) — opens or creates a FAT16 file → fd, or an error */
#define SYS_PCI_LIST      24  /* pci_list() — prints the PCI device table via VGA → device count */
#define SYS_FORK          25  /* fork() — duplicates the caller → child's pid (parent), 0 (child), or an error */
#define SYS_CHDIR         26  /* chdir(path) — changes the caller's FAT16 cwd → 0, or an error (cwd unchanged) */
#define SYS_MKDIR         27  /* mkdir(path) — creates a directory on FAT16 → 0, or an error */
#define SYS_PIPE          28  /* pipe(fds[2]) — creates a pipe; fds[0]=read end, fds[1]=write end → 0, or an error */
#define SYS_EXEC_PIPE     29  /* exec_pipe(name, stdin_fd, stdout_fd) — like exec(), but the new
                                  process's fd 0/1 are redirected to the caller's already-open
                                  stdin_fd/stdout_fd (each may be (uint32_t)-1 for "no redirect") →
                                  pid, or an error */
#define SYS_GETCWD        30  /* getcwd(buf, len) — writes the caller's cwd as an absolute
                                  path ("/", "/FOO/BAR") into buf → path length, or an error */
#define SYS_REBOOT        31  /* reboot() — resets the machine → does not return; an error if it failed */
#define SYS_SHUTDOWN      32  /* shutdown() — powers the machine off → does not return; an error if unsupported/failed */

#define SYS_PCI_FIND      33  /* pci_find(vendor, device) — looks a device up in the PCI table → 1 if present, 0 if not */
#define SYS_PAGEREF       34  /* pageref(addr) — reference count of the physical page behind the caller's
                                  address addr (1 = private, N = shared copy-on-write by N processes) → count, or an error */
#define SYS_UNLINK        35  /* unlink(path) — deletes a FAT16 file → 0, or an error (missing, a directory, open by any process) */
#define SYS_RMDIR         36  /* rmdir(path) — deletes an empty FAT16 directory → 0, or an error (missing, not empty, a file,
                                  root/"."/"..", or some process's cwd) */
#define SYS_PING          37  /* ping(ip, seq, timeout_ticks) — one ICMP echo request to ip (host order,
                                  10.0.2.2 = 0x0A000202), waits for its reply (timeout 0 = 100 ticks,
                                  capped at 1000) → round trip in ticks (>= 0), or -1 no card,
                                  -2 next hop did not answer ARP, -3 timeout, -4 another ping in
                                  flight, -5 send failed (kernel/net/icmp.h) */
#define SYS_USB_LIST      38  /* usb_list() — prints the USB devices found at boot via VGA → device
                                  count, or an error if there is no running xHCI controller */
#define SYS_INPUT_EVENT   39  /* input_event(ev, flags) — next Deflection event (input_event_t,
                                  kernel/input_event.h) copied to ev. flags: INPUT_EV_BLOCK waits
                                  for one, INPUT_EV_FLUSH first drops the events queued before
                                  the call. Reading an event also drops the typed characters,
                                  so they do not reach the shell later → 1, 0 if none and not
                                  blocking, or an error */
#define SYS_FB_INFO       40  /* fb_info(info) — the framebuffer's size (fb_info_t, kernel/fb_info.h)
                                  → 0, or an error in VGA text mode or on a bad pointer (Phase 28-B) */
#define SYS_FB_TAKE       41  /* fb_take(on) — on=1: this process takes the screen; the console
                                  stops drawing (it keeps its text). on=0: gives it back and the
                                  console is drawn again; exiting gives it back too → 0, or an error
                                  in text mode or when another process has it */
#define SYS_FB_BLIT       42  /* fb_blit(rect, pixels) — copies 0x00RRGGBB pixels to the screen
                                  (fb_rect_t, kernel/fb_info.h); only while this process has the
                                  screen → 0, or an error (not the owner, bad pointer, bad size) */
#define SYS_CLOCK         43  /* clock(which, ns) — NOS_CLOCK_MONOTONIC: nanoseconds since boot into the
                                  uint64_t at ns (kernel/clock_ping.h) → 0, or -EINVAL (unknown which),
                                  -ENODEV (NOS_CLOCK_REALTIME: no RTC driver yet), -EFAULT (Phase 29) */
#define SYS_ICMP_ECHO     44  /* icmp_echo(req) — one ICMP echo request (nos_echo_t, kernel/clock_ping.h);
                                  fills req->rtt_ns → 0, or -EINVAL (bad size or seq), -EFAULT,
                                  -ENODEV (no network card), -EHOSTUNREACH (next hop did not
                                  answer ARP), -ETIMEDOUT, -EBUSY (another ping in flight),
                                  -EIO (the card did not take the frame) (Phase 29) */
#define SYS_SEEK          45  /* seek(fd, offset, whence) — moves a file's position; offset points at
                                  an int64_t read as the request and overwritten with the new
                                  position (kernel/file_seek.h) → 0, or -EBADF, -EFAULT, -EINVAL
                                  (bad whence, or a position before 0 or past the end), -ESPIPE
                                  (a pipe or the keyboard/screen) (Phase 31) */
#define SYS_DISK_INFO     46  /* disk_info(info) — fills a nos_disk_info_t (kernel/disk_api.h): disk size,
                                  backend, mounted volume → 0, or -EINVAL (size/reserved), -EFAULT (Phase 32) */
#define SYS_DISK_IO       47  /* disk_io(req) — reads or writes req->count whole sectors (nos_disk_io_t)
                                  → 0, or -EINVAL, -EFAULT, -ENODEV (no disk), -EBUSY (any I/O while a
                                  volume is mounted: reads too, since AHCI has no lock of its own),
                                  -EIO (Phase 32) */
#define SYS_DISK_FORMAT   48  /* disk_format(req) — writes an empty FAT32 volume (nos_disk_format_t) and
                                  mounts it → 0, or -EINVAL (too small, over 32 GB, past the disk),
                                  -EFAULT, -ENODEV, -EBUSY (a volume is mounted), -EIO (Phase 32) */
#define SYS_BOOT_IMAGE    49  /* boot_image(offset, buf, len) — copies bytes of the ramfs image the system
                                  booted with → bytes copied (0 at the end), or -EFAULT, -ENOENT (no
                                  ramfs) (Phase 32) */
#define SYS_MEM_RESERVE   50  /* mem_reserve(bytes) — one block of zeroed memory for the program
                                  (kernel/mem_reserve.h) → its address, or -EINVAL (0 or over the
                                  maximum), -EEXIST (already reserved), -ENOMEM (Phase 34-B) */
#define SYS_SLEEP         51  /* sleep(ms) — stops the caller for at least ms milliseconds → 0
                                  (Phase 34-B) */
#define SYS_WAIT_STATUS   52  /* wait_status(pid, st, flags) — waits for pid and fills a nos_wait_status_t
                                  (kernel/wait_status.h) with how it ended → 1, 0 (NOS_WAIT_NOHANG and
                                  still running), or -ESRCH (no such pid), -EINVAL, -EFAULT (0.35) */
#define SYS_STAT          53  /* stat(path, st) — fills a nos_stat_t (kernel/file_info.h): file or directory,
                                  size in bytes, whether it is in the boot image → 0, or -ENOENT, -EIO,
                                  -EINVAL (short size), -EFAULT, -ENAMETOOLONG (0.35) */
#define SYS_DIR_READ      54  /* dir_read(path, index, ent) — entry number index of a directory (null or ""
                                  = the current one) into a nos_dirent_t → 1, 0 past the last entry, or
                                  -ENOENT, -ENOTDIR, -EIO, -EINVAL, -EFAULT (0.35) */
#define SYS_SPAWN         55  /* spawn(req) — starts a program with an argument and the standard fds given
                                  in a nos_spawn_t (kernel/spawn.h) → its pid, or the errors of exec() and
                                  exec_pipe(), -EINVAL (short size, flags, reserved, stderr_fd) (0.35) */
#define SYS_SYSINFO       56  /* sysinfo(info) — memory in bytes (64 bits), page size, processes running and
                                  their limit, in a nos_sysinfo_t (kernel/sysinfo.h) → 0, or -EINVAL (short
                                  size), -EFAULT; replaces SYS_MEMINFO (0.35) */
#define SYS_RENAME        57  /* rename(old, new) — renames or moves a file or directory on the disk,
                                  keeping its data → 0, or -ENOENT, -EEXIST (never replaces), -EINVAL,
                                  -EBUSY (the file is open), -ENOSPC, -ENODEV, -ENAMETOOLONG, -EFAULT,
                                  -ENOMEM, -EIO (0.35) */

uint32_t syscall_handler(uint32_t num, uint32_t arg1, uint32_t arg2, uint32_t arg3);

/* The argument the next exec() from the kernel itself gets (SYS_GETARG). */
void syscall_set_boot_arg(const char *s);

/* The argument the exec() in progress passes on: process_spawn_user() copies
   it into the new process and exec builds argv from it (Phase 31). */
const char *syscall_exec_arg(void);

/* A CPU fault in a program (ring 3) ends that program (Phase 30). Called
   from the architecture's exception handler; returns 0 when the fault must
   take the crash path (no process, or the boot shell), else never returns. */
int syscall_fault_exit(const char *what, uint32_t eip, int has_addr, uint32_t addr);

#endif
