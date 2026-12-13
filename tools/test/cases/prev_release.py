# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""The GRUB "previous release" entry boots the kernel and ramfs saved in
tools/prev/ (`make snapshot`, docs/safemode.md) to its own shell: the
fourth menu entry is picked with the arrow keys, the serial banner must
carry the version in tools/prev/VERSION, and the old shell must answer a
command. Skipped with a note when tools/prev/ holds no snapshot (the build
then drops the entry).

On Bochs the case is a SKIP while the snapshot is older than 0.33.0: those
kernels have no IDT gate for a spurious IRQ 7, which Bochs raises right
after the PS/2 mouse comes up, so they crash there with a #GP (vector 0x27)
some of the time. That bug is fixed in 0.33.0 (case `spurious_irq`); an old
binary cannot be fixed, so the case runs on Bochs again from the first
snapshot that has the fix."""

import os
import re

import qemu_driver
from qemu_driver import Vm, TestFailure, Skip, grub_boot

ORDER = 75
COST = 1   # seconds on CI, for run.py --shard

PREV_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "prev")

# First release whose kernel survives a spurious IRQ 7 (docstring).
SPURIOUS_IRQ_FIX = (0, 33, 0)


def version_tuple(v):
    """Turn "0.32.0" into (0, 32, 0); anything after the third number is ignored."""
    m = re.match(r"(\d+)\.(\d+)\.(\d+)", v)
    if not m:
        raise TestFailure("tools/prev/VERSION is not X.Y.Z: %r" % v)
    return tuple(int(x) for x in m.groups())


def run(ctx):
    vfile = os.path.join(PREV_DIR, "VERSION")
    if not os.path.isfile(vfile):
        ctx.note("tools/prev/ has no snapshot: no previous-release entry to boot")
        return
    prev = open(vfile).read().strip()
    if qemu_driver.DRIVER == "bochs" and version_tuple(prev) < SPURIOUS_IRQ_FIX:
        raise Skip("the previous release v%s predates the spurious IRQ 7 fix of 0.33.0 "
                   "and can crash on Bochs" % prev)
    with Vm(ctx.name, hold_menu=True) as vm:
        vm.wait_screen(r"\(previous release\)", 30)
        if ("BooleOS v%s (previous release)" % prev) not in vm.last_screen:
            raise TestFailure("GRUB entry does not name v%s" % prev)
        grub_boot(vm, r"\(previous release\)")
        vm.wait_serial(r"BooleOS v" + re.escape(prev) + r" - Phase", 60)
        vm.wait_serial(r"Shell started!", 60)
        vm.wait_prompt(10)
        out = vm.command("uname")
        if prev not in out:
            raise TestFailure("uname on the previous release does not print %s: %r" % (prev, out))
        ctx.note("booted v%s from the previous-release entry" % prev)
