; SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
bits 32

global jump_to_usermode

; void jump_to_usermode(uint32_t entry, uint32_t user_esp)
;
; Jumps from ring 0 to ring 3 via iret.
; Builds the 5-word frame on the stack that iret expects:
;   [ss, esp, eflags, cs, eip]  (ss at the top of the stack before iret)
;
; Destination segments:
;   cs  = 0x1B  (SEG_USER_CODE | RPL=3)
;   ss/ds/es/fs/gs = 0x23  (SEG_USER_DATA | RPL=3)
;
; Start state (Phase 31, docs/compatibility.md R11): EFLAGS = 0x202 (only IF
; and the always-one bit 1), and eax, ebx, ecx, edx, esi, edi, ebp all zero.
; Before 0.31 a program started with the kernel's flags and whatever the
; kernel left in the registers; nothing may come to depend on that.

jump_to_usermode:
    cli                     ; the idle loop calls this with IRQs on: a tick between the segment loads
                            ; would run an IRQ stub that sets DS to the kernel's and, seeing ring 0,
                            ; never puts the user's back, and the program would start with null
                            ; segments (rc.4 review, A4). The iret below restores IF from 0x202.
    mov eax, [esp + 4]      ; entry  (destination eip)
    mov ecx, [esp + 8]      ; user_esp

    ; Update data segments to ring 3 before iret
    mov dx, 0x23
    mov ds, dx
    mov es, dx
    mov fs, dx
    mov gs, dx

    ; Build the iret frame (push bottom-up = ss first)
    push dword 0x23         ; ss  (user data, RPL=3)
    push ecx                ; esp (user stack pointer)
    push dword 0x202        ; eflags: IF = 1, everything else clear
    push dword 0x1B         ; cs  (user code, RPL=3)
    push eax                ; eip (process entry point)

    xor eax, eax
    xor ebx, ebx
    xor ecx, ecx
    xor edx, edx
    xor esi, esi
    xor edi, edi
    xor ebp, ebp
    iret                    ; does not return
