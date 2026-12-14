# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 34: the DOOM port (user/doom, docs/doom.md).

No game data is in the repository, so without a WAD this checks what it can:
`run doom` loads the program, the engine starts, says it found no game file,
and the shell comes back with the console.

With DOOM_WAD=/path/to/a.wad in the environment (the shareware doom1.wad or a
Freedoom WAD) the file is put on the disk, and the game must reach its title
screen, start a new game from the menu, react to the arrow keys and leave
from the menu, with no fault."""

import os
import time

from qemu_driver import booted_vm, TestFailure

# QEMU only: the game needs the framebuffer, and Bochs boots without one.
DRIVERS = ("qemu",)
ORDER = 10
COST = 10   # seconds on CI, for run.py --shard


def no_wad(ctx):
    with booted_vm(ctx, subdir="nowad") as vm:
        vm.type_line("run doom")
        vm.wait_serial(r"IWAD file not found|Game mode indeterminate", 30)
        vm.wait_serial(r"command line parameter\.[^\n]*\n", 30)
        vm.type_line("echo back")
        vm.wait_serial(r"(?m)^back", 10)
        ctx.note("without a WAD: DOOM says so and the shell comes back")


def shot(vm, name):
    path = os.path.join(vm.dir, name + ".ppm")
    vm.screendump(path)
    with open(path, "rb") as f:
        return f.read()


def wait_picture(vm, name, ready, timeout, what):
    """Takes screenshots until ready(picture) holds; returns that picture."""
    deadline = time.monotonic() + timeout
    while True:
        picture = shot(vm, name)
        if ready(picture):
            return picture
        if time.monotonic() > deadline:
            raise TestFailure(what)
        time.sleep(1)


def play(ctx, wad):
    disk = "fat32" if os.path.getsize(wad) > 16 << 20 else "fat16"
    with booted_vm(ctx, subdir="play", disk=disk, disk_files=[(wad, "DOOM1.WAD")]) as vm:
        start = time.monotonic()
        vm.type_line("run doom")
        vm.wait_serial(r"I_InitGraphics: Auto-scaling", 180)
        ctx.note("the WAD loaded in %.1f s (from run doom to the game's screen)"
                 % (time.monotonic() - start))
        time.sleep(2)
        title = shot(vm, "title")
        for key in ("esc", "ret", "ret", "ret"):   # menu, New Game, episode, skill
            vm.press(key)
            time.sleep(1)

        # The level has loaded when the picture is no longer the title and
        # holds still (the menu's skull blinks).
        last = [title]

        def still(picture):
            same = picture == last[0]
            last[0] = picture
            return same and picture != title

        level = wait_picture(vm, "level", still, 180, "no level appeared after starting a new game")
        for _ in range(10):
            vm.press("left")
        wait_picture(vm, "turned", lambda p: p != level, 30, "the screen did not change after turning")
        if "[FAULT]" in vm.serial():
            raise TestFailure("DOOM faulted: see the serial log")
        vm.press("f10")
        time.sleep(1)
        vm.press("y")
        time.sleep(2)
        vm.type_line("echo back")   # the shell has the console again
        vm.wait_serial(r"(?m)^back", 30)
        ctx.note("title screen, new game, turning and quitting work with %s" % os.path.basename(wad))


def run(ctx):
    no_wad(ctx)
    wad = os.environ.get("DOOM_WAD")
    if wad:
        play(ctx, wad)
