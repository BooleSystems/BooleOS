// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/include/arch/fpu.h - floating point and vector registers of a
// program (Phase 31, docs/compatibility.md R11).
//
//   ARCH_FPU_STATE_SIZE    bytes one saved state takes
//   ARCH_FPU_STATE_ALIGN   alignment the save area needs
//   void arch_fpu_init(void)
//       turns the unit on at boot and records the state a new program starts
//       with; the kernel itself never uses these registers
//   void arch_fpu_save(void *area)
//       stores the registers of whatever ran last into area
//   void arch_fpu_restore(const void *area)
//       loads area into the registers
//   void arch_fpu_fresh(void *area)
//       fills area with the start state (as after reset, every exception masked)
//
// The scheduler restores a process's state before it runs and saves it when it
// stops, so two programs using floating point never see each other's values.

#ifndef BOOLEOS_ARCH_FPU_H
#define BOOLEOS_ARCH_FPU_H

#include "arch_fpu.h"

void arch_fpu_init(void);
void arch_fpu_save(void *area);
void arch_fpu_restore(const void *area);
void arch_fpu_fresh(void *area);

#endif // BOOLEOS_ARCH_FPU_H
