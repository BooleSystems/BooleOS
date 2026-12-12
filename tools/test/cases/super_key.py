# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 28: the Super (Windows) key opens and closes Raster from anywhere.

kernel/launcher.c opens Raster when Super is pressed and released alone and
no program owns the screen; Raster closes itself on the same key. Checked on
the pixels (raster.py's layout) and the serial lines.

1. At the shell prompt, with "echo " already typed: Super opens Raster on
   top of the shell; keys typed in Raster (an arrow, letters) never reach the
   shell; Super closes it and the shell carries on with its line ("echo kept"
   prints "kept", nothing else).
2. With another program open (inputmon, which prints every input event):
   Super opens Raster on top; inputmon prints nothing while Raster is open;
   Super closes Raster and inputmon gets the next key.
3. Raster started with the `raster` command owns the screen: Super closes it
   and opens nothing.
4. A program started from Raster (inputmon's tile) has the console: Super
   opens a second Raster on top, Esc closes it, inputmon still runs and gets
   the next key, then Raster's own "press a key" brings the first Raster back."""

import importlib.util
import os
import re
import time

from qemu_driver import booted_vm, TestFailure, POLL

ORDER = 9
COST = 15   # seconds on CI, for run.py --shard

_spec = importlib.util.spec_from_file_location(
    "raster_case", os.path.join(os.path.dirname(os.path.abspath(__file__)), "raster.py"))
raster = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(raster)

OPENED = r"launcher: Super key opened raster, pid (\d+)"
BACK = r"launcher: raster closed, input back to the program underneath"


def super_tap(vm):
    vm.press("meta_l")


def quiet_for(vm, regex, seconds):
    """Fails if regex shows up on serial (from the cursor on) within seconds."""
    start = vm.cursor
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if re.search(regex, vm.serial()[start:]):
            raise TestFailure("unexpected %r on serial: %r" % (regex, vm.serial()[start:][-300:]))
        time.sleep(POLL)


def run(ctx):
    with booted_vm(ctx, usb=True) as vm:
        m = re.search(raster.FB_RE, vm.serial())
        if not m:
            raise TestFailure("no [FB] framebuffer line on serial")
        scr = raster.Screen(vm, int(m.group(1)), int(m.group(2)))

        # 1. at the prompt
        vm.type_text("echo ")
        vm.wait_serial(r"echo ", 10)
        super_tap(vm)
        vm.wait_serial(OPENED, 10)
        scr.wait_selected(0)
        vm.press("right")
        scr.wait_selected(1)
        vm.type_text("zzq")
        # backpressure, like type_line(): QEMU's USB keyboard drops keys when
        # its small queue is full, so let Raster drain it before the next key
        vm.press("left")
        scr.wait_selected(0)
        start = vm.cursor
        super_tap(vm)
        vm.wait_serial(r"raster: closed with the Super key", 10)
        vm.wait_serial(r"raster: done", 10)
        vm.wait_serial(BACK, 10)
        scr.wait("the console after Raster", lambda: not scr.raster_up())
        if "zz" in vm.serial()[start:]:
            raise TestFailure("letters typed in Raster reached the shell")
        out = vm.command("kept")
        if not re.search(r"^kept\s*$", out.strip(), re.M) or "zz" in out:
            raise TestFailure("the shell lost its line or got Raster's keys: %r" % out)
        ctx.note("prompt: Super opened Raster over the shell, Super closed it, "
                 "the shell kept 'echo ' and got none of Raster's keys")

        # 2. another program open
        vm.type_line("inputmon")
        vm.wait_serial(r"inputmon: printing input events", 10)
        super_tap(vm)
        vm.wait_serial(OPENED, 10)
        scr.wait_selected(0)
        start = vm.cursor
        vm.press("right")
        scr.wait_selected(1)
        vm.type_text("ab")
        vm.press("left")
        scr.wait_selected(0)
        super_tap(vm)
        vm.wait_serial(r"raster: done", 10)
        vm.wait_serial(BACK, 10)
        if "ev key_down" in vm.serial()[start:]:
            raise TestFailure("inputmon read keys while Raster was open: %r"
                              % vm.serial()[start:][-400:])
        scr.wait("inputmon's console after Raster", lambda: not scr.raster_up())
        vm.press("c")
        vm.wait_serial(r"ev key_down code=", 10)
        vm.press("esc")
        vm.wait_serial(r"inputmon: done", 10)
        vm.wait_prompt(10)
        ctx.note("inputmon open: Super opened Raster on top, inputmon read nothing "
                 "meanwhile and got the next key after Super closed it")

        # 3. Raster owns the screen
        vm.type_line("raster")
        scr.wait_selected(0)
        super_tap(vm)
        vm.wait_serial(r"raster: closed with the Super key", 10)
        vm.wait_serial(r"raster: done", 10)
        vm.wait_prompt(10)
        quiet_for(vm, OPENED, 1.5)
        scr.wait("the console after Raster", lambda: not scr.raster_up())
        ctx.note("Raster from the shell: Super closed it and opened nothing")

        # 4. a program started from Raster
        vm.type_line("raster")
        scr.wait_selected(0)
        vm.press("right")
        scr.wait_selected(1)
        vm.press("ret")
        vm.wait_serial(r"inputmon: printing input events", 10)
        scr.wait("the console with inputmon", lambda: not scr.raster_up())
        super_tap(vm)
        vm.wait_serial(OPENED, 10)
        scr.wait_selected(0)
        start = vm.cursor
        vm.press("esc")
        vm.wait_serial(r"raster: done", 10)
        vm.wait_serial(BACK, 10)
        if "ev key_down" in vm.serial()[start:]:
            raise TestFailure("inputmon read the Esc meant for the second Raster")
        scr.wait("inputmon's console again", lambda: not scr.raster_up())
        vm.press("c")
        vm.wait_serial(r"ev key_down code=", 10)
        vm.press("esc")
        vm.wait_serial(r"inputmon: done", 10)
        vm.wait_serial(r"raster: press a key to go back", 10)
        vm.press("spc")
        scr.wait_selected(1)
        vm.press("esc")
        vm.wait_serial(r"raster: done", 10)
        vm.wait_prompt(10)
        log = vm.serial()
        if "ERROR" in log or "PANIC" in log:
            raise TestFailure("error on serial")
        ctx.note("program started from Raster: Super opened a second Raster on top, "
                 "Esc closed it, inputmon carried on, the first Raster came back")
