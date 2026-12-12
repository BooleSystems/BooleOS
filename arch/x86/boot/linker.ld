/* SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception */
/* booleos/arch/x86/boot/linker.ld
   BooleOS linker script — i686-elf
   The kernel is linked from 1 MB (0x100000), where GRUB loads it. */

ENTRY(_start)

SECTIONS
{
    /* Start at 1 MB */
    . = 0x100000;

    /* Multiboot2 header — must be within the first 32KB of the file */
    .multiboot2 : ALIGN(8)
    {
        KEEP(*(.multiboot2))
    }

    /* Code */
    .text ALIGN(4K) :
    {
        *(.text)
        *(.text.*)
    }

    /* Read-only data (strings, constants) */
    .rodata ALIGN(4K) :
    {
        *(.rodata)
        *(.rodata.*)
    }

    /* Initialized data */
    .data ALIGN(4K) :
    {
        *(.data)
        *(.data.*)
    }

    /* Uninitialized data (BSS) — the stack lives here */
    .bss ALIGN(4K) :
    {
        *(COMMON)
        *(.bss)
        *(.bss.*)
    }

    /* Discard unneeded sections */
    /DISCARD/ :
    {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}
