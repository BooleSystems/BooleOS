// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/arch/x86/include/arch_cpu.h - x86 implementation of include/arch/cpu.h.
// Included only through <arch/cpu.h>.

#ifndef BOOLEOS_X86_ARCH_CPU_H
#define BOOLEOS_X86_ARCH_CPU_H

#include <stdint.h>

/* The file exec() loads from an app directory (NAME.APP, docs/compatibility.md
   "Apps with more than one architecture"): one program per architecture, named
   for it, so a 32-bit x86 system reads I686.BAPP and ignores the others
   (I686.ELF before 0.35, when programs were renamed to .bapp). */
#define ARCH_APP_FILE "I686.BAPP"

/* Saves EFLAGS and disables interrupts; irq_restore() puts the saved EFLAGS
   back. Nestable, unlike a bare cli/sti: a section entered with interrupts
   already off (an exception handler, an outer section) leaves them off. */
static inline uint32_t irq_save(void) {
    uint32_t flags;
    __asm__ volatile ("pushf; pop %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static inline void irq_restore(uint32_t flags) {
    __asm__ volatile ("push %0; popf" : : "r"(flags) : "memory", "cc");
}

static inline void cpu_irq_disable(void) { __asm__ volatile ("cli" ::: "memory"); }
static inline void cpu_irq_enable(void)  { __asm__ volatile ("sti" ::: "memory"); }

/* Memory barriers for rings shared with a device (Phase 30,
   docs/compatibility.md R8). x86 keeps stores in order with other stores and
   loads in order with other loads, and an uncached MMIO write is not moved
   ahead of earlier stores, so cpu_wmb() and cpu_rmb() only have to stop the
   compiler. A store followed by a load of another address can still pass
   each other; cpu_mb() orders that too (a locked add to the stack, which
   every x86 CPU has, unlike mfence). ARM64, RISC-V and LoongArch need real
   barrier instructions for all three. */
static inline void cpu_wmb(void) { __asm__ volatile ("" ::: "memory"); }
static inline void cpu_rmb(void) { __asm__ volatile ("" ::: "memory"); }
static inline void cpu_mb(void)  { __asm__ volatile ("lock; addl $0, (%%esp)" ::: "memory", "cc"); }

/* "sti; hlt" in one statement: sti takes effect after the next instruction,
   so an interrupt pending at the sti is delivered after the hlt starts and
   wakes it (docs/scheduler.md, "Idle loop"). */
static inline void cpu_irq_enable_and_wait(void) { __asm__ volatile ("sti; hlt" ::: "memory"); }

static inline void cpu_wait(void) { __asm__ volatile ("hlt" ::: "memory"); }

static inline void cpu_halt_forever(void) __attribute__((noreturn));
static inline void cpu_halt_forever(void) {
    __asm__ volatile ("cli" ::: "memory");
    for (;;) __asm__ volatile ("hlt" ::: "memory");
}

static inline uintptr_t cpu_stack_pointer(void) {
    uintptr_t sp;
    __asm__ volatile ("mov %%esp, %0" : "=r"(sp));
    return sp;
}

static inline void cpu_compiler_barrier(void) { __asm__ volatile ("" ::: "memory"); }

#endif // BOOLEOS_X86_ARCH_CPU_H
