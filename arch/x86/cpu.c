// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/arch/x86/cpu.c - the out-of-line part of include/arch/cpu.h.

#include "arch/cpu.h"

// With the IDT empty the CPU cannot deliver the interrupt below (nor the fault
// that raises, nor the double fault after it): a triple fault, which resets it.
void cpu_force_reset(void) {
    static const struct { uint16_t limit; uint32_t base; } __attribute__((packed)) empty_idt = { 0, 0 };
    __asm__ volatile ("cli; lidt %0\n\tint3" : : "m"(empty_idt));
    for (;;) __asm__ volatile ("hlt");
}
