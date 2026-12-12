// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/include/arch/cpu.h - architecture-neutral CPU control (Phase 27-B).
//
// What the rest of the kernel may ask of the processor itself. Each
// architecture implements these as static inline functions in its own
// arch_cpu.h, found through -I arch/<name>/include (docs/arch.md). Files
// outside arch/ include this header, never the architecture's own.
//
//   uint32_t  irq_save(void)         interrupts off; returns the previous state
//   void      irq_restore(uint32_t)  puts back what irq_save() returned (nestable)
//   void      cpu_irq_disable(void)  interrupts off
//   void      cpu_irq_enable(void)   interrupts on
//   void      cpu_irq_enable_and_wait(void)
//                                    interrupts on and wait for the next one, as
//                                    one step: an interrupt that arrives in
//                                    between still ends the wait
//   void      cpu_wait(void)         wait for the next interrupt, interrupt
//                                    state unchanged
//   void      cpu_halt_forever(void) interrupts off and stop for good
//   uintptr_t cpu_stack_pointer(void) the current stack pointer
//   void      cpu_compiler_barrier(void)
//                                    keeps the compiler from moving memory
//                                    accesses across this point
//   void      cpu_wmb(void)          stores before it reach memory before
//                                    stores after it (fill a ring entry, then
//                                    tell the device)
//   void      cpu_rmb(void)          loads after it see memory at least as new
//                                    as loads before it (read a status the
//                                    device wrote, then the data)
//   void      cpu_mb(void)           both, and stores before loads
//
// The state irq_save() returns is a uint32_t today (x86 EFLAGS); a port
// whose flags do not fit widens it here and at its callers.

#ifndef BOOLEOS_ARCH_CPU_H
#define BOOLEOS_ARCH_CPU_H

#include <stdint.h>
#include "arch_cpu.h"

// Fault the processor into a reset, for the crash path when the normal reset
// did not happen (arch/<name>, not inline).
void cpu_force_reset(void) __attribute__((noreturn));

#endif // BOOLEOS_ARCH_CPU_H
