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

    /* The IDT (2 MB), the PMM's bitmap and counts and the kernel page tables
       (3 MB) live at fixed addresses outside the image. This empty section
       claims everything up to 4 MB, so GRUB loads the modules (the ramfs)
       and the Multiboot2 information above it; without it they land right
       after the kernel, and a ramfs of more than about 650 KB is overwritten
       by those structures. */
    _low_reserved = ALIGN(., 4K);
    .low_reserved _low_reserved (NOLOAD) :
    {
        . = . + (0x400000 - _low_reserved);
    }
    ASSERT(_low_reserved <= 0x200000, "the kernel image reached the IDT at 2 MB")

    /* Discard unneeded sections */
    /DISCARD/ :
    {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}
