// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/memory/pmm.c
#include "pmm.h"
#include "vmm.h"
#include "../hal.h"
#include "../messages.h"
#include "arch/cpu.h"
#include "../process.h"
#include "../serial.h"
#include <stdint.h>

// The PMM manages physical RAM up to VMM_DMAP_MAX (512 MB): the kernel
// reaches every frame it hands out through the direct map (phys_to_virt(),
// vmm.h), which covers exactly that range. RAM above it is left unused.
// Before Phase 27 the limit was 8 MB, the end of the identity map.
#define PMM_LIMIT_ADDR  VMM_DMAP_MAX
#define PMM_MAX_PAGES   (PMM_LIMIT_ADDR / PAGE_SIZE)   // 131072 pages
#define PMM_BITMAP_SIZE (PMM_MAX_PAGES / 32)           // 4096 words, 16 KB

// The low 8 MB is identity-mapped, so a frame there is reachable at its own
// address even without the direct map: pmm_alloc_page_low() hands those out
// (DMA buffers of the drivers). Everything else comes from the top of RAM
// down, which keeps the low frames free for the drivers.
#define PMM_LOW_LIMIT   0x800000u

// Bitmap and reference counts live at fixed addresses inside the 1-4 MB
// region pmm_init() reserves (the IDT is at 0x200000, the kernel page
// directory at 0x300000): 16 KB of bitmap at 0x202000, then 256 KB of
// counts at 0x210000. Fixed addresses work before paging and through the
// identity map after it, like the bitmap always did.
#define PMM_BITMAP_ADDR   0x202000u
#define PMM_REFCOUNT_ADDR 0x210000u

static uint32_t pmm_total = 0;
static uint32_t pmm_used  = 0;

// Per-page reference count, parallel to the bitmap (4 KB in .bss). A user
// page is shared by at most one mapping per process, so PROCESS_MAX bounds
// the count; uint16_t leaves room if that limit grows, uint8_t would not
// leave much.
typedef uint16_t pmm_ref_t;
#define PMM_REF_MAX 0xFFFFu
typedef char pmm_ref_size_check[(PROCESS_MAX < PMM_REF_MAX) ? 1 : -1];   // C99: no _Static_assert
typedef char pmm_layout_check[(PMM_BITMAP_ADDR + PMM_BITMAP_SIZE * 4 <= PMM_REFCOUNT_ADDR &&
                               PMM_REFCOUNT_ADDR + PMM_MAX_PAGES * sizeof(pmm_ref_t) <= 0x300000u) ? 1 : -1];
#define pmm_refcount ((pmm_ref_t *)PMM_REFCOUNT_ADDR)

static uint32_t *get_bitmap(void) {
    return (uint32_t *)PMM_BITMAP_ADDR;
}

static inline void bitmap_set(uint32_t page) {
    get_bitmap()[page / 32] |= (1U << (page % 32));
}
static inline void bitmap_clear(uint32_t page) {
    get_bitmap()[page / 32] &= ~(1U << (page % 32));
}
static inline int bitmap_test(uint32_t page) {
    return (get_bitmap()[page / 32] >> (page % 32)) & 1;
}

void pmm_mark_used(uint32_t addr, uint32_t size) {
    uint32_t page = addr / PAGE_SIZE;
    uint32_t n = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    uint32_t i;
    for (i = 0; i < n && (page+i) < pmm_total; i++) {
        if (!bitmap_test(page+i)) { bitmap_set(page+i); pmm_used++; }
    }
}

void pmm_mark_free(uint32_t addr, uint32_t size) {
    uint32_t page = addr / PAGE_SIZE;
    uint32_t n = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    uint32_t i;
    for (i = 0; i < n && (page+i) < pmm_total; i++) {
        if (bitmap_test(page+i)) { bitmap_clear(page+i); pmm_used--; }
        pmm_refcount[page+i] = 0;
    }
}

uint32_t pmm_free_pages(void)  { return pmm_total - pmm_used; }
uint32_t pmm_total_pages(void) { return pmm_total; }

// The allocation, reference and free paths below run with interrupts off:
// a copy-on-write fault or a fork() in another process changes the same
// counts, and a timer tick in the middle of a read-modify-write would lose
// an update.

// Highest free page in [lo, hi) (page numbers), or 0. Interrupts off.
static uint32_t take_highest(uint32_t lo, uint32_t hi) {
    uint32_t page = hi;
    while (page > lo) {
        page--;
        // A whole bitmap word in use: jump to the word below.
        if ((page & 31) == 31 && page - 31 >= lo && get_bitmap()[page / 32] == 0xFFFFFFFFu) {
            page -= 31;
            continue;
        }
        if (!bitmap_test(page)) {
            bitmap_set(page); pmm_used++;
            pmm_refcount[page] = 1;
            return page * PAGE_SIZE;
        }
    }
    return 0;
}

uint32_t pmm_alloc_page(void) {
    uint32_t flags = irq_save();
    uint32_t addr = take_highest(PMM_LOW_LIMIT / PAGE_SIZE, pmm_total);
    if (!addr)   /* nothing above 8 MB left: fall back to the low frames */
        addr = take_highest(0, pmm_total < PMM_LOW_LIMIT / PAGE_SIZE ? pmm_total : PMM_LOW_LIMIT / PAGE_SIZE);
    irq_restore(flags);
    return addr;
}

uint32_t pmm_alloc_page_low(void) {
    uint32_t flags = irq_save();
    uint32_t lim = pmm_total < PMM_LOW_LIMIT / PAGE_SIZE ? pmm_total : PMM_LOW_LIMIT / PAGE_SIZE;
    uint32_t addr = 0;
    for (uint32_t page = 0; page < lim; page++) {
        if (!bitmap_test(page)) {
            bitmap_set(page); pmm_used++;
            pmm_refcount[page] = 1;
            addr = page * PAGE_SIZE;
            break;
        }
    }
    irq_restore(flags);
    return addr;
}

// npages free frames in a row, the lowest run above 8 MB (see pmm.h).
uint32_t pmm_alloc_run(uint32_t npages) {
    if (!npages) return 0;
    uint32_t flags = irq_save();
    uint32_t addr = 0, run = 0;
    for (uint32_t page = PMM_LOW_LIMIT / PAGE_SIZE; page < pmm_total; page++) {
        if (bitmap_test(page)) { run = 0; continue; }
        if (++run == npages) {
            uint32_t first = page + 1 - npages;
            for (uint32_t p = first; p <= page; p++) {
                bitmap_set(p); pmm_used++;
                pmm_refcount[p] = 1;
            }
            addr = first * PAGE_SIZE;
            break;
        }
    }
    irq_restore(flags);
    return addr;
}

uint32_t pmm_alloc_page_at(uint32_t addr) {
    if (addr & (PAGE_SIZE - 1)) return 0;
    uint32_t page = addr / PAGE_SIZE;
    uint32_t flags = irq_save();
    if (page >= pmm_total || bitmap_test(page)) { irq_restore(flags); return 0; }
    bitmap_set(page); pmm_used++;
    pmm_refcount[page] = 1;
    irq_restore(flags);
    return addr;
}

// Reports a free of a page the PMM does not consider allocated (already free,
// or outside the managed range). Nothing is changed: ignoring it keeps the
// bitmap and pmm_used consistent, and the report makes a double free visible
// instead of silent. Serial only, so it never draws over a program's screen.
static void report_bad_free(uint32_t addr) {
    static const char hex[] = "0123456789ABCDEF";
    const char *s = msg(MSG_PMM_ERROR_BAD_FREE);
    while (*s) serial_putchar(*s++);
    serial_putchar('0'); serial_putchar('x');
    for (int shift = 28; shift >= 0; shift -= 4)
        serial_putchar(hex[(addr >> shift) & 0xF]);
    serial_putchar('\n');
}

void pmm_free_page(uint32_t addr) {
    uint32_t page = addr / PAGE_SIZE;
    uint32_t flags = irq_save();
    if (page >= pmm_total || !bitmap_test(page)) {
        report_bad_free(addr);
        irq_restore(flags);
        return;
    }
    // A used page with a count of 0 was reserved with pmm_mark_used(), never
    // allocated; treat it as a single owner, like before refcounts existed.
    if (pmm_refcount[page] > 1) {
        pmm_refcount[page]--;
    } else {
        pmm_refcount[page] = 0;
        bitmap_clear(page); pmm_used--;
    }
    irq_restore(flags);
}

int pmm_page_ref(uint32_t addr) {
    uint32_t page = addr / PAGE_SIZE;
    int r = -1;
    uint32_t flags = irq_save();
    if (page < pmm_total && bitmap_test(page)) {
        // A mapped page with no count still has an owner (the mapping that
        // is being shared); it must not look free once this new one drops.
        if (pmm_refcount[page] == 0) pmm_refcount[page] = 1;
        if (pmm_refcount[page] < PMM_REF_MAX) { pmm_refcount[page]++; r = 0; }
    }
    irq_restore(flags);
    return r;
}

uint32_t pmm_page_refcount(uint32_t addr) {
    uint32_t page = addr / PAGE_SIZE;
    if (page >= pmm_total) return 0;
    return pmm_refcount[page];
}

void pmm_init(const boot_mem_region_t *map, int nregions) {
    uint32_t i;

    // Every page starts USED (bitmap all ones, counter = every page); only
    // the usable regions below are then released. The counter used to start
    // at 0 while the bitmap was all ones, so every release drove it negative
    // and pmm_free_pages() over-reported by the total page count.
    pmm_total = PMM_MAX_PAGES;
    pmm_used  = PMM_MAX_PAGES;

    console_puts(msg(MSG_PMM_1_BITMAP_AT)); console_put_hex(PMM_BITMAP_ADDR); console_puts("\n");
    for (i = 0; i < PMM_BITMAP_SIZE; i++) get_bitmap()[i] = 0xFFFFFFFF;
    for (i = 0; i < PMM_MAX_PAGES; i++) pmm_refcount[i] = 0;

    console_puts(msg(MSG_PMM_2_FREEING_HIGH_MEM));
    if (nregions > 0) {
        uint64_t highest = 0;   // end of the last usable region, capped at the limit
        for (int r = 0; r < nregions; r++) {
            if (map[r].type != BOOT_MEM_USABLE) continue;
            // Round inward to whole pages; a region can start or end mid-page.
            uint64_t start = (map[r].base + PAGE_SIZE - 1) & ~(uint64_t)(PAGE_SIZE - 1);
            uint64_t end   = (map[r].base + map[r].length) & ~(uint64_t)(PAGE_SIZE - 1);
            if (end > PMM_LIMIT_ADDR) end = PMM_LIMIT_ADDR;
            if (start >= end) continue;   // empty, or entirely above the limit
            pmm_mark_free((uint32_t)start, (uint32_t)(end - start));
            if (end > highest) highest = end;
        }
        // Pages past the last usable byte (on any machine with less than
        // 512 MB) don't exist; don't count them as managed.
        if (highest && highest < PMM_LIMIT_ADDR) {
            uint32_t managed = (uint32_t)(highest / PAGE_SIZE);
            pmm_used -= (PMM_MAX_PAGES - managed);   // those pages were counted as used
            pmm_total = managed;
        }
    } else {
        console_puts(msg(MSG_PMM_NO_MEMORY_MAP));
        pmm_mark_free(0x100000, PMM_LOW_LIMIT - 0x100000);
        pmm_used -= (PMM_MAX_PAGES - PMM_LOW_LIMIT / PAGE_SIZE);
        pmm_total = PMM_LOW_LIMIT / PAGE_SIZE;
    }

    console_puts(msg(MSG_PMM_3_MARKING_USED_REGIONS));
    pmm_mark_used(0x0, 0x100000);       // first MB: real-mode area, BIOS, VGA
    pmm_mark_used(0x100000, 0x300000);  // 1-4MB: kernel image, ramfs module, IDT, bitmap, counts, page tables

    console_puts(msg(MSG_PMM_4_FREE)); console_put_dec(pmm_free_pages()); console_puts(msg(MSG_PMM_PAGES_NL));
}

void pmm_dump(void) {
    console_set_color(CONSOLE_CYAN, CONSOLE_BLACK);
    console_puts(msg(MSG_PMM_DUMP_TAG));
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
    console_puts(msg(MSG_PMM_TOTAL)); console_put_dec(pmm_total_pages() * 4);
    console_puts(msg(MSG_PMM_KB_FREE)); console_put_dec(pmm_free_pages() * 4); console_puts(msg(MSG_PMM_KB_NL));
}
