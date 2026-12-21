// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
#ifndef ELF_H
#define ELF_H

#include <stdint.h>

/* ELF32 header */
typedef struct {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint32_t e_entry;
    uint32_t e_phoff;
    uint32_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} __attribute__((packed)) elf32_ehdr_t;

/* ELF32 program header */
typedef struct {
    uint32_t p_type;
    uint32_t p_offset;
    uint32_t p_vaddr;
    uint32_t p_paddr;
    uint32_t p_filesz;
    uint32_t p_memsz;
    uint32_t p_flags;
    uint32_t p_align;
} __attribute__((packed)) elf32_phdr_t;

#define ELF_MAGIC0    0x7F
#define ELF_MAGIC1    'E'
#define ELF_MAGIC2    'L'
#define ELF_MAGIC3    'F'
#define ELF_CLASS32   1
#define ELF_DATA2LSB  1   /* little-endian */
#define ET_EXEC       2
#define EM_386        3
#define PT_LOAD       1
#define PT_NOTE       4

/* Program headers and segments must lie in [0x00800000, ELF_USER_LIMIT): below
   is the kernel's shared identity map (vmm_map_user_page() refuses it), and
   above it is one page left unmapped, then the user stack (USER_STACK_VIRT,
   0x02000000): a stack that grows past its end faults on that guard page
   instead of running into the program's last segment. */
#define ELF_USER_LIMIT 0x01FFF000u

/* At most this many program headers are examined. */
#define ELF_MAX_PHNUM  64

/*
 * elf_load - load an ELF32 executable into a process address space.
 *
 * cr3         : physical address of the process page directory
 * elf_data    : pointer to the ELF image in kernel-accessible memory
 * size        : size in bytes of that image. EVERY offset the file gives
 *               (program header table, each segment's file data) is checked
 *               against it, and every segment's virtual range against
 *               [0x00800000, ELF_USER_LIMIT) — a file that comes from disk
 *               is not trusted. Nothing is read outside [elf_data,
 *               elf_data + size).
 * entry_point : out — virtual entry point (e_entry)
 *
 * Returns 0 on success, -1 on error (malformed file, out of memory, ...).
 * On a malformed file nothing is mapped for the segments after the bad
 * header was found, but pages mapped for earlier segments are not returned
 * (the caller's address space is abandoned anyway; see PROGRESS.md, the
 * `process_exit()` leak).
 */
int elf_load(uint32_t cr3, const void *elf_data, uint32_t size, uint32_t *entry_point);

/*
 * elf_abi_check - read the BooleOS ABI note of a program (kernel/abi_note.h,
 * docs/compatibility.md R10) and apply a policy to it. Reads only; maps
 * nothing. Every offset is checked against size, like elf_load().
 *
 * The header must already look like an ELF32 file with a program header
 * table inside the file; otherwise the result is ELF_ABI_BAD (elf_load()
 * refuses such a file anyway).
 *
 * major/minor (out, may be 0): the ABI the note names, 0.0 without a note.
 */
typedef struct {
    uint32_t kernel_major, kernel_minor;   /* the ABI this kernel implements */
    uint32_t oldest_major, oldest_minor;   /* the oldest ABI it still runs */
    int      note_required;                /* a program without a note is refused */
} elf_abi_policy_t;

#define ELF_ABI_OK          0   /* note present, ABI from oldest to kernel's */
#define ELF_ABI_OK_OLDER    1   /* loads, but built for an older ABI than the kernel's */
#define ELF_ABI_NO_NOTE     2   /* no note, policy lets it load (before 1.0) */
#define ELF_ABI_TOO_NEW     -1  /* built for a newer ABI: refused */
#define ELF_ABI_TOO_OLD     -2  /* older than the oldest accepted ABI: refused */
#define ELF_ABI_MISSING     -3  /* no note, and the policy requires one: refused */
#define ELF_ABI_BAD         -4  /* malformed header or note: refused */

/* elf_abi_check() that also gives the NOS_NOTE_REQUIRES bits (0 without
   one). Notes are read from every PT_NOTE segment; a key given twice is
   ELF_ABI_BAD. */
int elf_abi_check_req(const void *elf_data, uint32_t size, const elf_abi_policy_t *pol,
                      uint32_t *major, uint32_t *minor, uint32_t *requires);
int elf_abi_check(const void *elf_data, uint32_t size, const elf_abi_policy_t *pol,
                  uint32_t *major, uint32_t *minor);

#endif
