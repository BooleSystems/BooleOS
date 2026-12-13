// SPDX-License-Identifier: MIT
/* booleos/user/lib/include/stdlib.h - BooleOS C library (Phase 34-A0, docs/sdk.md). */
#ifndef NOS_STDLIB_H
#define NOS_STDLIB_H

#include <stddef.h>

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1

void  *malloc(size_t n);
void  *calloc(size_t count, size_t size);
void  *realloc(void *p, size_t n);
void   free(void *p);
/* BooleOS only: the size of the block malloc() divides, asked of the kernel
   at the first allocation (16 MB if never set). 0, or -1 once it exists. */
int    nos_heap_size(size_t bytes);

int    atoi(const char *s);
double atof(const char *s);
int    abs(int v);
long   labs(long v);
void   exit(int code);
void   abort(void);
/* There is no command interpreter to run: always -1. */
int    system(const char *command);
#endif
