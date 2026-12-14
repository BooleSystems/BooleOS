// SPDX-License-Identifier: MIT
/* booleos/user/lib/booleos.c - thin syscall wrapper library ("libnos").
 * See booleos.h for the rationale. Every function below makes exactly one
 * system call with the matching number from kernel/syscall.h, through
 * nos_arch_syscall() (user/lib/arch/<arch>/nos_arch.h, the only machine
 * code of libnos), and returns what the kernel returned: no added logic, no
 * retries, no argument massaging. Arguments go as uintptr_t, the width of a
 * register, so a pointer is never squeezed into 32 bits on a 64-bit build
 * (docs/compatibility.md).
 */
#include "booleos.h"
#include "syscall.h"
#include "nos_arch.h"
#include "abi_note.h"

/* The ABI note (kernel/abi_note.h, docs/compatibility.md R10). Every
   program links this file, so every program carries the note; exec()
   reads it and refuses a program built for a newer ABI than the kernel's.
   user/link.ld keeps the section and the linker puts it in a PT_NOTE
   segment. */
__attribute__((section(".note.booleos"), aligned(4), used))
static const booleos_note_abi_t nos_abi_note = {
    sizeof(BOOLEOS_NOTE_NAME), 8, NT_BOOLEOS_APP, BOOLEOS_NOTE_NAME,
    NOS_NOTE_ABI, 4, BOOLEOS_ABI_MAJOR, BOOLEOS_ABI_MINOR
};

void nos_exit(int code) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_EXIT, (uintptr_t)(code), 0, 0);
    (void)ret;
    for (;;);
}

int nos_write(int fd, const char *buf, unsigned len) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_WRITE, (uintptr_t)(fd), (uintptr_t)(buf), (uintptr_t)(len));
    return ret;
}

int nos_read(int fd, char *buf, unsigned len) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_READ, (uintptr_t)(fd), (uintptr_t)(buf), (uintptr_t)(len));
    return ret;
}

int nos_yield(void) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_YIELD, 0, 0, 0);
    return ret;
}

uint32_t nos_getpid(void) {
    uint32_t ret;
    ret = (uint32_t)nos_arch_syscall(SYS_GETPID, 0, 0, 0);
    return ret;
}

uint32_t nos_uptime(void) {
    uint32_t ret;
    ret = (uint32_t)nos_arch_syscall(SYS_UPTIME, 0, 0, 0);
    return ret;
}

int nos_meminfo(uint32_t *pmm_pages, uint32_t *heap_bytes, uint32_t *nprocs) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_MEMINFO, (uintptr_t)(pmm_pages), (uintptr_t)(heap_bytes), (uintptr_t)(nprocs));
    return ret;
}

int nos_ps(void) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_PS, 0, 0, 0);
    return ret;
}

int nos_kill(uint32_t pid) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_KILL, (uintptr_t)(pid), 0, 0);
    return ret;
}

int nos_exec(const char *name, const char *arg) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_EXEC, (uintptr_t)(name), (uintptr_t)(arg), 0);
    return ret;
}

int nos_open(const char *name) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_OPEN, (uintptr_t)(name), 0, 0);
    return ret;
}

int nos_close(int fd) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_CLOSE, (uintptr_t)(fd), 0, 0);
    return ret;
}

unsigned nos_read_raw(void) {
    unsigned ret;
    ret = (unsigned)nos_arch_syscall(SYS_READ_RAW, 0, 0, 0);
    return ret;
}

int nos_gotoxy(unsigned col, unsigned row) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_GOTOXY, (uintptr_t)(col), (uintptr_t)(row), 0);
    return ret;
}

int nos_clear(void) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_CLEAR, 0, 0, 0);
    return ret;
}

int nos_getarg(char *buf, unsigned len) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_GETARG, (uintptr_t)(buf), (uintptr_t)(len), 0);
    return ret;
}

int nos_kbd_flush(void) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_KBD_FLUSH, 0, 0, 0);
    return ret;
}

int nos_setcolor(unsigned fg, unsigned bg) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_SETCOLOR, (uintptr_t)(fg), (uintptr_t)(bg), 0);
    return ret;
}

int nos_set_raw_mode(unsigned enable) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_SET_RAW_MODE, (uintptr_t)(enable), 0, 0);
    return ret;
}

int nos_wait(int pid) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_WAIT, (uintptr_t)(pid), 0, 0);
    return ret;
}

int nos_wait_status(int pid, nos_wait_status_t *st, uint32_t flags) {
    return (int)nos_arch_syscall(SYS_WAIT_STATUS, (uintptr_t)pid, (uintptr_t)st, (uintptr_t)flags);
}

int nos_stat(const char *path, nos_stat_t *st) {
    return (int)nos_arch_syscall(SYS_STAT, (uintptr_t)path, (uintptr_t)st, 0);
}

int nos_dir_read(const char *path, uint32_t index, nos_dirent_t *ent) {
    return (int)nos_arch_syscall(SYS_DIR_READ, (uintptr_t)path, (uintptr_t)index, (uintptr_t)ent);
}

int nos_sysinfo(nos_sysinfo_t *info) {
    return (int)nos_arch_syscall(SYS_SYSINFO, (uintptr_t)info, 0, 0);
}

int nos_spawn(const nos_spawn_t *req) {
    return (int)nos_arch_syscall(SYS_SPAWN, (uintptr_t)req, 0, 0);
}

int nos_spawn_simple(const char *name, const char *arg, int in_fd, int out_fd) {
    nos_spawn_t r;
    r.size = sizeof r;
    r.flags = 0;
    r.name = (uint64_t)(uintptr_t)name;
    r.arg = (uint64_t)(uintptr_t)arg;
    r.stdin_fd = in_fd;
    r.stdout_fd = out_fd;
    r.stderr_fd = out_fd;
    r.reserved = 0;
    return nos_spawn(&r);
}

int nos_readdir(const char *path) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_READDIR, (uintptr_t)(path), 0, 0);
    return ret;
}

int nos_write_file(int fd, const char *buf, unsigned len) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_WRITE_FILE, (uintptr_t)(fd), (uintptr_t)(buf), (uintptr_t)(len));
    return ret;
}

int nos_create(const char *name) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_CREATE, (uintptr_t)(name), 0, 0);
    return ret;
}

int nos_pci_list(void) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_PCI_LIST, 0, 0, 0);
    return ret;
}

int nos_fork(void) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_FORK, 0, 0, 0);
    return ret;
}

int nos_chdir(const char *path) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_CHDIR, (uintptr_t)(path), 0, 0);
    return ret;
}

int nos_mkdir(const char *path) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_MKDIR, (uintptr_t)(path), 0, 0);
    return ret;
}

int nos_pipe(int fds[2]) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_PIPE, (uintptr_t)(fds), 0, 0);
    return ret;
}

int nos_exec_pipe(const char *name, int stdin_fd, int stdout_fd) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_EXEC_PIPE, (uintptr_t)(name), (uintptr_t)(stdin_fd), (uintptr_t)(stdout_fd));
    return ret;
}

int nos_getcwd(char *buf, unsigned len) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_GETCWD, (uintptr_t)(buf), (uintptr_t)(len), 0);
    return ret;
}

int nos_pci_find(unsigned vendor, unsigned device) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_PCI_FIND, (uintptr_t)(vendor), (uintptr_t)(device), 0);
    return ret;
}

int nos_pageref(const void *addr) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_PAGEREF, (uintptr_t)(addr), 0, 0);
    return ret;
}

int nos_unlink(const char *path) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_UNLINK, (uintptr_t)(path), 0, 0);
    return ret;
}

int nos_rmdir(const char *path) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_RMDIR, (uintptr_t)(path), 0, 0);
    return ret;
}

int nos_rename(const char *old_path, const char *new_path) {
    return (int)nos_arch_syscall(SYS_RENAME, (uintptr_t)old_path, (uintptr_t)new_path, 0);
}

int nos_ping(uint32_t ip, unsigned seq, unsigned timeout_ticks) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_PING, (uintptr_t)(ip), (uintptr_t)(seq), (uintptr_t)(timeout_ticks));
    return ret;
}

int nos_usb_list(void) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_USB_LIST, 0, 0, 0);
    return ret;
}

int nos_input_event(input_event_t *ev, unsigned flags) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_INPUT_EVENT, (uintptr_t)(ev), (uintptr_t)(flags), 0);
    return ret;
}

int nos_fb_info(fb_info_t *info) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_FB_INFO, (uintptr_t)(info), 0, 0);
    return ret;
}

int nos_fb_take(int on) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_FB_TAKE, (uintptr_t)(on), 0, 0);
    return ret;
}

int nos_fb_blit(const fb_rect_t *rect, const uint32_t *pixels) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_FB_BLIT, (uintptr_t)(rect), (uintptr_t)(pixels), 0);
    return ret;
}

int nos_clock(int which, uint64_t *ns) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_CLOCK, (uintptr_t)(which), (uintptr_t)(ns), 0);
    return ret;
}

intptr_t nos_mem_reserve(uint32_t bytes) {
    return (intptr_t)(int32_t)nos_arch_syscall(SYS_MEM_RESERVE, (uintptr_t)(bytes), 0, 0);
}

int nos_sleep(uint32_t ms) {
    return (int)nos_arch_syscall(SYS_SLEEP, (uintptr_t)(ms), 0, 0);
}

int nos_icmp_echo(nos_echo_t *req) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_ICMP_ECHO, (uintptr_t)(req), 0, 0);
    return ret;
}

int nos_seek(int fd, int64_t *offset, int whence) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_SEEK, (uintptr_t)(fd), (uintptr_t)(offset), (uintptr_t)(whence));
    return ret;
}

int nos_disk_info(nos_disk_info_t *info) {
    return (int)nos_arch_syscall(SYS_DISK_INFO, (uintptr_t)(info), 0, 0);
}

int nos_disk_io(nos_disk_io_t *req) {
    return (int)nos_arch_syscall(SYS_DISK_IO, (uintptr_t)(req), 0, 0);
}

int nos_disk_format(nos_disk_format_t *req) {
    return (int)nos_arch_syscall(SYS_DISK_FORMAT, (uintptr_t)(req), 0, 0);
}

int nos_boot_image(uint32_t offset, void *buf, unsigned len) {
    return (int)nos_arch_syscall(SYS_BOOT_IMAGE, (uintptr_t)(offset), (uintptr_t)(buf), (uintptr_t)(len));
}

int nos_reboot(void) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_REBOOT, 0, 0, 0);
    return ret;
}

int nos_shutdown(void) {
    int ret;
    ret = (int)nos_arch_syscall(SYS_SHUTDOWN, 0, 0, 0);
    return ret;
}

/* ── string / memory helpers (see booleos.h) ───────────────────────
   memcpy/memset/memmove use the architecture's block copy and fill
   (nos_arch_copy_fwd/back, nos_arch_fill: rep movsb / rep stosb on x86)
   instead of C loops: a plain byte loop can be recognized by GCC's
   loop-idiom pass and turned back into a call to the very function being
   defined (infinite recursion). */

void *memcpy(void *dst, const void *src, size_t n) {
    nos_arch_copy_fwd(dst, src, n);
    return dst;
}

void *memset(void *dst, int c, size_t n) {
    nos_arch_fill(dst, c, n);
    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if (d == s || n == 0) return dst;
    if (d < s || d >= s + n) {
        return memcpy(dst, src, n);          /* no harmful overlap: forward copy */
    }
    /* overlapping with dst above src: copy backward */
    nos_arch_copy_back(d, s, n);
    return dst;
}

int memcmp(const void *a, const void *b, size_t n) {
    const uint8_t *x = (const uint8_t *)a;
    const uint8_t *y = (const uint8_t *)b;
    for (size_t i = 0; i < n; i++) {
        if (x[i] != y[i]) return (int)x[i] - (int)y[i];
    }
    return 0;
}

size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (int)(uint8_t)*a - (int)(uint8_t)*b;
}

int strncmp(const char *a, const char *b, size_t n) {
    while (n > 0 && *a && *a == *b) { a++; b++; n--; }
    if (n == 0) return 0;
    return (int)(uint8_t)*a - (int)(uint8_t)*b;
}

char *nos_uitoa(uint32_t v, char *buf, unsigned bufsz) {
    buf[--bufsz] = '\0';
    if (v == 0) { buf[--bufsz] = '0'; return &buf[bufsz]; }
    while (v && bufsz > 0) {
        buf[--bufsz] = (char)('0' + (v % 10));
        v /= 10;
    }
    return &buf[bufsz];
}

/* ── portability helpers (Phase 28, docs/compatibility.md) ───────── */

int nos_syscall(uint32_t num, uintptr_t a, uintptr_t b, uintptr_t c) {
    return (int)nos_arch_syscall(num, a, b, c);
}

void nos_debug_fault(int kind) {
    nos_arch_fault(kind);
}

uint32_t nos_debug_flags(void) {
    return nos_arch_flags();
}
