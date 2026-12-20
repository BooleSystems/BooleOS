// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/abi_note.h - the notes every program carries (Phase 28,
// key/value since 0.35; docs/compatibility.md R10).
// Shared with userland: libnos puts one note in every program it is linked
// into, a program may add a second one with NOS_APP_INFO(), and exec()
// reads them before loading.
//
// The notes are ordinary ELF notes in a PT_NOTE segment (section
// .note.booleos, kept by user/link.ld), owner name "BooleOS":
//
//   offset  size  field
//        0     4  namesz = 8
//        4     4  descsz
//        8     4  type   = NT_BOOLEOS_APP (2)
//       12     8  name   = "BooleOS\0"
//       20     -  entries, each: key (2 bytes), len (2 bytes), len bytes of
//                 value, then zeros up to a multiple of 4
//
// Keys (NOS_NOTE_*): ABI (the lowest ABI the program needs, major and minor
// as two 16-bit numbers), NAME and VERSION (text, NUL-padded), REQUIRES (32
// bits of NOS_REQ_*, what the machine must have). The kernel skips a key it
// does not know, so a later key never breaks an older kernel; a key given
// twice, across all the notes, is a damaged note.
//
// The ABI version is its own number, not the release's (decided 2026-12-14):
// ABI 1.0 is the one frozen for BooleOS 1.0. The major number moves only on
// a break; a compatible addition (a system call, a note key, a REQUIRES bit)
// is 1.1, 1.2. A program needs a kernel whose ABI is at least its own.
// Before the freeze the ABI is 0.<release that last changed it>.
//
// Programs built from 0.28 to 0.34 carry the older note, type
// NT_BOOLEOS_ABI (1): two 32-bit numbers, the release that last changed the
// system calls (0.28 to 0.34). The kernel reads it as ABI 0.x, older than 1.

#ifndef BOOLEOS_ABI_NOTE_H
#define BOOLEOS_ABI_NOTE_H

#include <stdint.h>
#include "abi.h"

/* The ABI this tree implements (CLAUDE.md, "Portability rules"). Before the
   freeze it was 0.<release> and moved whenever a system call, flag, note key
   or shared structure changed. The freeze (35-C) set it to 1.0; from here
   only a compatible addition moves it (1.1, 1.2) and only a break moves the
   major number. */
#define BOOLEOS_ABI_MAJOR 1
#define BOOLEOS_ABI_MINOR 0

/* The policy exec() applies (kernel/elf.c, elf_abi_check()).
   Before 1.0 nothing is promised, but nothing is refused that might run
   either: a program without a note (built before 0.28) or built for an
   older ABI loads, with a line on the serial port. From 1.0 the note is
   required and the oldest accepted ABI is 1.0: a program without the note
   or older than that is refused with "recompile it". A program built for a
   NEWER ABI than the kernel's is always refused: it may make calls this
   kernel does not have. */
#define BOOLEOS_ABI_OLDEST_MAJOR   1   /* the freeze (35-C): no pre-1.0 programs */
#define BOOLEOS_ABI_OLDEST_MINOR   0
#define BOOLEOS_ABI_NOTE_REQUIRED  1

#define NT_BOOLEOS_ABI      1   /* 0.28 to 0.34: two 32-bit numbers (booleos_abi_note_t) */
#define NT_BOOLEOS_APP      2   /* 0.35 on: key/value entries */
#define BOOLEOS_NOTE_NAME   "BooleOS"   /* 7 characters plus the 0: namesz 8 */

/* Keys of an NT_BOOLEOS_APP note */
#define NOS_NOTE_ABI        1   /* len 4: uint16 major, uint16 minor; the lowest ABI the program needs */
#define NOS_NOTE_NAME       2   /* the program's name, text, NUL-padded, at most 64 bytes */
#define NOS_NOTE_VERSION    3   /* the program's own version, text, NUL-padded, at most 32 bytes */
#define NOS_NOTE_REQUIRES   4   /* len 4: NOS_REQ_* bits */

/* NOS_NOTE_REQUIRES bits. exec() refuses the program, saying what is
   missing, when the machine lacks one. A bit this kernel does not know is
   something it cannot give, so it is refused too. */
#define NOS_REQ_SCREEN      (1u << 0)   /* a graphical screen (fb_info works) */
#define NOS_REQ_SSE2        (1u << 1)   /* SSE2 instructions */
#define NOS_REQ_KNOWN       (NOS_REQ_SCREEN | NOS_REQ_SSE2)

/* The note before 0.35 (NT_BOOLEOS_ABI). Old programs still carry it. */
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

/* The note libnos puts in every program: one ABI entry. 28 bytes. */
typedef struct {
    uint32_t namesz;     /* 8 */
    uint32_t descsz;     /* 8 */
    uint32_t type;       /* NT_BOOLEOS_APP */
    char     name[8];    /* "BooleOS" */
    uint16_t key;        /* NOS_NOTE_ABI */
    uint16_t len;        /* 4 */
    uint16_t abi_major;
    uint16_t abi_minor;
} booleos_note_abi_t;
ABI_SIZE(booleos_note_abi_t, 28);
ABI_OFFSET(booleos_note_abi_t, key, 20);
ABI_OFFSET(booleos_note_abi_t, abi_major, 24);
ABI_OFFSET(booleos_note_abi_t, abi_minor, 26);

/* What NOS_APP_INFO() writes: a name of up to 31 characters and a version of
   up to 15, each ending in a 0. The kernel itself takes a NAME of up to 64
   bytes and a VERSION of up to 32 (read_entries() in kernel/elf.c), so a
   later macro may allow longer ones. */
#define NOS_APP_NAME_SIZE     32
#define NOS_APP_VERSION_SIZE  16

/* The note NOS_APP_INFO() adds: name, version and requirements. 84 bytes. */
typedef struct {
    uint32_t namesz;     /* 8 */
    uint32_t descsz;     /* 64: everything after `name` */
    uint32_t type;       /* NT_BOOLEOS_APP */
    char     name[8];    /* "BooleOS" */
    uint16_t name_key, name_len;          /* NOS_NOTE_NAME, NOS_APP_NAME_SIZE */
    char     app_name[NOS_APP_NAME_SIZE];
    uint16_t version_key, version_len;    /* NOS_NOTE_VERSION, NOS_APP_VERSION_SIZE */
    char     app_version[NOS_APP_VERSION_SIZE];
    uint16_t requires_key, requires_len;  /* NOS_NOTE_REQUIRES, 4 */
    uint32_t requires;
} booleos_note_app_t;
ABI_SIZE(booleos_note_app_t, 84);
ABI_OFFSET(booleos_note_app_t, app_name, 24);
ABI_OFFSET(booleos_note_app_t, app_version, 60);
ABI_OFFSET(booleos_note_app_t, requires, 80);

/* In ONE source file of a program, at file scope:
       NOS_APP_INFO("DOOM", "1.10", NOS_REQ_SCREEN);
   A name longer than 31 characters or a version longer than 15 stops the
   build. The note is a global, not a static, so a second NOS_APP_INFO() in
   another file of the same program is a link error (two of them would be
   two NAME keys, which exec() takes for a damaged note). */
#define NOS_APP_INFO(app_name_, app_version_, requires_)                        \
    _Static_assert(sizeof(app_name_) <= NOS_APP_NAME_SIZE,                      \
                   "NOS_APP_INFO: the name is longer than 31 characters");      \
    _Static_assert(sizeof(app_version_) <= NOS_APP_VERSION_SIZE,                \
                   "NOS_APP_INFO: the version is longer than 15 characters");   \
    __attribute__((section(".note.booleos"), aligned(4), used))                 \
    const booleos_note_app_t nos_app_info_note = {                              \
        sizeof(BOOLEOS_NOTE_NAME), sizeof(booleos_note_app_t) - 20,             \
        NT_BOOLEOS_APP, BOOLEOS_NOTE_NAME,                                      \
        NOS_NOTE_NAME, NOS_APP_NAME_SIZE, app_name_,                            \
        NOS_NOTE_VERSION, NOS_APP_VERSION_SIZE, app_version_,                   \
        NOS_NOTE_REQUIRES, 4, (requires_) }

#endif // BOOLEOS_ABI_NOTE_H
