// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/mem_reserve.h - SYS_MEM_RESERVE (Phase 34-B). Shared with
// userland.
//
// A program asks once for a block of memory and divides it itself (libnos
// builds malloc() on it). The block is contiguous in the program's address
// space, zeroed, and all of it is taken from physical memory at the call,
// so a later access cannot fail. It lasts as long as the program; fork()
// shares it copy-on-write like every other page.

#ifndef BOOLEOS_MEM_RESERVE_H
#define BOOLEOS_MEM_RESERVE_H

/* The most one program can reserve. */
#define NOS_MEM_RESERVE_MAX (64u * 1024u * 1024u)

#endif
