// SPDX-License-Identifier: MIT
/* booleos/user/lib/include/sys/stat.h - BooleOS C library (Phase 34-A0, docs/sdk.md). */
#ifndef NOS_SYS_STAT_H
#define NOS_SYS_STAT_H

#include <sys/types.h>
/* FAT has no permission bits: mode is ignored. */
int mkdir(const char *name, mode_t mode);
#endif
