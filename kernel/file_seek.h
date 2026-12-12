// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/file_seek.h - what SYS_SEEK exchanges with a program
// (Phase 31). Shared with userland, like clock_ping.h: part of the syscall
// interface, fixed-size types only.
//
// SYS_SEEK(fd, offset, whence) moves an open file's position. offset points
// at an int64_t: the kernel reads the requested offset from it and writes
// the new position back, so the call is 64-bit from the start even though
// FAT16 files are at most 4 GB - 1 (docs/compatibility.md, Phase 32).

#ifndef FILE_SEEK_H
#define FILE_SEEK_H

#define NOS_SEEK_SET 0   /* offset from the start of the file */
#define NOS_SEEK_CUR 1   /* offset from the current position */
#define NOS_SEEK_END 2   /* offset from the end of the file */

#endif
