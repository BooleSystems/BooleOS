# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""The GRUB "previous release" entry boots the kernel and ramfs saved in
tools/prev/ (`make snapshot`, docs/safemode.md) to its own shell: the
fourth menu entry is picked with the arrow keys, the serial banner must
carry the version in tools/prev/VERSION, and the old shell must answer a
command. Skipped with a note when tools/prev/ holds no snapshot (the build
then drops the entry)."""

import os
import re

from qemu_driver import Vm, TestFailure

ORDER = 75
COST = 1   # seconds on CI, for run.py --shard

# Position of the previous-release entry in tools/grub.cfg.in, counted from
# 0: default, serial debug, Safe Mode, text mode (Phase 28), previous.
PREV_ENTRY = 4

PREV_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "prev")


def run(ctx):
    vfile = os.path.join(PREV_DIR, "VERSION")
    if not os.path.isfile(vfile):
        ctx.note("tools/prev/ has no snapshot: no previous-release entry to boot")
        return
    prev = open(vfile).read().strip()
    with Vm(ctx.name) as vm:
        vm.wait_screen(r"\(previous release\)", 30)
        if ("BooleOS v%s (previous release)" % prev) not in vm.last_screen:
            raise TestFailure("GRUB entry does not name v%s" % prev)
        for _ in range(PREV_ENTRY):
            vm.press("down")
        vm.press("ret")
        vm.wait_serial(r"BooleOS v" + re.escape(prev) + r" - Phase", 60)
        vm.wait_serial(r"Shell started!", 60)
        vm.wait_prompt(10)
        out = vm.command("uname")
        if prev not in out:
            raise TestFailure("uname on the previous release does not print %s: %r" % (prev, out))
        ctx.note("booted v%s from the previous-release entry" % prev)
