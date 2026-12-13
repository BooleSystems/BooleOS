// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/launcher.h - the Super key opens Raster from anywhere (Phase 28).
//
// A Super tap (pressed and released alone) while no program owns the
// framebuffer opens Raster on top of whatever is running. That Raster and
// every program started from it form a focus group: while it lives, the
// keyboard, the mouse and the input queues are theirs, and the programs
// underneath wait without losing their place. When it ends, what was typed
// into it is dropped and the programs underneath read again. A Super tap
// while a program owns the framebuffer is that program's (Raster closes
// itself on it). See docs/input.md, "Super key".

#ifndef LAUNCHER_H
#define LAUNCHER_H

#include <stdint.h>
#include "process.h"

#define LAUNCHER_DEPTH 4   /* Rasters opened on top of each other, at most */

void launcher_init(void);        /* hooks the Super tap into the input queue */
void launcher_service(void);     /* from the idle loop: opens Raster after a tap */

/* 1 if p may take input now: no focus group is open, or p belongs to the
   newest one; and no other program has the screen (SYS_FB_TAKE). Also notices a group that ended and drops what was typed into
   it. Process context only. */
int  launcher_may_read(process_t *p);

#endif
