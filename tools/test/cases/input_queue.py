# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Host-side test of Deflection, the kernel's input queue (`make test-input`,
tools/test_input_queue.c): fake key, mouse and button events go in through the
functions the PS/2 and USB drivers call and come back out through the ones the
system calls use, with no QEMU and no USB device. Checks ordering, modifiers,
the character and legacy raw queues, flush, a full queue and wrap-around.
Built into the harness's own build directory (never the dev's build/)."""

import os
import subprocess

from qemu_driver import ROOT, TestFailure

# Host only, no VM: the same on every driver, so it runs once, on QEMU.
DRIVERS = ("qemu",)
ORDER = 0
COST = 1   # seconds on CI, for run.py --shard


def run(ctx):
    build = os.environ.get("BOOLEOS_TEST_BUILD") or os.path.join(ROOT, "build-test")
    r = subprocess.run(["make", "-C", os.path.join(ROOT, "tools"), "BUILD=" + build, "test-input"],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True,
                       timeout=120)
    lines = r.stdout.strip().splitlines()
    if r.returncode != 0 or "ALL OK" not in r.stdout:
        bad = [l for l in lines if l.startswith("FAIL")]
        raise TestFailure("make test-input failed: " + ("; ".join(bad) if bad else "\n".join(lines[-8:])))
    checks = [l for l in lines if l.startswith("ok  ")]
    ctx.note("%d checks on the real kernel/input.c, ALL OK" % len(checks))
