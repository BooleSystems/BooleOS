// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/arch/x86/fpu.c - the x87/SSE unit for user programs (Phase 31).
//
// The kernel is built with -mno-sse -mno-mmx -mno-80387 and never touches these
// registers, so they hold the user program's values from the moment it is
// interrupted until the scheduler saves them (eager save on every switch; the
// lazy CR0.TS trick saves time but needs a #NM handler and gets SMP wrong).
//
// FXSAVE/FXRSTOR need CPUID.1:EDX.FXSR (bit 24), present on every CPU since the
// Pentium II and in QEMU's default model. Without it the kernel saves the x87
// part only, with FNSAVE/FRSTOR (108 bytes, same area), and programs must not
// use SSE; docs/scheduler.md says so.

#include <arch/fpu.h>
#include <stdint.h>

#define CR0_MP (1u << 1)
#define CR0_EM (1u << 2)
#define CR0_TS (1u << 3)
#define CR0_NE (1u << 5)
#define CR4_OSFXSR     (1u << 9)
#define CR4_OSXMMEXCPT (1u << 10)
#define CPUID_FXSR (1u << 24)
#define CPUID_SSE  (1u << 25)
#define CPUID_SSE2 (1u << 26)

static int g_fxsr;
static uint32_t g_features;   /* ARCH_CPU_* */

uint32_t arch_cpu_features(void) { return g_features; }
static uint8_t g_fresh[ARCH_FPU_STATE_SIZE] __attribute__((aligned(ARCH_FPU_STATE_ALIGN)));

void arch_fpu_save(void *area) {
    if (g_fxsr) __asm__ volatile ("fxsave (%0)" : : "r"(area) : "memory");
    else        __asm__ volatile ("fnsave (%0); frstor (%0)" : : "r"(area) : "memory");
}

void arch_fpu_restore(const void *area) {
    if (g_fxsr) __asm__ volatile ("fxrstor (%0)" : : "r"(area) : "memory");
    else        __asm__ volatile ("frstor (%0)" : : "r"(area) : "memory");
}

void arch_fpu_fresh(void *area) {
    uint8_t *d = (uint8_t *)area;
    for (uint32_t i = 0; i < ARCH_FPU_STATE_SIZE; i++) d[i] = g_fresh[i];
}

void arch_fpu_init(void) {
    uint32_t a = 1, b, c, d;
    __asm__ volatile ("cpuid" : "+a"(a), "=b"(b), "=c"(c), "=d"(d));
    g_fxsr = (d & CPUID_FXSR) != 0;

    uint32_t cr0;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
    cr0 &= ~(CR0_EM | CR0_TS);       /* real unit, no trap on use */
    cr0 |= CR0_MP | CR0_NE;          /* WAIT checks TS; x87 errors as #MF, not IRQ13 */
    __asm__ volatile ("mov %0, %%cr0" : : "r"(cr0) : "memory");

    if (g_fxsr) {
        uint32_t cr4;
        __asm__ volatile ("mov %%cr4, %0" : "=r"(cr4));
        cr4 |= CR4_OSFXSR;
        if (d & CPUID_SSE) cr4 |= CR4_OSXMMEXCPT;   /* SSE errors as #XM */
        __asm__ volatile ("mov %0, %%cr4" : : "r"(cr4) : "memory");
        /* SSE2 is usable only with FXSAVE turned on, which saves its registers */
        if ((d & CPUID_SSE) && (d & CPUID_SSE2)) g_features |= ARCH_CPU_SSE2;
    }

    /* The start state: FNINIT (control word 0x037F, every x87 exception
       masked, empty stack) and, with FXSR, MXCSR 0x1F80 (every SSE exception
       masked, round to nearest), the values the System V i386 ABI expects. */
    __asm__ volatile ("fninit");
    if (g_fxsr && (d & CPUID_SSE)) {
        uint32_t mxcsr = 0x1F80u;
        __asm__ volatile ("ldmxcsr %0" : : "m"(mxcsr));
    }
    arch_fpu_save(g_fresh);
}
