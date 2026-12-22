// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* Host tests only (make test-input): there are no interrupts to turn off. */
#ifndef HOSTSTUB_ARCH_CPU_H
#define HOSTSTUB_ARCH_CPU_H
#include <stdint.h>
static inline uint32_t irq_save(void) { return 0; }
static inline void irq_restore(uint32_t flags) { (void)flags; }
#endif
