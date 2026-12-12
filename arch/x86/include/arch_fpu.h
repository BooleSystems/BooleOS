// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/arch/x86/include/arch_fpu.h - x86 implementation of
// include/arch/fpu.h. Included only through <arch/fpu.h>.

#ifndef BOOLEOS_X86_ARCH_FPU_H
#define BOOLEOS_X86_ARCH_FPU_H

/* FXSAVE: x87, MMX and SSE registers plus MXCSR, 512 bytes on 16 bytes. */
#define ARCH_FPU_STATE_SIZE  512u
#define ARCH_FPU_STATE_ALIGN 16u

#endif
