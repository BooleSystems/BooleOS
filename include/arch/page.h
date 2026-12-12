// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/include/arch/page.h - the page size, from the architecture
// (Phase 30, docs/compatibility.md R8).
//
//   ARCH_PAGE_SIZE   bytes in one page of the MMU
//
// Code outside arch/ uses PAGE_SIZE (kernel/memory/pmm.h), which is this
// value, never a literal 4096: ARM64 and LoongArch systems also run with 16 KB
// or 64 KB pages. Found through -I arch/<name>/include like the other bridges
// (docs/arch.md). Holds only constants, so host-side tests can include it.

#ifndef BOOLEOS_ARCH_PAGE_H
#define BOOLEOS_ARCH_PAGE_H

#include "arch_page.h"

#endif // BOOLEOS_ARCH_PAGE_H
