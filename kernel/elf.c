// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
#include "elf.h"
#include "memory/pmm.h"
#include "memory/vmm.h"
#include "abi_note.h"
#include <stdint.h>

/* Copy len bytes from src to dst without libc. */
static void memcpy8(uint8_t *dst, const uint8_t *src, uint32_t len) {
    for (uint32_t i = 0; i < len; i++)
        dst[i] = src[i];
}

/* Zero len bytes at dst. */
static void memzero8(uint8_t *dst, uint32_t len) {
    for (uint32_t i = 0; i < len; i++)
        dst[i] = 0;
}

int elf_load(uint32_t cr3, const void *elf_data, uint32_t size, uint32_t *entry_point) {
    const uint8_t      *base = (const uint8_t *)elf_data;
    const elf32_ehdr_t *ehdr = (const elf32_ehdr_t *)base;

    if (!elf_data || !entry_point || size < sizeof(elf32_ehdr_t)) return -1;

    /* Validate magic */
    if (ehdr->e_ident[0] != ELF_MAGIC0 ||
        ehdr->e_ident[1] != ELF_MAGIC1 ||
        ehdr->e_ident[2] != ELF_MAGIC2 ||
        ehdr->e_ident[3] != ELF_MAGIC3)
        return -1;

    if (ehdr->e_ident[4] != ELF_CLASS32)  return -1;  /* not 32-bit */
    if (ehdr->e_ident[5] != ELF_DATA2LSB) return -1;  /* not little-endian */
    if (ehdr->e_type      != ET_EXEC)      return -1;  /* not executable */
    if (ehdr->e_machine   != EM_386)       return -1;  /* not x86 */

    /* The program header table must fit inside the file (64-bit math: the
       fields are 32-bit and their product/sum can wrap). */
    if (ehdr->e_phnum > ELF_MAX_PHNUM)                 return -1;
    if (ehdr->e_phnum != 0) {
        if (ehdr->e_phentsize < sizeof(elf32_phdr_t))  return -1;
        uint64_t ph_end = (uint64_t)ehdr->e_phoff +
                          (uint64_t)ehdr->e_phnum * ehdr->e_phentsize;
        if (ph_end > size)                             return -1;
    }

    /* Validate EVERY program header before mapping anything: a bad header
       found half way would otherwise leave earlier segments mapped. */
    for (uint16_t i = 0; i < ehdr->e_phnum; i++) {
        const elf32_phdr_t *ph = (const elf32_phdr_t *)
            (base + ehdr->e_phoff + (uint32_t)i * ehdr->e_phentsize);

        if (ph->p_type != PT_LOAD || ph->p_memsz == 0)
            continue;

        if (ph->p_filesz > ph->p_memsz)                          return -1;
        /* p_offset only means something when there is file data: a pure .bss
           segment (filesz == 0) commonly has an offset AT or PAST the end of
           the file, and is perfectly valid. */
        if (ph->p_filesz != 0 &&
            (uint64_t)ph->p_offset + ph->p_filesz > size)        return -1;
        if (ph->p_vaddr < 0x00800000u)                           return -1;
        if ((uint64_t)ph->p_vaddr + ph->p_memsz > ELF_USER_LIMIT) return -1;
    }

    /* Iterate program headers */
    for (uint16_t i = 0; i < ehdr->e_phnum; i++) {
        const elf32_phdr_t *ph = (const elf32_phdr_t *)
            (base + ehdr->e_phoff + (uint32_t)i * ehdr->e_phentsize);

        if (ph->p_type != PT_LOAD)
            continue;

        uint32_t vaddr  = ph->p_vaddr;
        uint32_t memsz  = ph->p_memsz;
        uint32_t filesz = ph->p_filesz;

        if (memsz == 0)
            continue;

        /* Map every page covered by [vaddr, vaddr+memsz) (no overflow: the
           range was validated above to end at or below ELF_USER_LIMIT). */
        uint32_t page_start = vaddr & ~(PAGE_SIZE - 1);
        uint32_t page_end   = (vaddr + memsz + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

        for (uint32_t va = page_start; va < page_end; va += PAGE_SIZE) {
            /* A page an earlier segment already mapped (two PT_LOAD segments
               sharing a page) is reused as it is: mapping a fresh frame over
               it would leak the first one and wipe that segment's data. */
            if (vmm_get_phys_from_dir(cr3, va))
                continue;

            uint32_t phys = pmm_alloc_page();
            if (!phys)
                return -1;

            /* Zero the frame through the direct map */
            memzero8((uint8_t *)phys_to_virt(phys), PAGE_SIZE);
            if (vmm_map_user_page(cr3, va, phys) != 0) {
                pmm_free_page(phys);
                return -1;
            }
        }

        /* Copy file data into mapped virtual pages.
         * Since we're still in the kernel with the process CR3 not yet active,
         * we write through the direct map (phys_to_virt()).
         * Walk page by page to resolve vaddr → phys via the page directory. */
        const uint8_t *src = base + ph->p_offset;
        uint32_t       copied = 0;

        while (copied < filesz) {
            uint32_t va      = vaddr + copied;
            uint32_t phys    = vmm_get_phys_from_dir(cr3, va);
            uint32_t pg_off  = va & (PAGE_SIZE - 1);
            uint32_t chunk   = PAGE_SIZE - pg_off;
            if (chunk > filesz - copied)
                chunk = filesz - copied;

            memcpy8((uint8_t *)phys_to_virt(phys) + pg_off, src + copied, chunk);
            copied += chunk;
        }
    }

    *entry_point = ehdr->e_entry;
    return 0;
}

/* ABI note (Phase 28, docs/compatibility.md R10). */

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int abi_less(uint32_t amaj, uint32_t amin, uint32_t bmaj, uint32_t bmin) {
    return amaj < bmaj || (amaj == bmaj && amin < bmin);
}

/* Looks for the BooleOS note in the notes of one PT_NOTE segment:
   1 found (out filled), 0 not there, -1 malformed. */
static int find_note(const uint8_t *seg, uint32_t len, uint32_t *maj, uint32_t *min) {
    uint32_t off = 0;
    while (len - off >= 12) {
        uint32_t namesz = rd32(seg + off), descsz = rd32(seg + off + 4), type = rd32(seg + off + 8);
        uint64_t name_end = (uint64_t)off + 12 + ((namesz + 3u) & ~3u);
        uint64_t desc_end = name_end + ((descsz + 3u) & ~3u);
        if (namesz > len || descsz > len || desc_end > len) return -1;
        const uint8_t *name = seg + off + 12;
        if (type == NT_BOOLEOS_ABI && namesz == sizeof(BOOLEOS_NOTE_NAME)) {
            int same = 1;
            for (uint32_t i = 0; i < namesz; i++)
                if (name[i] != (uint8_t)BOOLEOS_NOTE_NAME[i]) same = 0;
            if (same) {
                if (descsz < 8) return -1;
                *maj = rd32(seg + name_end);
                *min = rd32(seg + name_end + 4);
                return 1;
            }
        }
        off = (uint32_t)desc_end;
    }
    return 0;
}

int elf_abi_check(const void *elf_data, uint32_t size, const elf_abi_policy_t *pol,
                  uint32_t *major, uint32_t *minor) {
    const uint8_t      *base = (const uint8_t *)elf_data;
    const elf32_ehdr_t *ehdr = (const elf32_ehdr_t *)base;
    uint32_t maj = 0, min = 0;
    int found = 0;

    if (major) *major = 0;
    if (minor) *minor = 0;
    if (!elf_data || !pol || size < sizeof(elf32_ehdr_t)) return ELF_ABI_BAD;
    if (ehdr->e_ident[0] != ELF_MAGIC0 || ehdr->e_ident[1] != ELF_MAGIC1 ||
        ehdr->e_ident[2] != ELF_MAGIC2 || ehdr->e_ident[3] != ELF_MAGIC3)
        return ELF_ABI_BAD;
    if (ehdr->e_phnum > ELF_MAX_PHNUM) return ELF_ABI_BAD;
    if (ehdr->e_phnum != 0) {
        if (ehdr->e_phentsize < sizeof(elf32_phdr_t)) return ELF_ABI_BAD;
        if ((uint64_t)ehdr->e_phoff + (uint64_t)ehdr->e_phnum * ehdr->e_phentsize > size)
            return ELF_ABI_BAD;
    }

    for (uint16_t i = 0; i < ehdr->e_phnum && !found; i++) {
        const elf32_phdr_t *ph = (const elf32_phdr_t *)
            (base + ehdr->e_phoff + (uint32_t)i * ehdr->e_phentsize);
        if (ph->p_type != PT_NOTE) continue;
        if ((uint64_t)ph->p_offset + ph->p_filesz > size) return ELF_ABI_BAD;
        int r = find_note(base + ph->p_offset, ph->p_filesz, &maj, &min);
        if (r < 0) return ELF_ABI_BAD;
        found = r;
    }

    if (major) *major = maj;
    if (minor) *minor = min;
    if (!found) return pol->note_required ? ELF_ABI_MISSING : ELF_ABI_NO_NOTE;
    if (abi_less(pol->kernel_major, pol->kernel_minor, maj, min)) return ELF_ABI_TOO_NEW;
    if (abi_less(maj, min, pol->oldest_major, pol->oldest_minor)) return ELF_ABI_TOO_OLD;
    if (abi_less(maj, min, pol->kernel_major, pol->kernel_minor)) return ELF_ABI_OK_OLDER;
    return ELF_ABI_OK;
}
