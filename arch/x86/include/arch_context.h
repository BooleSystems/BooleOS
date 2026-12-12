// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/arch/x86/include/arch_context.h - x86 constants for include/arch/context.h.
// Included only through <arch/context.h>.

#ifndef BOOLEOS_X86_ARCH_CONTEXT_H
#define BOOLEOS_X86_ARCH_CONTEXT_H

/* The block isr128 (isr.asm) points g_syscall_frame at: the 8 pusha
   registers followed by the CPU's ring3->ring0 trap frame (eip, cs, eflags,
   user_esp, user_ss). 'popa; iret' on it resumes the caller. */
#define ARCH_SYSCALL_FRAME_WORDS  13
#define ARCH_SYSCALL_FRAME_RETVAL 7    /* the saved EAX: what the syscall returns */

#endif // BOOLEOS_X86_ARCH_CONTEXT_H
