// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/memory/vmm.c
#include "vmm.h"
#include "pmm.h"
#include "../hal.h"
#include "../messages.h"
#include "../irq.h"
#include <stdint.h>

typedef uint32_t pde_t;
typedef uint32_t pte_t;

#define PAGE_DIR_ADDR    0x300000
#define PAGE_TABLE_START 0x301000
#define PAGE_TABLE_END   0x341000

/* vmm_init() takes the first two tables of the pool for the 0-8MB identity
   map; new kernel page tables start after them. (Starting at
   PAGE_TABLE_START made the first new one overwrite the 0-4MB table.) */
static uint32_t pt_next      = PAGE_TABLE_START + 2 * PAGE_SIZE;
static uint8_t  paging_active = 0;

static void zero_4kb(uint32_t addr) {
    uint32_t *p = (uint32_t *)addr;
    uint32_t i;
    for (i = 0; i < 1024; i++) p[i] = 0;
}

/* Returns 0 on success, VMM_ERR_NOMEM if the static page-table pool
   (PAGE_TABLE_START..PAGE_TABLE_END) is exhausted; nothing is mapped
   in that case. */
static int map_page_early(uint32_t virt, uint32_t phys, uint32_t flags) {
    uint32_t di = virt >> 22;
    uint32_t ti = (virt >> 12) & 0x3FF;
    pde_t *pd = (pde_t *)PAGE_DIR_ADDR;
    if (!(pd[di] & VMM_PRESENT)) {
        if (pt_next >= PAGE_TABLE_END) return VMM_ERR_NOMEM;
        zero_4kb(pt_next);
        pd[di] = pt_next | VMM_KERNEL;
        pt_next += PAGE_SIZE;
    }
    pte_t *pt = (pte_t *)(pd[di] & 0xFFFFF000);
    pt[ti] = (phys & 0xFFFFF000) | (flags & 0xFFF) | VMM_PRESENT;
    return 0;
}

int vmm_map_page(uint32_t virt, uint32_t phys, uint32_t flags) {
    int r = map_page_early(virt, phys, flags);
    if (r != 0)
        return r;
    if (paging_active)
        __asm__ volatile ("invlpg (%0)" : : "r"(virt) : "memory");
    return 0;
}

void vmm_unmap_page(uint32_t virt) {
    uint32_t di = virt >> 22;
    uint32_t ti = (virt >> 12) & 0x3FF;
    pde_t *pd = (pde_t *)PAGE_DIR_ADDR;
    if (!(pd[di] & VMM_PRESENT)) return;
    pte_t *pt = (pte_t *)(pd[di] & 0xFFFFF000);
    pt[ti] = 0;
    if (paging_active)
        __asm__ volatile ("invlpg (%0)" : : "r"(virt) : "memory");
}

uint32_t vmm_get_phys(uint32_t virt) {
    uint32_t di = virt >> 22;
    uint32_t ti = (virt >> 12) & 0x3FF;
    pde_t *pd = (pde_t *)PAGE_DIR_ADDR;
    if (!(pd[di] & VMM_PRESENT)) return 0;
    pte_t *pt = (pte_t *)(pd[di] & 0xFFFFF000);
    if (!(pt[ti] & VMM_PRESENT)) return 0;
    return (pt[ti] & 0xFFFFF000) | (virt & 0xFFF);
}

uint32_t vmm_get_phys_from_dir(uint32_t pd_phys, uint32_t virt) {
    uint32_t di = virt >> 22;
    uint32_t ti = (virt >> 12) & 0x3FF;
    pde_t *pd = (pde_t *)pd_phys;
    if (!(pd[di] & VMM_PRESENT)) return 0;
    pte_t *pt = (pte_t *)(pd[di] & 0xFFFFF000);
    if (!(pt[ti] & VMM_PRESENT)) return 0;
    return (pt[ti] & 0xFFFFF000) | (virt & 0xFFF);
}

/* Same as vmm_get_phys_from_dir(), but additionally requires VMM_USER on
   both the PDE and the PTE — i.e. only resolves addresses a ring-3
   process is actually meant to touch. vmm_get_phys_from_dir() returns a
   physical address for ANY present mapping, including the shared
   kernel identity map (PDE 0/1, cloned into every process's directory
   by vmm_create_directory() with VMM_KERNEL — PRESENT|WRITABLE, no
   VMM_USER — so it never satisfies this check). This is what syscalls
   validating a userland-supplied pointer must use instead: without the
   USER-bit check, a process could hand the kernel an address inside
   its own cloned 0-8MB identity map (kernel heap, page tables, ...) and
   have it treated as "mapped, therefore fine to read/write". */
uint32_t vmm_get_user_phys_from_dir(uint32_t pd_phys, uint32_t virt) {
    uint32_t di = virt >> 22;
    uint32_t ti = (virt >> 12) & 0x3FF;
    pde_t *pd = (pde_t *)pd_phys;
    if (!(pd[di] & VMM_PRESENT) || !(pd[di] & VMM_USER)) return 0;
    pte_t *pt = (pte_t *)(pd[di] & 0xFFFFF000);
    if (!(pt[ti] & VMM_PRESENT) || !(pt[ti] & VMM_USER)) return 0;
    return (pt[ti] & 0xFFFFF000) | (virt & 0xFFF);
}

uint32_t vmm_get_kernel_directory(void) {
    return (uint32_t)PAGE_DIR_ADDR;
}

void vmm_switch_directory(uint32_t cr3) {
    __asm__ volatile ("mov %0, %%cr3" : : "r"(cr3) : "memory");
}

int vmm_map_user_page(uint32_t pd_phys, uint32_t virt, uint32_t phys) {
    return vmm_map_user_page_flags(pd_phys, virt, phys, VMM_WRITABLE);
}

int vmm_map_user_page_flags(uint32_t pd_phys, uint32_t virt, uint32_t phys, uint32_t flags) {
    /* The first 8MB (PDE 0/1) is the kernel's identity map, cloned into
       every process's directory. A user mapping there would either
       overwrite a shared kernel PTE or hand ring 3 access to kernel
       memory, so refuse it outright. */
    if (virt < 0x800000)
        return VMM_ERR_RANGE;

    uint32_t di = virt >> 22;
    uint32_t ti = (virt >> 12) & 0x3FF;
    pde_t *pd = (pde_t *)pd_phys;   /* pd_phys is identity-mapped (<8MB) */

    if (!(pd[di] & VMM_PRESENT)) {
        uint32_t pt_phys = pmm_alloc_page();
        if (!pt_phys) return VMM_ERR_NOMEM;
        if (pt_phys >= 0x800000) {
            /* can't be zeroed/written through its physical address */
            pmm_free_page(pt_phys);
            return VMM_ERR_NOMEM;
        }
        zero_4kb(pt_phys);
        pd[di] = pt_phys | VMM_PRESENT | VMM_WRITABLE | VMM_USER;
    } else if (!(pd[di] & VMM_USER)) {
        /* A kernel page table shared by every directory (an MMIO mapping,
           see vmm_create_directory()): a user PTE in it would show up in
           every process and expose kernel memory. */
        return VMM_ERR_RANGE;
    }

    pte_t *pt = (pte_t *)(pd[di] & 0xFFFFF000);
    pt[ti] = (phys & 0xFFFFF000) | (flags & 0xFFF) | VMM_PRESENT | VMM_USER;
    return 0;
}

uint32_t *vmm_get_user_pte(uint32_t pd_phys, uint32_t virt) {
    uint32_t di = virt >> 22;
    uint32_t ti = (virt >> 12) & 0x3FF;
    pde_t *pd = (pde_t *)pd_phys;
    if (!(pd[di] & VMM_PRESENT) || !(pd[di] & VMM_USER)) return 0;
    pte_t *pt = (pte_t *)(pd[di] & 0xFFFFF000);
    if (!(pt[ti] & VMM_PRESENT) || !(pt[ti] & VMM_USER)) return 0;
    return &pt[ti];
}

static uint32_t read_cr3(void) {
    uint32_t cr3;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(cr3));
    return cr3;
}

int vmm_cow_break(uint32_t pd_phys, uint32_t virt) {
    /* Interrupts stay off for the whole break, the 4 KB copy included (about
       a thousand word moves): a timer tick in the middle could run a fork()
       or another break on the same shared page and see the PTE and the
       refcount disagree. Nothing in here blocks. */
    uint32_t flags = irq_save();
    uint32_t *pte = vmm_get_user_pte(pd_phys, virt);
    if (!pte || !(*pte & VMM_COW)) {
        irq_restore(flags);
        return 0;
    }

    uint32_t old_phys = *pte & 0xFFFFF000;
    uint32_t bits     = (*pte & 0xFFF & ~VMM_COW) | VMM_WRITABLE;

    if (pmm_page_refcount(old_phys) <= 1) {
        /* Last owner: every other sharer already copied or exited, so the
           page is this process's alone. Take it back writable, no copy. */
        *pte = old_phys | bits;
    } else {
        uint32_t new_phys = pmm_alloc_page();
        if (!new_phys) {
            irq_restore(flags);
            return -1;
        }
        /* Both frames are below PMM_LIMIT_ADDR, inside the identity map. */
        uint32_t *src = (uint32_t *)old_phys;
        uint32_t *dst = (uint32_t *)new_phys;
        for (uint32_t w = 0; w < PAGE_SIZE / 4; w++) dst[w] = src[w];
        *pte = new_phys | bits;
    }

    /* Flush the stale read-only entry right away. Another directory's
       entries are not cached: CR3 is reloaded on every switch and user pages
       are not global. */
    if (pd_phys == read_cr3())
        __asm__ volatile ("invlpg (%0)" : : "r"(virt) : "memory");

    if ((*pte & 0xFFFFF000) != old_phys)
        pmm_free_page(old_phys);   /* drops this process's reference only */

    irq_restore(flags);
    return 1;
}

uint32_t vmm_create_directory(void) {
    uint32_t pd_phys = pmm_alloc_page();
    if (!pd_phys) return 0;

    /* Must be within the identity-mapped region (first 8MB) so we can
       write to it via its physical address before mapping it elsewhere. */
    if (pd_phys >= 0x800000) {
        pmm_free_page(pd_phys);
        return 0;
    }

    pde_t *new_pd = (pde_t *)pd_phys;
    pde_t *kernel_pd = (pde_t *)PAGE_DIR_ADDR;

    for (int i = 0; i < 1024; i++)
        new_pd[i] = 0;

    /* Clone every kernel PDE: PDE 0/1 (the 0-8MB identity map) and any
       kernel mapping made at boot, such as a device's MMIO registers. The
       PDE points at the kernel's own page table, so a PTE changed in it
       later is seen by every directory; a kernel PDE created AFTER this
       directory is not. Kernel mappings above 8MB must therefore be made
       before the first process is created (drivers map at boot). None of
       these PDEs has VMM_USER, which is what fork() and
       vmm_destroy_directory() use to leave them alone. */
    for (int i = 0; i < 1024; i++)
        if (kernel_pd[i] & VMM_PRESENT)
            new_pd[i] = kernel_pd[i];

    return pd_phys;
}

void vmm_destroy_directory(uint32_t pd_phys) {
    if (!pd_phys || pd_phys == (uint32_t)PAGE_DIR_ADDR)
        return;

    /* Interrupts stay off for the whole teardown: a tick in the middle could
       run a fork() or a copy-on-write break of a sharer while this directory
       still holds some references and not others, or hand a page freed here
       to another process while this one still runs on the directory. */
    uint32_t flags = irq_save();

    /* Never free the directory the CPU is walking. The kernel directory has
       the same PDE 0/1 (identity map 0-8MB), so the caller keeps running on
       its kernel stack after the switch; it only loses its own user pages,
       which a dying process never touches again. */
    if (read_cr3() == pd_phys)
        vmm_switch_directory((uint32_t)PAGE_DIR_ADDR);

    pde_t *pd = (pde_t *)pd_phys;
    for (uint32_t di = 2; di < 1024; di++) {
        if (!(pd[di] & VMM_PRESENT)) continue;
        /* Only vmm_map_user_page_flags() creates PDEs from 2 up in a process
           directory, always with VMM_USER and a PT of its own. A PDE without
           VMM_USER would be a kernel page table: leave it alone. */
        if (!(pd[di] & VMM_USER)) continue;
        pte_t *pt = (pte_t *)(pd[di] & 0xFFFFF000);
        for (uint32_t ti = 0; ti < 1024; ti++) {
            if (pt[ti] & VMM_PRESENT)
                pmm_free_page(pt[ti] & 0xFFFFF000);   /* drops one reference */
            pt[ti] = 0;
        }
        pd[di] = 0;
        pmm_free_page((uint32_t)pt);
    }
    pmm_free_page(pd_phys);

    irq_restore(flags);
}

void vmm_init(void) {
    uint32_t i;
    uint32_t *pd  = (uint32_t *)PAGE_DIR_ADDR;
    uint32_t *pt0 = (uint32_t *)PAGE_TABLE_START;
    uint32_t *pt1 = (uint32_t *)(PAGE_TABLE_START + PAGE_SIZE);

    console_puts(msg(MSG_VMM_1_ZEROING_PD_AND));
    for (i = 0; i < 1024; i++) {
        pd[i]  = 0;
        pt0[i] = 0;
        pt1[i] = 0;
    }

    console_puts(msg(MSG_VMM_2_MAPPING_0_4MB));
    for (i = 0; i < 1024; i++)
        pt0[i] = (i * PAGE_SIZE) | VMM_KERNEL | VMM_PRESENT;

    console_puts(msg(MSG_VMM_3_MAPPING_4MB_8MB));
    for (i = 0; i < 1024; i++)
        pt1[i] = (0x400000 + i * PAGE_SIZE) | VMM_KERNEL | VMM_PRESENT;

    pd[0] = PAGE_TABLE_START | VMM_KERNEL | VMM_PRESENT;
    pd[1] = (PAGE_TABLE_START + PAGE_SIZE) | VMM_KERNEL | VMM_PRESENT;

    console_puts(msg(MSG_VMM_4_CR3_CR0_PG));
    __asm__ volatile ("mov %0, %%cr3" : : "r"((uint32_t)PAGE_DIR_ADDR) : "memory");
    uint32_t cr0;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
    /* PG, plus WP: without WP the CPU lets ring 0 write through a read-only
       PTE, so a kernel write to a copy-on-write page by its user virtual
       address would land in the shared frame instead of faulting. */
    cr0 |= 0x80010000U;
    __asm__ volatile ("mov %0, %%cr0" : : "r"(cr0) : "memory");

    paging_active = 1;
    console_puts(msg(MSG_VMM_5_OK));
}

void vmm_dump(void) {
    console_set_color(CONSOLE_CYAN, CONSOLE_BLACK);
    console_puts(msg(MSG_VMM_DUMP_TAG));
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
    console_puts(msg(MSG_VMM_PTS_USED));
    console_put_dec((pt_next - PAGE_TABLE_START) / PAGE_SIZE);
    console_puts("\n");
}
