// SPDX-License-Identifier: MIT
/* booleos/user/lib/arch/x86/nos_arch.h - the only machine code of libnos on
 * 32-bit x86 (Phase 28, docs/compatibility.md). Everything in user/ above
 * this directory is plain C: a program reaches the kernel only through the
 * libnos functions, and libnos reaches it only through these.
 *
 * System call: int $0x80, number in eax, arguments in ebx, ecx, edx, result
 * in eax (docs/syscalls.md). "=a"(ret) keeps the compiler from assuming
 * eax survives the call.
 */
#ifndef NOS_ARCH_H
#define NOS_ARCH_H

#include <stdint.h>
#include <stddef.h>

#define NOS_ARCH_NAME "x86"

static inline uintptr_t nos_arch_syscall(uint32_t num, uintptr_t a, uintptr_t b, uintptr_t c) {
    uint32_t ret;
    __asm__ volatile ("int $0x80"
        : "=a"(ret) : "0"(num), "b"(a), "c"(b), "d"(c) : "memory");
    return ret;
}

/* Debug faults for the crash tests (shell `crash`): kind 0 divides by
   zero (#DE), 1 reads an unmapped address (#PF), 2 loads a bad segment
   selector (#GP). Does not return when the fault is taken. */
static inline void nos_arch_fault(int kind) {
    if (kind == 0) {
        /* 1 / 0 with a real div, so the compiler cannot fold or drop it */
        __asm__ volatile ("xor %%edx, %%edx\n\tmov $1, %%eax\n\txor %%ecx, %%ecx\n\tdiv %%ecx"
                          : : : "eax", "ecx", "edx", "cc");
    } else if (kind == 1) {
        volatile uint32_t v = *(volatile uint32_t *)0xDEADBEEFu;   /* not mapped for anyone */
        (void)v;
    } else if (kind == 2) {
        /* 0xFFFF is far beyond the GDT: loading it into a segment register is a #GP */
        __asm__ volatile ("mov $0xFFFF, %%ax\n\tmov %%ax, %%ds" : : : "ax", "memory");
    }
}

/* A system call made with DS and ES loaded with the null selector and the
   direction flag set, as a program that did not clean up after itself would
   leave them. The kernel must take nothing from either (rc.3). The program's
   own segments and flag are restored on return. */
static inline uintptr_t nos_arch_syscall_dirty(uint32_t num, uintptr_t a, uintptr_t b, uintptr_t c) {
    uint32_t ret;
    __asm__ volatile ("push %%ds\n\t"
                      "push %%es\n\t"
                      "xor %%esi, %%esi\n\t"
                      "mov %%si, %%ds\n\t"
                      "mov %%si, %%es\n\t"
                      "std\n\t"
                      "int $0x80\n\t"
                      "cld\n\t"
                      "pop %%es\n\t"
                      "pop %%ds"
        : "=a"(ret) : "0"(num), "b"(a), "c"(b), "d"(c) : "esi", "memory", "cc");
    return ret;
}

/* The flags register (EFLAGS) as the program sees it. */
static inline uint32_t nos_arch_flags(void) {
    uint32_t f;
    /* The value goes to a register: a pop to a memory operand addressed
       through esp is compiled wrong by some GCC 13 builds (off by 4). */
    __asm__ volatile ("pushfl\n\tpopl %0" : "=r"(f));
    return f;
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
