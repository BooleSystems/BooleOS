// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/user/bigprog.c - test program for large executables (Phase 27).
 *
 * It is NOT in the ramfs: the test harness copies build/user/bigprog.bapp to
 * the test disk as BIGPROG.BAPP (tools/test/cases/bigprog.py) and starts it
 * with "run bigprog.bapp", so exec() reads it from FAT16 into the kernel heap.
 *
 * The file carries BIGPROG_DATA_SIZE bytes of initialized data
 * (bigprog_data.bin, made by tools/gen_bigprog_data.py and turned into an
 * object file by objcopy) and has a large .bss. It checks:
 *   - every data byte against the same generator the build used, so a
 *     segment loaded at the wrong place, truncated or copied twice fails;
 *   - that the .bss reads as zero, then that a pattern written over all of
 *     it reads back (the pages are really there and are not shared).
 * The result is one line: "bigprog: OK ..." or "bigprog: FAIL ...".
 */
#include "lib/booleos.h"

#define BIGPROG_DATA_SIZE (1024u * 1024u)    /* keep equal to gen_bigprog_data.py */
#define BIGPROG_SEED      0x0027A001u
#define BIGPROG_BSS_SIZE  (4u * 1024u * 1024u)

extern const uint8_t _binary_bigprog_data_bin_start[];
extern const uint8_t _binary_bigprog_data_bin_end[];

static uint8_t big_bss[BIGPROG_BSS_SIZE];

static void put(const char *s) {
    unsigned n = 0;
    while (s[n]) n++;
    nos_write(1, s, n);
}

static void put_hex(uint32_t v) {
    char b[11] = "0x00000000";
    for (int i = 0; i < 8; i++) {
        unsigned d = (v >> (28 - 4 * i)) & 0xF;
        b[2 + i] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
    }
    put(b);
}

static void fail(const char *what, uint32_t off) {
    put("bigprog: FAIL ");
    put(what);
    put(" at offset ");
    put_hex(off);
    put("\n");
    nos_exit(1);
}

void _start(void) {
    uint32_t size = (uint32_t)(_binary_bigprog_data_bin_end - _binary_bigprog_data_bin_start);
    if (size != BIGPROG_DATA_SIZE)
        fail("data size", size);

    uint32_t x = BIGPROG_SEED;
    for (uint32_t i = 0; i < size; i++) {
        x = x * 1103515245u + 12345u;
        if (_binary_bigprog_data_bin_start[i] != (uint8_t)(x >> 24))
            fail("data", i);
    }

    volatile uint8_t *bss = big_bss;
    for (uint32_t i = 0; i < BIGPROG_BSS_SIZE; i++)
        if (bss[i] != 0)
            fail("bss not zero", i);
    for (uint32_t i = 0; i < BIGPROG_BSS_SIZE; i++)
        bss[i] = (uint8_t)(i * 7u + (i >> 12));
    for (uint32_t i = 0; i < BIGPROG_BSS_SIZE; i++)
        if (bss[i] != (uint8_t)(i * 7u + (i >> 12)))
            fail("bss readback", i);

    put("bigprog: OK data ");
    put_hex(size);
    put(" bss ");
    put_hex(BIGPROG_BSS_SIZE);
    put("\n");
    nos_exit(0);
}
