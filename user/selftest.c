// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/user/selftest.c — automated regression test suite. Run with
   "run selftest" from the shell after any kernel change to get a quick
   PASS/FAIL readout instead of manually typing touch/edit/ls/fork by
   hand every time. Not a numbered phase — just a standalone diagnostic
   tool, and expected to grow as more subsystems get their own test. */

#include "lib/booleos.h"
#include "syscall.h"      /* SYS_GOTOXY, for a raw call the wrapper cannot report */
#if defined(__i386__) || defined(__x86_64__)
#include <cpuid.h>

const char *selftest_libc(int have_disk);   /* selftest_libc.c */
int selftest_short_fwrite(const char *name, const void *p, unsigned n);
#endif

/* ── tiny helpers (no libc) ───────────────────────────────────────── */

static void st_puts(const char *s) {
    nos_write(1, s, strlen(s));
}

/* ── PASS/FAIL bookkeeping ────────────────────────────────────────── */

static int g_tests_run = 0;
static int g_tests_passed = 0;

static void st_pass(const char *name) {
    st_puts("[PASS] "); st_puts(name); st_puts("\n");
    g_tests_run++;
    g_tests_passed++;
}

/* The names of the failed tests, repeated in a short list after the summary
   line: on a real machine the whole run scrolls past, and that list is what
   fits in one photo of the screen. Names longer than ST_NAME_MAX are cut. */
#define ST_FAILED_MAX 32
#define ST_NAME_MAX   96
static char g_failed[ST_FAILED_MAX][ST_NAME_MAX];
static int g_failed_count = 0;
static int g_tests_skipped = 0;

static void st_fail(const char *name, const char *reason) {
    st_puts("[FAIL] "); st_puts(name); st_puts(": "); st_puts(reason); st_puts("\n");
    if (g_failed_count < ST_FAILED_MAX) {
        unsigned int i = 0;
        while (name[i] && i < ST_NAME_MAX - 1) { g_failed[g_failed_count][i] = name[i]; i++; }
        g_failed[g_failed_count][i] = '\0';
    }
    g_failed_count++;
    g_tests_run++;
}

/* 1 when a FAT volume is mounted (SYS_DISK_INFO), set once at start. A
   machine can have none: a laptop whose only disk is NVMe or sits behind a
   RAID controller (Intel VMD), or a live USB stick the kernel has no driver
   for. The file tests then cannot run at all. */
static int g_have_disk = 0;

static void st_skip(const char *name, const char *reason) {
    st_puts("[SKIP] "); st_puts(name); st_puts(": "); st_puts(reason); st_puts(" (not counted)\n");
    g_tests_skipped++;
}

/* For a test that needs the FAT volume: a failure is a SKIP when there is
   no volume, so a machine with no disk the kernel can use shows only the
   failures that matter. With a volume mounted it is st_fail(). */
static void st_fail_disk(const char *name, const char *reason) {
    if (g_have_disk) st_fail(name, reason);
    else             st_skip(name, "no FAT disk mounted");
}

/* True if the caller's current directory is exactly `want`
   ("/" or e.g. "/st_d1/st_d2": names as they were made, see SYS_GETCWD). */
static int st_cwd_is(const char *want) {
    char b[64];
    int n = nos_getcwd(b, sizeof(b));
    return n >= 0 && strcmp(b, want) == 0;
}

/* Builds "C<idx>:<pid>\n" into out (>= 32 bytes) and returns its length.
   Used by the multi-child waitpid test: each child reports this string
   about itself, and the parent rebuilds the expected one from the pid
   fork() returned. */
static unsigned int st_child_result(char *out, unsigned int idx, unsigned int pid) {
    char nbuf[16];
    char *num = nos_uitoa(pid, nbuf, sizeof(nbuf));
    unsigned int at = 0;
    out[at++] = 'C';
    out[at++] = (char)('0' + idx);
    out[at++] = ':';
    while (*num) out[at++] = *num++;
    out[at++] = '\n';
    out[at] = '\0';
    return at;
}

/* ── copy-on-write fork() (Phase 21) ──────────────────────────────── */

/* Page-aligned and page-sized, so nothing else lives on these pages and
   their refcounts only move with the tests' own forks and writes. */
static volatile char g_cow_page[4096] __attribute__((aligned(4096)));
static volatile char g_cow_multi[4][4096] __attribute__((aligned(4096)));

static int st_pageref(volatile const void *p) {
    return nos_pageref((const void *)p);
}

/* Timer ticks (10 ms) from the monotonic clock: uptime() left at 1.0. */
static uint32_t st_ticks(void) {
    uint64_t ns = 0;
    nos_clock(NOS_CLOCK_MONOTONIC, &ns);
    return (uint32_t)(ns / 10000000u);
}

/* A pipe read may return fewer bytes than asked for. */
static int st_read_n(int fd, char *buf, int n) {
    int got = 0;
    while (got < n) {
        int r = nos_read(fd, buf + got, (unsigned)(n - got));
        if (r <= 0) return -1;
        got += r;
    }
    return 0;
}

/* ── unlink()/rmdir() (Phase 22) ──────────────────────────────────── */

/* 1 if path opens as a file. Only for names that are not in the ramfs
   (vfs_open() looks there first). */
static int st_file_exists(const char *path) {
    int fd = nos_open(path);
    if (fd < 0) return 0;
    nos_close(fd);
    return 1;
}

/* 1 if path is a directory the caller can cd into. Assumes cwd is the root
   and leaves it there. */
static int st_dir_exists(const char *path) {
    if (nos_chdir(path) != 0) return 0;
    nos_chdir("/");
    return 1;
}

/* Creates path with the given content. 0 on success, -1 on failure. */
static int st_make_file(const char *path, const char *content) {
    int fd = nos_create(path);
    if (fd < 0) return -1;
    int r = nos_write_file(fd, content, strlen(content));
    nos_close(fd);
    return r == 0 ? 0 : -1;
}

/* ── memory release on exit (Phase 23-B) ─────────────────────────── */

/* Free memory pages, free kernel heap bytes and running processes right
   now, from sysinfo (SYS_MEMINFO went away in rc.2). */
static int st_meminfo(uint32_t *pmm_pages, uint32_t *heap_bytes, uint32_t *nprocs) {
    nos_sysinfo_t si;
    si.size = sizeof si;
    int r = nos_sysinfo(&si);
    if (r != 0) return r;
    *pmm_pages = (uint32_t)(si.mem_free / si.page_size);
    *heap_bytes = (uint32_t)si.kheap_free;
    *nprocs = si.procs;
    return 0;
}

/* Free PMM pages right now. */
static uint32_t st_pmm_free(void) {
    uint32_t pmm = 0, heap = 0, nprocs = 0;
    st_meminfo(&pmm, &heap, &nprocs);
    return pmm;
}

/* Gives every other process a turn, so a process that is still on its way
   out of the CPU after exiting has finished before the next measurement. */
static void st_settle(void) {
    for (int i = 0; i < 8; i++) nos_yield();
}

static unsigned int st_append(char *dst, unsigned int at, const char *src) {
    while (*src) dst[at++] = *src++;
    dst[at] = '\0';
    return at;
}

/* Fails `name` with "free PMM pages: <before> before, <after> after". */
static void st_fail_pages(const char *name, uint32_t before, uint32_t after) {
    static char why[96];
    char nbuf[16];
    unsigned int at = 0;
    at = st_append(why, at, "free PMM pages: ");
    at = st_append(why, at, nos_uitoa(before, nbuf, sizeof(nbuf)));
    at = st_append(why, at, " before, ");
    at = st_append(why, at, nos_uitoa(after, nbuf, sizeof(nbuf)));
    st_append(why, at, " after");
    st_fail(name, why);
}

/* ── the test suite itself ────────────────────────────────────────── */

/* ── Phase 27 additions ───────────────────────────────────────────── */

/* A system call by number, for the bad-syscall tests: libnos has a wrapper
   per valid number only, and nos_syscall() for the rest. */
static int st_raw_syscall(uint32_t num, uintptr_t a, uintptr_t b, uintptr_t c) {
    return nos_syscall(num, a, b, c);
}

/* Parses the decimal number that starts at s (0 if none). */
static uint32_t st_parse_u32(const char *s) {
    uint32_t v = 0;
    while (*s >= '0' && *s <= '9') v = v * 10u + (uint32_t)(*s++ - '0');
    return v;
}

/* The disk-full test fills the whole FAT16 disk, so it only runs where the
   disk says it may: the test harness puts this file, with this first line,
   on the throwaway disk copy of its VM (tools/test/cases/selftest.py). On
   any other disk the test is skipped and not counted. */
#define ST_FULL_MARKER      "FULLTEST.OK"
#define ST_FULL_MARKER_LINE "BooleOS selftest may fill this disk\n"
#define ST_FULL_CHUNK       (64u * 1024u)      /* = SYS_WRITE_FILE's limit */
#define ST_FULL_MAX_FILES   600                /* 32 MB / 64 KB = 512 */

static char g_full_buf[ST_FULL_CHUNK];
static char g_full_read[ST_FULL_CHUNK];

static int st_full_allowed(void) {
    char b[sizeof(ST_FULL_MARKER_LINE)];
    int fd = nos_open(ST_FULL_MARKER);
    if (fd < 0) return 0;
    int n = st_read_n(fd, b, (int)sizeof(ST_FULL_MARKER_LINE) - 1);
    nos_close(fd);
    return n == 0 && memcmp(b, ST_FULL_MARKER_LINE, sizeof(ST_FULL_MARKER_LINE) - 1) == 0;
}

/* "f<i>.bin" */
static void st_full_name(char *out, int i) {
    char nbuf[16];
    unsigned at = 0;
    out[at++] = 'f';
    at = st_append(out, at, nos_uitoa((uint32_t)i, nbuf, sizeof(nbuf)));
    st_append(out, at, ".bin");
}

static void st_full_fill(int i, uint32_t len) {
    for (uint32_t k = 0; k < len; k++)
        g_full_buf[k] = (char)((k * 31u) ^ (k >> 9) ^ (uint32_t)i);
}

/* Writes f<i>.bin with pattern i, `len` bytes. 0, or -1 (create or write). */
static int st_full_write(int i, uint32_t len) {
    char name[16];
    st_full_name(name, i);
    int fd = nos_create(name);
    if (fd < 0) return fd;
    st_full_fill(i, len);
    int r = nos_write_file(fd, g_full_buf, len);
    nos_close(fd);
    return r;   /* 0, or the error code (ENOSPC once the disk is full) */
}

/* 1 if f<i>.bin holds exactly `len` bytes of pattern i. */
static int st_full_check(int i, uint32_t len) {
    char name[16];
    st_full_name(name, i);
    int fd = nos_open(name);
    if (fd < 0) return 0;
    uint32_t got = 0;
    while (got < ST_FULL_CHUNK) {
        int r = nos_read(fd, g_full_read + got, ST_FULL_CHUNK - got);
        if (r < 0) { nos_close(fd); return 0; }
        if (r == 0) break;
        got += (uint32_t)r;
    }
    char extra;
    int more = (got == ST_FULL_CHUNK) ? nos_read(fd, &extra, 1) : 0;
    nos_close(fd);
    if (got != len || more != 0) return 0;
    st_full_fill(i, len);
    return memcmp(g_full_read, g_full_buf, len) == 0;
}

/* Writes f<first>.bin, f<first+1>.bin, ... with 64 KB each until a write
   fails; returns how many succeeded, or -1 if the disk never filled. */
static int st_full_until_full(int first) {
    for (int i = first; i < ST_FULL_MAX_FILES; i++)
        if (st_full_write(i, ST_FULL_CHUNK) != 0) return i - first;
    return -1;
}


/* Test 46 helpers (Phase 31, docs/scheduler.md "Floating point"). Each loop
   runs long enough that the timer switches processes in the middle of it, so
   its running values sit in the floating point registers across a switch.
   noinline keeps the parent's precomputed answer and the children's run on
   the very same code, so the results must match bit for bit. */
__attribute__((noinline)) static double st_fp_x87(double seed) {
    double x = seed, y = 1.0 / seed;
    for (int i = 0; i < 400000; i++) {
        x = x * 1.0000001 + y * 1e-7;
        y = y * 0.9999999 + x * 1e-9;
    }
    return x + y;
}

/* Not static: a static function built for SSE would pass its double in an
   SSE register, which callers built without SSE cannot do. */
double st_fp_sse(double seed);
#if defined(__i386__)
__attribute__((noinline, target("sse2,fpmath=sse")))
#else
__attribute__((noinline))
#endif
double st_fp_sse(double seed) {
    double x = seed, y = 2.0 / seed;
    for (int i = 0; i < 400000; i++) {
        x = x * 0.99999993 + y * 3e-8;
        y = y * 1.00000007 - x * 2e-9;
    }
    return x - y;
}

static int st_has_sse2(void) {
#if defined(__i386__) || defined(__x86_64__)
    unsigned a, b, c, d;
    if (!__get_cpuid(1, &a, &b, &c, &d)) return 0;
    return (d >> 26) & 1u;
#else
    return 0;   /* no SSE outside x86; the x87 half of test 46 is x86 too */
#endif
}

/* 1 when CPUID says a hypervisor runs this machine (leaf 1, ECX bit 31):
   QEMU sets it, real hardware never does. */
static int st_under_hypervisor(void) {
#if defined(__i386__) || defined(__x86_64__)
    unsigned a, b, c, d;
    if (!__get_cpuid(1, &a, &b, &c, &d)) return 0;
    return (c >> 31) & 1u;
#else
    return 0;
#endif
}

/* "run selftest fsdamage": the damaged entries of the disk that
   tools/test/cases/dir_loop.py makes. Returns 0, or what went wrong. */
static const char *st_fsdamage(void) {
    static char big[32768];
    memset(big, 'Z', sizeof big);
    int fd = nos_open("loopf.bin");
    if (fd < 0) return "open loopf.bin failed";
    if (nos_write(fd, big, sizeof big) != -NOS_EIO) return "a stream write to a looping chain did not return -EIO";
    if (nos_write_file(fd, big, sizeof big) != -NOS_EIO) return "a rewrite of a looping chain did not return -EIO";
    nos_close(fd);

    fd = nos_open("short.bin");
    if (fd < 0) return "open short.bin failed";
    int total = 0, r;
    while ((r = nos_read(fd, big, 512)) > 0) total += r;
    nos_close(fd);
    if (total == 0) return "nothing of short.bin was read";
    if (r != -NOS_EIO) return "a cut chain read as the end of the file";

    if (nos_create("bad/new.txt") >= 0) return "a file was made in a directory with no cluster";
    return 0;
}

/* Phase 31 start state (docs/sdk.md "Starting a program"): the kernel lays
   out argc, argv and envp as if _start had been called with them. */
void _start(int argc, char **argv, char **envp) {
    uint32_t start_flags = nos_debug_flags();
    {
        nos_disk_info_t info;
        memset(&info, 0, sizeof info);
        info.size = sizeof info;
        g_have_disk = nos_disk_info(&info) == 0 && (info.flags & NOS_DISK_MOUNTED);
    }

    if (argc == 2 && argv[1] && strcmp(argv[1], "fsdamage") == 0) {
        const char *why = st_fsdamage();
        st_puts("fsdamage: ");
        st_puts(why ? why : "ok");
        st_puts("\n");
        nos_exit(why ? 1 : 0);
    }

    /* Test 47 starts a second copy of this program with the argument
       "argcheck a  b": that copy only checks its argv, leaves a file saying
       so, and ends. */
    if (argc >= 2 && argv[1] && strcmp(argv[1], "argcheck") == 0) {
        char note[2] = "n";
        if (argc == 4 && strcmp(argv[2], "a") == 0 && strcmp(argv[3], "b") == 0 &&
            argv[4] == 0 && envp && envp[0] == 0)
            note[0] = 'y';
        int fd = nos_create("st_argv.txt");
        if (fd >= 0) nos_close(fd);
        fd = nos_open("st_argv.txt");
        if (fd >= 0) { nos_write_file(fd, note, 1); nos_close(fd); }
        nos_exit(note[0] == 'y' ? 7 : 8);   /* test 43 reads the code through spawn() and wait_status() */
    }

    st_puts("=== BooleOS selftest ===\n");

    /* 1. Memory: there's no userland-facing syscall that allocates a
       raw heap block directly, so this exercises the closest available
       memory operation (SYS_SYSINFO, which reads pmm_free_pages() and
       heap_free_bytes() from the kernel side) and checks it doesn't
       error and reports at least this process in the table. */
    {
        uint32_t pmm = 0, heap = 0, nprocs = 0;
        st_meminfo(&pmm, &heap, &nprocs);
        if (nprocs == 0)
            st_fail("memory: SYS_SYSINFO reports pmm/heap/process stats",
                     "nprocs == 0 (expected >= 1 for this process)");
        else
            st_pass("memory: SYS_SYSINFO reports pmm/heap/process stats");
    }

    /* 2. Process: fork(). The child exits immediately and silently so
       it doesn't re-run (and double-report) the rest of the suite. */
    {
        int ret = nos_fork();
        if (ret == 0) {
            nos_exit(0);
        } else if (ret > 0) {
            nos_wait(ret);   /* reap the child's process-table slot before continuing */
            st_pass("fork() returns a valid child PID (> 0) to the parent");
        } else {
            st_fail("fork() returns a valid child PID (> 0) to the parent",
                     "fork() returned a negative value");
        }
    }

    /* 3-5. File tests: create, write/read roundtrip, and the Phase 10
       duplicate-create regression — all on one disposable test file,
       named so it can't collide with anything a real user created. */
    {
        const char *fname   = "st_root.txt";
        const char *content = "BooleOS selftest data 1234\n";
        unsigned int clen   = strlen(content);
        int file_ok = 1;

        /* 3. creation */
        int fd = nos_create(fname);
        if (fd < 0) {
            st_fail_disk("file create (st_root.txt)", "nos_create() returned -1 (no disk?)");
            file_ok = 0;
        } else {
            st_pass("file create (st_root.txt)");
            nos_close(fd);
        }

        /* 4. write known content, close, reopen, read back, compare */
        if (!file_ok) {
            st_fail_disk("file write/read roundtrip", "skipped: create already failed");
        } else {
            int ok = 1;
            int wfd = nos_open(fname);
            if (wfd < 0) { st_fail_disk("file write/read roundtrip", "nos_open() for write failed"); ok = 0; }
            if (ok && nos_write_file(wfd, content, clen) != 0) {
                st_fail_disk("file write/read roundtrip", "nos_write_file() failed");
                ok = 0;
            }
            if (wfd >= 0) nos_close(wfd);

            if (ok) {
                int rfd = nos_open(fname);
                char rbuf[64];
                memset(rbuf, 0, sizeof(rbuf));
                int n = (rfd >= 0) ? nos_read(rfd, rbuf, sizeof(rbuf) - 1) : -1;
                if (rfd >= 0) nos_close(rfd);

                if (rfd < 0 || n != (int)clen || memcmp(rbuf, content, clen) != 0) {
                    st_fail_disk("file write/read roundtrip", "content read back does not match what was written");
                    ok = 0;
                } else {
                    st_pass("file write/read roundtrip");
                }
            }
            if (!ok) file_ok = 0;
        }

        /* 5. re-create the SAME file (already exists) — regression test
           for the Phase 10 bug where a second create() on an existing
           name added a duplicate directory entry instead of reusing it.
           There's no directory-listing syscall that returns parsed
           entries (SYS_READDIR only prints via VGA), so this checks the
           next best observable symptom: re-creating must not fail, and
           the original content must still read back unchanged
           afterward (a duplicate/reset entry would show up as the file
           losing its content or fat16_create() erroring out). */
        if (!file_ok) {
            st_fail_disk("file duplicate-create regression (Phase 10)", "skipped: an earlier file test already failed");
        } else {
            int fd2 = nos_create(fname);
            if (fd2 < 0) {
                st_fail_disk("file duplicate-create regression (Phase 10)", "nos_create() on an existing file returned -1");
            } else {
                nos_close(fd2);
                int rfd2 = nos_open(fname);
                char rbuf2[64];
                memset(rbuf2, 0, sizeof(rbuf2));
                int n2 = (rfd2 >= 0) ? nos_read(rfd2, rbuf2, sizeof(rbuf2) - 1) : -1;
                if (rfd2 >= 0) nos_close(rfd2);

                if (rfd2 < 0 || n2 != (int)clen || memcmp(rbuf2, content, clen) != 0)
                    st_fail_disk("file duplicate-create regression (Phase 10)",
                             "content changed/lost after re-create (possible duplicate entry)");
                else
                    st_pass("file duplicate-create regression (Phase 10)");
            }
        }
    }

    /* 6. Security: an obviously-invalid pointer must be rejected by the
       syscall, not crash the kernel. 0x1000 falls inside the kernel's
       shared 0-8MB identity map (arch/x86/vmm.c: vmm_init() maps
       0-8MB with VMM_KERNEL, never VMM_USER, and every process's own
       directory clones those same two PDEs) — present in this
       process's page directory, but not VMM_USER, so
       user_ptr_valid()/vmm_get_user_phys_from_dir() (kernel/syscall.c,
       kernel/memory/vmm.h) must reject it. If this test doesn't even
       print its result, the kernel crashed instead of returning -1. */
    {
        int ret = nos_write(1, (const char *)0x1000, 4);
        if (ret == -NOS_EFAULT)
            st_pass("invalid pointer into kernel-only region (0x1000) rejected by syscall");
        else
            st_fail("invalid pointer into kernel-only region (0x1000) rejected by syscall",
                     "syscall did not return -EFAULT");
    }

    /* 7. PCI: enumeration should have found at least one device (every
       real or emulated x86 machine has at least a host bridge on
       bus 0). */
    {
        int count = nos_pci_list();
        if (count >= 1)
            st_pass("PCI enumeration found at least 1 device");
        else
            st_fail("PCI enumeration found at least 1 device", "device count == 0");
    }

    /* 7b. PCI: a SPECIFIC, stable device — the Intel 440FX host bridge
       (vendor 0x8086, device 0x1237) that QEMU's default "pc" machine
       always has, and that already shows up in the boot log.

       This test only holds on QEMU's `-machine pc`. Phase 25 (AHCI) did not
       switch the harness to q35: the AHCI controller is added to the pc
       machine, so the check keeps passing. Under `-machine q35` the host
       bridge is a different chip (Intel 82G33, 8086:29c0) and this check
       fails by design; the generic ">= 1 device" test above stays valid.
       On real hardware (no hypervisor bit in CPUID) there is no 440FX to
       find, so the check is skipped there instead of failing. */
    {
        if (nos_pci_find(0x8086, 0x1237))
            st_pass("PCI: Intel 440FX host bridge (8086:1237) present [QEMU -machine pc only]");
        else if (!st_under_hypervisor())
            st_skip("PCI: Intel 440FX host bridge (8086:1237) present [QEMU -machine pc only]",
                    "real hardware, not a QEMU -machine pc");
        else
            st_fail("PCI: Intel 440FX host bridge (8086:1237) present [QEMU -machine pc only]",
                     "not found (expected if QEMU does not run -machine pc, e.g. -machine q35)");
    }

    /* 8-11. Phase 15: FAT16 subdirectories. Everything below runs on
       one disposable test directory, named so it can't collide with
       anything a real user created (same convention as st_root.txt
       above). dir_ok gates the later steps the same way file_ok does
       for the file tests: if mkdir/cd itself fails, there's no point
       attempting anything that depends on it.

       IMPORTANT — 8.3 collisions: FAT16 truncates a name to 8 base
       characters + a 3-character extension, case-insensitively. Every
       filename here (and st_root.txt above) MUST have a distinct 8.3
       encoding from every other one used anywhere in this test suite
       — "selftest_root.txt"/"selftest_sub.txt"/"selftest_mark.txt"
       would all collide on the identical packed name "SELFTESTTXT"
       (same first 8 chars "selftest", same "txt" extension), which
       previously caused test 11 to see an unrelated ROOT-level file
       as a false "leak" of a subdirectory file — not an actual
       directory-scoping bug, dir_lookup() correctly scopes by
       dir_cluster; the two files just happened to share one 8.3
       identity. Kept short and distinct here specifically to avoid
       repeating that mistake. */
    {
        const char *dname     = "selftest_dir";
        const char *subfname  = "st_sub.txt";
        const char *subcontent = "BooleOS selftest subdir data 5678\n";
        unsigned int subclen  = strlen(subcontent);
        const char *markname  = "st_mark.txt";
        int dir_ok = 1;

        /* 8. mkdir */
        if (nos_mkdir(dname) != 0) {
            st_fail_disk("mkdir (selftest_dir)", "nos_mkdir() returned nonzero (no disk?)");
            dir_ok = 0;
        } else {
            st_pass("mkdir (selftest_dir)");
        }

        /* cd into it — gates every step below, same as dir_ok itself */
        if (dir_ok && nos_chdir(dname) != 0) {
            st_fail_disk("cd into selftest_dir", "nos_chdir() returned nonzero right after a successful mkdir");
            dir_ok = 0;
        }

        /* 9. create + write + read roundtrip INSIDE the subdirectory —
           the exact scenario that exposed the exec()-doesn't-inherit-
           cwd bug during this phase's own manual test (there it was
           edit's process losing the cwd across exec(); here, this
           process never execs, so this specifically checks the FAT16/
           vfs side: that a relative create/write/read all land inside
           selftest_dir, not silently at the root). */
        if (!dir_ok) {
            st_fail_disk("file write/read roundtrip inside selftest_dir", "skipped: mkdir/cd already failed");
        } else {
            int ok = 1;
            int fd = nos_create(subfname);
            if (fd < 0) { st_fail_disk("file write/read roundtrip inside selftest_dir", "nos_create() failed"); ok = 0; }
            if (ok) nos_close(fd);

            int wfd = ok ? nos_open(subfname) : -1;
            if (ok && wfd < 0) { st_fail_disk("file write/read roundtrip inside selftest_dir", "nos_open() for write failed"); ok = 0; }
            if (ok && nos_write_file(wfd, subcontent, subclen) != 0) {
                st_fail_disk("file write/read roundtrip inside selftest_dir", "nos_write_file() failed");
                ok = 0;
            }
            if (wfd >= 0) nos_close(wfd);

            if (ok) {
                int rfd = nos_open(subfname);
                char rbuf[64];
                memset(rbuf, 0, sizeof(rbuf));
                int n = (rfd >= 0) ? nos_read(rfd, rbuf, sizeof(rbuf) - 1) : -1;
                if (rfd >= 0) nos_close(rfd);

                if (rfd < 0 || n != (int)subclen || memcmp(rbuf, subcontent, subclen) != 0)
                    st_fail_disk("file write/read roundtrip inside selftest_dir",
                             "content read back does not match what was written");
                else
                    st_pass("file write/read roundtrip inside selftest_dir");
            }
        }

        /* 10. fork() while cwd == selftest_dir: the child creates a
           marker file via a RELATIVE path with no cd of its own — it
           only ends up inside selftest_dir if process_fork() actually
           copied cwd_cluster from the parent. The parent (still in
           selftest_dir) then opens that same relative name: finding it
           proves the child wrote to the same directory, i.e. that the
           inherited cwd matched. This is deliberately done in-process
           here (a real fork(), not exec()) rather than duplicating
           forktest.c's exec()-based marker-file approach — fork()'s
           cwd inheritance was never the bug this phase found (only
           exec()'s was; see docs/scheduler.md), but it's cheap to keep
           covered by an actual regression test here rather than only
           by forktest.c's separate, exec-launched check. */
        if (!dir_ok) {
            st_fail_disk("fork() child inherits cwd_cluster", "skipped: mkdir/cd already failed");
        } else {
            int fret = nos_fork();
            if (fret == 0) {
                int mfd = nos_create(markname);
                if (mfd >= 0) nos_close(mfd);
                nos_exit(0);
            } else if (fret > 0) {
                nos_wait(fret);
                int mfd2 = nos_open(markname);
                if (mfd2 >= 0) {
                    nos_close(mfd2);
                    st_pass("fork() child inherits cwd_cluster (marker created by child found in selftest_dir)");
                } else {
                    st_fail_disk("fork() child inherits cwd_cluster",
                             "marker file not found in selftest_dir after the child exited");
                }
            } else {
                st_fail_disk("fork() child inherits cwd_cluster", "fork() returned a negative value");
            }
        }

        /* 11. cd back to the root and confirm NEITHER file created
           above leaked out of selftest_dir — this is the exact
           observable symptom the manual test caught (a file written
           inside a subdirectory showing up at the root instead). Both
           nos_open() calls are expected to FAIL (-1) here: there's no
           parsed-directory-listing syscall to check against (SYS_READDIR
           only prints via VGA), so "can't be opened by this name at the
           root" is the next best observable proof of isolation. */
        if (!dir_ok) {
            st_fail_disk("subdirectory files do not leak into the root", "skipped: mkdir/cd already failed");
        } else if (nos_chdir("..") != 0) {
            st_fail_disk("subdirectory files do not leak into the root", "nos_chdir(\"..\") back to the root failed");
        } else {
            int leaked_sub  = (nos_open(subfname) >= 0);
            int leaked_mark = (nos_open(markname) >= 0);
            if (leaked_sub || leaked_mark)
                st_fail_disk("subdirectory files do not leak into the root",
                         "a file created inside selftest_dir was openable by name at the root");
            else
                st_pass("subdirectory files do not leak into the root");
        }
    }

    /* 13-14. Pipes (Phase 16): nos_pipe() gives BOTH ends to this same
       process, so the basic mechanics — write/read roundtrip and the
       symmetric EOF-on-writer-close protocol — are fully testable
       here without fork()/SYS_EXEC_PIPE. A real two-process pipeline
       genuinely needs a second, independent process on the other end
       (that's the whole point of SYS_EXEC_PIPE), so it isn't
       something a single-process automated test can meaningfully
       substitute for — see docs/pipes.md's "forktest | cat" manual
       walkthrough for that coverage instead. */
    {
        int fds[2];
        int pipe_ok = (nos_pipe(fds) == 0);
        if (!pipe_ok) st_fail("pipe write/read roundtrip", "nos_pipe() failed");

        /* 13. write known content, read it back from the other end */
        if (pipe_ok) {
            const char *msg = "hello through the pipe";
            unsigned int mlen = strlen(msg);
            if (nos_write(fds[1], msg, mlen) != (int)mlen) {
                st_fail("pipe write/read roundtrip", "nos_write() to the write end failed");
                pipe_ok = 0;
            } else {
                char rbuf[64];
                memset(rbuf, 0, sizeof(rbuf));
                int n = nos_read(fds[0], rbuf, sizeof(rbuf) - 1);
                if (n != (int)mlen || memcmp(rbuf, msg, mlen) != 0)
                    st_fail("pipe write/read roundtrip", "content read back does not match what was written");
                else
                    st_pass("pipe write/read roundtrip");
            }
        }

        /* 14. EOF: once the write end is closed (the LAST write
           reference — this process never forked or dup'd it), a read
           on the now-permanently-empty read end must return 0
           immediately instead of blocking forever. This is the same
           symmetric-close protocol docs/pipes.md describes
           (pipe_release_write() waking a blocked reader), just
           observed here on an already-empty pipe rather than caught
           mid-block. */
        if (!pipe_ok) {
            st_fail("pipe read returns EOF after writer closes", "skipped: pipe setup already failed");
        } else {
            nos_close(fds[1]);
            char eofbuf[8];
            int n = nos_read(fds[0], eofbuf, sizeof(eofbuf));
            if (n != 0)
                st_fail("pipe read returns EOF after writer closes", "read() did not return 0 after the write end closed");
            else
                st_pass("pipe read returns EOF after writer closes");
            nos_close(fds[0]);
        }
    }

    /* 15. Stream writes accumulate (Phase 17-C regression). SYS_WRITE
       stages a write in 128-byte chunks, and each chunk used to replace
       the WHOLE file, so only the last chunk survived a write over 128
       bytes. This writes 2100 bytes as two nos_write() calls (600 + 1500:
       several chunks each, and the total crosses the first 2048-byte
       cluster so the chain has to grow), then reads everything back. */
    {
        static char wbuf[2100];
        static char rbuf[2100 + 16];   /* a little spare, to notice extra data */
        const unsigned int total = sizeof(wbuf);
        const unsigned int first = 600;
        const char *name = "st_big.txt";
        const char *why  = 0;

        for (unsigned int i = 0; i < total; i++)
            wbuf[i] = (char)('a' + (i * 7) % 26);

        int fd = nos_create(name);
        if (fd < 0)
            why = "nos_create() returned -1 (no disk?)";
        else if (nos_write_file(fd, "", 0) != 0)
            why = "could not truncate the file before writing";
        else if (nos_write(fd, wbuf, first) != (int)first)
            why = "first nos_write() (600 bytes) failed";
        else if (nos_write(fd, wbuf + first, total - first) != (int)(total - first))
            why = "second nos_write() (1500 bytes) failed";
        if (fd >= 0) nos_close(fd);

        if (why) {
            st_fail_disk("SYS_WRITE >128 bytes accumulates in a FAT16 file", why);
        } else {
            unsigned int got = 0;
            int rfd = nos_open(name);
            if (rfd >= 0) {
                for (;;) {
                    int r = nos_read(rfd, rbuf + got, (unsigned int)sizeof(rbuf) - got);
                    if (r <= 0) break;
                    got += (unsigned int)r;
                    if (got >= sizeof(rbuf)) break;
                }
                nos_close(rfd);
            }

            if (rfd < 0) {
                st_fail_disk("SYS_WRITE >128 bytes accumulates in a FAT16 file",
                         "could not reopen the file");
            } else if (got != total) {
                static char msg[64];
                char nbuf[16];
                const char *p1 = "read back ";
                const char *num = nos_uitoa(got, nbuf, sizeof(nbuf));
                const char *p2 = " of 2100 bytes";
                unsigned int at = 0;
                memcpy(msg + at, p1, strlen(p1));   at += strlen(p1);
                memcpy(msg + at, num, strlen(num)); at += strlen(num);
                memcpy(msg + at, p2, strlen(p2) + 1);
                st_fail_disk("SYS_WRITE >128 bytes accumulates in a FAT16 file", msg);
            } else if (memcmp(rbuf, wbuf, total) != 0) {
                st_fail_disk("SYS_WRITE >128 bytes accumulates in a FAT16 file",
                         "size is right but the content differs");
            } else {
                st_pass("SYS_WRITE >128 bytes accumulates in a FAT16 file");
            }
        }
    }

    /* 16. Two-process pipeline, automated (Phase 17-D). Until now
       "forktest | cat" was only ever run by hand in the shell; the pipe
       tests above use both ends inside ONE process. Here the two ends
       really belong to different processes:
           writer  = a fork()ed child (inherits the pipe fds via vfs_dup)
           reader  = "cat", launched with SYS_EXEC_PIPE, stdin <- pipe 1,
                     stdout -> pipe 2
           parent  = reads pipe 2 to EOF and compares with what the writer sent.
       EOF only arrives once EVERY copy of a write end is closed, so each
       process closes what it doesn't use (this is the same discipline
       docs/pipes.md describes for the shell). */
    {
        const char *tname = "two-process pipe (fork writer -> exec cat -> parent)";
        const char *msg   = "BooleOS two-process pipe test 4242\n";
        unsigned int mlen = strlen(msg);
        int p1[2] = { -1, -1 }, p2[2] = { -1, -1 };
        int wpid = -1, cpid = -1;
        const char *why = 0;

        if (nos_pipe(p1) != 0) {
            why = "nos_pipe() #1 failed";
        } else if (nos_pipe(p2) != 0) {
            why = "nos_pipe() #2 failed";
            nos_close(p1[0]); nos_close(p1[1]);
        } else {
            wpid = nos_fork();
            if (wpid == 0) {
                /* writer child: keep only p1's write end */
                nos_close(p1[0]); nos_close(p2[0]); nos_close(p2[1]);
                nos_write(p1[1], msg, mlen);
                nos_close(p1[1]);
                nos_exit(0);
            }
            if (wpid < 0) {
                why = "fork() for the writer failed";
            } else {
                cpid = nos_exec_pipe("cat", p1[0], p2[1]);
                if (cpid < 0) why = "nos_exec_pipe(\"cat\") failed";
            }
            /* the parent's own copies must go before reading to EOF */
            nos_close(p1[0]); nos_close(p1[1]); nos_close(p2[1]);

            if (!why) {
                static char rbuf[128];
                unsigned int got = 0;
                memset(rbuf, 0, sizeof(rbuf));
                for (;;) {
                    int r = nos_read(p2[0], rbuf + got, (unsigned)sizeof(rbuf) - 1 - got);
                    if (r <= 0) break;   /* 0 = EOF: writer and cat are both done */
                    got += (unsigned int)r;
                    if (got >= sizeof(rbuf) - 1) break;
                }
                if (got != mlen || memcmp(rbuf, msg, mlen) != 0)
                    why = "data read from the pipeline output differs from what the writer sent";
            }
            nos_close(p2[0]);
            if (wpid > 0) nos_wait(wpid);
            if (cpid > 0) nos_wait(cpid);
        }

        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 17. waitpid with several children (Phase 17-D). fork() three
       children; child i yields a DIFFERENT number of times (child 0 the
       longest) so they finish in the opposite order to how they were
       forked, then reports "C<i>:<its own pid>" through its own pipe.
       The parent waits for the SLOWEST child first, then the others, and
       for each specific pid checks that (a) the pid is really gone
       afterwards (SYS_KILL on it fails), and (b) the result read from
       THAT child's pipe is the one built from THAT pid — not just "all
       three ended". (There is no exit-code syscall yet, hence a pipe.) */
    {
        enum { NCH = 3 };
        const char *tname = "waitpid with 3 children: each pid collected with its own result";
        int pfd[NCH][2];
        int cpid[NCH];
        const char *why = 0;
        int i, j, forked = 0;

        for (i = 0; i < NCH; i++) { pfd[i][0] = pfd[i][1] = -1; cpid[i] = -1; }

        for (i = 0; i < NCH && !why; i++)
            if (nos_pipe(pfd[i]) != 0) why = "nos_pipe() failed";

        for (i = 0; i < NCH && !why; i++) {
            int r = nos_fork();
            if (r == 0) {
                char m[32];
                unsigned int ml = st_child_result(m, (unsigned)i, nos_getpid());
                for (j = 0; j < NCH; j++) {
                    nos_close(pfd[j][0]);
                    if (j != i) nos_close(pfd[j][1]);
                }
                for (j = 0; j < (NCH - i) * 3; j++) nos_yield();
                nos_write(pfd[i][1], m, ml);
                nos_close(pfd[i][1]);
                nos_exit(0);
            }
            if (r < 0) { why = "fork() failed"; break; }
            cpid[i] = r;
            forked++;
        }

        /* the parent's write ends are never used */
        for (i = 0; i < NCH; i++) if (pfd[i][1] >= 0) nos_close(pfd[i][1]);

        if (!why) {
            static const int order[NCH] = { 0, 2, 1 };   /* slowest child first */
            for (j = 0; j < NCH && !why; j++) {
                int k = order[j];
                char want[32], got[32];
                unsigned int wl = st_child_result(want, (unsigned)k, (unsigned)cpid[k]);
                nos_wait(cpid[k]);
                if (nos_kill((uint32_t)cpid[k]) >= 0) {
                    why = "a pid is still alive after nos_wait() returned for it";
                    break;
                }
                memset(got, 0, sizeof(got));
                int n = nos_read(pfd[k][0], got, sizeof(got) - 1);
                if (n != (int)wl || memcmp(got, want, wl) != 0)
                    why = "a child's result does not match its own pid";
            }
        }

        for (i = 0; i < NCH; i++) if (pfd[i][0] >= 0) nos_close(pfd[i][0]);
        if (why) {   /* don't leave children behind on failure */
            for (i = 0; i < forked; i++) nos_wait(cpid[i]);
            st_fail(tname, why);
        } else {
            st_pass(tname);
        }
    }

    /* 18. mkdir/cd three levels deep (Phase 17-D): /st_d1/st_d2/st_d3.
       Checks pwd after every step, a file created and read at the
       deepest level, that a multi-component path from the root resolves
       to it, and that "cd .." walks back up to "/" one level at a time.
       Directory names are 8.3-distinct from every other name here.
       Assumes the earlier tests left cwd at the root. */
    {
        const char *tname   = "mkdir/cd 3 levels deep, file at the bottom, cd .. back to /";
        const char *content = "BooleOS selftest deep data 9012\n";
        unsigned int clen   = strlen(content);
        const char *why     = 0;
        int depth = 0;   /* successful cd's below the root, for cleanup */

        static const char *dirs[3]  = { "st_d1", "st_d2", "st_d3" };
        static const char *paths[4] = { "/", "/st_d1", "/st_d1/st_d2", "/st_d1/st_d2/st_d3" };

        if (!st_cwd_is("/")) why = "cwd is not the root before the test starts";

        for (int i = 0; i < 3 && !why; i++) {
            if (nos_mkdir(dirs[i]) != 0)      why = "nos_mkdir() failed";
            else if (nos_chdir(dirs[i]) != 0) why = "nos_chdir() into the new directory failed";
            else {
                depth++;
                if (!st_cwd_is(paths[i + 1])) why = "pwd is wrong after cd into a level";
            }
        }

        if (!why) {
            int fd = nos_create("st_deep.txt");
            if (fd < 0) why = "nos_create() at the deepest level failed";
            else {
                nos_close(fd);
                int wfd = nos_open("st_deep.txt");
                if (wfd < 0 || nos_write_file(wfd, content, clen) != 0)
                    why = "writing the file at the deepest level failed";
                if (wfd >= 0) nos_close(wfd);
            }
        }
        if (!why) {
            char rbuf[64];
            memset(rbuf, 0, sizeof(rbuf));
            int rfd = nos_open("st_deep.txt");
            int n = (rfd >= 0) ? nos_read(rfd, rbuf, sizeof(rbuf) - 1) : -1;
            if (rfd >= 0) nos_close(rfd);
            if (n != (int)clen || memcmp(rbuf, content, clen) != 0)
                why = "content read back at the deepest level does not match";
        }

        while (depth > 0) {   /* also the failure-path cleanup: always end at the root */
            if (nos_chdir("..") != 0) { if (!why) why = "nos_chdir(\"..\") failed"; break; }
            depth--;
            if (!why && !st_cwd_is(paths[depth])) why = "pwd is wrong after cd ..";
        }

        if (!why) {   /* from the root, by a multi-component relative path */
            char rbuf[64];
            memset(rbuf, 0, sizeof(rbuf));
            int rfd = nos_open("st_d1/st_d2/st_d3/st_deep.txt");
            int n = (rfd >= 0) ? nos_read(rfd, rbuf, sizeof(rbuf) - 1) : -1;
            if (rfd >= 0) nos_close(rfd);
            if (n != (int)clen || memcmp(rbuf, content, clen) != 0)
                why = "the file is not reachable by its 3-component path from the root";
            else if (nos_open("st_deep.txt") >= 0)
                why = "the deep file leaked into the root";
        }

        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 19. exec() from FAT16 (Phase 19). Until now exec() only loaded programs
       from the ramfs baked into the ISO. Here the ramfs program "cat" is
       COPIED to a FAT16 file (st_cat.bapp) and then launched from there with
       SYS_EXEC_PIPE, stdin <- pipe 1, stdout -> pipe 2: the parent feeds a
       known string in and checks the same string comes back. That proves the
       whole path: exec()'s lookup finds a program that exists only on disk,
       reads it from disk by its directory-entry size, loads it and runs it.
       Runs from the root (test 18 leaves cwd there). */
    {
        const char *tname = "exec() runs a program that exists only on FAT16";
        const char *msg   = "BooleOS exec-from-FAT16 test 7431\n";
        unsigned int mlen = strlen(msg);
        static char chunk[512];
        const char *why = 0;

        int src = nos_open("cat");                   /* ramfs */
        int dst = nos_create("st_cat.bapp");          /* FAT16 */
        if (src < 0)      why = "could not open the ramfs program \"cat\"";
        else if (dst < 0) why = "could not create st_cat.bapp on FAT16 (no disk?)";
        else if (nos_write_file(dst, "", 0) != 0) why = "could not truncate st_cat.bapp";
        else {
            for (;;) {
                int r = nos_read(src, chunk, sizeof(chunk));
                if (r < 0) { why = "reading the ramfs program failed"; break; }
                if (r == 0) break;
                if (nos_write(dst, chunk, (unsigned)r) != r) { why = "writing st_cat.bapp failed"; break; }
            }
        }
        if (src >= 0) nos_close(src);
        if (dst >= 0) nos_close(dst);

        if (!why) {
            int p1[2] = { -1, -1 }, p2[2] = { -1, -1 };
            if (nos_pipe(p1) != 0) {
                why = "nos_pipe() #1 failed";
            } else if (nos_pipe(p2) != 0) {
                why = "nos_pipe() #2 failed";
                nos_close(p1[0]); nos_close(p1[1]);
            } else {
                int pid = nos_exec_pipe("st_cat.bapp", p1[0], p2[1]);
                if (pid < 0) why = "exec of st_cat.bapp (FAT16) failed";
                else if (nos_write(p1[1], msg, mlen) != (int)mlen) why = "writing to the program's stdin failed";
                nos_close(p1[0]); nos_close(p1[1]); nos_close(p2[1]);

                if (!why) {
                    static char rbuf[128];
                    unsigned int got = 0;
                    memset(rbuf, 0, sizeof(rbuf));
                    for (;;) {
                        int r = nos_read(p2[0], rbuf + got, (unsigned)sizeof(rbuf) - 1 - got);
                        if (r <= 0) break;
                        got += (unsigned int)r;
                        if (got >= sizeof(rbuf) - 1) break;
                    }
                    if (got != mlen || memcmp(rbuf, msg, mlen) != 0)
                        why = "the FAT16 program's output differs from its input";
                }
                nos_close(p2[0]);
                if (pid > 0) nos_wait(pid);
            }
        }

        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 20. exec() refuses malformed programs on FAT16 (Phase 19). A disk file
       is not trusted: a file that isn't an ELF at all, and a real ELF cut
       short so its program headers point past the end, must both be rejected
       (nos_exec() returns -1) — not crash the kernel, not run. */
    {
        const char *tname = "exec() rejects a FAT16 file that is not a valid program";
        static char hdr[512];
        const char *why = 0;

        /* (a) garbage: 100 bytes of a repeated pattern */
        int gf = nos_create("st_bad.bin");
        if (gf < 0 || nos_write_file(gf, "", 0) != 0) why = "could not create st_bad.bin";
        else {
            for (unsigned i = 0; i < 100; i++) hdr[i] = (char)('A' + (i % 26));
            if (nos_write(gf, hdr, 100) != 100) why = "could not write st_bad.bin";
        }
        if (gf >= 0) nos_close(gf);
        if (!why && nos_exec("st_bad.bin", 0) >= 0) why = "a garbage file was accepted by exec()";

        /* (b) the first 100 bytes of a real ELF: valid header, program
           headers pointing past the end of the file */
        int src = nos_open("cat");
        int tf  = nos_create("st_trunc.bapp");
        if (!why && (src < 0 || tf < 0 || nos_write_file(tf, "", 0) != 0))
            why = "could not create st_trunc.bapp";
        if (!why) {
            int r = nos_read(src, hdr, 100);
            if (r != 100 || nos_write(tf, hdr, 100) != 100) why = "could not write st_trunc.bapp";
        }
        if (src >= 0) nos_close(src);
        if (tf >= 0)  nos_close(tf);
        if (!why && nos_exec("st_trunc.bapp", 0) >= 0) why = "a truncated ELF was accepted by exec()";

        /* (c) a name that does not exist anywhere */
        if (!why && nos_exec("st_nothere.bapp", 0) >= 0) why = "a missing program was reported as launched";

        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 21. The printf family in libnos (Phase 19): snprintf/sprintf with the
       required conversions, run on the real i386 target (the same code was
       also compared with a host libc over ~9000 formats). Covers %d %u %x %X
       %s %c %%, width/zero-pad/left-justify, precision, negative numbers and
       INT_MIN, a NULL string, bounded truncation with the C99 return value,
       and sprintf. */
    {
        const char *tname = "printf family: %d %u %x %s %c %% and snprintf truncation";
        const char *why = 0;
        static char b[64];

        snprintf(b, sizeof(b), "%d|%u|%x|%X|%c|%s|%%", -42, 42u, 255u, 255u, 'Z', "str");
        if (strcmp(b, "-42|42|ff|FF|Z|str|%") != 0) why = "basic conversions wrong";

        if (!why) {
            snprintf(b, sizeof(b), "[%5d][%-5d][%05d][%+d][%.3d]", 42, 42, 42, 42, 7);
            if (strcmp(b, "[   42][42   ][00042][+42][007]") != 0) why = "width/flags/precision wrong";
        }
        if (!why) {
            snprintf(b, sizeof(b), "%d %d %u %x", 0, -2147483647 - 1, 4294967295u, 0xDEADBEEFu);
            if (strcmp(b, "0 -2147483648 4294967295 deadbeef") != 0) why = "extreme values wrong";
        }
        if (!why) {
            snprintf(b, sizeof(b), "[%s][%.2s][%6s][%-6s]", "abc", "abc", "abc", "abc");
            if (strcmp(b, "[abc][ab][   abc][abc   ]") != 0) why = "%s width/precision wrong";
        }
        if (!why) {
            snprintf(b, sizeof(b), "%s", (const char *)0);
            if (strcmp(b, "(null)") != 0) why = "NULL %s wrong";
        }
        if (!why) {
            char small[8];
            int r = snprintf(small, sizeof(small), "%s", "0123456789");
            if (r != 10 || strcmp(small, "0123456") != 0) why = "snprintf truncation/return value wrong";
        }
        if (!why) {
            int r = sprintf(b, "%d-%s", 7, "x");
            if (r != 3 || strcmp(b, "7-x") != 0) why = "sprintf wrong";
        }

        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 22. Copy-on-write fork() (Phase 21): after fork() both processes map
       the same frame (refcount 2) and the first write by either side copies
       it (refcount back to 1 on each side). Two rounds, the order forced
       with pipes: the child writes first, then the parent writes first.
       Neither write may show up in the other process. The child always
       waits for "start" so the parent can see the refcount at 2 first. */
    {
        const char *tname = "copy-on-write fork: writes stay private (child first, then parent first)";
        const char *why = 0;
        int round;
        for (round = 0; round < 2 && !why; round++) {
            int up[2], down[2];   /* up: child -> parent, down: parent -> child */
            char c, res;
            g_cow_page[0] = 'A';
            if (nos_pipe(up) < 0) { why = "pipe() failed"; break; }
            if (nos_pipe(down) < 0) {
                nos_close(up[0]); nos_close(up[1]);
                why = "pipe() failed";
                break;
            }
            int pid = nos_fork();
            if (pid == 0) {
                res = 'y';
                st_read_n(down[0], &c, 1);                   /* start */
                if (round == 0) {
                    g_cow_page[0] = 'C';                     /* child first */
                    nos_write(up[1], "w", 1);
                    st_read_n(down[0], &c, 1);               /* the parent has written */
                    if (g_cow_page[0] != 'C') res = 'n';
                } else {
                    if (g_cow_page[0] != 'A') res = 'n';     /* the parent wrote first */
                    g_cow_page[0] = 'C';
                    if (g_cow_page[0] != 'C') res = 'n';
                }
                nos_write(up[1], &res, 1);
                nos_exit(0);
            }
            if (pid < 0) {
                why = "fork() failed";
            } else {
                if (st_pageref(g_cow_page) != 2) why = "refcount is not 2 right after fork()";
                if (round == 0) {
                    nos_write(down[1], "s", 1);
                    st_read_n(up[0], &c, 1);                 /* the child has written */
                    if (!why && g_cow_page[0] != 'A') why = "the child's write leaked into the parent";
                    if (!why && st_pageref(g_cow_page) != 1) why = "refcount is not 1 after the child copied";
                    g_cow_page[0] = 'P';
                    nos_write(down[1], "g", 1);
                } else {
                    g_cow_page[0] = 'P';                     /* parent first */
                    if (!why && st_pageref(g_cow_page) != 1) why = "refcount is not 1 after the parent copied";
                    nos_write(down[1], "s", 1);
                }
                res = 'n';
                if (st_read_n(up[0], &res, 1) < 0 && !why) why = "no answer from the child";
                if (!why && res != 'y') why = "the parent's write leaked into the child";
                if (!why && g_cow_page[0] != 'P') why = "the parent lost its own write";
                nos_wait(pid);
            }
            nos_close(up[0]); nos_close(up[1]); nos_close(down[0]); nos_close(down[1]);
        }
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 23. Three generations (this process -> middle -> youngest) share one
       page: the refcount must be 3 while all three hold it, drop to 2 when
       the youngest exits WITHOUT writing, and to 1 when the middle one
       exits too; the page must survive both exits with its content. */
    {
        const char *tname = "copy-on-write fork: 3 generations, refcount follows the live holders";
        const char *why = 0;
        int rep[2], rel[2];   /* rep: reports to this process; rel: release */
        char m[2], c;
        g_cow_page[0] = 'G';
        if (st_pageref(g_cow_page) != 1) why = "page not private before the test";
        if (!why && nos_pipe(rep) < 0) why = "pipe() failed";
        if (!why && nos_pipe(rel) < 0) {
            nos_close(rep[0]); nos_close(rep[1]);
            why = "pipe() failed";
        }
        if (!why) {
            int ppid = nos_fork();
            if (ppid == 0) {
                int cpid = nos_fork();
                if (cpid == 0) {
                    m[0] = 'C'; m[1] = (char)('0' + st_pageref(g_cow_page));
                    nos_write(rep[1], m, 2);
                    st_read_n(rel[0], &c, 1);            /* exits without writing */
                    nos_exit(0);
                }
                m[0] = 'P'; m[1] = cpid > 0 ? (char)('0' + st_pageref(g_cow_page)) : 'x';
                nos_write(rep[1], m, 2);
                if (cpid > 0) nos_wait(cpid);
                m[0] = 'Q'; m[1] = (char)('0' + st_pageref(g_cow_page));
                if (g_cow_page[0] != 'G') m[1] = 'x';
                nos_write(rep[1], m, 2);
                st_read_n(rel[0], &c, 1);
                nos_exit(0);
            }
            if (ppid < 0) {
                why = "fork() failed";
            } else {
                int i;
                for (i = 0; i < 2 && !why; i++) {
                    if (st_read_n(rep[0], m, 2) < 0)     why = "no report from a descendant";
                    else if (m[0] != 'C' && m[0] != 'P') why = "unexpected report";
                    else if (m[1] != '3')                why = "refcount is not 3 with 3 holders";
                }
                if (!why && st_pageref(g_cow_page) != 3) why = "refcount is not 3 in the oldest process";
                nos_write(rel[1], "1", 1);               /* the youngest exits */
                if (!why && st_read_n(rep[0], m, 2) < 0) why = "no report from the middle process";
                if (!why && (m[0] != 'Q' || m[1] != '2'))
                    why = "refcount is not 2 after the youngest exited (or the page changed)";
                if (!why && st_pageref(g_cow_page) != 2) why = "refcount is not 2 in the oldest process";
                nos_write(rel[1], "2", 1);               /* the middle one exits */
                nos_wait(ppid);
                if (!why && st_pageref(g_cow_page) != 1) why = "refcount is not 1 after both exited";
                if (!why && g_cow_page[0] != 'G')        why = "the page lost its content";
                g_cow_page[0] = 'H';
                if (!why && (g_cow_page[0] != 'H' || st_pageref(g_cow_page) != 1))
                    why = "the last holder could not write its page";
            }
            nos_close(rep[0]); nos_close(rep[1]); nos_close(rel[0]); nos_close(rel[1]);
        }
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 24. Copy-on-write under preemption: four children, forked one after
       another while the earlier ones are already running, each rewrite
       every 64th byte of 4 shared pages for ~300 ms (many timer ticks),
       while this process rewrites its own copy between forks. Each child
       must end with only its own bytes plus the untouched bytes it
       inherited; this process must end with its own content and a
       refcount of 1 on every page (no reference lost or left behind). */
    {
        const char *tname = "copy-on-write fork under preemption: 4 children rewrite 4 shared pages";
        const char *why = 0;
        int rep[2], i, p, k, forked = 0, have_pipe = 0;
        int pids[4];
        for (p = 0; p < 4; p++) for (k = 0; k < 4096; k++) g_cow_multi[p][k] = 'p';
        if (nos_pipe(rep) < 0) why = "pipe() failed";
        else have_pipe = 1;
        for (i = 0; i < 4 && !why; i++) {
            int r = nos_fork();
            if (r == 0) {
                char id = (char)('0' + i), res = 'y';
                uint32_t end = st_ticks() + 30;
                do {
                    for (p = 0; p < 4; p++)
                        for (k = 0; k < 4096; k += 64) g_cow_multi[p][k] = id;
                } while (st_ticks() < end);
                for (p = 0; p < 4; p++) {
                    for (k = 0; k < 4096; k++) {
                        char want = (k % 64 == 0) ? id : 'p';
                        if (g_cow_multi[p][k] != want) res = 'n';
                    }
                }
                char out[2] = { id, res };
                nos_write(rep[1], out, 2);
                nos_exit(0);
            }
            if (r < 0) { why = "fork() failed"; break; }
            pids[forked++] = r;
            for (p = 0; p < 4; p++)
                for (k = 0; k < 4096; k += 64) g_cow_multi[p][k] = 'p';
        }
        if (!why) {
            int seen = 0;
            char out[2];
            for (i = 0; i < forked && !why; i++) {
                if (st_read_n(rep[0], out, 2) < 0)  why = "no report from a child";
                else if (out[0] < '0' || out[0] > '3') why = "unexpected report";
                else if (out[1] != 'y')             why = "a child saw another process's writes";
                else seen |= 1 << (out[0] - '0');
            }
            if (!why && seen != 0xF) why = "a child reported twice or not at all";
        }
        for (i = 0; i < forked; i++) nos_wait(pids[i]);
        for (p = 0; p < 4 && !why; p++) {
            for (k = 0; k < 4096; k++) {
                if (g_cow_multi[p][k] != 'p') { why = "a child's write leaked into the parent"; break; }
            }
            if (!why && st_pageref(g_cow_multi[p]) != 1) why = "a page's refcount is not 1 after all children exited";
        }
        if (have_pipe) { nos_close(rep[0]); nos_close(rep[1]); }
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 25. unlink() of an ordinary file (Phase 22): the file is gone
       afterwards, a second unlink of the same name fails, and creating the
       name again gives a fresh, empty file (not the old data). Runs from the
       root, like every test from 18 on. */
    {
        const char *tname = "unlink() deletes a file; a second unlink of it fails";
        const char *why = 0;

        if (st_make_file("st_unl.txt", "BooleOS selftest unlink data 3141\n") != 0)
            why = "could not create st_unl.txt (no disk?)";
        else if (nos_unlink("st_unl.txt") != 0)
            why = "nos_unlink() returned nonzero on an existing, closed file";
        else if (st_file_exists("st_unl.txt"))
            why = "the file can still be opened after unlink()";
        else if (nos_unlink("st_unl.txt") >= 0)
            why = "a second unlink() of the same name did not fail";
        else {
            int fd = nos_create("st_unl.txt");
            char b[8];
            if (fd < 0) why = "could not create the name again after unlink()";
            else {
                if (nos_read(fd, b, sizeof(b)) != 0) why = "the re-created file is not empty";
                nos_close(fd);
                if (nos_unlink("st_unl.txt") != 0 && !why) why = "unlink() of the re-created file failed";
            }
        }

        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 26. unlink() refuses a file that is open (Phase 22). The open fd is
       this process's own; the check covers every live process the same
       way. After the close the same unlink() must succeed. */
    {
        const char *tname = "unlink() refuses an open file, then succeeds after close";
        const char *why = 0;
        int fd = -1;

        if (st_make_file("st_open.txt", "BooleOS selftest open-file data 2718\n") != 0)
            why = "could not create st_open.txt (no disk?)";
        else if ((fd = nos_open("st_open.txt")) < 0)
            why = "could not open st_open.txt";
        else if (nos_unlink("st_open.txt") >= 0)
            why = "unlink() of an open file did not fail";
        else if (!st_file_exists("st_open.txt"))
            why = "the refused unlink() deleted the file anyway";
        if (fd >= 0) nos_close(fd);
        if (!why && nos_unlink("st_open.txt") != 0) why = "unlink() after close failed";
        if (!why && st_file_exists("st_open.txt"))  why = "the file still exists after unlink()";

        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 27. rmdir() of an empty directory (Phase 22): cd into it fails
       afterwards, and a second rmdir fails. */
    {
        const char *tname = "rmdir() deletes an empty directory; a second rmdir of it fails";
        const char *why = 0;

        if (nos_mkdir("st_rmd") != 0)        why = "nos_mkdir(st_rmd) failed (no disk?)";
        else if (nos_rmdir("st_rmd") != 0)   why = "nos_rmdir() returned nonzero on an empty directory";
        else if (st_dir_exists("st_rmd"))    why = "cd into the directory still works after rmdir()";
        else if (nos_rmdir("st_rmd") >= 0)  why = "a second rmdir() of the same name did not fail";

        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 28. rmdir() refuses a directory that is not empty (Phase 22); once its
       only file is unlinked (by a path through the directory), rmdir()
       succeeds. */
    {
        const char *tname = "rmdir() refuses a non-empty directory, then succeeds once emptied";
        const char *why = 0;

        if (nos_mkdir("st_full") != 0)
            why = "nos_mkdir(st_full) failed (no disk?)";
        else if (st_make_file("st_full/st_in.txt", "BooleOS selftest inner data 1618\n") != 0)
            why = "could not create st_full/st_in.txt";
        else if (nos_rmdir("st_full") >= 0)
            why = "rmdir() of a non-empty directory did not fail";
        else if (!st_file_exists("st_full/st_in.txt"))
            why = "the refused rmdir() lost the file inside";
        else if (nos_unlink("st_full/st_in.txt") != 0)
            why = "unlink() of the file inside failed";
        else if (nos_rmdir("st_full") != 0)
            why = "rmdir() of the emptied directory failed";
        else if (st_dir_exists("st_full"))
            why = "the directory still exists after rmdir()";

        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 29. The wrong kind and the special names are refused (Phase 22):
       unlink() of a directory, rmdir() of a file, rmdir() of the root, "."
       and "..". Nothing may be deleted by any of them. */
    {
        const char *tname = "unlink()/rmdir() refuse the wrong kind, the root, \".\" and \"..\"";
        const char *why = 0;

        if (nos_mkdir("st_kind") != 0)                       why = "nos_mkdir(st_kind) failed (no disk?)";
        else if (st_make_file("st_kind.txt", "k\n") != 0)    why = "could not create st_kind.txt";
        else if (nos_unlink("st_kind") >= 0)                why = "unlink() of a directory did not fail";
        else if (nos_rmdir("st_kind.txt") >= 0)             why = "rmdir() of a file did not fail";
        else if (nos_rmdir("/") >= 0)                       why = "rmdir(\"/\") did not fail";
        else if (nos_rmdir(".") >= 0)                       why = "rmdir(\".\") did not fail";
        else if (nos_rmdir("..") >= 0)                      why = "rmdir(\"..\") did not fail";
        else if (!st_dir_exists("st_kind"))                  why = "st_kind was deleted by a refused call";
        else if (!st_file_exists("st_kind.txt"))             why = "st_kind.txt was deleted by a refused call";
        if (nos_unlink("st_kind.txt") != 0 && !why)          why = "cleanup: unlink(st_kind.txt) failed";
        if (nos_rmdir("st_kind") != 0 && !why)               why = "cleanup: rmdir(st_kind) failed";

        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 30. rmdir() refuses a directory that is another live process's cwd
       (Phase 22). A forked child cd's into st_cwd and waits; while it is
       alive rmdir() must fail. After it exits (and is reaped) the same
       rmdir() must succeed. The directory being this process's own cwd is
       refused the same way, checked with "../st_cwd" from inside it. */
    {
        const char *tname = "rmdir() refuses a directory that is a live process's cwd";
        const char *why = 0;
        int up[2] = { -1, -1 }, down[2] = { -1, -1 };
        char c = 'n';

        if (nos_mkdir("st_cwd") != 0)  why = "nos_mkdir(st_cwd) failed (no disk?)";
        else if (nos_pipe(up) != 0)    why = "pipe() failed";
        else if (nos_pipe(down) != 0)  why = "pipe() failed";

        if (!why) {
            int pid = nos_fork();
            if (pid == 0) {
                char r = (nos_chdir("st_cwd") == 0) ? 'y' : 'n';
                nos_write(up[1], &r, 1);
                st_read_n(down[0], &r, 1);               /* released */
                nos_exit(0);
            }
            if (pid < 0) {
                why = "fork() failed";
            } else {
                if (st_read_n(up[0], &c, 1) < 0 || c != 'y') why = "the child could not cd into st_cwd";
                else if (nos_rmdir("st_cwd") >= 0)          why = "rmdir() of another process's cwd did not fail";
                else if (!st_dir_exists("st_cwd"))           why = "the refused rmdir() deleted the directory anyway";
                nos_write(down[1], "x", 1);
                nos_wait(pid);
            }
        }
        if (!why) {
            if (nos_chdir("st_cwd") != 0)            why = "cd into st_cwd failed";
            else {
                if (nos_rmdir("../st_cwd") >= 0)    why = "rmdir() of this process's own cwd did not fail";
                if (nos_chdir("/") != 0 && !why)     why = "cd back to / failed";
            }
        }
        if (!why && nos_rmdir("st_cwd") != 0) why = "rmdir() failed after the child exited";

        if (up[0] >= 0)   { nos_close(up[0]);   nos_close(up[1]); }
        if (down[0] >= 0) { nos_close(down[0]); nos_close(down[1]); }
        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 31. Cleanup (Phase 22): delete every file and directory the suite
       created, deepest first, so the disk ends as it was. Also removes what
       an earlier failed run, or a run of a pre-Phase 22 selftest (which could
       not delete anything), left behind. A name that is already gone is
       fine; the test fails only if something still exists afterwards. The
       names of tests 25-30 are included in case one of them failed midway. */
    {
        const char *tname = "cleanup: every test file and directory deleted";
        static const char *files[] = {
            "st_root.txt", "st_big.txt", "st_cat.bapp", "st_bad.bin", "st_trunc.bapp",
            "selftest_dir/st_sub.txt", "selftest_dir/st_mark.txt",
            "st_d1/st_d2/st_d3/st_deep.txt",
            "st_unl.txt", "st_open.txt", "st_full/st_in.txt", "st_kind.txt",
        };
        static const char *dirs[] = {
            "selftest_dir", "st_d1/st_d2/st_d3", "st_d1/st_d2", "st_d1",
            "st_rmd", "st_full", "st_kind", "st_cwd",
        };
        const char *why = 0;
        unsigned int i;

        if (!st_cwd_is("/")) nos_chdir("/");
        for (i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
            nos_unlink(files[i]);
            if (!why && st_file_exists(files[i])) why = "a test file still exists";
        }
        for (i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
            nos_rmdir(dirs[i]);
            if (!why && st_dir_exists(dirs[i])) why = "a test directory still exists";
        }

        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 32. Concurrent console writers survive (0.22.1). Found while
       validating Phase 22: typing at the shell while `run selftest` kept
       printing garbled the screen, and in the worst case looked like a
       command running again by itself — traced to `vga_putchar()`/
       `vga_scroll()` mutating shared, unprotected state (`term_col`,
       `term_row`, the VGA buffer itself), so a preemption mid-write left it
       half-updated for whoever ran next. Fixed by running each of their
       whole bodies with interrupts off (`kernel/drivers/vga.c`).
       There is no syscall that reads back screen content, so this can't
       assert the screen looks right (see docs/testing.md for the manual
       check that does); what IS checkable through syscalls alone is the
       more serious failure mode the same bug could cause: a torn scroll
       let `term_row` run past `VGA_ROWS` before being clamped, which wrote
       past the mapped VGA buffer into unrelated physical memory. Four
       children write ~4000 bytes each (50+ screen-fuls, forcing many
       scrolls) at the same time this process does the same, all pushing
       the exact race that used to corrupt that shared state; a survival
       and clean-exit check is what's left once nothing can inspect the
       screen directly. */
    {
        const char *tname = "concurrent console writers don't corrupt kernel state (vga race, 0.22.1)";
        const char *why = 0;
        static char burst[512];
        for (unsigned int i = 0; i < sizeof(burst) - 1; i++)
            burst[i] = (char)('a' + (i % 26));
        burst[sizeof(burst) - 2] = '\n';
        burst[sizeof(burst) - 1] = '\0';
        unsigned int blen = strlen(burst);

        int pids[4];
        int forked = 0;
        for (int i = 0; i < 4 && !why; i++) {
            int r = nos_fork();
            if (r == 0) {
                for (int rep = 0; rep < 8; rep++)
                    nos_write(1, burst, blen);
                nos_exit(0);
            }
            if (r < 0) { why = "fork() failed"; break; }
            pids[forked++] = r;
        }
        /* this process races the children the same way the shell's echo
           used to race a background process's output */
        for (int rep = 0; rep < 8; rep++)
            nos_write(1, burst, blen);

        for (int i = 0; i < forked; i++) nos_wait(pids[i]);
        for (int i = 0; i < forked && !why; i++)
            if (nos_kill((uint32_t)pids[i]) >= 0)
                why = "a child is still alive after nos_wait() returned for it";

        /* the kernel itself must still be in one piece: a plain, unrelated
           syscall should still behave normally right after the storm */
        if (!why && nos_pci_list() < 1) why = "PCI enumeration broke after the console write storm";

        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 33. fork() + exit frees the whole address space (Phase 23-B).
       Before 23-B, process_exit() released the user pages but leaked the
       page directory and the page tables, 3-4 pages per process. Each of
       30 children writes a page shared copy-on-write with this process
       (so a private copy is made) and exits; after all of them are
       collected the free page count must be EXACTLY what it was before.
       Why an exact count is safe here: the only things that move it are
       page allocations by some process. The kernel heap stopped taking
       PMM pages at boot, pipes and fd tables are static, and the only
       other process alive is the shell, which allocates nothing while it
       waits for a key. This process's own copy-on-write breaks while a
       child is alive move one of its pages to a fresh frame, but the old
       frame is freed when the child exits, so the count still balances.
       Typing a command into the shell while this test runs WILL change
       the count; don't. */
    {
        const char *tname = "fork()+exit x30 returns every page to the PMM (23-B)";
        const char *why = 0;
        st_settle();
        uint32_t before = st_pmm_free();
        for (int i = 0; i < 30 && !why; i++) {
            int r = nos_fork();
            if (r == 0) {
                g_cow_page[0] = (char)i;     /* forces the copy-on-write copy */
                g_cow_page[4095] = (char)i;
                nos_exit(0);
            }
            if (r < 0) { why = "fork() failed"; break; }
            nos_wait(r);
        }
        st_settle();
        uint32_t after = st_pmm_free();
        if (why)                 st_fail(tname, why);
        else if (after != before) st_fail_pages(tname, before, after);
        else                     st_pass(tname);
    }

    /* 34. exec() + exit frees the whole address space (Phase 23-B). Same
       idea as 33 with 20 programs started by exec(): `cat` from the ramfs
       (no disk, no heap buffer), its stdin a pipe whose write end this
       process closes right away, so it reads EOF and exits at once. Each
       one has a directory, page tables, ELF and stack pages of its own,
       all of which must come back. Same exact-count reasoning as 33. */
    {
        const char *tname = "exec()+exit x20 returns every page to the PMM (23-B)";
        const char *why = 0;
        st_settle();
        uint32_t before = st_pmm_free();
        for (int i = 0; i < 20 && !why; i++) {
            int p[2] = { -1, -1 };
            if (nos_pipe(p) != 0) { why = "nos_pipe() failed"; break; }
            int pid = nos_exec_pipe("cat", p[0], -1);
            nos_close(p[0]);
            nos_close(p[1]);
            if (pid < 0) { why = "nos_exec_pipe(\"cat\") failed"; break; }
            nos_wait(pid);
        }
        st_settle();
        uint32_t after = st_pmm_free();
        if (why)                 st_fail(tname, why);
        else if (after != before) st_fail_pages(tname, before, after);
        else                     st_pass(tname);
    }

    /* 35. A 12 MB program (Phase 27). `bigmem` (user/bigmem.c, in the ramfs)
       has a 12 MB .bss: 3072 frames, most of them above the 8 MB that the
       identity map covers. It zero-checks, writes and reads back all of it
       and reports the free page count while it holds the memory; every page
       must come back after it exits (same exact-count reasoning as 33). */
    {
        const char *tname = "12 MB program: written, read back, every page returned (27)";
        const char *why = 0;
        static char line[64];
        st_settle();
        uint32_t before = st_pmm_free();
        uint32_t during = 0;
        int p[2] = { -1, -1 };
        if (nos_pipe(p) != 0) why = "nos_pipe() failed";
        int pid = why ? -1 : nos_exec_pipe("bigmem", -1, p[1]);
        if (p[1] >= 0) nos_close(p[1]);
        if (!why && pid < 0) why = "nos_exec_pipe(\"bigmem\") failed";
        if (!why) {
            int n = 0, r;
            while (n < (int)sizeof(line) - 1 && (r = nos_read(p[0], line + n, 1)) == 1 && line[n] != '\n')
                n++;
            line[n] = '\0';
            nos_wait(pid);
            if (memcmp(line, "bigmem: OK ", 11) != 0) why = line[0] ? line : "bigmem printed nothing";
            else during = st_parse_u32(line + 11);
        }
        if (p[0] >= 0) nos_close(p[0]);
        st_settle();
        uint32_t after = st_pmm_free();
        if (!why && (during == 0 || before < during || before - during < 3072))
            why = "the free page count did not drop by 3072 pages while bigmem ran";
        if (why)                  st_fail(tname, why);
        else if (after != before) st_fail_pages(tname, before, after);
        else                      st_pass(tname);
    }

    /* 36. 200 x fork()+exec()+exit (Phase 27). Each child forks off this
       process, starts `cat` (stdin a closed pipe, so it exits at once),
       waits for it and exits. Free pages must be exactly what they were
       (33's reasoning); the kernel heap may differ by at most 256 bytes. */
    {
        const char *tname = "fork()+exec()+exit x200 leaks no page and no heap (27)";
        const char *why = 0;
        uint32_t pmm0 = 0, heap0 = 0, np0 = 0, pmm1 = 0, heap1 = 0, np1 = 0;
        st_settle();
        st_meminfo(&pmm0, &heap0, &np0);
        for (int i = 0; i < 200 && !why; i++) {
            int r = nos_fork();
            if (r == 0) {
                int q[2] = { -1, -1 };
                if (nos_pipe(q) != 0) nos_exit(1);
                int c = nos_exec_pipe("cat", q[0], -1);
                nos_close(q[0]);
                nos_close(q[1]);
                if (c > 0) nos_wait(c);
                nos_exit(0);
            }
            if (r < 0) { why = "fork() failed"; break; }
            nos_wait(r);
        }
        st_settle();
        st_meminfo(&pmm1, &heap1, &np1);
        uint32_t heap_diff = heap1 > heap0 ? heap1 - heap0 : heap0 - heap1;
        if (why)                  st_fail(tname, why);
        else if (pmm1 != pmm0)    st_fail_pages(tname, pmm0, pmm1);
        else if (heap_diff > 256) st_fail(tname, "kernel heap free changed by more than 256 bytes");
        else if (np1 != np0)      st_fail(tname, "process count differs after the loop");
        else                      st_pass(tname);
    }

    /* 37-39. Bad system calls (Phase 27): each must return -ENOSYS (-1
       before 0.29), and the kernel must keep running. */
    {
        const char *tname = "unknown system call numbers return -ENOSYS";
        int r1 = st_raw_syscall(9999, 0, 0, 0);
        int r2 = st_raw_syscall(0xFFFFFFFFu, 1, 2, 3);
        int r3 = st_raw_syscall(0, 0, 0, 0);
        if (r1 != -NOS_ENOSYS || r2 != -NOS_ENOSYS || r3 != -NOS_ENOSYS)
            st_fail(tname, "a call with a bad number did not return -ENOSYS");
        else                                  st_pass(tname);
    }
    {
        /* Since 27-A the kernel has a direct map at 0xC0000000, its heap at
           0xE0000000 and devices at 0xE4000000, all present in every page
           directory but without the user bit: a system call must refuse
           them as buffers, for reading and for writing. 0xC0000000 maps
           physical 0 (the real-mode interrupt table, unused), so if the
           check were broken the write would not hit anything live. */
        const char *tname = "kernel addresses (direct map, heap, MMIO) refused as buffers (27)";
        const char *why = 0;
        static const uintptr_t addrs[] = { 0xC0000000u, 0xC0001000u, 0xE0000000u, 0xE4000000u, 0xFFFFF000u };
        for (unsigned i = 0; i < sizeof(addrs) / sizeof(addrs[0]) && !why; i++) {
            if (nos_write(1, (const char *)(uintptr_t)addrs[i], 16) >= 0)  why = "write() from a kernel address did not fail";
            if (!why && nos_getcwd((char *)(uintptr_t)addrs[i], 16) >= 0)  why = "getcwd() into a kernel address did not fail";
        }
        if (!why && nos_write(1, (const char *)0xBFFFFFF8u, 64) >= 0)
            why = "a buffer that runs from user space into the kernel was accepted";
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }
    {
        const char *tname = "exec() of a missing or empty program name fails";
        if (nos_exec("nosuchprog", 0) >= 0 || nos_exec("", 0) >= 0 || nos_exec_pipe("nosuch.bapp", -1, -1) >= 0)
            st_fail(tname, "exec() returned a pid");
        else
            st_pass(tname);
    }

    /* 40. Timer (Phase 27): wait 50 ticks (500 ms at 100 Hz). In here this
       checks that the ticks advance and the wait ends; the test harness
       (tools/test/cases/selftest.py) times the two lines below against the
       host clock, which catches a timer programmed at the wrong rate. */
    {
        const char *tname = "timer: a 50-tick wait ends (500 ms, timed by the harness)";
        st_puts("timer: waiting 50 ticks\n");
        uint32_t t0 = st_ticks();
        uint32_t last = t0, spins = 0;
        const char *why = 0;
        while (st_ticks() - t0 < 50) {
            nos_yield();
            uint32_t now = st_ticks();
            if (now != last) { last = now; spins = 0; }
            else if (++spins > 2000000u) { why = "the tick count stopped advancing"; break; }
        }
        uint32_t waited = st_ticks() - t0;
        st_puts("timer: 50 ticks done\n");
        if (!why && waited > 60) why = "the wait overshot by more than 10 ticks";
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 41. Disk full (Phase 27). Only on a disk that carries the FULLTEST.OK
       marker (see st_full_allowed()): fills the disk with 64 KB files and
       then 512-byte ones until nothing fits, and checks that
         - the write that does not fit fails, and the next one too;
         - rewriting a small file with more than fits fails and leaves the
           old content as it was;
         - every file written before still reads back;
         - after deleting everything, exactly as much fits again (nothing
           was leaked by the failed writes). */
    if (!st_full_allowed()) {
        st_puts("[SKIP] disk full: no " ST_FULL_MARKER " marker on this disk (not counted)\n");
    } else {
        const char *tname = "disk full: clean errors, nothing corrupted or leaked (27)";
        const char *why = 0;
        static const char keep[] = "this file must survive a failed rewrite on a full disk\n";
        int n1 = -1, s1 = -1, n2 = -1, s2 = -1;
        if (!st_cwd_is("/")) nos_chdir("/");
        if (nos_mkdir("stfull") != 0 || nos_chdir("stfull") != 0) why = "mkdir/cd stfull failed";
        for (int round = 0; round < 2 && !why; round++) {
            if (st_make_file("keep.txt", keep) != 0) { why = "keep.txt could not be written"; break; }
            int n = st_full_until_full(0);
            if (n < 0) { why = "the disk never filled up"; break; }
            if (n < 1) { why = "not even one 64 KB file fit (disk too full to test)"; break; }
            /* top up with 512-byte files, names from 1000 on */
            int sm = 0;
            while (sm < 200 && st_full_write(1000 + sm, 512) == 0) sm++;
            if (sm >= 200) { why = "512-byte files never filled the last 64 KB"; break; }
            if (round == 0) {
                n1 = n; s1 = sm;
                /* the disk is full now */
                int fw = st_full_write(2000, 512);
                if (fw == 0) { why = "a write on a full disk succeeded"; break; }
                if (fw != -NOS_ENOSPC) { why = "a write on a full disk did not return -ENOSPC"; break; }
                char name[16];
                st_full_name(name, n);       /* exists, empty, from the failed write */
                int fd = nos_open(name);
                int sw = fd < 0 ? 0 : nos_write(fd, "abcd", 4);
                if (fd < 0)                           why = "the file of the failed write is gone";
                else if (sw >= 0)                     why = "a stream write on a full disk succeeded";
                else if (sw != -NOS_ENOSPC)           why = "a stream write on a full disk did not return -ENOSPC";
                if (fd >= 0) nos_close(fd);
                if (why) break;
                /* rewrite keep.txt with 64 KB: does not fit, must change nothing */
                int kfd = nos_create("keep.txt");
                st_full_fill(7, ST_FULL_CHUNK);
                int kr = kfd < 0 ? -1 : nos_write_file(kfd, g_full_buf, ST_FULL_CHUNK);
                if (kfd >= 0) nos_close(kfd);
                if (kr == 0) { why = "a 64 KB rewrite fit on a full disk"; break; }
                if (kr != -NOS_ENOSPC) { why = "a 64 KB rewrite on a full disk did not return -ENOSPC"; break; }
                int kfd2 = nos_open("keep.txt");
                static char kb[sizeof(keep)];
                int kn = kfd2 < 0 ? -1 : st_read_n(kfd2, kb, (int)sizeof(keep) - 1);
                char kx;
                int kmore = kfd2 < 0 ? 1 : nos_read(kfd2, &kx, 1);
                if (kfd2 >= 0) nos_close(kfd2);
                if (kn != 0 || kmore != 0 || memcmp(kb, keep, sizeof(keep) - 1) != 0) {
                    why = "keep.txt changed after a rewrite that did not fit"; break;
                }
                for (int i = 0; i < n && !why; i++)
                    if (!st_full_check(i, ST_FULL_CHUNK)) why = "a 64 KB file written before the disk filled reads back wrong";
                for (int i = 0; i < sm && !why; i++)
                    if (!st_full_check(1000 + i, 512)) why = "a 512-byte file reads back wrong";
                if (why) break;
                /* room for one 512-byte file again: stdio must not call a
                   write that only fits in part a success */
                if (sm > 0) {
                    st_full_name(name, 1000);
                    nos_unlink(name);
                    st_full_fill(9, ST_FULL_CHUNK);
                    int said_ok = selftest_short_fwrite("SHORT.BIN", g_full_buf, ST_FULL_CHUNK);
                    nos_unlink("SHORT.BIN");
                    if (said_ok) { why = "fwrite and fclose reported a cut write as a success"; break; }
                    if (st_full_write(1000, 512) != 0) { why = "the freed 512-byte file did not fit again"; break; }
                }
            } else {
                n2 = n; s2 = sm;
            }
            /* delete everything this round made */
            char name[16];
            for (int i = 0; i <= n; i++) { st_full_name(name, i); nos_unlink(name); }
            for (int i = 0; i <= sm; i++) { st_full_name(name, 1000 + i); nos_unlink(name); }
            st_full_name(name, 2000); nos_unlink(name);
            if (nos_unlink("keep.txt") != 0) { why = "keep.txt could not be deleted"; break; }
            st_full_name(name, 0);
            if (st_file_exists(name)) { why = "a file is still there after unlink"; break; }
        }
        nos_chdir("/");
        if (nos_rmdir("stfull") != 0 && !why) why = "stfull is not empty after deleting everything";
        if (!why && (n2 != n1 || s2 != s1)) {
            static char m[96];
            char nb[16];
            unsigned at = st_append(m, 0, "space leaked: 64K/512B files ");
            at = st_append(m, at, nos_uitoa((uint32_t)n1, nb, sizeof(nb)));
            at = st_append(m, at, "/");
            at = st_append(m, at, nos_uitoa((uint32_t)s1, nb, sizeof(nb)));
            at = st_append(m, at, " first, then ");
            at = st_append(m, at, nos_uitoa((uint32_t)n2, nb, sizeof(nb)));
            at = st_append(m, at, "/");
            st_append(m, at, nos_uitoa((uint32_t)s2, nb, sizeof(nb)));
            why = m;
        }
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 42. Unknown flag bits (Phase 28, docs/compatibility.md R5): a call
       must refuse flags it does not know instead of ignoring them, or the
       bits could never be given a meaning later. The flush bit with a bad
       bit next to it must fail too, without blocking. */
    {
        const char *tname = "unknown flag bits and reserved fields rejected";
        input_event_t ev;
        const char *why = 0;
        if (nos_input_event(&ev, 4u) >= 0)                        why = "flag bit 2 was accepted";
        else if (nos_input_event(&ev, 0x80000000u) >= 0)          why = "flag bit 31 was accepted";
        else if (nos_input_event(&ev, INPUT_EV_FLUSH | 8u) >= 0)  why = "FLUSH with an unknown bit was accepted";
        else if (nos_input_event(&ev, INPUT_EV_FLUSH) < 0)       why = "FLUSH alone was refused";
        /* On a framebuffer: a blit whose reserved field is not 0 fails, the
           same blit with 0 works. The screen is taken for two calls and
           given back at once. In text mode there is nothing to blit. */
        fb_info_t fi;
        if (!why && nos_fb_info(&fi) == 0 && fi.owner_pid == 0 && nos_fb_take(1) == 0) {
            static const uint32_t px = 0;
            fb_rect_t r = { 0, 0, 1, 1, 0, 1 };
            if (nos_fb_blit(&r, &px) >= 0) why = "fb_blit with a nonzero reserved field was accepted";
            r.reserved = 0;
            if (!why && nos_fb_blit(&r, &px) != 0) why = "fb_blit with reserved 0 failed";
            if (!why && nos_fb_take(2) >= 0) why = "fb_take(2) was accepted";
            nos_fb_take(0);
        }
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 43. Error codes and the nanosecond clock (Phase 29, docs/syscalls.md
       "Errors", docs/compatibility.md R4). A failed call says why with a
       negative code from nos_errno.h. nos_clock() counts in nanoseconds and
       agrees with the tick count; dividing its uint64_t also checks that
       libgcc's 64-bit division is linked into programs. */
    {
        const char *tname = "error codes and the nanosecond clock";
        const char *why = 0;
        char c;
        uint64_t a = 0, b = 0;
        nos_echo_t e;
        if (nos_open("st_none29.txt") != -NOS_ENOENT)            why = "open() of a missing file did not return -ENOENT";
        else if (nos_exec("st_none29.bapp", 0) != -NOS_ENOENT)     why = "exec() of a missing program did not return -ENOENT";
        else if (nos_close(77) != -NOS_EBADF)                     why = "close() of a bad fd did not return -EBADF";
        else if (nos_read(77, &c, 1) != -NOS_EBADF)               why = "read() of a bad fd did not return -EBADF";
        else if (nos_kill(99999u) != -NOS_ESRCH)                  why = "kill() of a missing pid did not return -ESRCH";
        else if (nos_set_raw_mode(2) != -NOS_EINVAL)              why = "set_raw_mode(2) did not return -EINVAL";
        else if (nos_clock(NOS_CLOCK_REALTIME, &a) != -NOS_ENODEV) why = "the realtime clock did not return -ENODEV";
        else if (nos_clock(7, &a) != -NOS_EINVAL)                 why = "an unknown clock did not return -EINVAL";
        else if (nos_clock(NOS_CLOCK_MONOTONIC, (uint64_t *)0x1000) != -NOS_EFAULT)
            why = "the clock into a kernel address did not return -EFAULT";
        if (!why) {
            e.size = 0; e.ip = 0x0A000202u; e.seq = 1; e.timeout_ms = 1; e.rtt_ns = 0;
            if (nos_icmp_echo(&e) != -NOS_EINVAL)                 why = "icmp_echo with size 0 did not return -EINVAL";
            e.size = sizeof e; e.seq = 70000u;
            if (!why && nos_icmp_echo(&e) != -NOS_EINVAL)         why = "icmp_echo with seq 70000 did not return -EINVAL";
            if (!why && nos_icmp_echo((nos_echo_t *)0x1000) != -NOS_EFAULT)
                why = "icmp_echo from a kernel address did not return -EFAULT";
        }
        /* Phase 35-A: nothing is cut short or silently accepted. */
        if (!why) {
            static char longn[301];   /* past the 255-byte path limit (0.35) */
            for (int i = 0; i < 300; i++) longn[i] = 'a';
            longn[300] = 0;
            if (nos_open(longn) != -NOS_ENAMETOOLONG)            why = "open() of a 300 byte name did not return -ENAMETOOLONG";
            else if (nos_unlink(longn) != -NOS_ENAMETOOLONG)     why = "unlink() of a 300 byte name did not return -ENAMETOOLONG";
            else if (nos_exec("cat", longn) != -NOS_E2BIG)       why = "exec() with a 300 byte argument did not return -E2BIG";
            else if (nos_exec("cat", (const char *)0x1000) != -NOS_EFAULT)
                why = "exec() with a bad argument pointer did not return -EFAULT";
            else if (nos_syscall(SYS_GOTOXY, 80, 0, 0) != -NOS_EINVAL) why = "gotoxy off the screen did not return -EINVAL";
            else if (nos_pci_find(0x10000u, 0) != -NOS_EINVAL)   why = "pci_find of a 17 bit id did not return -EINVAL";
            else if (nos_read(0, &c, 0) != 0)                    why = "a read of 0 bytes did not return 0";
        }
        /* Phase 35-A pass 2: errors from below the dispatcher keep their
           name. A pipe with no read end is EPIPE, the wrong end of a pipe
           is EBADF, and getarg never cuts the argument (this copy has an
           empty one, so a buffer of 0 bytes is ERANGE and 1 byte fits). */
        if (!why) {
            int p[2], q[2];
            char gb[4];
            if (nos_pipe(p) != 0 || nos_pipe(q) != 0)             why = "nos_pipe() failed";
            else {
                nos_close(p[0]);
                if (nos_write(p[1], "x", 1) != -NOS_EPIPE)        why = "a write to a pipe with no reader did not return -EPIPE";
                else if (nos_write(q[0], "x", 1) != -NOS_EBADF)   why = "a write to a pipe's read end did not return -EBADF";
                else if (nos_read(q[1], &c, 1) != -NOS_EBADF)     why = "a read from a pipe's write end did not return -EBADF";
                nos_close(p[1]); nos_close(q[0]); nos_close(q[1]);
            }
            if (!why && nos_getarg(gb, 0) != -NOS_ERANGE)          why = "getarg into 0 bytes did not return -ERANGE";
            else if (!why && nos_getarg((char *)0, 4) != -NOS_EFAULT) why = "getarg into a null buffer did not return -EFAULT";
            else if (!why && (nos_getarg(gb, 1) != 0 || gb[0] != 0)) why = "getarg of an empty argument into 1 byte failed";
        }
        /* wait_status (0.35, ABI review A3/A4): the exit code reaches the
           waiter, a kill is told apart, NOHANG does not block, a pid that
           never ran is -ESRCH and bad arguments are refused. */
        if (!why) {
            nos_wait_status_t ws;
            int c = nos_fork();
            if (c == 0) nos_exit(42);
            if (c < 0) why = "fork() failed for the wait_status check";
            ws.size = sizeof ws;
            if (!why && nos_wait_status(c, &ws, 0) != 1)          why = "wait_status of an ended child did not return 1";
            else if (!why && (ws.pid != (uint32_t)c || ws.how != NOS_END_EXIT || ws.code != 42))
                why = "wait_status did not report exit(42)";
            if (!why) {
                int k = nos_fork();
                if (k == 0) { for (;;) nos_sleep(10); }
                if (k < 0) why = "fork() failed for the kill check";
                ws.size = sizeof ws;
                if (!why && nos_wait_status(k, &ws, NOS_WAIT_NOHANG) != 0) why = "wait_status with NOHANG on a running child did not return 0";
                if (k > 0) nos_kill((uint32_t)k);
                ws.size = sizeof ws;
                if (!why && (nos_wait_status(k, &ws, 0) != 1 || ws.how != NOS_END_KILLED || ws.code != 0))
                    why = "wait_status did not report a killed child";
            }
            ws.size = sizeof ws;
            if (!why && (nos_wait_status(c, &ws, NOS_WAIT_CTRL_C) != 1 || ws.how != NOS_END_EXIT))
                why = "wait_status with CTRL_C on an ended child did not return its record";
            if (!why && nos_wait_status(0x7fffff00, &ws, 0) != -NOS_ESRCH)  why = "wait_status of a pid that never ran did not return -ESRCH";
            else if (!why && nos_wait_status(c, &ws, 4) != -NOS_EINVAL)     why = "wait_status with an unknown flag did not return -EINVAL";
            else if (!why && nos_wait_status(nos_getpid(), &ws, 0) != -NOS_EINVAL) why = "wait_status of itself did not return -EINVAL";
            else if (!why && nos_wait_status(c, (nos_wait_status_t *)0, 0) != -NOS_EFAULT) why = "wait_status into a null pointer did not return -EFAULT";
            if (!why) { ws.size = 8; if (nos_wait_status(c, &ws, 0) != -NOS_EINVAL) why = "wait_status with a short size did not return -EINVAL"; }
        }
        /* spawn (0.35, ABI review A6): a second copy of this program gets
           its argument (it ends with 7 when its argv is right), and cat runs
           between two pipes given as its fd 0 and fd 1. */
        if (!why) {
            nos_wait_status_t ws;
            int pid = nos_spawn_simple(argv[0], "argcheck a  b", -1, -1);
            ws.size = sizeof ws;
            if (pid <= 0) why = "spawn of a second copy failed";
            else if (nos_wait_status(pid, &ws, 0) != 1 || ws.how != NOS_END_EXIT || ws.code != 7)
                why = "the copy started by spawn did not get its argument";
            nos_unlink("st_argv.txt");
        }
        if (!why) {
            int in[2], out[2];
            char got[16];
            int n = 0, r;
            if (nos_pipe(in) != 0 || nos_pipe(out) != 0) why = "pipe() failed for the spawn check";
            else {
                int pid = nos_spawn_simple("cat", 0, in[0], out[1]);
                nos_close(in[0]); nos_close(out[1]);
                if (pid <= 0) why = "spawn of cat between two pipes failed";
                else {
                    nos_write(in[1], "hello", 5);
                    nos_close(in[1]);
                    while (n < (int)sizeof got - 1 && (r = nos_read(out[0], got + n, sizeof got - 1 - n)) > 0) n += r;
                    got[n] = 0;
                    nos_wait(pid);
                    if (n != 5 || strcmp(got, "hello") != 0) why = "cat started by spawn did not copy its stdin to its stdout";
                }
                if (pid <= 0) nos_close(in[1]);
                nos_close(out[0]);
            }
        }
        if (!why) {
            nos_spawn_t rq;
            rq.size = sizeof rq; rq.flags = 0; rq.name = (uint64_t)(uintptr_t)"cat"; rq.arg = 0;
            rq.stdin_fd = -1; rq.stdout_fd = -1; rq.stderr_fd = -1; rq.reserved = 0;
            rq.flags = 1;
            if (nos_spawn(&rq) != -NOS_EINVAL) why = "spawn with an unknown flag did not return -EINVAL";
            rq.flags = 0; rq.size = 8;
            if (!why && nos_spawn(&rq) != -NOS_EINVAL) why = "spawn with a short size did not return -EINVAL";
            rq.size = sizeof rq; rq.name = 0;
            if (!why && nos_spawn(&rq) != -NOS_EFAULT) why = "spawn with no name did not return -EFAULT";
            rq.name = (uint64_t)(uintptr_t)"st_none35.bapp";
            if (!why && nos_spawn(&rq) != -NOS_ENOENT) why = "spawn of a missing program did not return -ENOENT";
            rq.name = (uint64_t)(uintptr_t)"cat"; rq.stdin_fd = 77;
            if (!why && nos_spawn(&rq) != -NOS_EBADF) why = "spawn with a bad fd did not return -EBADF";
            if (!why && nos_spawn((const nos_spawn_t *)0) != -NOS_EFAULT) why = "spawn from a null pointer did not return -EFAULT";
        }
        /* sysinfo (0.35, ABI review A7): memory in bytes, the page size and the process limit. */
        if (!why) {
            nos_sysinfo_t si;
            si.size = sizeof si;
            if (nos_sysinfo(&si) != 0) why = "sysinfo failed";
            else if (si.page_size != 4096 || si.procs == 0 || si.procs > si.procs_max || si.mem_total == 0 ||
                     si.mem_free > si.mem_total || si.kheap_free == 0)
                why = "sysinfo reports numbers that cannot be true";
            si.size = 4;
            if (!why && nos_sysinfo(&si) != -NOS_EINVAL) why = "sysinfo with a short size did not return -EINVAL";
            if (!why && nos_sysinfo((nos_sysinfo_t *)0) != -NOS_EFAULT) why = "sysinfo into a null pointer did not return -EFAULT";
        }
        /* stat and dir_read (0.35, ABI review A5): a file's size and type
           as data. "/" lists the boot image's programs first; one of them
           must stat the same. On a disk, a 1234-byte file and a directory
           must show as such, both by stat and in the listing. */
        if (!why) {
            static nos_dirent_t de;
            nos_stat_t sb;
            uint32_t i = 0;
            int r, boot = 0;
            de.size = sizeof de;
            while ((r = nos_dir_read("/", i, &de)) == 1 && !boot) {
                if (de.flags & NOS_FILE_BOOT) boot = 1; else i++;
                de.size = sizeof de;
            }
            if (r < 0)  why = "dir_read of / failed";
            else if (!boot) why = "dir_read of / listed no file of the boot image";
            if (!why) {
                sb.size = sizeof sb;
                if (nos_stat(de.name, &sb) != 0 || sb.type != NOS_FILE_REGULAR || !(sb.flags & NOS_FILE_BOOT) || sb.bytes != de.bytes || sb.bytes == 0)
                    why = "stat of a boot image file did not match its dir_read entry";
            }
            sb.size = sizeof sb;
            if (!why && nos_stat("st_nothere35.txt", &sb) != -NOS_ENOENT)   why = "stat of a missing file did not return -ENOENT";
            else if (!why && nos_stat(de.name, (nos_stat_t *)0) != -NOS_EFAULT) why = "stat into a null pointer did not return -EFAULT";
            else if (!why) { sb.size = 4; if (nos_stat(de.name, &sb) != -NOS_EINVAL) why = "stat with a short size did not return -EINVAL"; }
            de.size = sizeof de;
            if (!why && nos_dir_read("/", 0x7fffffff, &de) != 0)          why = "dir_read past the last entry did not return 0";
            else if (!why && nos_dir_read("/st_nothere35", 0, &de) != -NOS_ENOENT && g_have_disk)
                why = "dir_read of a missing directory did not return -ENOENT";
            if (!why && g_have_disk) {
                static char buf[1234];
                int fd = nos_create("st_a5.txt");
                if (fd < 0) why = "could not create st_a5.txt";
                else {
                    int wr = nos_write_file(fd, buf, sizeof buf);
                    if (wr != 0) { static char wm[48]; snprintf(wm, sizeof wm, "could not write st_a5.txt (%d)", wr); why = wm; }
                    nos_close(fd);
                }
                nos_rmdir("st_a5d");
                if (!why && nos_mkdir("st_a5d") != 0) why = "could not make st_a5d";
                sb.size = sizeof sb;
                if (!why && (nos_stat("st_a5.txt", &sb) != 0 || sb.type != NOS_FILE_REGULAR || sb.bytes != 1234 || sb.flags != 0))
                    why = "stat of a 1234-byte file was wrong";
                sb.size = sizeof sb;
                if (!why && (nos_stat("st_a5d", &sb) != 0 || sb.type != NOS_FILE_DIR || sb.bytes != 0))
                    why = "stat of a directory was wrong";
                de.size = sizeof de;
                if (!why && nos_dir_read("st_a5.txt", 0, &de) != -NOS_ENOTDIR) why = "dir_read of a file did not return -ENOTDIR";
                if (!why) {
                    int seen_f = 0, seen_d = 0;
                    for (i = 0; ; i++) {
                        de.size = sizeof de;
                        r = nos_dir_read("", i, &de);
                        if (r != 1) break;
                        if (!strcmp(de.name, "st_a5.txt") && de.type == NOS_FILE_REGULAR && de.bytes == 1234) seen_f = 1;
                        if (!strcmp(de.name, "st_a5d") && de.type == NOS_FILE_DIR) seen_d = 1;
                    }
                    if (r < 0) why = "dir_read of the current directory failed";
                    else if (!seen_f || !seen_d) why = "dir_read did not list the new file and directory";
                }
                nos_unlink("st_a5.txt");
                nos_rmdir("st_a5d");
            }
        }
        if (!why) {
            /* uptime() left at 1.0, so the clock is checked against a
               30 ms sleep instead of the tick count */
            if (nos_clock(NOS_CLOCK_MONOTONIC, &a) != 0) why = "the monotonic clock failed";
            else if (nos_sleep(30) != 0) why = "sleep(30) failed";
            else if (nos_clock(NOS_CLOCK_MONOTONIC, &b) != 0) why = "the monotonic clock failed the second time";
            if (!why && b <= a) why = "the monotonic clock did not move forward";
            if (!why && b - a < 30000000u) why = "the clock moved less than a 30 ms sleep";
        }
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 44. A fault ends only the program that caused it (Phase 30,
       docs/scheduler.md "Faults in programs"). Three children each raise a
       different CPU fault in ring 3 (divide error, a page fault on an
       unmapped address, a protection fault); each one must end, its pid
       must be gone, and this process keeps running. The kernel prints a
       "[FAULT] stopped" line for each, which the selftest case counts. */
    {
        const char *tname = "a fault in a program ends only that program";
        const char *why = 0;
        static const int kinds[3] = { NOS_FAULT_DIVIDE, NOS_FAULT_BAD_ADDRESS, NOS_FAULT_PROTECTION };
        for (int k = 0; k < 3 && !why; k++) {
            int pid = nos_fork();
            if (pid == 0) {
                nos_debug_fault(kinds[k]);
                nos_exit(0);   /* not reached: the fault ends this child */
            }
            if (pid < 0) { why = "fork() failed"; break; }
            nos_wait_status_t ws;
            ws.size = sizeof ws;
            if (nos_wait_status(pid, &ws, 0) != 1 || ws.how != NOS_END_FAULT) why = "wait_status did not report the fault";
            else if (nos_kill((uint32_t)pid) != -NOS_ESRCH) why = "the faulting child is still in the process table";
        }
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 45. Two processes writing files at the same time (Phase 30,
       docs/fat16.md "One operation at a time"). Two children each create and
       write six 3000-byte files (more than one cluster each, so a write
       allocates clusters and waits on the disk several times) while the
       other does the same. Every file must then read back exactly; two
       writers that both took the same free cluster or directory slot would
       leave one file with the other's bytes or missing. */
    {
        const char *tname = "two processes writing files at once do not mix them up";
        const char *why = 0;
        static char wbuf[3000];
        static char rbuf[3001];
        int kids[2];
        for (int w = 0; w < 2; w++) {
            int pid = nos_fork();
            if (pid == 0) {
                for (int i = 0; i < 6; i++) {
                    char name[16] = "st_cw00.txt";
                    name[5] = (char)('0' + w);
                    name[6] = (char)('0' + i);
                    for (unsigned j = 0; j < sizeof wbuf; j++)
                        wbuf[j] = (char)('a' + (j + (unsigned)(w * 7 + i)) % 26);
                    int fd = nos_create(name);
                    if (fd >= 0) nos_close(fd);
                    fd = nos_open(name);
                    if (fd >= 0) {
                        nos_write_file(fd, wbuf, sizeof wbuf);
                        nos_close(fd);
                    }
                    nos_yield();
                }
                nos_exit(0);
            }
            kids[w] = pid;
            if (pid < 0) why = "fork() failed";
        }
        for (int w = 0; w < 2; w++)
            if (kids[w] > 0) nos_wait(kids[w]);
        for (int w = 0; w < 2 && !why; w++) {
            for (int i = 0; i < 6 && !why; i++) {
                char name[16] = "st_cw00.txt";
                name[5] = (char)('0' + w);
                name[6] = (char)('0' + i);
                for (unsigned j = 0; j < sizeof wbuf; j++)
                    wbuf[j] = (char)('a' + (j + (unsigned)(w * 7 + i)) % 26);
                int fd = nos_open(name);
                if (fd < 0) { why = "a file written by one of the two processes is missing"; break; }
                int got = 0, n;
                while (got < (int)sizeof rbuf - 1 &&
                       (n = nos_read(fd, rbuf + got, (unsigned)(sizeof rbuf - 1 - got))) > 0)
                    got += n;
                nos_close(fd);
                if (got != (int)sizeof wbuf || memcmp(rbuf, wbuf, sizeof wbuf) != 0)
                    why = "a file read back with the wrong size or bytes";
            }
        }
        for (int w = 0; w < 2; w++)
            for (int i = 0; i < 6; i++) {
                char name[16] = "st_cw00.txt";
                name[5] = (char)('0' + w);
                name[6] = (char)('0' + i);
                nos_unlink(name);
            }
        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 46. Floating point survives a switch (Phase 31, docs/scheduler.md
       "Floating point"). Two children and the parent each run x87 loops (and
       SSE loops where the CPU has SSE2) with different seeds at the same
       time. Every process must get exactly the answer the parent worked out
       alone before forking; a kernel that left one process's floating point
       registers for the next would mix the loops up. */
    {
        const char *tname = "floating point survives a switch between programs";
        const char *why = 0;
        int sse = st_has_sse2();
        double want[3][2];
        for (int k = 0; k < 3; k++) {
            want[k][0] = st_fp_x87(1.5 + k);
            want[k][1] = sse ? st_fp_sse(2.5 + k) : 0.0;
        }
        int fds[2][2];
        int kids[2] = { -1, -1 };
        for (int k = 0; k < 2 && !why; k++) {
            if (nos_pipe(fds[k]) != 0) { why = "pipe() failed"; break; }
            int pid = nos_fork();
            if (pid == 0) {
                double got[2];
                got[0] = st_fp_x87(1.5 + k);
                got[1] = sse ? st_fp_sse(2.5 + k) : 0.0;
                nos_write(fds[k][1], (const char *)got, sizeof got);
                nos_exit(0);
            }
            if (pid < 0) { why = "fork() failed"; break; }
            kids[k] = pid;
            nos_close(fds[k][1]);
        }
        if (!why) {
            double mine0 = st_fp_x87(3.5);
            double mine1 = sse ? st_fp_sse(4.5) : 0.0;
            if (memcmp(&mine0, &want[2][0], sizeof mine0) != 0 ||
                memcmp(&mine1, &want[2][1], sizeof mine1) != 0)
                why = "the parent's floating point result changed while the children ran";
        }
        for (int k = 0; k < 2; k++) {
            if (kids[k] <= 0) continue;
            double got[2];
            int have = 0, n;
            while (have < (int)sizeof got &&
                   (n = nos_read(fds[k][0], (char *)got + have, (unsigned)(sizeof got - have))) > 0)
                have += n;
            nos_close(fds[k][0]);
            nos_wait(kids[k]);
            if (!why && (have != (int)sizeof got || memcmp(got, want[k], sizeof got) != 0))
                why = "a child's floating point result changed while other programs ran";
        }
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 47. Start state and argc/argv (Phase 31, docs/compatibility.md R11).
       This program was started with no argument, so argc is 1, argv[0] is
       its name and the lists end with NULL; the flags it started with have
       the interrupt flag set and the direction flag and I/O privilege clear.
       Then a second copy started with "argcheck a  b" must see exactly
       argv = { name, "argcheck", "a", "b", NULL } (two spaces between a and
       b count as one break), and nos_getarg() still returns the whole
       string. */
    {
        const char *tname = "a program starts with argc, argv and clean flags";
        const char *why = 0;
        /* The second copy reports through a file, so with no FAT volume
           only that part is skipped; the checks of this copy still count. */
        const char *no_result = "the second copy left no result";
        if (argc != 1 || !argv || !argv[0] || !argv[0][0] || argv[1] != 0)
            why = "argc/argv of this program are not { name, NULL }";
        else if (!envp || envp[0] != 0)
            why = "envp is not an empty list";
        else if (!(start_flags & 0x200u) || (start_flags & 0x400u) || (start_flags & 0x3000u))
            why = "the start flags are not IF set, DF clear, IOPL 0";
        if (!why) {
            char got[2] = { 0, 0 };
            nos_unlink("st_argv.txt");
            int pid = nos_exec(argv[0], "argcheck a  b");
            if (pid <= 0) why = "could not start a second copy";
            else {
                nos_wait(pid);
                int fd = nos_open("st_argv.txt");
                if (fd < 0) why = no_result;
                else {
                    nos_read(fd, got, 1);
                    nos_close(fd);
                    if (got[0] != 'y') why = "the second copy got the wrong argv";
                }
                nos_unlink("st_argv.txt");
            }
        }
        if (why == no_result) st_fail_disk(tname, why);
        else if (why)         st_fail(tname, why);
        else                  st_pass(tname);
    }

    /* 48. Seeking in a file (Phase 31, docs/syscalls.md SYS_SEEK). A
       3000-byte file (more than one cluster) is read back from positions
       set from the start, the current position and the end, written in the
       middle after a seek, and the calls that must fail do (past the end,
       before the start, an unknown whence, a pipe, the screen). */
    {
        const char *tname = "seek moves a file's position and refuses bad ones";
        const char *why = 0;
        static char sbuf[3000];
        char got[16];
        int64_t off;
        for (unsigned j = 0; j < sizeof sbuf; j++) sbuf[j] = (char)('a' + j % 26);
        nos_unlink("st_seek.txt");
        int fd = nos_create("st_seek.txt");
        if (fd >= 0) nos_close(fd);
        fd = nos_open("st_seek.txt");
        if (fd < 0) why = "could not create the file";
        else if (nos_write_file(fd, sbuf, sizeof sbuf) < 0) why = "could not write the file";
        if (fd >= 0) nos_close(fd);
        if (!why) {
            fd = nos_open("st_seek.txt");
            if (fd < 0) why = "could not open the file again";
        }
        if (!why) {
            off = 2500;
            if (nos_seek(fd, &off, NOS_SEEK_SET) != 0 || off != 2500) why = "SEEK_SET 2500 failed";
            else if (nos_read(fd, got, 10) != 10 || memcmp(got, sbuf + 2500, 10) != 0) why = "read after SEEK_SET gave the wrong bytes";
        }
        if (!why) {
            off = -2000;
            if (nos_seek(fd, &off, NOS_SEEK_CUR) != 0 || off != 510) why = "SEEK_CUR -2000 did not land at 510";
            else if (nos_read(fd, got, 10) != 10 || memcmp(got, sbuf + 510, 10) != 0) why = "read after SEEK_CUR gave the wrong bytes";
        }
        if (!why) {
            off = -5;
            if (nos_seek(fd, &off, NOS_SEEK_END) != 0 || off != 2995) why = "SEEK_END -5 did not land at 2995";
            else if (nos_read(fd, got, 10) != 5 || memcmp(got, sbuf + 2995, 5) != 0) why = "read after SEEK_END gave the wrong bytes";
        }
        if (!why) {
            off = 1;
            if (nos_seek(fd, &off, NOS_SEEK_END) != -NOS_EINVAL) why = "a seek past the end was not refused";
            off = -1;
            if (!why && nos_seek(fd, &off, NOS_SEEK_SET) != -NOS_EINVAL) why = "a seek before the start was not refused";
            off = 0;
            if (!why && nos_seek(fd, &off, 7) != -NOS_EINVAL) why = "an unknown whence was not refused";
            off = 0;
            if (!why && nos_seek(1, &off, NOS_SEEK_SET) != -NOS_ESPIPE) why = "a seek on the screen was not refused";
        }
        if (!why) {
            off = 100;
            if (nos_seek(fd, &off, NOS_SEEK_SET) != 0 || nos_write(fd, "XYZ", 3) != 3)
                why = "a write after a seek failed";
            else {
                sbuf[100] = 'X'; sbuf[101] = 'Y'; sbuf[102] = 'Z';
                static char back[3001];
                off = 0;
                int have = 0, n;
                if (nos_seek(fd, &off, NOS_SEEK_SET) != 0) why = "SEEK_SET 0 failed";
                while (!why && have < (int)sizeof back - 1 &&
                       (n = nos_read(fd, back + have, (unsigned)(sizeof back - 1 - have))) > 0)
                    have += n;
                if (!why && (have != (int)sizeof sbuf || memcmp(back, sbuf, sizeof sbuf) != 0))
                    why = "the write after a seek did not land in the middle of the file";
            }
        }
        if (fd >= 0) nos_close(fd);
        if (!why) {
            int pfd[2];
            if (nos_pipe(pfd) != 0) why = "pipe() failed";
            else {
                off = 0;
                if (nos_seek(pfd[0], &off, NOS_SEEK_SET) != -NOS_ESPIPE) why = "a seek on a pipe was not refused";
                nos_close(pfd[0]);
                nos_close(pfd[1]);
            }
        }
        nos_unlink("st_seek.txt");
        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 49. Disk calls of the installer (Phase 32-B, docs/install.md). The
       selftest always runs with the disk's volume mounted, so: disk_info
       reports it, and raw I/O and a format are refused with -EBUSY. The
       format is asked for only on a throwaway disk (the FULLTEST.OK marker),
       since a kernel that broke the check would erase the volume. */
    {
        const char *tname = "disk calls: info, and raw I/O and format refused while mounted (32)";
        const char *why = 0;
        nos_disk_info_t info;
        memset(&info, 0, sizeof info);
        info.size = sizeof info;
        int r = nos_disk_info(&info);
        if (r != 0) why = "disk_info failed";
        else if ((info.flags & (NOS_DISK_PRESENT | NOS_DISK_MOUNTED)) != (NOS_DISK_PRESENT | NOS_DISK_MOUNTED))
            why = "disk_info does not report a present disk with a mounted volume";
        else if (info.sectors < 1024) why = "disk_info reports a disk of under 1024 sectors";
        else if (info.fat_type != 16 && info.fat_type != 32) why = "disk_info reports no FAT type";
        else if (memcmp(info.backend, "ATA", 4) != 0 && memcmp(info.backend, "AHCI", 5) != 0)
            why = "disk_info names no ATA or AHCI backend";
        if (!why) {
            info.size = 8;
            if (nos_disk_info(&info) != -NOS_EINVAL) why = "disk_info took a wrong size";
        }
        static uint8_t sec[512];
        nos_disk_io_t io;
        if (!why) {
            memset(&io, 0, sizeof io);
            io.size = sizeof io;
            io.op = NOS_DISK_READ;
            io.lba = 0;
            io.buf = (uint64_t)(uintptr_t)sec;
            io.count = 1;
            if (nos_disk_io(&io) != -NOS_EBUSY) why = "a raw read under the mounted volume was not refused with EBUSY";
        }
        if (!why) {
            io.count = 0;
            if (nos_disk_io(&io) != -NOS_EINVAL) why = "a raw read of 0 sectors was not refused with EINVAL";
            io.count = 1;
            io.op = 7;
            if (!why && nos_disk_io(&io) != -NOS_EINVAL) why = "an unknown disk op was not refused with EINVAL";
        }
        nos_disk_format_t fmt;
        if (!why) {
            memset(&fmt, 0, sizeof fmt);
            fmt.size = sizeof fmt;
            fmt.flags = 1;
            fmt.start = 0;
            fmt.sectors = 1024;
            if (nos_disk_format(&fmt) != -NOS_EINVAL) why = "a format with unknown flags was not refused with EINVAL";
        }
        if (!why && st_full_allowed()) {
            fmt.flags = 0;
            if (nos_disk_format(&fmt) != -NOS_EBUSY) why = "a format under the mounted volume was not refused with EBUSY";
        }
        if (!why) {
            static uint8_t head[16];
            r = nos_boot_image(0, head, sizeof head);
            if (r != (int)sizeof head) why = "boot_image did not copy the start of the ramfs image";
            else if (head[0] == 0 && head[1] == 0 && head[2] == 0 && head[3] == 0)
                why = "the ramfs image copied by boot_image has no files";
        }
        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 50. The C library (Phase 34-A0, selftest_libc.c), in a child: malloc()
       takes the child's one memory block, and this process still has none
       for the next test. */
    {
        const char *tname = "C library: strings, numbers, malloc and FILE (34)";
        static char why[80];
        int fds[2];
        const char *failed = 0;
        if (nos_pipe(fds) != 0) failed = "pipe";
        else {
            int pid = nos_fork();
            if (pid == 0) {
                const char *r = selftest_libc(g_have_disk);
                nos_close(fds[0]);
                nos_write(fds[1], r ? r : "ok", (unsigned)strlen(r ? r : "ok") + 1);
                nos_exit(0);
            }
            nos_close(fds[1]);
            if (pid < 0) failed = "fork";
            else {
                int n = nos_read(fds[0], why, sizeof why - 1);
                nos_wait(pid);
                if (n <= 0) failed = "the child ended without a result";
                else if (strcmp(why, "ok") != 0) failed = why;
            }
            nos_close(fds[0]);
        }
        if (failed) st_fail(tname, failed);
        else if (g_have_disk) st_pass(tname);
        else {
            /* Counted as a pass for the parts that ran; the name says FILE,
               so the line says it was left out. */
            st_puts("[PASS] C library: strings, numbers, malloc (FILE skipped: no FAT disk mounted)\n");
            g_tests_run++;
            g_tests_passed++;
        }
    }

    /* 51. One block of memory and a millisecond sleep (Phase 34-B). */
    {
        const char *tname = "memory reservation and sleep (34)";
        const char *why = 0;
        const uint32_t size = 4u * 1024u * 1024u;
        intptr_t r;
        if (nos_mem_reserve(0) != -NOS_EINVAL)                          why = "mem_reserve(0) was not refused with EINVAL";
        else if (nos_mem_reserve(NOS_MEM_RESERVE_MAX + 1) != -NOS_EINVAL) why = "a reservation over the maximum was not refused with EINVAL";
        if (!why) {
            r = nos_mem_reserve(size);
            if (r <= 0) why = "mem_reserve(4 MB) failed";
            else {
                volatile uint8_t *m = (volatile uint8_t *)r;
                if (m[0] != 0 || m[size / 2] != 0 || m[size - 1] != 0) why = "the reserved block is not zeroed";
                m[0] = 0x5A;
                m[size - 1] = 0xA5;
                if (!why && (m[0] != 0x5A || m[size - 1] != 0xA5)) why = "the reserved block does not hold what was written";
                if (!why && nos_mem_reserve(4096) != -NOS_EEXIST) why = "a second reservation was not refused with EEXIST";
                if (!why) {
                    int pid = nos_fork();
                    if (pid == 0) {
                        m[0] = 0x11;   /* the child's own copy */
                        nos_exit(0);
                    } else if (pid < 0) {
                        why = "fork with a reserved block failed";
                    } else {
                        nos_wait(pid);
                        if (m[0] != 0x5A) why = "a write by the child reached the parent's block";
                    }
                }
            }
        }
        if (!why) {
            uint64_t a = 0, b = 0;
            nos_clock(NOS_CLOCK_MONOTONIC, &a);
            if (nos_sleep(50) != 0) why = "sleep(50) failed";
            nos_clock(NOS_CLOCK_MONOTONIC, &b);
            if (!why && b - a < 50000000u) why = "sleep(50) returned before 50 ms";
            if (!why && b - a > 2000000000u) why = "sleep(50) took over 2 s";
            if (!why && nos_sleep(0) != 0) why = "sleep(0) failed";
        }
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* 52. rename() (0.35, docs/syscalls.md SYS_RENAME): in place, a change of
       case only, to a long name, into a subdirectory, and a whole directory
       to another parent (its ".." must follow, so getcwd() from inside it
       names the new place). Refused: a taken name (-EEXIST, nothing
       replaced), a missing file, a directory into itself, an open file. */
    {
        const char *tname = "rename(): files, case, long names, directories, and refusals (35)";
        const char *why = 0;
        static char got[16];
        int fd;

        nos_unlink("st_ren.txt"); nos_unlink("st_ren2.txt"); nos_unlink("st_rx.txt");
        nos_unlink("st_ry.txt"); nos_unlink("St-Rename-Long-Name.text");
        nos_unlink("st_rd/moved.txt"); nos_unlink("st_rd2/inner/moved.txt");
        nos_rmdir("st_rd2/inner"); nos_rmdir("st_rd2"); nos_rmdir("st_rd");

        if (st_make_file("st_ren.txt", "ren\n") != 0)                       why = "could not create st_ren.txt (no disk?)";
        else if (nos_rename("st_ren.txt", "st_ren2.txt") != 0)              why = "rename(st_ren.txt, st_ren2.txt) failed";
        else if (st_file_exists("st_ren.txt"))                              why = "the old name still opens after rename()";
        else if (!st_file_exists("st_ren2.txt"))                            why = "the new name does not open after rename()";
        else if (nos_rename("st_ren2.txt", "ST_REN2.TXT") != 0)             why = "a rename that only changes case failed";
        else if (nos_rename("ST_REN2.TXT", "St-Rename-Long-Name.text") != 0) why = "rename() to a long name failed";
        else if (nos_mkdir("st_rd") != 0)                                   why = "mkdir(st_rd) failed";
        else if (nos_rename("St-Rename-Long-Name.text", "st_rd/moved.txt") != 0) why = "rename() into a subdirectory failed";
        else if (st_file_exists("St-Rename-Long-Name.text"))                why = "the long name still opens after the move";
        if (!why) {
            memset(got, 0, sizeof got);
            fd = nos_open("st_rd/moved.txt");
            if (fd < 0) why = "st_rd/moved.txt does not open";
            else {
                if (nos_read(fd, got, sizeof got - 1) != 4 || strcmp(got, "ren\n") != 0)
                    why = "the moved file does not hold its data";
                nos_close(fd);
            }
        }
        if (!why) {
            if (st_make_file("st_rx.txt", "x\n") != 0)                       why = "could not create st_rx.txt";
            else if (nos_rename("st_rx.txt", "st_rd/moved.txt") != -NOS_EEXIST) why = "rename() onto a taken name did not return -EEXIST";
            else if (!st_file_exists("st_rx.txt"))                          why = "a refused rename() deleted its source";
            else if (nos_rename("st_nope.txt", "st_nope2.txt") != -NOS_ENOENT) why = "rename() of a missing file did not return -ENOENT";
            else if (nos_rename("st_rd", "st_rd/sub") != -NOS_EINVAL)      why = "rename() of a directory into itself did not return -EINVAL";
        }
        if (!why) {
            fd = nos_open("st_rx.txt");
            if (fd < 0) why = "st_rx.txt does not open";
            else {
                if (nos_rename("st_rx.txt", "st_ry.txt") != -NOS_EBUSY) why = "rename() of an open file did not return -EBUSY";
                nos_close(fd);
            }
        }
        if (!why) {
            if (nos_mkdir("st_rd2") != 0)                                   why = "mkdir(st_rd2) failed";
            else if (nos_rename("st_rd", "st_rd2/inner") != 0)              why = "rename() of a directory to another parent failed";
            else if (st_dir_exists("st_rd"))                                why = "the old directory name still exists";
            else if (nos_chdir("st_rd2/inner") != 0)                        why = "cd into the moved directory failed";
            else {
                if (!st_cwd_is("/st_rd2/inner"))                             why = "getcwd() inside the moved directory is wrong (stale \"..\")";
                else if (!st_file_exists("moved.txt"))                       why = "the moved directory lost its file";
                nos_chdir("/");
            }
        }
        nos_unlink("st_rx.txt"); nos_unlink("st_ry.txt"); nos_unlink("st_ren.txt"); nos_unlink("st_ren2.txt");
        nos_unlink("St-Rename-Long-Name.text"); nos_unlink("st_rd/moved.txt");
        if (nos_unlink("st_rd2/inner/moved.txt") != 0 && !why)               why = "cleanup: unlink(st_rd2/inner/moved.txt) failed";
        if (nos_rmdir("st_rd2/inner") != 0 && !why)                          why = "cleanup: rmdir(st_rd2/inner) failed";
        if (nos_rmdir("st_rd2") != 0 && !why)                                why = "cleanup: rmdir(st_rd2) failed";
        nos_rmdir("st_rd");

        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* 53. Reading a big file out of order (rc.1): the FAT driver remembers
       where the last reads of a chain stopped and every 128th cluster of it,
       so a seek no longer walks the chain from its start. A file of 320 KB
       (more than 128 clusters on the test disk) is read backwards in 4 KB
       steps, then at scattered offsets, then again after the file grew and
       after another file took clusters: every byte must be the one written
       there, so a stale remembered position shows as wrong data. */
    {
        const char *tname = "reading a big file out of order and after it changes";
        const char *why = 0;
        static unsigned char blk[4096];
        const uint32_t nblk = 80;              /* 320 KB */
        nos_unlink("st_big.bin");
        nos_unlink("st_big2.bin");
        int fd = nos_create("st_big.bin");
        for (uint32_t b = 0; !why && fd >= 0 && b < nblk; b++) {
            for (uint32_t j = 0; j < sizeof blk; j++)
                blk[j] = (unsigned char)((b * 4096u + j) * 7u + b);
            if (nos_write(fd, (const char *)blk, sizeof blk) != (int)sizeof blk)
                why = "writing the 320 KB file failed";
        }
        if (fd < 0) why = "could not create st_big.bin";
        else nos_close(fd);

        /* reads len bytes at off and checks them against the pattern */
        #define ST_BIG_CHECK(fd_, off_, len_, msg_) do {                         \
            int64_t o_ = (int64_t)(off_);                                        \
            uint32_t l_ = (len_);                                                \
            if (nos_seek((fd_), &o_, NOS_SEEK_SET) != 0) { why = msg_; break; }  \
            if (nos_read((fd_), (char *)blk, l_) != (int)l_) { why = msg_; break; } \
            for (uint32_t j_ = 0; j_ < l_; j_++) {                               \
                uint32_t p_ = (uint32_t)(off_) + j_;                             \
                uint32_t b_ = p_ / 4096u;                                        \
                if (blk[j_] != (unsigned char)(p_ * 7u + b_)) { why = msg_; break; } \
            }                                                                    \
        } while (0)

        if (!why) {
            fd = nos_open("st_big.bin");
            if (fd < 0) why = "could not open st_big.bin";
            for (int b = (int)nblk - 1; !why && b >= 0; b--)
                ST_BIG_CHECK(fd, (uint32_t)b * 4096u + 100u, 3000u, "reading backwards gave wrong data");
            static const uint32_t offs[] = { 300000u, 5u, 200000u, 70000u, 326900u, 4095u, 131072u, 0u };
            for (unsigned k = 0; !why && k < sizeof offs / sizeof offs[0]; k++)
                ST_BIG_CHECK(fd, offs[k], 700u, "reading at scattered offsets gave wrong data");
            if (fd >= 0) nos_close(fd);
        }
        /* another file takes clusters, then the big one grows: the chain
           changes, and what was remembered about it must not be used */
        if (!why) {
            int fd2 = nos_create("st_big2.bin");
            if (fd2 < 0 || nos_write(fd2, "x", 1) != 1) why = "could not write st_big2.bin";
            if (fd2 >= 0) nos_close(fd2);
        }
        if (!why) {
            fd = nos_open("st_big.bin");
            int64_t end = 0;
            if (fd < 0 || nos_seek(fd, &end, NOS_SEEK_END) != 0) why = "could not reopen st_big.bin";
            for (uint32_t b = nblk; !why && b < nblk + 4; b++) {
                for (uint32_t j = 0; j < sizeof blk; j++)
                    blk[j] = (unsigned char)((b * 4096u + j) * 7u + b);
                if (nos_write(fd, (const char *)blk, sizeof blk) != (int)sizeof blk)
                    why = "growing st_big.bin failed";
            }
            for (int b = (int)nblk + 3; !why && b >= 0; b -= 7)
                ST_BIG_CHECK(fd, (uint32_t)b * 4096u, 4096u, "reading after the file grew gave wrong data");
            if (fd >= 0) nos_close(fd);
        }
        #undef ST_BIG_CHECK
        if (nos_unlink("st_big.bin") != 0 && !why) why = "cleanup: unlink(st_big.bin) failed";
        nos_unlink("st_big2.bin");

        if (why) st_fail_disk(tname, why);
        else     st_pass(tname);
    }

    /* rc.2 hardening: what the review of 1.0.0-rc.1 found, as far as a
       program can see it. A blit left of the screen by more than its width
       must clip to nothing (it once read kernel memory), a structure bigger
       than the kernel's is taken only with zero bytes past its end (one size
       rule for every call), the boot image is read-only (EROFS), and a
       process cannot wait for itself. */
    {
        const char *tname = "rc.2 hardening: offscreen blit, one size rule, EROFS, wait(self), boot_image(0)";
        const char *why = 0;
        fb_info_t fi;
        if (nos_fb_info(&fi) == 0 && fi.owner_pid == 0 && nos_fb_take(1) == 0) {
            static const uint32_t px[4] = { 1, 2, 3, 4 };
            fb_rect_t r = { -100, 0, 4, 1, 0, 0 };     /* wholly left of the screen */
            if (nos_fb_blit(&r, px) > 0) why = "a blit left of the screen reported pixels drawn";
            r.x = -2; r.w = 4;                          /* half in: fine */
            if (!why && nos_fb_blit(&r, px) != 0) why = "a half-offscreen blit failed";
            r.x = 0x7FFFFFF0; r.w = 4;                  /* far right */
            if (!why && nos_fb_blit(&r, px) > 0) why = "a blit right of the screen reported pixels drawn";
            nos_fb_take(0);
        }
        if (!why) {
            union { nos_sysinfo_t si; uint8_t raw[64]; } u;
            memset(&u, 0, sizeof u);
            u.si.size = sizeof(nos_sysinfo_t) + 8;
            if (nos_sysinfo(&u.si) != 0) why = "sysinfo with a bigger size and zero extra bytes failed";
            memset(&u, 0, sizeof u);
            u.si.size = sizeof(nos_sysinfo_t) + 8;
            u.raw[sizeof(nos_sysinfo_t) + 3] = 1;
            /* a structure the kernel only fills (rc.5, B1): what a later 1.x program leaves past the
               known end is its own business, and the size written back is what the kernel wrote */
            if (!why && nos_sysinfo(&u.si) != 0) why = "sysinfo with garbage past the known size failed";
            else if (!why && u.si.size != sizeof(nos_sysinfo_t)) why = "sysinfo did not write back the size it filled";
            else if (!why && u.raw[sizeof(nos_sysinfo_t) + 3] != 1) why = "sysinfo wrote past the known size";
            if (!why) {
                union { nos_stat_t st; uint8_t raw[64]; } us;
                memset(&us, 0xA5, sizeof us);
                us.st.size = sizeof us;
                if (nos_stat("/", &us.st) != 0 || us.st.type != NOS_FILE_DIR) why = "stat with a bigger, dirty structure failed";
                else if (us.raw[sizeof(nos_stat_t)] != 0xA5) why = "stat wrote past the known size";
            }
        }
        if (!why && nos_wait((int)nos_getpid()) != -NOS_EINVAL) why = "wait() for the caller's own pid did not return -EINVAL";
        if (!why) {
            char b;
            if (nos_boot_image(0, &b, 0) != 0) why = "boot_image with length 0 did not return 0";
        }
        if (!why) {
            nos_stat_t sb;
            sb.size = sizeof sb;
            if (nos_stat("/", &sb) != 0 || sb.type != NOS_FILE_DIR) why = "stat(\"/\") is not a directory";
        }
        if (!why) {
            static nos_dirent_t de;
            uint32_t i = 0;
            int r, boot = 0;
            de.size = sizeof de;
            while ((r = nos_dir_read("/", i, &de)) == 1 && !boot) {
                if (de.flags & NOS_FILE_BOOT) boot = 1; else i++;
                de.size = sizeof de;
            }
            if (boot) {
                int fd = nos_open(de.name);
                if (fd < 0) why = "could not open a boot image file";
                else {
                    if (nos_write(fd, "x", 1) != -NOS_EROFS) why = "a write to a boot image file did not return -EROFS";
                    nos_close(fd);
                }
            }
        }
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* rc.3: the kernel takes nothing from the caller's DS/ES or direction
       flag (a null DS at int 0x80 once reset the machine), and a read from a
       pipe returns what is there. */
    {
        const char *tname = "rc.3: syscall with a null DS and DF set, pipe read of one full chunk";
        const char *why = 0;
        uint32_t pid = (uint32_t)nos_debug_syscall_dirty(SYS_GETPID, 0, 0, 0);
        if (pid != (uint32_t)nos_getpid()) why = "getpid() with a null DS did not return the pid";
        int pf[2];
        if (!why && nos_pipe(pf) == 0) {
            static char chunk[128], in[256];
            if (nos_write(pf[1], chunk, sizeof chunk) < 0) why = "could not write into a pipe";
            else if (nos_read(pf[0], in, sizeof in) != (int)sizeof chunk) why = "a read of 256 from a pipe holding 128 did not return 128";
            nos_close(pf[0]);
            nos_close(pf[1]);
        } else if (!why) why = "nos_pipe() failed";
        if (why) st_fail(tname, why);
        else     st_pass(tname);
    }

    /* rc.6: a process killed while it is in the middle of fork() or wait()
       leaves no process and no memory behind. The kill lands at a different
       point each round. */
    {
        const char *tname = "rc.6: kill during fork leaves no process and no memory";
        const char *why = 0;
        uint32_t pages0 = 0, heap0 = 0, procs0 = 0, pages1 = 0, heap1 = 0, procs1 = 0;
        st_settle();
        if (st_meminfo(&pages0, &heap0, &procs0) != 0) why = "sysinfo failed";
        for (int round = 0; !why && round < 24; round++) {
            int pid = nos_fork();
            if (pid == 0) {
                for (;;) {
                    int c = nos_fork();
                    if (c == 0) nos_exit(0);
                    if (c > 0) nos_wait(c);
                }
            }
            if (pid < 0) why = "fork() failed";
            else {
                if (round % 3) nos_sleep((uint32_t)(round % 3) * 10);
                else nos_yield();
                if (nos_kill((uint32_t)pid) != 0) why = "kill() of the forking child failed";
                nos_wait(pid);
            }
        }
        st_settle();
        if (!why && st_meminfo(&pages1, &heap1, &procs1) != 0) why = "sysinfo failed";
        if (!why && procs1 != procs0) why = "a process was left behind";
        if (why) st_fail(tname, why);
        else if (pages1 < pages0) st_fail_pages(tname, pages0, pages1);
        else st_pass(tname);
    }

    st_puts("Selftest: ");
    char nbuf[16];
    st_puts(nos_uitoa((unsigned int)g_tests_passed, nbuf, sizeof(nbuf)));
    st_puts("/");
    st_puts(nos_uitoa((unsigned int)g_tests_run, nbuf, sizeof(nbuf)));
    st_puts(" passed\n");
    if (g_tests_skipped) {
        st_puts(nos_uitoa((unsigned int)g_tests_skipped, nbuf, sizeof(nbuf)));
        st_puts(g_have_disk ? " skipped\n" : " skipped: no FAT disk mounted, file tests not run\n");
    }
    if (g_failed_count) {
        st_puts("Failed:\n");
        for (int i = 0; i < g_failed_count && i < ST_FAILED_MAX; i++) {
            st_puts("  "); st_puts(g_failed[i]); st_puts("\n");
        }
        if (g_failed_count > ST_FAILED_MAX) st_puts("  (and more, see above)\n");
        /* Nothing is printed after this list, so it is what stays on the
           screen: the shell gave its prompt back when `run` started us, and
           Raster shows "press a key to go back" under it and waits. */
    }

    nos_exit(0);
}
