// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/memory/heap.c
// Kernel heap — kmalloc/kfree
// Simple implementation using a linked list of blocks
// The heap starts at 0x400000 (4MB) and grows upward

#include "heap.h"
#include "pmm.h"
#include "vmm.h"
#include "../hal.h"
#include "../messages.h"
#include <stdint.h>
#include <stddef.h>

#define HEAP_START  0x400000   // 4MB
#define HEAP_MAX    0x800000   // 8MB (4MB of heap)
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

static block_header_t *heap_start_ptr = 0;
static uint32_t        heap_end       = HEAP_START;

// ============================================================
// Internal functions
// ============================================================

// Expands the heap by allocating new physical pages.
//
// The heap's virtual range (4-8MB) is the SAME memory as the identity-mapped
// physical range 4-8MB: the kernel reaches page tables, page directories and
// user pages there by their physical address. So a heap page must be mapped
// to the physical page with the SAME address (virt == phys), which keeps that
// identity mapping intact. Mapping heap_end to whatever page the PMM returns
// instead (the lowest free one) silently REPOINTS the identity view of the
// physical page at heap_end: if a process's page directory or page table lives
// there, the kernel then reads another page's contents through it and faults
// (this is what broke `run hello.elf` when exec() grew the heap after a
// process had already been given the pages right after it). If the physical
// page at heap_end is no longer free, the heap simply cannot grow.
static int heap_expand(uint32_t size) {
    uint32_t pages_needed = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    uint32_t i;

    for (i = 0; i < pages_needed; i++) {
        if (heap_end + PAGE_SIZE > HEAP_MAX) {
            console_puts(msg(MSG_HEAP_ERROR_NO_ROOM_TO));
            return 0;
        }
        uint32_t phys = pmm_alloc_page_at(heap_end);
        if (!phys) {
            console_puts(msg(MSG_HEAP_ERROR_OUT_OF_PHYSICAL));
            return 0;
        }
        if (vmm_map_page(heap_end, phys, VMM_KERNEL) != 0) {
            pmm_free_page(phys);
            console_puts(msg(MSG_HEAP_ERROR_OUT_OF_PAGE));
            return 0;
        }
        heap_end += PAGE_SIZE;
    }
    return 1;
}

// ============================================================
// Public API
// ============================================================

// The heap is grown to this size up front, while the physical pages right
// after it are still free (see heap_expand()); once processes exist they take
// those pages and the heap can no longer grow. 256 KB covers the FAT cache and
// the temporary buffer exec() reads a program file into.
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
    heap_start_ptr = (block_header_t *)HEAP_START;
    heap_start_ptr->magic = MAGIC_FREE;
    heap_start_ptr->size  = heap_end - HEAP_START - HEADER_SIZE;
    heap_start_ptr->next  = 0;
    heap_start_ptr->prev  = 0;

    console_puts(msg(MSG_HEAP_INITIAL_BLOCK_SIZE));
    console_put_dec(heap_start_ptr->size);
    console_puts(msg(MSG_HEAP_BYTES_NL));
}

void *kmalloc(size_t size) {
    if (size == 0) return 0;

    // Reject anything that could never fit before doing any arithmetic on
    // it: a size close to UINT32_MAX would overflow the "align to 4 bytes"
    // step below (size + 3 wrapping past 0), silently handing back a much
    // smaller block than requested. The heap can never satisfy more than
    // HEAP_MAX - HEAP_START bytes anyway, so this is a real limit, not an
    // arbitrary one.
    if (size > (HEAP_MAX - HEAP_START)) return 0;

    // Align to 4 bytes
    size = (size + 3) & ~3U;

    block_header_t *cur = heap_start_ptr;

    while (cur) {
        if (cur->magic != MAGIC_FREE && cur->magic != MAGIC_USED) {
            console_puts(msg(MSG_HEAP_CORRUPTION_DETECTED));
            return 0;
        }

        if (cur->magic == MAGIC_FREE && cur->size >= size) {
            // Free block big enough

            // Split the block if there's leftover space
            if (cur->size >= size + HEADER_SIZE + 4) {
                block_header_t *new_block = (block_header_t *)
                    ((uint8_t *)cur + HEADER_SIZE + size);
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
    uint32_t old_end = heap_end;
    if (!heap_expand(size + HEADER_SIZE)) return 0;

    block_header_t *new_block = (block_header_t *)old_end;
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
    return kmalloc(size);
}

void kfree(void *ptr) {
    if (!ptr) return;

    block_header_t *hdr = (block_header_t *)((uint8_t *)ptr - HEADER_SIZE);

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

uint32_t heap_free_bytes(void) {
    block_header_t *cur = heap_start_ptr;
    uint32_t free = 0;
    while (cur) {
        if (cur->magic == MAGIC_FREE) free += cur->size;
        cur = cur->next;
    }
    return free;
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
