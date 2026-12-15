// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/user/abicheck.c - the program the `compat` test keeps from every
   release (Phase 29, docs/compatibility.md, docs/testing.md "compat").

   Each release stores the abicheck program it built in tools/compat/<X.Y>/,
   with the libnos of that release linked in. The compat case runs every
   stored copy on the current kernel and compares what it prints with the
   .out file stored next to it, so a change that breaks an old program fails
   the build. The output must not depend on timing or on the machine: only
   results the system call interface promises, and error codes as numbers,
   because their numbers are part of that promise.

   Not in the ramfs. The compat case puts it on the test disk. */
#include "lib/booleos.h"
#include "abi_note.h"
#include <stdio.h>

static void ac_puts(const char *s) {
    nos_write(1, s, (unsigned)strlen(s));
}

/* "abicheck: <what> = <r>", r printed with its sign */
static void ac_result(const char *what, int r) {
    char nbuf[16];
    ac_puts("abicheck: ");
    ac_puts(what);
    ac_puts(" = ");
    if (r < 0) {
        ac_puts("-");
        ac_puts(nos_uitoa((uint32_t)-r, nbuf, sizeof nbuf));
    } else {
        ac_puts(nos_uitoa((uint32_t)r, nbuf, sizeof nbuf));
    }
    ac_puts("\n");
}

static void ac_check(const char *what, int ok) {
    ac_puts("abicheck: ");
    ac_puts(what);
    ac_puts(ok ? " ok\n" : " FAILED\n");
}

static int file_roundtrip(void) {
    static const char text[] = "abicheck file";
    char back[32];
    int ok = 0;
    int fd = nos_create("ABICHK.TMP");
    if (fd < 0) return 0;
    if (nos_write_file(fd, text, sizeof text - 1) == 0) {
        nos_close(fd);
        fd = nos_open("ABICHK.TMP");
        if (fd >= 0) {
            int n = nos_read(fd, back, sizeof back);
            ok = n == (int)(sizeof text - 1) && memcmp(back, text, sizeof text - 1) == 0;
        }
    }
    if (fd >= 0) nos_close(fd);
    if (nos_unlink("ABICHK.TMP") != 0) ok = 0;
    return ok;
}

static int pipe_roundtrip(void) {
    int fds[2];
    char c = 0;
    if (nos_pipe(fds) != 0) return 0;
    int ok = nos_write(fds[1], "p", 1) == 1;
    nos_close(fds[1]);
    ok = ok && nos_read(fds[0], &c, 1) == 1 && c == 'p';
    ok = ok && nos_read(fds[0], &c, 1) == 0;   /* EOF once the writer closed */
    nos_close(fds[0]);
    return ok;
}

static int memory_works(void) {
    intptr_t r = nos_mem_reserve(65536);
    if (r <= 0) return 0;
    volatile unsigned char *m = (volatile unsigned char *)r;
    if (m[0] != 0 || m[65535] != 0) return 0;
    m[65535] = 7;
    return m[65535] == 7;
}

/* The C library's FILE on the file calls (Phase 34-A0): a stored copy of
   this program keeps the calls it uses working on later kernels. */
static int libc_file_works(void) {
    char back[8] = { 0 };
    FILE *f = fopen("ABICHK.TMP", "w+");
    if (!f) return 0;
    int ok = fprintf(f, "%d", 4242) == 4 && fseek(f, 0, SEEK_SET) == 0
             && fread(back, 1, 4, f) == 4 && back[0] == '4' && back[3] == '2';
    ok = fclose(f) == 0 && ok;
    return remove("ABICHK.TMP") == 0 && ok;
}

static int clock_moves(void) {
    uint64_t a = 0, b = 0;
    if (nos_clock(NOS_CLOCK_MONOTONIC, &a) != 0) return 0;
    uint32_t spins = 0;
    do {
        nos_yield();
        if (nos_clock(NOS_CLOCK_MONOTONIC, &b) != 0) return 0;
    } while (b == a && ++spins < 2000000u);
    return b > a;
}

void _start(void) {
    char nbuf[16];
    ac_puts("abicheck: built for ABI ");
    ac_puts(nos_uitoa(BOOLEOS_ABI_MAJOR, nbuf, sizeof nbuf));
    ac_puts(".");
    ac_puts(nos_uitoa(BOOLEOS_ABI_MINOR, nbuf, sizeof nbuf));
    ac_puts("\n");

    ac_check("pid", nos_getpid() > 0);
    ac_result("open missing", nos_open("ABICHK.NO"));
    ac_result("close bad fd", nos_close(77));
    ac_result("unknown call", nos_syscall(9999u, 0, 0, 0));
    ac_result("raw mode 2", nos_set_raw_mode(2));
    ac_check("file", file_roundtrip());
    ac_check("pipe", pipe_roundtrip());
    ac_check("clock", clock_moves());
    ac_check("memory", memory_works());
    ac_result("second reservation", (int)nos_mem_reserve(4096));
    ac_check("sleep", nos_sleep(20) == 0);
    ac_check("libc file", libc_file_works());
    ac_puts("abicheck: done\n");
    nos_exit(0);
}
