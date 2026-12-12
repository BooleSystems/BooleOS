// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/include/arch/context.h - kernel stacks, context switch, user entry (Phase 27-B).
//
// The scheduler and process.c decide WHO runs; these functions are HOW the
// processor gets there. The layout of a saved kernel stack belongs to the
// architecture, so process.c asks for one instead of building it.

#ifndef BOOLEOS_ARCH_CONTEXT_H
#define BOOLEOS_ARCH_CONTEXT_H

#include <stdint.h>
#include "arch_context.h"   // ARCH_SYSCALL_FRAME_WORDS, ARCH_SYSCALL_FRAME_RETVAL

// Saves the current kernel stack pointer in *old_sp, loads address space
// new_dir (a physical page directory) and continues on new_sp. Returns when
// something switches back to *old_sp.
void context_switch(uint32_t *old_sp, uint32_t new_sp, uint32_t new_dir);

// The kernel stack the CPU uses when an interrupt or system call arrives from
// user mode (x86: TSS.esp0). Set before running a process.
void arch_set_kernel_stack(uintptr_t stack_top);

// Leaves the kernel for user mode at entry, with user stack user_sp.
// Does not return.
void arch_enter_user(uintptr_t entry, uintptr_t user_sp) __attribute__((noreturn));

// Prepares a new kernel stack (stack_top = one past its highest byte) so the
// first context_switch() to it starts entry(). Returns the stack pointer to
// store for the process.
uint32_t arch_stack_for_new(void *stack_top, void (*entry)(void));

// Prepares the kernel stack of a fork() child: the first context_switch() to
// it returns to user mode with the registers in saved_frame (the parent's
// system call frame, ARCH_SYSCALL_FRAME_WORDS words, with the return value
// already set to 0 by the caller). Returns the stack pointer to store.
uint32_t arch_stack_for_fork(void *stack_top, const uint32_t *saved_frame);

#endif // BOOLEOS_ARCH_CONTEXT_H
