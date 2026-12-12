// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/abi.h - compile-time checks on the layout of the structures
// that system calls exchange with programs (Phase 28, docs/compatibility.md).
// Shared with userland. Each header that defines such a structure states
// its size and the offset of every field here, so the 32-bit build and the
// 64-bit portability build (test case portable_build) agree on the layout,
// and a field added in the wrong place fails the build instead of breaking
// old programs.

#ifndef BOOLEOS_ABI_H
#define BOOLEOS_ABI_H

#include <stddef.h>

#define ABI_CAT_(a, b) a##b
#define ABI_CAT(a, b)  ABI_CAT_(a, b)
// A negative array size stops the compiler. C99, so no _Static_assert.
#define ABI_CHECK(cond) typedef char ABI_CAT(abi_check_line_, __LINE__)[(cond) ? 1 : -1]
#define ABI_SIZE(type, n)            ABI_CHECK(sizeof(type) == (n))
#define ABI_OFFSET(type, field, n)   ABI_CHECK(offsetof(type, field) == (n))

#endif // BOOLEOS_ABI_H
