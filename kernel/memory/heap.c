// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/memory/heap.c
// Kernel heap — kmalloc/kfree
// Simple implementation using a linked list of blocks
// The heap has its own virtual range (VMM_HEAP_BASE, 64 MB, see vmm.h) and
// grows upward one page at a time, with any free physical frame behind it.

#include "heap.h"
#include "pmm.h"
#include "vmm.h"
#include "../hal.h"
#include "../messages.h"
#include "arch/cpu.h"
#include <stdint.h>
#include <stddef.h>

#define HEAP_START  VMM_HEAP_BASE
#define HEAP_MAX    (VMM_HEAP_BASE + VMM_HEAP_SIZE)
#define MAGIC_FREE  0xDEAD1234
#define MAGIC_USED  0xBEEF5678

// Header for each heap block
typedef struct block_header {
    uint32_t             magic;   // MAGIC_FREE or MAGIC_USED
    uint32_t             size;    // Block size (without the header)
    struct block_header *next;    // Next block
    struct block_header *prev;    // Previous block
} block_header_t;

#define HEADER_SIZE sizeof(block_header_t)

/* Every block, and so every header, starts on a multiple of this: the size
   of a pointer (4 on i686, 8 on a 64-bit port), which is what the header's
   own next/prev fields need (R8). On i686 this is the same 4 bytes as before. */
#define HEAP_ALIGN  ((size_t)sizeof(uintptr_t))

static block_header_t *heap_start_ptr = 0;
static uintptr_t       heap_end       = HEAP_START;

// ============================================================
// Internal functions
// ============================================================

// Expands the heap by allocating new physical pages.
//
// Phase 27-A: the heap's virtual range is its own (VMM_HEAP_BASE), so a page
// can be any free frame; the page tables of that range are shared by every
// page directory (vmm_init() makes them before the first process), so the
// new page is visible in every process at once. Before Phase 27 the heap was
// the identity-mapped 4-8 MB, had to take the frame with the same address
// (pmm_alloc_page_at()), and could not grow once processes owned the pages
// after it.
/* A failed expansion gives back the pages it had already mapped: no block
   was made for them, so they would be lost. */
static void heap_shrink_to(uint32_t end) {
    while (heap_end > end) {
        heap_end -= PAGE_SIZE;
        uint32_t phys = vmm_get_phys(heap_end);
        vmm_unmap_page(heap_end);
        if (phys) pmm_free_page(phys & ~(uint32_t)(PAGE_SIZE - 1));
    }
}

static int heap_expand(uint32_t size) {
    uint32_t start_end = heap_end;
    uint32_t pages_needed = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    uint32_t i;

    for (i = 0; i < pages_needed; i++) {
        if (heap_end + PAGE_SIZE > HEAP_MAX) {
            console_puts(msg(MSG_HEAP_ERROR_NO_ROOM_TO));
            heap_shrink_to(start_end);
            return 0;
        }
        uint32_t phys = pmm_alloc_page();
        if (!phys) {
            console_puts(msg(MSG_HEAP_ERROR_OUT_OF_PHYSICAL));
            heap_shrink_to(start_end);
            return 0;
        }
        if (vmm_map_page(heap_end, phys, VMM_KERNEL) != 0) {
            pmm_free_page(phys);
            console_puts(msg(MSG_HEAP_ERROR_OUT_OF_PAGE));
            heap_shrink_to(start_end);
            return 0;
        }
        heap_end += PAGE_SIZE;
    }
    return 1;
}

// ============================================================
// Public API
// ============================================================

// The heap starts with this much mapped and grows on demand after that
// (heap_expand()), up to HEAP_MAX.
#define HEAP_INITIAL_SIZE (256 * 1024)

void heap_init(void) {
    console_puts(msg(MSG_HEAP_INITIALIZING_AT));
    console_put_hex(HEAP_START);
    console_puts("\n");

    // Allocate the first page
    if (!heap_expand(HEAP_INITIAL_SIZE)) {
        console_puts(msg(MSG_HEAP_ERROR_INITIALIZING));
        return;
    }

    // Create the initial block covering the whole available heap
    heap_start_ptr = (block_header_t *)(uintptr_t)HEAP_START;
    heap_start_ptr->magic = MAGIC_FREE;
    heap_start_ptr->size  = heap_end - HEAP_START - HEADER_SIZE;
    heap_start_ptr->next  = 0;
    heap_start_ptr->prev  = 0;

    console_puts(msg(MSG_HEAP_INITIAL_BLOCK_SIZE));
    console_put_dec(heap_start_ptr->size);
    console_puts(msg(MSG_HEAP_BYTES_NL));
}

static void *kmalloc_locked(size_t size) {
    if (size == 0) return 0;

    // Reject anything that could never fit before doing any arithmetic on
    // it: a size close to UINT32_MAX would overflow the "align to 4 bytes"
    // step below (size + 3 wrapping past 0), silently handing back a much
    // smaller block than requested. The heap can never satisfy more than
    // HEAP_MAX - HEAP_START bytes anyway, so this is a real limit, not an
    // arbitrary one.
    if (size > (HEAP_MAX - HEAP_START)) return 0;

    // Round up to HEAP_ALIGN. The mask is size_t on purpose: ~3U is only
    // 32 bits wide and would cut a 64-bit size down.
    size = (size + HEAP_ALIGN - 1) & ~(HEAP_ALIGN - 1);

    block_header_t *cur = heap_start_ptr;

    while (cur) {
        if (cur->magic != MAGIC_FREE && cur->magic != MAGIC_USED) {
            console_puts(msg(MSG_HEAP_CORRUPTION_DETECTED));
            return 0;
        }

        if (cur->magic == MAGIC_FREE && cur->size >= size) {
            // Free block big enough

            // Split the block if there's leftover space
            if (cur->size >= size + HEADER_SIZE + HEAP_ALIGN) {
                block_header_t *new_block = (block_header_t *)(void *)
                    ((uint8_t *)cur + HEADER_SIZE + size);   /* HEAP_ALIGN-aligned */
                new_block->magic = MAGIC_FREE;
                new_block->size  = cur->size - size - HEADER_SIZE;
                new_block->next  = cur->next;
                new_block->prev  = cur;
                if (cur->next)
                    cur->next->prev = new_block;
                cur->next = new_block;
                cur->size = size;
            }

            cur->magic = MAGIC_USED;
            return (void *)((uint8_t *)cur + HEADER_SIZE);
        }

        cur = cur->next;
    }

    // No free block — expand the heap and append the new space to the list.
    uintptr_t old_end = heap_end;
    if (!heap_expand(size + HEADER_SIZE)) return 0;

    block_header_t *new_block = (block_header_t *)old_end;   /* page-aligned */
    new_block->magic = MAGIC_FREE;
    new_block->size  = heap_end - old_end - HEADER_SIZE;
    new_block->next  = 0;
    new_block->prev  = 0;

    block_header_t *tail = heap_start_ptr;
    while (tail && tail->next)
        tail = tail->next;

    if (!tail) {
        heap_start_ptr = new_block;
    } else {
        tail->next = new_block;
        new_block->prev = tail;

        if (tail->magic == MAGIC_FREE) {
            tail->size += HEADER_SIZE + new_block->size;
            tail->next = 0;
        }
    }

    // Try allocating again now that the expanded block is linked in.
    return kmalloc_locked(size);
}

static void kfree_locked(void *ptr) {
    if (!ptr) return;

    block_header_t *hdr = (block_header_t *)(void *)((uint8_t *)ptr - HEADER_SIZE);

    if (hdr->magic != MAGIC_USED) {
        console_puts(msg(MSG_HEAP_KFREE_INVALID_POINTER));
        return;
    }

    hdr->magic = MAGIC_FREE;

    // Merge with the next block if it's also free
    if (hdr->next && hdr->next->magic == MAGIC_FREE) {
        hdr->size += HEADER_SIZE + hdr->next->size;
        hdr->next  = hdr->next->next;
        if (hdr->next)
            hdr->next->prev = hdr;
    }

    // Merge with the previous block if it's also free
    if (hdr->prev && hdr->prev->magic == MAGIC_FREE) {
        hdr->prev->size += HEADER_SIZE + hdr->size;
        hdr->prev->next  = hdr->next;
        if (hdr->next)
            hdr->next->prev = hdr->prev;
    }
}

static uint32_t heap_free_bytes_locked(void) {
    block_header_t *cur = heap_start_ptr;
    uint32_t free = 0;
    while (cur) {
        if (cur->magic == MAGIC_FREE) free += cur->size;
        cur = cur->next;
    }
    return free;
}

/* The kernel is preemptible (a syscall runs with interrupts on and the timer
   can switch away inside it), so the block list is only touched with
   interrupts off: a switch in the middle of a split or a merge would let
   another process walk a half-built list. Nestable (irq_save()). */
void *kmalloc(size_t size) {
    uint32_t f = irq_save();
    void *p = kmalloc_locked(size);
    irq_restore(f);
    return p;
}

void kfree(void *ptr) {
    uint32_t f = irq_save();
    kfree_locked(ptr);
    irq_restore(f);
}

uint32_t heap_free_bytes(void) {
    uint32_t f = irq_save();
    uint32_t n = heap_free_bytes_locked();
    irq_restore(f);
    return n;
}

void heap_dump(void) {
    block_header_t *cur = heap_start_ptr;
    uint32_t        free_bytes = 0;
    uint32_t        used_bytes = 0;
    uint32_t        n_blocks   = 0;

    while (cur) {
        if (cur->magic == MAGIC_FREE)
            free_bytes += cur->size;
        else
            used_bytes += cur->size;
        n_blocks++;
        cur = cur->next;
    }

    console_set_color(CONSOLE_CYAN, CONSOLE_BLACK);
    console_puts(msg(MSG_TAG_HEAP));
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
    console_puts(msg(MSG_HEAP_BLOCKS));
    console_put_dec(n_blocks);
    console_puts(msg(MSG_HEAP_FREE_SEP));
    console_put_dec(free_bytes);
    console_puts(msg(MSG_HEAP_B_USED_SEP));
    console_put_dec(used_bytes);
    console_puts(msg(MSG_HEAP_B_NL));
}
