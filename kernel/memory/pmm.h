// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/memory/pmm.h
// Physical Memory Manager — public interface

#ifndef PMM_H
#define PMM_H

#include <stdint.h>
#include <stddef.h>
#include "../hal.h"
#include "arch/page.h"

#define PAGE_SIZE ARCH_PAGE_SIZE  // from the architecture (include/arch/page.h)

// Initializes the PMM from the bootloader's memory map (boot_get_memory_map()).
// Only BOOT_MEM_USABLE regions become allocatable, and only the part of them
// below PMM_LIMIT_ADDR (512 MB, see pmm.c), the part the direct map covers.
// nregions <= 0 (no map) falls back to
// assuming 1MB-8MB is usable, with a warning. The caller still has to reserve
// what the bootloader placed in RAM (ramfs module, boot info) with
// pmm_mark_used().
void pmm_init(const boot_mem_region_t *map, int nregions);

// Every allocated page carries a reference count: the number of owners
// (for a user page, the number of page tables mapping it — more than one
// after a copy-on-write fork()). An allocation starts at 1.

// Allocates a physical page (returns physical address or 0 if out of memory).
// The page can be anywhere in RAM: reach it with phys_to_virt() (vmm.h).
// Pages above 8 MB are handed out first, highest first.
uint32_t pmm_alloc_page(void);

// Allocates a physical page below 8 MB, inside the identity map, so its
// physical address is also a kernel pointer, before and after paging.
// For the drivers' DMA buffers. Returns 0 if none is left.
uint32_t pmm_alloc_page_low(void);

// Allocates npages contiguous physical pages above 8 MB, the lowest such
// run, and returns the address of the first (0 if there is none). Early
// boot uses it to move the ramfs module out of the low 8 MB, which the
// drivers' DMA buffers need (pmm_alloc_page_low()).
uint32_t pmm_alloc_run(uint32_t npages);

// Allocates the physical page at exactly `addr` (page aligned), if it is free.
// Returns addr, or 0 if it is out of range or already in use.
uint32_t pmm_alloc_page_at(uint32_t addr);

// Drops one reference to a page; the page returns to the free pool only when
// the count reaches 0. For a page with a single owner this is a plain free.
void pmm_free_page(uint32_t addr);

// Adds a reference to an allocated page. Returns 0, or -1 if the page is not
// allocated or the count would overflow.
int pmm_page_ref(uint32_t addr);

// Current reference count of the page containing addr (0 = free or not
// managed).
uint32_t pmm_page_refcount(uint32_t addr);

// Returns the number of free pages
uint32_t pmm_free_pages(void);

// Returns the total number of pages
uint32_t pmm_total_pages(void);

// Marks a memory region as used (e.g. kernel, IDT)
void pmm_mark_used(uint32_t addr, uint32_t size);

// Marks a memory region as free
void pmm_mark_free(uint32_t addr, uint32_t size);

// Debug: prints PMM state via VGA
void pmm_dump(void);

#endif // PMM_H
