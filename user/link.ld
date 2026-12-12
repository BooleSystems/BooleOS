/* SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception */
/* booleos/user/link.ld — user process linker script */

ENTRY(_start)

SECTIONS
{
    . = 0x01000000;

    .text ALIGN(4K) :
    {
        *(.text)
        *(.text.*)
    }

    .rodata ALIGN(4K) :
    {
        *(.rodata)
        *(.rodata.*)
    }

    /* The ABI note libnos puts in every program (kernel/abi_note.h). Kept
       here, before the /DISCARD/ rule below drops every other note; the
       linker gives it a PT_NOTE segment, which exec() reads. */
    .note.booleos ALIGN(4) :
    {
        KEEP(*(.note.booleos))
    }

    .data ALIGN(4K) :
    {
        *(.data)
        *(.data.*)
    }

    .bss ALIGN(4K) :
    {
        *(COMMON)
        *(.bss)
        *(.bss.*)
    }

    /DISCARD/ :
    {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}
