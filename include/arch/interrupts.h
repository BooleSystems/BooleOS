// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/include/arch/interrupts.h - interrupt setup and device IRQ lines (Phase 27-B).
//
// Device interrupts are named by their IRQ line (0 = timer, 1 = keyboard,
// 14/15 = IDE channels on a PC), not by a CPU vector: how a line reaches the
// processor (x86: the 8259 PIC and IDT vectors 32-47) is the architecture's
// business. Exceptions and the system call entry are installed by
// arch_interrupts_init() and need nothing from the caller.

#ifndef BOOLEOS_ARCH_INTERRUPTS_H
#define BOOLEOS_ARCH_INTERRUPTS_H

#include <stdint.h>

// Called with the number the architecture gave the interrupt (on x86, the
// IDT vector). Handlers that serve one line ignore it.
typedef void (*irq_handler_t)(uint32_t vector);

// Boot steps, in this order, before interrupts are enabled. They are split so
// kmain can print one progress line per step.
void arch_cpu_tables_init(void);       // x86: GDT and TSS
void arch_irq_controller_init(void);   // x86: remaps the PIC, every line masked
void arch_interrupts_init(void);       // x86: IDT (exceptions, IRQ stubs, int 0x80)

// Installs handler for IRQ line "line" and unmasks that line (and whatever
// the line needs to reach the CPU, such as the PIC cascade line for 8-15).
void arch_irq_install(uint8_t line, irq_handler_t handler);

// Name of a CPU exception, for the crash screen and Safe Mode.
const char *exception_name(uint32_t int_no);

#endif // BOOLEOS_ARCH_INTERRUPTS_H
