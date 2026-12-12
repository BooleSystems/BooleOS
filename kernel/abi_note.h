// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/abi_note.h - the ABI note every program carries (Phase 28,
// docs/compatibility.md R10). Shared with userland: libnos puts one note in
// every program it is linked into, and exec() reads it before loading.
//
// The note is an ordinary ELF note in a PT_NOTE segment (section
// .note.booleos, kept by user/link.ld):
//
//   offset  size  field
//        0     4  namesz = 8
//        4     4  descsz = 8
//        8     4  type   = NT_BOOLEOS_ABI (1)
//       12     8  name   = "BooleOS\0"
//       20     4  abi_major  \  the syscall ABI the program was built for:
//       24     4  abi_minor  /  the BooleOS version that last changed it
//
// The ABI version is not the release version. It moves only when the
// system call interface changes (a call added, removed, or changed in its
// arguments, results or structures), and then it becomes the version of
// the release that changes it. A program needs a kernel whose ABI is at
// least its own.

#ifndef BOOLEOS_ABI_NOTE_H
#define BOOLEOS_ABI_NOTE_H

#include <stdint.h>
#include "abi.h"

/* The ABI this tree implements. Bump in the commit that changes a system
   call, to the version that commit will ship in (CLAUDE.md, "Portability
   rules"). */
#define BOOLEOS_ABI_MAJOR 0
#define BOOLEOS_ABI_MINOR 31

/* The policy exec() applies (kernel/elf.c, elf_abi_check()).
   Before 1.0 nothing is promised, but nothing is refused that might run
   either: a program without a note (built before 0.28) or built for an
   older ABI loads, with a line on the serial port. From 1.0 the note is
   required and the oldest accepted ABI is 1.0: a program without the note
   or older than that is refused with "recompile it". A program built for a
   NEWER ABI than the kernel's is always refused: it may make calls this
   kernel does not have. */
#define BOOLEOS_ABI_OLDEST_MAJOR   0
#define BOOLEOS_ABI_OLDEST_MINOR   0
#define BOOLEOS_ABI_NOTE_REQUIRED  0

#define NT_BOOLEOS_ABI      1
#define BOOLEOS_NOTE_NAME   "BooleOS"   /* 7 characters plus the 0: namesz 8 */

typedef struct {
    uint32_t namesz;
    uint32_t descsz;
    uint32_t type;
    char     name[8];
    uint32_t abi_major;
    uint32_t abi_minor;
} booleos_abi_note_t;
ABI_SIZE(booleos_abi_note_t, 28);
ABI_OFFSET(booleos_abi_note_t, namesz, 0);
ABI_OFFSET(booleos_abi_note_t, descsz, 4);
ABI_OFFSET(booleos_abi_note_t, type, 8);
ABI_OFFSET(booleos_abi_note_t, name, 12);
ABI_OFFSET(booleos_abi_note_t, abi_major, 20);
ABI_OFFSET(booleos_abi_note_t, abi_minor, 24);

#endif // BOOLEOS_ABI_NOTE_H
