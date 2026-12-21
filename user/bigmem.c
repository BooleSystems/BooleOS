// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/user/bigmem.c - helper of the selftest (Phase 27).
 *
 * A small file with a 12 MB .bss, so exec() has to find 3072 free frames
 * for it, most of them above the 8 MB the identity map covers (the PMM hands
 * out high frames first, docs/memory.md). It checks that the .bss reads as
 * zero, writes a pattern over every byte, reads it back, and prints one line
 * on stdout:
 *     bigmem: OK <free PMM pages while all 12 MB were in use>
 * or "bigmem: FAIL <what>". The selftest starts it with stdout on a pipe,
 * checks the line, and checks that every page came back after it exited.
 * It does nothing useful by hand.
 */
#include "lib/booleos.h"

#define BIGMEM_SIZE (12u * 1024u * 1024u)

static uint8_t g_big[BIGMEM_SIZE];

static void put(const char *s) {
    nos_write(1, s, strlen(s));
}

void _start(void) {
    volatile uint8_t *p = g_big;
    for (uint32_t i = 0; i < BIGMEM_SIZE; i += 4096)
        if (p[i] != 0 || p[i + 4095] != 0) { put("bigmem: FAIL bss not zero\n"); nos_exit(1); }
    for (uint32_t i = 0; i < BIGMEM_SIZE; i++)
        p[i] = (uint8_t)(i ^ (i >> 12) ^ 0x5A);
    for (uint32_t i = 0; i < BIGMEM_SIZE; i++)
        if (p[i] != (uint8_t)(i ^ (i >> 12) ^ 0x5A)) { put("bigmem: FAIL readback\n"); nos_exit(1); }

    nos_sysinfo_t si;
    si.size = sizeof si;
    uint32_t pmm = 0;
    if (nos_sysinfo(&si) == 0) pmm = (uint32_t)(si.mem_free / si.page_size);
    char nbuf[16];
    put("bigmem: OK ");
    put(nos_uitoa(pmm, nbuf, sizeof(nbuf)));
    put("\n");
    nos_exit(0);
}
