# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 28-B: Raster, the graphical launcher, driven by keys and the mouse.

Everything is checked on the pixels QEMU shows (QMP screendump), with the
colors and layout of user/raster.c, and on the serial lines Raster prints.

1. `raster` takes the screen: title bar, the first tile selected.
2. Right arrow moves the selection to the second tile (inputmon), Enter runs
   it: the console comes back with inputmon on it, Esc ends inputmon, Raster
   asks for a key, and a key gives the screen back to Raster with inputmon's
   tile still selected.
3. The USB mouse moved over the fourth tile (forktest) selects it, a left
   click runs it, a mouse button brings Raster back.
4. Esc leaves Raster ("raster: done"), the console is back, and none of the
   keys Raster read leak into the shell.
5. The DOOM tile asks for a .wad file; on the default disk the only one is
   the Freedoom WAD BooleOS ships (freedoom1.wad, in the boot image), so
   Raster starts `doom -iwad freedoom1.wad` at once; the game reaches its
   screen, F10 and Y leave it, and a key gives the screen back to Raster.
6. Many entries, in a second VM: an /apps.txt on the disk adds 20 programs
   (and one that does not exist) to the 6 of raster.apps, so 28 tiles go on
   pages of 3x3. Down past the last row, PgDn, End, Up and the < button move
   across pages (serial "raster: page N of 3" and the pixels agree), a tile
   from apps.txt runs its program, and the missing one says it cannot run.
7. Picking a file, in a third VM with two .wad files on the disk: the DOOM
   tile shows them and the shipped one as tiles with "back" last, Esc returns to the programs,
   and picking the second runs `doom -iwad <that file>` (the files are not
   real WADs, so DOOM stops at once and Raster comes back)."""

import os
import re
import tempfile
import time

from qemu_driver import booted_vm, TestFailure, POLL, Timeout

ORDER = 9
COST = 25   # seconds on CI, for run.py --shard

FB_RE = r"\[FB\]\s+Framebuffer (\d+)x(\d+)x\d+ at"
TITLEBAR = 0x304A68
TILE = 0x384858
TILE_SEL = 0xD08030
TITLE_H, HINT_H, TILE_W, TILE_H, GAP, MARGIN, BTN_W, BTN_H = 48, 80, 240, 128, 32, 32, 48, 48
SYSTEM = 6   # the programs of raster.apps (DOOM last)
NTILES = SYSTEM + 1   # and exit
DOOM = 5     # the DOOM tile, whose {.wad} picks a file of the disk


class Screen:
    """The layout of user/raster.c layout(), for ntiles tiles. Tile numbers
    are global; tile_xy() places a tile on its own page."""

    def __init__(self, vm, w, h, ntiles=NTILES):
        self.vm, self.w, self.h, self.n = vm, w, h, ntiles
        self.cols = max(1, min(ntiles, (w - 2 * MARGIN + GAP) // (TILE_W + GAP)))
        self.rows = max(1, (h - TITLE_H - HINT_H - 2 * GAP + GAP) // (TILE_H + GAP))
        self.per_page = self.cols * self.rows
        self.pages = (ntiles + self.per_page - 1) // self.per_page
        used = min(self.rows, (ntiles + self.cols - 1) // self.cols)
        self.grid_x = (w - (self.cols * TILE_W + (self.cols - 1) * GAP)) // 2
        self.grid_y = TITLE_H + (h - TITLE_H - HINT_H - (used * TILE_H + (used - 1) * GAP)) // 2
        self.path = os.path.join(vm.dir, "screen.ppm")
        self.px = None

    def on_page(self, i):
        p = i // self.per_page
        return range(p * self.per_page, min(self.n, (p + 1) * self.per_page))

    def button_xy(self, which):   # -1 = previous page, 1 = next page
        return (MARGIN if which < 0 else self.w - MARGIN - BTN_W,
                self.h - HINT_H + (HINT_H - BTN_H) // 2)

    def dump(self):
        w, h, self.px = self.vm.screendump(self.path)
        if (w, h) != (self.w, self.h):
            raise TestFailure("screendump is %dx%d, the [FB] line says %dx%d"
                              % (w, h, self.w, self.h))

    def pixel(self, x, y):
        o = (y * self.w + x) * 3
        r, g, b = self.px[o:o + 3]
        return (r << 16) | (g << 8) | b

    def tile_xy(self, i):
        k = i % self.per_page
        return (self.grid_x + (k % self.cols) * (TILE_W + GAP),
                self.grid_y + (k // self.cols) * (TILE_H + GAP))

    def tile_color(self, i):
        x, y = self.tile_xy(i)
        return self.pixel(x + 8, y + 8)   # inside the 2-pixel border, above the label

    def raster_up(self):
        return self.pixel(2, 2) == TITLEBAR

    def selected(self):
        return [i for i in range(min(self.n, self.per_page)) if self.tile_color(i) == TILE_SEL]

    def wait(self, what, cond, timeout=10):
        deadline = time.monotonic() + timeout
        while True:
            self.dump()
            if cond():
                return
            if time.monotonic() > deadline:
                raise TestFailure("timeout (%ss) waiting for %s; selected tiles %r, "
                                  "title bar 0x%06X" % (timeout, what, self.selected(),
                                                        self.pixel(2, 2)))
            time.sleep(POLL)

    def wait_selected(self, i, timeout=10):
        def cond():
            return (self.raster_up() and self.tile_color(i) == TILE_SEL
                    and all(self.tile_color(j) == TILE for j in self.on_page(i) if j != i))
        self.wait("tile %d to be the only selected one" % i, cond, timeout)


def move_mouse(vm, dx, dy, step=50):
    while dx or dy:
        sx = max(-step, min(step, dx))
        sy = max(-step, min(step, dy))
        vm.mouse_move(sx, sy)
        dx -= sx
        dy -= sy


def run(ctx):
    with booted_vm(ctx, usb=True) as vm:
        m = re.search(FB_RE, vm.serial())
        if not m:
            raise TestFailure("no [FB] framebuffer line on serial")
        scr = Screen(vm, int(m.group(1)), int(m.group(2)))

        vm.type_line("raster")
        scr.wait_selected(0)
        ctx.note("Raster up on %dx%d, first tile selected" % (scr.w, scr.h))

        vm.press("right")
        scr.wait_selected(1)
        start = vm.cursor
        vm.press("ret")
        vm.wait_serial(r"raster: running inputmon", 10)
        vm.wait_serial(r"inputmon: printing input events", 10)
        scr.wait("the console to come back", lambda: not scr.raster_up())
        vm.wait_screen(r"inputmon: printing input events", 10)
        # inputmon prints its banner and then drops what is queued, on its
        # first read: on a loaded host the Esc can fall between the two.
        vm.press("esc")
        try:
            vm.wait_serial(r"inputmon: done", 3)
        except Timeout:
            vm.press("esc")
            vm.wait_serial(r"inputmon: done", 10)
        vm.wait_serial(r"raster: press a key to go back", 10)
        vm.press("spc")
        scr.wait_selected(1)
        ctx.note("arrows and Enter: inputmon ran on the console, a key brought Raster back")

        tx, ty = scr.tile_xy(3)
        move_mouse(vm, tx + TILE_W // 2 - scr.w // 2, ty + TILE_H // 2 - scr.h // 2)
        scr.wait_selected(3)
        vm.mouse_button("left", True)
        vm.mouse_button("left", False)
        vm.wait_serial(r"raster: running forktest", 10)
        vm.wait_serial(r"raster: press a key to go back", 30)
        vm.mouse_button("left", True)
        vm.mouse_button("left", False)
        scr.wait_selected(3)
        ctx.note("mouse: hover selected forktest, a click ran it, a click came back")

        for _ in range(DOOM - 3):
            vm.press("right")
        scr.wait_selected(DOOM)
        vm.press("ret")
        vm.wait_serial(r"raster: files to pick: 1 \.wad", 10)
        vm.wait_serial(r"raster: running doom -iwad freedoom1\.wad", 10)
        vm.wait_serial(r"I_InitGraphics: Auto-scaling", 180)
        time.sleep(2)
        vm.press("f10")
        time.sleep(1)
        vm.press("y")
        vm.wait_serial(r"raster: press a key to go back", 30)
        vm.press("spc")
        scr.wait_selected(DOOM)
        ctx.note("the DOOM tile started the shipped freedoom1.wad at once; quitting came back")

        vm.press("esc")
        vm.wait_serial(r"raster: done", 10)
        vm.wait_prompt(10)
        scr.wait("the console after Raster", lambda: not scr.raster_up())
        log = vm.serial()[start:]
        if "ERROR" in log or "PANIC" in log:
            raise TestFailure("error on serial while Raster ran")
        out = vm.command("echo after")
        if not re.search(r"^after\s*$", out.replace("echo after", "").strip(), re.M):
            raise TestFailure("keys read by Raster leaked into the shell: %r" % out)

    many_entries(ctx)
    pick_file(ctx)


APPS = ["# added by the raster test, like a user would"] + \
       ["forktest|app%02d|disk program %d" % (k, k) for k in range(1, 20)] + \
       ["nothere|missing|a program that is not on the disk",
        "  forktest  |  app20  |  spaces are trimmed  "]
LIST_RE = r"raster: entries (\d+), (\d+)x(\d+) per page, pages (\d+)"


def many_entries(ctx):
    tmp = tempfile.mkdtemp(prefix="raster.")
    path = os.path.join(tmp, "apps.txt")
    with open(path, "w") as f:
        f.write("\n".join(APPS) + "\n")
    try:
        with booted_vm(ctx, usb=True, disk_files=[(path, "APPS.TXT")]) as vm:
            m = re.search(FB_RE, vm.serial())
            w, h = int(m.group(1)), int(m.group(2))
            n = SYSTEM + 21 + 1
            scr = Screen(vm, w, h, n)
            vm.type_line("raster")
            m = vm.wait_serial(LIST_RE, 10)
            got = tuple(int(x) for x in m.groups())
            want = (n, scr.cols, scr.rows, scr.pages)
            if got != want:
                raise TestFailure("Raster says %r (entries, cols, rows, pages), want %r" % (got, want))
            scr.wait_selected(0)

            def page_is(p, sel):
                vm.wait_serial(r"raster: page %d of %d" % (p, scr.pages), 10)
                scr.wait_selected(sel)

            per = scr.per_page
            for _ in range(scr.rows):            # down off the last row: next page
                vm.press("down")
            page_is(2, per)
            vm.press("pgdn")
            page_is(3, 2 * per)
            vm.press("end")
            scr.wait_selected(n - 1)             # exit, last tile of the last page
            vm.press("up")
            scr.wait_selected(n - 1 - scr.cols)
            ctx.note("%d entries on %d pages of %dx%d; Down, PgDn, End and Up move across them"
                     % (n, scr.pages, scr.cols, scr.rows))

            bx, by = scr.button_xy(-1)
            move_mouse(vm, bx + BTN_W // 2 - w // 2, by + BTN_H // 2 - h // 2)
            vm.mouse_button("left", True)
            vm.mouse_button("left", False)
            page_is(2, per)
            ctx.note("the < button goes back a page")

            # app05 is tile SYSTEM + 4 (on page 2 with 9 per page)
            target = SYSTEM + 4
            vm.press("pgup")
            vm.wait_serial(r"raster: page 1 of %d" % scr.pages, 10)
            for _ in range(target):
                vm.press("right")
            scr.wait_selected(target)
            vm.press("ret")
            vm.wait_serial(r"raster: running forktest", 10)
            vm.wait_serial(r"raster: press a key to go back", 30)
            vm.press("spc")
            scr.wait_selected(target)

            missing = SYSTEM + 19                    # "nothere", after app01..app19
            vm.press("end")
            scr.wait_selected(n - 1)
            for _ in range(n - 1 - missing):
                vm.press("left")
            scr.wait_selected(missing)
            vm.press("ret")
            vm.wait_serial(r"raster: cannot run nothere", 10)
            vm.wait_serial(r"raster: press a key to go back", 10)
            vm.press("spc")
            scr.wait_selected(missing)
            ctx.note("a tile from /apps.txt runs its program; a missing program says it cannot run")

            vm.press("esc")
            vm.wait_serial(r"raster: done", 10)
            vm.wait_prompt(10)
    finally:
        os.remove(path)
        os.rmdir(tmp)


def pick_file(ctx):
    tmp = tempfile.mkdtemp(prefix="raster.")
    files = []
    for name in ("ONE.WAD", "TWO.WAD"):
        path = os.path.join(tmp, name.lower())
        with open(path, "w") as f:
            f.write("not a real WAD, for the raster test\n")
        files.append((path, name))
    try:
        with booted_vm(ctx, usb=True, disk_files=files) as vm:
            m = re.search(FB_RE, vm.serial())
            w, h = int(m.group(1)), int(m.group(2))
            grid = Screen(vm, w, h)
            picks = Screen(vm, w, h, 4)   # freedoom1.wad, the two files, "back"
            vm.type_line("raster")
            grid.wait_selected(0)
            for _ in range(DOOM):
                vm.press("right")
            grid.wait_selected(DOOM)
            vm.press("ret")
            vm.wait_serial(r"raster: files to pick: 3 \.wad", 10)
            picks.wait_selected(0)
            vm.press("esc")
            grid.wait_selected(DOOM)
            ctx.note("the DOOM tile shows the shipped WAD and the two .wad files; Esc goes back")

            start = vm.cursor
            vm.press("ret")
            vm.wait_serial(r"raster: files to pick: 3 \.wad", 10)
            picks.wait_selected(0)
            vm.press("right")
            picks.wait_selected(1)
            vm.press("right")
            picks.wait_selected(2)
            vm.press("ret")
            m = vm.wait_serial(r"raster: running doom -iwad (\S+)", 10)
            if m.group(1).upper() not in ("ONE.WAD", "TWO.WAD"):
                raise TestFailure("Raster ran doom with %r, not one of the two files" % m.group(1))
            vm.wait_serial(r"raster: press a key to go back", 60)
            if "[FAULT]" in vm.serial()[start:]:
                raise TestFailure("DOOM faulted on a file that is not a WAD")
            vm.press("spc")
            grid.wait_selected(DOOM)
            ctx.note("picking a disk file ran doom -iwad %s; Raster came back" % m.group(1))

            vm.press("esc")
            vm.wait_serial(r"raster: done", 10)
            vm.wait_prompt(10)
    finally:
        for path, _ in files:
            os.remove(path)
        os.rmdir(tmp)
