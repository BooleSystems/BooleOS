// SPDX-License-Identifier: MIT
/* booleos/user/lib/arch/x86_64/nos_arch.h - libnos on x86-64, for the
 * portability build only (Phase 28, docs/compatibility.md): there is no
 * 64-bit kernel yet, so nothing here runs. The test case portable_build
 * compiles libnos and every program against this file with the host gcc
 * (-m64), so code that only works on 32-bit x86 (a pointer kept in a
 * uint32_t, inline assembly outside user/lib/arch/) fails the build now.
 *
 * The register use below is a placeholder, not an ABI: the real 64-bit
 * system call entry is decided with the x86-64 port (after 1.0).
 */
#ifndef NOS_ARCH_H
#define NOS_ARCH_H

#include <stdint.h>
#include <stddef.h>

#define NOS_ARCH_NAME "x86_64"

static inline uintptr_t nos_arch_syscall(uint32_t num, uintptr_t a, uintptr_t b, uintptr_t c) {
    uint64_t ret;
    __asm__ volatile ("syscall"
        : "=a"(ret) : "0"((uint64_t)num), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return (uintptr_t)ret;   /* the whole register: a call that returns an address must not lose its top half (rc.5, B2) */
}

static inline void nos_arch_fault(int kind) {
    if (kind == 0) {
        __asm__ volatile ("xor %%edx, %%edx\n\tmov $1, %%eax\n\txor %%ecx, %%ecx\n\tdiv %%ecx"
                          : : : "eax", "ecx", "edx", "cc");
    } else if (kind == 1) {
        volatile uint32_t v = *(volatile uint32_t *)(uintptr_t)0xDEADBEEFu;
        (void)v;
    } else if (kind == 2) {
        __asm__ volatile ("ud2");
    }
}

/* No segment state to dirty in 64-bit mode: an ordinary call. */
static inline uintptr_t nos_arch_syscall_dirty(uint32_t num, uintptr_t a, uintptr_t b, uintptr_t c) {
    return nos_arch_syscall(num, a, b, c);
}

/* The flags register (RFLAGS, low 32 bits) as the program sees it. */
static inline uint32_t nos_arch_flags(void) {
    uint64_t f;
    __asm__ volatile ("pushfq\n\tpopq %0" : "=r"(f));
    return (uint32_t)f;
}

/* Block copy and fill for memcpy/memmove/memset (user/lib/booleos.c).
   The direction flag is clear on entry per the ABI; the backward copy sets
   it and clears it again. copy_back copies n bytes ending at d + n - 1 from
   s + n - 1, downward. */
static inline void nos_arch_copy_fwd(void *d, const void *s, size_t n) {
    __asm__ volatile ("rep movsb" : "+D"(d), "+S"(s), "+c"(n) : : "memory");
}

static inline void nos_arch_fill(void *d, int c, size_t n) {
    __asm__ volatile ("rep stosb" : "+D"(d), "+c"(n) : "a"(c) : "memory");
}

static inline void nos_arch_copy_back(void *d, const void *s, size_t n) {
    uint8_t *dd = (uint8_t *)d + n - 1;
    const uint8_t *ss = (const uint8_t *)s + n - 1;
    __asm__ volatile ("std; rep movsb; cld" : "+D"(dd), "+S"(ss), "+c"(n) : : "memory", "cc");
}

#endif /* NOS_ARCH_H */
