// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/fb_info.h - what SYS_FB_INFO and SYS_FB_BLIT exchange with
// a program (Phase 28-B, docs/graphics.md). Shared with userland, like
// input_event.h: fixed-size types only, part of the syscall interface.

#ifndef FB_INFO_H
#define FB_INFO_H

#include <stdint.h>
#include "abi.h"

/* SYS_FB_INFO fills this. 16 bytes. */
typedef struct {
    uint32_t width;      /* pixels */
    uint32_t height;
    uint32_t bpp;        /* bits per pixel of the screen (programs always send 32-bit pixels) */
    uint32_t owner_pid;  /* pid that has the screen (SYS_FB_TAKE), 0 when the console has it */
} fb_info_t;
ABI_SIZE(fb_info_t, 16);
ABI_OFFSET(fb_info_t, width, 0);
ABI_OFFSET(fb_info_t, height, 4);
ABI_OFFSET(fb_info_t, bpp, 8);
ABI_OFFSET(fb_info_t, owner_pid, 12);

/* SYS_FB_BLIT copies a w x h block of 0x00RRGGBB pixels to (x, y) on the
   screen. Row r of the block starts at pixels + r * pitch (pitch counted in
   pixels, at least w; 0 = every row is the first row, which fills a
   rectangle from one row of pixels). Clipped to the screen. 24 bytes: the
   size is a multiple of 8 and `reserved` must be 0, or the call fails, so
   it can carry a meaning later (docs/compatibility.md, R2 and R5). */
typedef struct {
    int32_t  x, y;
    uint32_t w, h;
    uint32_t pitch;
    uint32_t reserved;   /* must be 0 */
} fb_rect_t;
ABI_SIZE(fb_rect_t, 24);
ABI_OFFSET(fb_rect_t, x, 0);
ABI_OFFSET(fb_rect_t, y, 4);
ABI_OFFSET(fb_rect_t, w, 8);
ABI_OFFSET(fb_rect_t, h, 12);
ABI_OFFSET(fb_rect_t, pitch, 16);
ABI_OFFSET(fb_rect_t, reserved, 20);

#define FB_BLIT_MAX_W 4096   /* wider blocks are refused */
#define FB_BLIT_MAX_H 4096

#endif // FB_INFO_H
