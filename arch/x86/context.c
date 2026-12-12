// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/arch/x86/context.c - x86 side of include/arch/context.h.
//
// A saved kernel stack, as context_switch.asm leaves it and expects it:
// ebp, ebx, esi, edi (popped in that order) and then the return address.

#include "arch/context.h"
#include "gdt.h"
#include "tss.h"
#include "usermode.h"

extern void isr128_resume(void);   /* isr.asm: 'popa; iret' on the frame above it */

static uint32_t *stack_push(uint32_t *stack, uint32_t value) {
    stack--;
    *stack = value;
    return stack;
}

/* The four callee-saved registers context_switch() pops, all 0, under ret_to. */
static uint32_t *push_switch_frame(uint32_t *sp, uint32_t ret_to) {
    sp = stack_push(sp, ret_to);
    sp = stack_push(sp, 0);   /* edi */
    sp = stack_push(sp, 0);   /* esi */
    sp = stack_push(sp, 0);   /* ebx */
    sp = stack_push(sp, 0);   /* ebp */
    return sp;
}

void arch_set_kernel_stack(uintptr_t stack_top) {
    tss_set_stack(SEG_KERNEL_DATA, (uint32_t)stack_top);
}

void arch_enter_user(uintptr_t entry, uintptr_t user_sp) {
    jump_to_usermode(entry, user_sp);
    __builtin_unreachable();
}

uint32_t arch_stack_for_new(void *stack_top, void (*entry)(void)) {
    return (uint32_t)push_switch_frame((uint32_t *)stack_top, (uint32_t)entry);
}

/* From the top down: the 13-word system call frame, then the same switch
   frame a new process gets, except that the "return address" is
   isr128_resume. The first time the scheduler runs the child,
   context_switch()'s pop/ret lands there, and 'popa; iret' resumes exactly
   where the parent's fork() was, with the return value the caller set. */
uint32_t arch_stack_for_fork(void *stack_top, const uint32_t *saved_frame) {
    uint32_t *frame = (uint32_t *)stack_top - ARCH_SYSCALL_FRAME_WORDS;
    for (int i = 0; i < ARCH_SYSCALL_FRAME_WORDS; i++) frame[i] = saved_frame[i];
    return (uint32_t)push_switch_frame(frame, (uint32_t)isr128_resume);
}
