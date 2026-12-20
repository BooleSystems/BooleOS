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
    int entry_ok = 0;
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
        /* the entry point has to be inside what gets loaded (A7) */
        if (ehdr->e_entry >= ph->p_vaddr && ehdr->e_entry - ph->p_vaddr < ph->p_filesz)
            entry_ok = 1;
    }
    if (!entry_ok) return -1;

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

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}

/* What the BooleOS notes of a program say, gathered across every note. */
typedef struct {
    int      have_abi;
    uint32_t maj, min;
    int      have_requires;
    uint32_t requires;
    uint32_t seen;      /* bit k: key k already given (duplicates are damage) */
    uint16_t later[16]; /* keys of 32 and up already given (a later ABI's keys) */
    uint32_t nlater;
} note_state_t;

/* The entries of one NT_BOOLEOS_APP note: 0, or -1 when damaged. */
static int read_entries(const uint8_t *d, uint32_t len, note_state_t *st) {
    uint32_t off = 0;
    while (len - off >= 4) {
        uint32_t key = rd16(d + off), vlen = rd16(d + off + 2);
        uint64_t end = (uint64_t)off + 4 + ((vlen + 3u) & ~3u);
        if ((uint64_t)off + 4 + vlen > len || end > len) return -1;
        const uint8_t *v = d + off + 4;
        if (key < 32) {
            if (st->seen & (1u << key)) return -1;
            st->seen |= 1u << key;
        } else {
            /* A key this kernel does not know is still given once at most
               (A7): the first 16 of them are remembered, the rest pass. */
            for (uint32_t i = 0; i < st->nlater; i++)
                if (st->later[i] == key) return -1;
            if (st->nlater < sizeof st->later / sizeof st->later[0])
                st->later[st->nlater++] = (uint16_t)key;
        }
        switch (key) {
        case NOS_NOTE_ABI:
            if (vlen != 4) return -1;
            st->have_abi = 1; st->maj = rd16(v); st->min = rd16(v + 2);
            break;
        case NOS_NOTE_REQUIRES:
            if (vlen != 4) return -1;
            st->have_requires = 1; st->requires = rd32(v);
            break;
        case NOS_NOTE_NAME:
            if (vlen > 64) return -1;
            break;
        case NOS_NOTE_VERSION:
            if (vlen > 32) return -1;
            break;
        default:
            break;   /* a key from a later ABI: skipped */
        }
        off = (uint32_t)end;
    }
    return off == len ? 0 : -1;
}

/* The BooleOS notes among the notes of one PT_NOTE segment: 1 if there was
   at least one, 0 if none, -1 malformed. */
static int find_note(const uint8_t *seg, uint32_t len, note_state_t *st) {
    uint32_t off = 0;
    int any = 0;
    while (len - off >= 12) {
        uint32_t namesz = rd32(seg + off), descsz = rd32(seg + off + 4), type = rd32(seg + off + 8);
        uint64_t name_end = (uint64_t)off + 12 + ((namesz + 3u) & ~3u);
        uint64_t desc_end = name_end + ((descsz + 3u) & ~3u);
        if (namesz > len || descsz > len || desc_end > len) return -1;
        const uint8_t *name = seg + off + 12;
        int ours = namesz == sizeof(BOOLEOS_NOTE_NAME);
        for (uint32_t i = 0; ours && i < namesz; i++)
            if (name[i] != (uint8_t)BOOLEOS_NOTE_NAME[i]) ours = 0;
        if (ours && type == NT_BOOLEOS_ABI) {
            if (descsz < 8 || (st->seen & (1u << NOS_NOTE_ABI))) return -1;
            st->seen |= 1u << NOS_NOTE_ABI;
            st->have_abi = 1;
            st->maj = rd32(seg + name_end);
            st->min = rd32(seg + name_end + 4);
            any = 1;
        } else if (ours && type == NT_BOOLEOS_APP) {
            if (read_entries(seg + name_end, descsz, st) < 0) return -1;
            any = 1;
        }
        off = (uint32_t)desc_end;
    }
    return any;
}

int elf_abi_check(const void *elf_data, uint32_t size, const elf_abi_policy_t *pol,
                  uint32_t *major, uint32_t *minor) {
    return elf_abi_check_req(elf_data, size, pol, major, minor, 0);
}

int elf_abi_check_req(const void *elf_data, uint32_t size, const elf_abi_policy_t *pol,
                      uint32_t *major, uint32_t *minor, uint32_t *requires) {
    const uint8_t      *base = (const uint8_t *)elf_data;
    const elf32_ehdr_t *ehdr = (const elf32_ehdr_t *)base;
    note_state_t st;
    memzero8((uint8_t *)&st, sizeof st);
    uint32_t maj = 0, min = 0;
    int found = 0;

    if (major) *major = 0;
    if (minor) *minor = 0;
    if (requires) *requires = 0;
    if (!elf_data || !pol || size < sizeof(elf32_ehdr_t)) return ELF_ABI_BAD;
    if (ehdr->e_ident[0] != ELF_MAGIC0 || ehdr->e_ident[1] != ELF_MAGIC1 ||
        ehdr->e_ident[2] != ELF_MAGIC2 || ehdr->e_ident[3] != ELF_MAGIC3)
        return ELF_ABI_BAD;
    /* The same file kind elf_load() accepts: a note in a file that could never
       run says nothing (A7). */
    if (ehdr->e_ident[4] != ELF_CLASS32 || ehdr->e_ident[5] != ELF_DATA2LSB ||
        ehdr->e_type != ET_EXEC || ehdr->e_machine != EM_386)
        return ELF_ABI_BAD;
    if (ehdr->e_phnum > ELF_MAX_PHNUM) return ELF_ABI_BAD;
    if (ehdr->e_phnum != 0) {
        if (ehdr->e_phentsize < sizeof(elf32_phdr_t)) return ELF_ABI_BAD;
        if ((uint64_t)ehdr->e_phoff + (uint64_t)ehdr->e_phnum * ehdr->e_phentsize > size)
            return ELF_ABI_BAD;
    }

    for (uint16_t i = 0; i < ehdr->e_phnum; i++) {
        const elf32_phdr_t *ph = (const elf32_phdr_t *)
            (base + ehdr->e_phoff + (uint32_t)i * ehdr->e_phentsize);
        if (ph->p_type != PT_NOTE) continue;
        if ((uint64_t)ph->p_offset + ph->p_filesz > size) return ELF_ABI_BAD;
        int r = find_note(base + ph->p_offset, ph->p_filesz, &st);
        if (r < 0) return ELF_ABI_BAD;
        if (r) found = 1;
    }
    /* A BooleOS note with no ABI entry says nothing about the calls the
       program makes: damaged, like a short one. */
    if (found && !st.have_abi) return ELF_ABI_BAD;
    maj = st.maj;
    min = st.min;

    if (major) *major = maj;
    if (minor) *minor = min;
    if (requires) *requires = st.requires;
    if (!found) return pol->note_required ? ELF_ABI_MISSING : ELF_ABI_NO_NOTE;
    if (abi_less(pol->kernel_major, pol->kernel_minor, maj, min)) return ELF_ABI_TOO_NEW;
    if (abi_less(maj, min, pol->oldest_major, pol->oldest_minor)) return ELF_ABI_TOO_OLD;
    if (abi_less(maj, min, pol->kernel_major, pol->kernel_minor)) return ELF_ABI_OK_OLDER;
    return ELF_ABI_OK;
}
