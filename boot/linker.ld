/* booleos/boot/linker.ld
   Linker script do BooleOS — x86_64-elf
   O kernel é linkado a partir de 1MB (0x100000), que é onde o GRUB carrega. */

ENTRY(_start)

SECTIONS
{
    /* Começa em 1MB */
    . = 0x100000;

    /* Multiboot2 header — must be within the first 32KB of the file */
    .multiboot2 : ALIGN(8)
    {
        KEEP(*(.multiboot2))
    }

    /* Código */
    .text ALIGN(4K) :
    {
        *(.text)
        *(.text.*)
    }

    /* Dados somente leitura (strings, constantes) */
    .rodata ALIGN(4K) :
    {
        *(.rodata)
        *(.rodata.*)
    }

    /* Dados inicializados */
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

    /* Descarta seções desnecessárias */
    /DISCARD/ :
    {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}
