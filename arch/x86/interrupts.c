// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/arch/x86/interrupts.c - x86 side of include/arch/interrupts.h.
// The GDT/TSS, the 8259 PIC and the IDT stay in their own files; this only
// gives them the architecture-neutral names the kernel calls.

#include "arch/interrupts.h"
#include "gdt.h"
#include "idt.h"
#include "pic.h"

#define PIC_VECTOR_BASE 32   /* pic_init() remaps IRQ 0-15 to vectors 32-47 */
#define PIC_CASCADE     2    /* the slave PIC's line on the master */

void arch_cpu_tables_init(void) { gdt_init(); }   /* also loads the TSS */

void arch_irq_controller_init(void) {
    pic_init();
    for (int i = 0; i < 16; i++) pic_mask_irq((uint8_t)i);
}

void arch_interrupts_init(void) { idt_init(); }

void arch_irq_install(uint8_t line, irq_handler_t handler) {
    idt_register_handler((uint8_t)(PIC_VECTOR_BASE + line), handler);
    if (line >= 8)
        pic_unmask_irq(PIC_CASCADE);   /* lines 8-15 reach the CPU only through it */
    pic_unmask_irq(line);
}
