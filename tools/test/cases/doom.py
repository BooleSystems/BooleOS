# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 34: the DOOM port (user/doom, docs/doom.md).

BooleOS ships a censored, cut-down Freedoom Phase 1 (freedoom1.wad in the
boot image, tools/freedoom/README.md), so `run doom` must show the loading
screen, reach the title screen, start a new game from the menu, walk, fire,
react to the arrow keys and leave from the menu, with no fault. A WAD that
is not there (`doom -iwad none.wad`) makes the engine say so, and the shell
comes back with the console.

With DOOM_WAD=/path/to/a.wad in the environment (the shareware doom1.wad or a
Freedoom WAD; several WADs separated by ":", like Freedoom's Phase 1 and
Phase 2) each file is put on a disk of its own and played the same way."""

import os
import time

from qemu_driver import booted_vm, TestFailure

# QEMU only: the game needs the framebuffer, and Bochs boots without one.
DRIVERS = ("qemu",)
ORDER = 10
COST = 60   # seconds on CI, for run.py --shard


def no_wad(ctx):
    with booted_vm(ctx, subdir="nowad") as vm:
        vm.type_line("run doom -iwad none.wad")
        vm.wait_serial(r"IWAD file 'none\.wad' not found", 30)
        vm.type_line("echo back")
        vm.wait_serial(r"(?m)^back", 30)
        ctx.note("a WAD that is not there: DOOM says so and the shell comes back")


def shot(vm, name):
    path = os.path.join(vm.dir, name + ".ppm")
    vm.screendump(path)
    with open(path, "rb") as f:
        return f.read()


def wait_picture(vm, name, ready, timeout, what, every=1.0):
    """Takes screenshots until ready(picture) holds; returns that picture."""
    deadline = time.monotonic() + timeout
    while True:
        picture = shot(vm, name)
        if ready(picture):
            return picture
        if time.monotonic() > deadline:
            raise TestFailure(what)
        time.sleep(every)


def has_colour(picture, rgb):
    """True when some pixel of a PPM screenshot is exactly rgb (3 bytes)."""
    header_end = 0
    for _ in range(3):                       # P6, size, depth
        header_end = picture.index(b"\n", header_end) + 1
    data = picture[header_end:]
    i = data.find(rgb)
    while i != -1:
        if i % 3 == 0:
            return True
        i = data.find(rgb, i + 1)
    return False


def status_corner(picture):
    """The ammo and health part of DOOM's status bar in a PPM screenshot.
    The engine draws 320x200 doubled into its 640x400 buffer
    (DOOMGENERIC_RESX/RESY), which dg_booleos.c zooms and centres; the bar
    is the bottom 32 of the 200 rows, ammo and health its left 104 columns."""
    header_end = 0
    for _ in range(3):
        header_end = picture.index(b"\n", header_end) + 1
    w, h = (int(v) for v in picture.split(b"\n")[1].split())
    zoom = max(1, min(w // 640, h // 400, 4096 // 640))
    scale = 2 * zoom
    x0 = (w - 640 * zoom) // 2
    y0 = (h - 400 * zoom) // 2 + 168 * scale
    rows = []
    for y in range(y0, y0 + 32 * scale):
        start = header_end + (y * w + x0) * 3
        rows.append(picture[start:start + 104 * scale * 3])
    return b"".join(rows)


LOAD_BG = b"\x10\x10\x10"      # dg_booleos.c LOAD_BG and LOAD_TITLE
LOAD_TITLE = b"\xc0\x00\x00"


def is_doom2(wad):
    """True for a Doom II style WAD (its levels are MAP01..., not E1M1...)."""
    with open(wad, "rb") as f:
        head = f.read(12)
        if head[:4] not in (b"IWAD", b"PWAD"):
            raise TestFailure("%s is not a WAD file" % wad)
        count = int.from_bytes(head[4:8], "little")
        f.seek(int.from_bytes(head[8:12], "little"))
        table = f.read(16 * count)
    return any(table[i + 8:i + 16].rstrip(b"\0") == b"MAP01"
               for i in range(0, len(table), 16))


def play(ctx, wad):
    """Plays wad from a disk of its own, or, with wad None, the WAD that
    BooleOS ships (Freedoom Phase 1, one level)."""
    if wad is None:
        doom2, subdir, opts = False, "play-shipped", {}
        label = "the shipped freedoom1.wad"
    else:
        disk = "fat32" if os.path.getsize(wad) > 16 << 20 else "fat16"
        doom2 = is_doom2(wad)
        # The engine knows the game from the file's name: doom2.wad is Doom II.
        name = "DOOM2.WAD" if doom2 else "DOOM1.WAD"
        subdir = "play-" + os.path.splitext(os.path.basename(wad))[0].lower()
        opts = {"disk": disk, "disk_files": [(wad, name)]}
        label = os.path.basename(wad)
    with booted_vm(ctx, subdir=subdir, **opts) as vm:
        start = time.monotonic()
        vm.type_line("run doom")
        # While the WAD is read, the loading screen (the name and the keys)
        # is up instead of a black screen.
        # The shipped WAD comes from the boot image and can be read in about
        # a second, before a screenshot catches the screen: then the log line
        # dg_booleos.c prints when it draws the screen has to be there, and
        # the game's screen must have followed. A WAD on a disk takes longer
        # and has to be seen.
        try:
            wait_picture(vm, "loading",
                         lambda p: has_colour(p, LOAD_BG) and has_colour(p, LOAD_TITLE),
                         15, "no loading screen while the WAD was read", every=0.2)
            ctx.note("the loading screen showed while the WAD was read")
        except TestFailure:
            log = vm.serial()
            if (wad is not None or "doom: loading screen up" not in log
                    or "I_InitGraphics: Auto-scaling" not in log):
                raise
            ctx.note("the WAD was read before a screenshot caught the loading screen; "
                     "the log shows it was drawn")
        vm.wait_serial(r"I_InitGraphics: Auto-scaling", 180)
        ctx.note("the WAD loaded in %.1f s (from run doom to the game's screen)"
                 % (time.monotonic() - start))
        time.sleep(2)
        title = shot(vm, "title")
        # menu, New Game, (episode,) skill: Doom II has no episode menu
        for key in ("esc", "ret", "ret") if doom2 else ("esc", "ret", "ret", "ret"):
            vm.press(key)
            time.sleep(1)

        # The level has loaded when the left of the status bar (ammo and
        # health) is up and holds still. The rest of the picture may never
        # hold still: the face looks around and some levels have blinking
        # lights; on the title and its menu that corner is the title art.
        title_corner = status_corner(title)
        last = [title_corner]

        def still(picture):
            corner = status_corner(picture)
            same = corner == last[0]
            last[0] = corner
            return same and corner != title_corner

        level = wait_picture(vm, "level", still, 180, "no level appeared after starting a new game")
        for _ in range(10):
            vm.press("left")
        turned = wait_picture(vm, "turned", lambda p: p != level, 30,
                              "the screen did not change after turning")
        # Walk and fire a little: the game runs, not only its first frame.
        for key in ("up",) * 10 + ("ctrl",) * 3 + ("right",) * 5:
            vm.press(key)
        wait_picture(vm, "played", lambda p: p != turned, 30,
                     "the screen did not change after walking and firing")
        if "[FAULT]" in vm.serial():
            raise TestFailure("DOOM faulted: see the serial log")
        vm.press("f10")
        time.sleep(1)
        vm.press("y")
        time.sleep(2)
        vm.type_line("echo back")   # the shell has the console again
        vm.wait_serial(r"(?m)^back", 30)
        ctx.note("title screen, new game, turning, walking, firing and quitting work with %s" % label)


def run(ctx):
    no_wad(ctx)
    play(ctx, None)
    # DOOM_WAD may name several WADs, separated like PATH (for Freedoom,
    # Phase 1 and Phase 2: one Doom and one Doom II game).
    for wad in filter(None, os.environ.get("DOOM_WAD", "").split(os.pathsep)):
        play(ctx, wad)
