// SPDX-License-Identifier: MIT
/* booleos/user/lib/include/assert.h - BooleOS C library (Phase 34-A0, docs/sdk.md). */
#ifndef NOS_ASSERT_H
#define NOS_ASSERT_H

#include <stdio.h>
#include <stdlib.h>
#ifdef NDEBUG
#define assert(e) ((void)0)
#else
#define assert(e) ((e) ? (void)0 : (fprintf(stderr, "assertion failed: %s:%d: %s\n", __FILE__, __LINE__, #e), abort()))
#endif
#endif
