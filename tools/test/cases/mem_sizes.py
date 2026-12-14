# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""The kernel boots and runs a big program with less and with more RAM than
the usual 256 MB (Phase 27-A, docs/memory.md "Physical memory"):

- 32 MB: the PMM manages what is there (no frame above the end of RAM);
  user/bigprog.c (about 5 MB in memory) still runs.
- 1 GB: the PMM stops at its 512 MB limit (the direct map covers 0-512 MB)
  and the rest is ignored, not handed out.

[PMM] Total in the boot log is the RAM the PMM manages, so it is checked
against each size."""

import os
import re

from qemu_driver import booted_vm, BUILD, TestFailure

ORDER = 3
COST = 10   # seconds on CI, for run.py --shard
PMM_LIMIT_KB = 512 * 1024
# (QEMU -m, lowest and highest acceptable [PMM] Total in KB). The low end
# leaves room for the BIOS areas and ACPI tables below the end of RAM.
SIZES = (("32M", 28 * 1024, 32 * 1024),
         ("1G", PMM_LIMIT_KB - 1024, PMM_LIMIT_KB))


def run(ctx):
    elf = os.path.join(BUILD, "user", "bigprog.bapp")
    if not os.path.exists(elf):
        raise TestFailure("%s not built" % elf)
    for mem, lo, hi in SIZES:
        with booted_vm(ctx, subdir=mem, mem=mem, disk_files=[(elf, "BIGPROG.BAPP")]) as vm:
            m = re.search(r"\[PMM\] Total: (\d+)KB", vm.serial())
            if not m:
                raise TestFailure("-m %s: no [PMM] Total line" % mem)
            total = int(m.group(1))
            if not lo <= total <= hi:
                raise TestFailure("-m %s: [PMM] Total %d KB, want %d..%d"
                                  % (mem, total, lo, hi))
            vm.type_line("run bigprog.bapp")
            r = vm.wait_serial(r"bigprog: (OK|FAIL)[^\n]*", 60)
            if r.group(1) != "OK":
                raise TestFailure("-m %s: %s" % (mem, r.group(0)))
            ctx.note("-m %s: PMM Total %d KB, bigprog OK" % (mem, total))
