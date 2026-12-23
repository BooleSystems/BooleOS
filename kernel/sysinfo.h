// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/sysinfo.h - what SYS_SYSINFO tells a program about memory
// and processes (0.35, ABI review A7). Shared with userland: fixed-size types
// only, part of the syscall interface.
//
// It replaced SYS_MEMINFO (removed in 1.0.0-rc.2), which handed back 32-bit
// page counts in pages of a size it did not say, through three pointers, and
// could not grow.

#ifndef BOOLEOS_SYSINFO_H
#define BOOLEOS_SYSINFO_H

#include <stdint.h>
#include "abi.h"

/* The program sets size; the kernel fills the rest. 40 bytes. A smaller
   size is -EINVAL; a larger one is accepted, whatever it holds past the
   end, and only these fields are written; `size` comes back as the number
   of bytes written (R5, an output structure). Memory is in bytes, 64 bits. */
typedef struct {
    uint32_t size;          /* in: sizeof(nos_sysinfo_t) */
    uint32_t procs;         /* out: processes running now, the caller included */
    uint32_t procs_max;     /* out: how many can run at once */
    uint32_t page_size;     /* out: bytes in a memory page */
    uint64_t mem_total;     /* out: physical memory the kernel manages */
    uint64_t mem_free;      /* out: of it, not in use */
    uint64_t kheap_free;    /* out: free bytes in the kernel's own heap */
} nos_sysinfo_t;
ABI_SIZE(nos_sysinfo_t, 40);
ABI_OFFSET(nos_sysinfo_t, size, 0);
ABI_OFFSET(nos_sysinfo_t, procs, 4);
ABI_OFFSET(nos_sysinfo_t, procs_max, 8);
ABI_OFFSET(nos_sysinfo_t, page_size, 12);
ABI_OFFSET(nos_sysinfo_t, mem_total, 16);
ABI_OFFSET(nos_sysinfo_t, mem_free, 24);
ABI_OFFSET(nos_sysinfo_t, kheap_free, 32);

#endif
