// SPDX-License-Identifier: MIT
/* booleos/user/lib/nosalloc.c - malloc() over the program's one memory block
   (SYS_MEM_RESERVE, Phase 34-A0, docs/sdk.md). First fit over the blocks in
   address order; a freed block joins its free neighbours at once. */
#include "booleos.h"
#include <errno.h>
#include <stdlib.h>

#define ALIGN        16u
#define ROUND(n)     (((n) + (ALIGN - 1)) & ~(size_t)(ALIGN - 1))
#define HEAP_DEFAULT (16u * 1024u * 1024u)
#define HEAP_LEAST   (1024u * 1024u)

typedef struct block {
    size_t        size;   /* bytes after the header, a multiple of ALIGN */
    struct block *prev;   /* the block just before in memory, or 0 */
    size_t        used;
} block_t;

#define HDR ROUND(sizeof(block_t))

int errno;

static char  *heap_start, *heap_end;
static size_t heap_wanted = HEAP_DEFAULT;

int nos_heap_size(size_t bytes) {
    if (heap_start || bytes == 0 || bytes > NOS_MEM_RESERVE_MAX) return -1;
    heap_wanted = bytes;
    return 0;
}

static char *payload(block_t *b) { return (char *)b + HDR; }

static block_t *block_at(char *p) { return (block_t *)(void *)p; }

static block_t *next_block(block_t *b) {
    char *p = payload(b) + b->size;
    return p < heap_end ? block_at(p) : 0;
}

/* Takes the block at the first call: the wanted size, or half of it again
   and again on a machine that does not have that much. */
static int heap_init(void) {
    if (heap_start) return 0;
    for (size_t n = heap_wanted; ; n /= 2) {
        intptr_t r = nos_mem_reserve((uint32_t)n);
        if (r > 0) {
            heap_start = (char *)r;
            heap_end = heap_start + (n & ~(size_t)(ALIGN - 1));
            block_t *b = block_at(heap_start);
            b->size = (size_t)(heap_end - heap_start) - HDR;
            b->prev = 0;
            b->used = 0;
            return 0;
        }
        if (r != -NOS_ENOMEM || n / 2 < HEAP_LEAST) return -1;
    }
}

/* Cuts what b holds beyond n into a free block of its own. */
static void split(block_t *b, size_t n) {
    if (b->size < n + HDR + ALIGN) return;
    block_t *rest = block_at(payload(b) + n);
    rest->size = b->size - n - HDR;
    rest->prev = b;
    rest->used = 0;
    b->size = n;
    block_t *after = next_block(rest);
    if (after) {
        after->prev = rest;
        if (!after->used) {
            rest->size += HDR + after->size;
            block_t *last = next_block(rest);
            if (last) last->prev = rest;
        }
    }
}

/* b and the free block after it become one. */
static void join_next(block_t *b) {
    block_t *n = next_block(b);
    if (!n || n->used) return;
    b->size += HDR + n->size;
    n = next_block(b);
    if (n) n->prev = b;
}

void *malloc(size_t n) {
    if (n <= NOS_MEM_RESERVE_MAX && heap_init() == 0) {
        n = n ? ROUND(n) : ALIGN;
        for (block_t *b = block_at(heap_start); b; b = next_block(b)) {
            if (b->used || b->size < n) continue;
            split(b, n);
            b->used = 1;
            return payload(b);
        }
    }
    errno = ENOMEM;
    return 0;
}

void free(void *p) {
    if (!p) return;
    block_t *b = block_at((char *)p - HDR);
    b->used = 0;
    join_next(b);
    if (b->prev && !b->prev->used) join_next(b->prev);
}

void *calloc(size_t count, size_t size) {
    if (size && count > (size_t)-1 / size) {
        errno = ENOMEM;
        return 0;
    }
    void *p = malloc(count * size);
    if (p) memset(p, 0, count * size);
    return p;
}

void *realloc(void *p, size_t n) {
    if (!p) return malloc(n);
    if (n == 0) {
        free(p);
        return 0;
    }
    if (n > NOS_MEM_RESERVE_MAX) {
        errno = ENOMEM;
        return 0;
    }
    block_t *b = block_at((char *)p - HDR);
    size_t want = ROUND(n), old = b->size;
    if (b->size < want) {
        block_t *after = next_block(b);
        if (after && !after->used && b->size + HDR + after->size >= want) join_next(b);
    }
    if (b->size >= want) {
        split(b, want);
        return p;
    }
    void *q = malloc(n);
    if (q) {
        memcpy(q, p, old < n ? old : n);
        free(p);
    }
    return q;
}
