# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 28-A: the console on the linear framebuffer, and the text-mode entry.

1. The default GRUB entry boots on the framebuffer: serial has the [FB]
   line with the mode and the font scale, and the console's cells are read
   from the kernel's shadow copy (screen_source "framebuffer").
2. A command typed in the shell shows on that console.
3. The pixels QEMU shows (QMP screendump) are exactly the cells drawn with
   the font of tools/font/booleos-5x8.txt and the 16 VGA colors, cell by
   cell, and black around the 80x25 area. One cell may differ only in its
   bottom rows, filled with its text color: the cursor bar. The screen is
   dumped twice around the read of the cells, and the two dumps
   must match, so a screen still changing fails instead of passing by luck.
4. `crash fb`: the shell takes the framebuffer, paints it white and divides
   by zero. The crash text must be on the screen, not under the white: the
   VM is paused at the crash handler's "Restarting" line and the pixels are
   checked against the cells again, with a white-on-red banner among them.
5. The "BooleOS (text mode)" GRUB entry boots in VGA text mode: serial says
   so, the cells come from 0xB8000, and the shell answers."""

import os
import re
import time
import sys

from qemu_driver import Vm, ROOT, boot_to_shell, grub_boot, TestFailure

sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_font  # noqa: E402

ORDER = 8
COST = 15   # seconds on CI, for run.py --shard

FB_RE = (r"\[FB\]\s+Framebuffer (\d+)x(\d+)x(\d+) at 0x[0-9A-Fa-f]+, "
         r"80x25 console, font scale (\d)")
PALETTE = [0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
           0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF]


def rgb(v):
    return bytes(((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF))


def expected_cell(glyphs, ch, attr, scale):
    """The cell's pixels, row by row, as kernel/drivers/vga.c draws them
    (fb_draw_cell: background, then the glyph at (scale/2, scale))."""
    cw, chh = 6 * scale, 10 * scale
    fg, bg = rgb(PALETTE[attr & 0x0F]), rgb(PALETTE[(attr >> 4) & 0x0F])
    rows = [[bg] * cw for _ in range(chh)]
    g = glyphs.get(ch if 0x20 <= ch <= 0x7E else 0x7F)
    for r in range(8):
        for c in range(5):
            if (g[r] >> (4 - c)) & 1:
                for dy in range(scale):
                    for dx in range(scale):
                        rows[scale + r * scale + dy][scale // 2 + c * scale + dx] = fg
    return [b"".join(row) for row in rows]


def check_pixels(vm, ctx, w, h, scale, what):
    glyphs = gen_font.parse(os.path.join(ROOT, "tools", "font", "booleos-5x8.txt"))
    d1 = vm.screendump(os.path.join(vm.dir, "screen1.ppm"))
    raw = vm.screen_raw()
    d2 = vm.screendump(os.path.join(vm.dir, "screen2.ppm"))
    if d1 != d2:
        raise TestFailure("the screen changed between two dumps of an idle shell")
    dw, dh, px = d1
    if (dw, dh) != (w, h):
        raise TestFailure("screendump is %dx%d, the [FB] line says %dx%d" % (dw, dh, w, h))
    cw, chh = 6 * scale, 10 * scale
    x0, y0 = max(0, (w - 80 * cw) // 2), max(0, (h - 25 * chh) // 2)
    bad, cache, cursor = [], {}, []
    for i in range(80 * 25):
        ch, attr = raw[2 * i], raw[2 * i + 1]
        if ch == 0:
            ch, attr = 0x20, 0x07 if attr == 0 else attr   # never-written cell: drawn as blank
        key = (ch, attr)
        if key not in cache:
            cache[key] = expected_cell(glyphs, ch, attr, scale)
        x, y = x0 + (i % 80) * cw, y0 + (i // 80) * chh
        bar = rgb(PALETTE[attr & 0x0F]) * cw

        def at(r, n):
            off = ((y + r) * w + x) * 3
            return px[off:off + n]
        diff = [r for r, want in enumerate(cache[key]) if at(r, len(want)) != want]
        if diff and all(r >= chh - scale and at(r, len(bar)) == bar for r in diff):
            cursor.append(i)
        elif diff:
            bad.append("cell %d (row %d col %d, %r attr 0x%02X) pixel row %d"
                       % (i, i // 80, i % 80, chr(ch), attr, diff[0]))
        if len(bad) >= 5:
            break
    if len(cursor) > 1:
        bad.append("%d cells look like a cursor bar, want at most 1: %r" % (len(cursor), cursor[:5]))
    if bad:
        raise TestFailure("%s: framebuffer pixels differ from the cells:\n  " % what
                          + "\n  ".join(bad))
    black = b"\x00\x00\x00"
    for y in (0, y0 - 1, y0 + 25 * chh, h - 1):
        if 0 <= y < h and not (y0 <= y < y0 + 25 * chh):
            line = px[y * w * 3:(y + 1) * w * 3]
            if line != black * w:
                raise TestFailure("%s: row %d outside the console area is not black" % (what, y))
    ctx.note("%s: 2000 cells match the font and palette pixel for pixel "
             "(%d distinct cells, cursor bar in %d)" % (what, len(cache), len(cursor)))
    return raw


def run(ctx):
    with Vm(ctx.name, subdir="fb", framebuffer=True) as vm:
        boot_to_shell(vm, require_disk=False)
        m = re.search(FB_RE, vm.serial())
        if not m:
            raise TestFailure("no [FB] framebuffer line on serial")
        w, h, bpp, scale = (int(g) for g in m.groups())
        ctx.note("framebuffer %dx%dx%d, font scale %d" % (w, h, bpp, scale))
        out = vm.command("echo FbProbe")
        if "FbProbe" not in out.replace("echo FbProbe", ""):
            raise TestFailure("echo on the framebuffer console: %r" % out)
        screen = vm.screen_text()
        if vm.screen_source != "framebuffer":
            raise TestFailure("cells not read from the framebuffer console")
        if "FbProbe" not in screen:
            raise TestFailure("the echoed text is not in the console's cells")
        check_pixels(vm, ctx, w, h, scale, "idle shell")

        vm.type_line("crash fb")
        vm.wait_serial(r"Restarting into Safe Mode|Not restarting", 15)
        # The line reaches the serial port before it is drawn: stop the VM
        # only when it is on the screen, or a half-drawn cell is compared.
        vm.wait_screen(r"Restarting into Safe Mode\.\.\.|Not restarting", 2)
        time.sleep(0.3)   # the newline and the cursor after it
        vm._qmp_cmd("stop")   # the handler waits 3 s, then resets
        raw = check_pixels(vm, ctx, w, h, scale, "crash under a taken screen")
        if not any(raw[2 * i + 1] == 0x4F for i in range(2000)):
            raise TestFailure("no white-on-red cell: the crash banner is not on the console")

    with Vm(ctx.name, subdir="text", keep_dir=True, framebuffer=True) as vm:
        grub_boot(vm, r"\(text mode\)")
        boot_to_shell(vm, require_disk=False)
        if "[FB]   VGA text mode, 80x25" not in vm.serial():
            raise TestFailure("text-mode entry: no '[FB] VGA text mode' line on serial")
        out = vm.command("echo TextProbe")
        if "TextProbe" not in out.replace("echo TextProbe", ""):
            raise TestFailure("echo in text mode: %r" % out)
        vm.screen_text()
        if vm.screen_source != "text":
            raise TestFailure("text-mode entry: cells not read from VGA text memory")
        ctx.note("text-mode entry boots in VGA text mode and the shell answers")
