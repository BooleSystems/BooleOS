; SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
; tools/test/drivercheck/check.asm
; A tiny Multiboot2 kernel that the driver_check case boots on every test
; driver (Phase 33). It is NOT BooleOS: it checks the harness itself, so a
; driver that cannot see a failure is caught before it reports a pass.
;
;   (default)   prints "DRIVERCHECK: alive" on COM1, writes "DRIVERCHECK"
;               into VGA text memory, then echoes each PS/2 scancode it
;               reads as "KEY xx" (hex) on COM1, forever.
;   -DTRIPLE    prints "DRIVERCHECK: alive", then loads an empty IDT and
;               raises int3: a triple fault, which the driver has to report
;               as a dead VM (QEMU -no-reboot exits, Bochs panics).
;   -DSILENT    prints nothing and halts: a wait for output has to time out.

bits 32
section .text
align 8
mb_header:
    dd 0xE85250D6                                   ; Multiboot2 magic
    dd 0                                            ; i386
    dd mb_end - mb_header
    dd -(0xE85250D6 + 0 + (mb_end - mb_header))
    dw 0, 0                                         ; end tag
    dd 8
mb_end:

global _start
_start:
    mov esp, stack_top
    call serial_init
%ifdef SILENT
    jmp halt
%endif
    mov esi, msg_alive
    call puts
    ; "DRIVERCHECK" white on blue at the top left of the text screen
    mov esi, msg_screen
    mov edi, 0xB8000
.scr:
    mov al, [esi]
    test al, al
    jz .scr_done
    mov [edi], al
    mov byte [edi + 1], 0x1F
    inc esi
    add edi, 2
    jmp .scr
.scr_done:
%ifdef TRIPLE
    lidt [empty_idt]
    int3
%endif
.key:
    in al, 0x64                     ; i8042 status: output buffer full?
    test al, 1
    jz .key
    in al, 0x60
    mov bl, al
    mov esi, msg_key
    call puts
    mov al, bl
    shr al, 4
    call puthex
    mov al, bl
    and al, 0x0F
    call puthex
    mov al, 13
    call putc
    mov al, 10
    call putc
    jmp .key

halt:
    cli
.h: hlt
    jmp .h

; serial_init: COM1 at 115200 baud, 8N1, FIFO on. A BIOS need not set the
; port up: SeaBIOS on Bochs leaves the line control register at 0, which is
; 5 data bits, and every byte came out with its top 3 bits cut off.
serial_init:
    mov dx, 0x3F9
    xor al, al
    out dx, al                      ; no interrupts
    mov dx, 0x3FB
    mov al, 0x80
    out dx, al                      ; DLAB on
    mov dx, 0x3F8
    mov al, 1
    out dx, al                      ; divisor 1 = 115200 baud
    mov dx, 0x3F9
    xor al, al
    out dx, al
    mov dx, 0x3FB
    mov al, 0x03
    out dx, al                      ; DLAB off, 8 bits, no parity, 1 stop bit
    mov dx, 0x3FA
    mov al, 0xC7
    out dx, al                      ; FIFO on and cleared
    mov dx, 0x3FC
    mov al, 0x03
    out dx, al                      ; DTR, RTS
    ret

; putc: AL to COM1
putc:
    push edx
    push eax
    mov dx, 0x3FD
.wait:
    in al, dx
    test al, 0x20
    jz .wait
    pop eax
    mov dx, 0x3F8
    out dx, al
    pop edx
    ret

puthex:
    and al, 0x0F
    add al, '0'
    cmp al, '9'
    jbe .digit
    add al, 'A' - '9' - 1
.digit:
    jmp putc

; puts: the 0-terminated string at ESI
puts:
    mov al, [esi]
    test al, al
    jz .done
    call putc
    inc esi
    jmp puts
.done:
    ret

section .data
msg_alive:  db "DRIVERCHECK: alive", 13, 10, 0
msg_screen: db "DRIVERCHECK", 0
msg_key:    db "KEY ", 0
empty_idt:  dw 0
            dd 0

section .bss
align 16
    resb 4096
stack_top:
