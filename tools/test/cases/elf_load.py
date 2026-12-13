# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Host-side test of the kernel's ELF loader (`make test-elf`, tools/test_elf_load.c):
every built program loads, truncated and fuzzed images do not fault, hostile
headers are rejected, and two PT_LOAD segments that share a page map it once
and leak no frame (the `elf_load()` item of docs/TODO.md, fixed in 0.24.2).
It builds the loader for the host with gcc, into the harness's own build
directory (never the dev's build/)."""

import os
import subprocess

from qemu_driver import ROOT, TestFailure

# Host only, no VM: the same on every driver, so it runs once, on QEMU.
DRIVERS = ("qemu",)
ORDER = 0
COST = 13   # seconds on CI, for run.py --shard


def run(ctx):
    build = os.environ.get("BOOLEOS_TEST_BUILD") or os.path.join(ROOT, "build-test")
    r = subprocess.run(["make", "-C", os.path.join(ROOT, "tools"), "BUILD=" + build, "test-elf"],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True,
                       timeout=300)
    tail = r.stdout.strip().splitlines()[-3:]
    if r.returncode != 0 or "ALL OK" not in r.stdout:
        raise TestFailure("make test-elf failed:\n" + "\n".join(r.stdout.strip().splitlines()[-12:]))
    shared = [l for l in r.stdout.splitlines() if "sharing a page" in l]
    ctx.note(shared[0] if shared else tail[-1])
