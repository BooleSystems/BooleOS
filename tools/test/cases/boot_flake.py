# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Boot RUNS times (default 30) and count the boots where the ATA probe found
no disk. It used to happen on ~1 boot in 100 (the probe sent IDENTIFY to a
drive still coming out of its soft reset; fixed in 0.24.2). Each boot only
runs until the FAT16 init line. On a failure, the serial log of that boot and
of the boot before it go to build/test/boot_flake/fail_<n>/.

With the default count, any failure fails the case. With an explicit RUNS=
it only reports (use it to measure a rate, e.g. RUNS=300)."""

import os
import shutil

from qemu_driver import Vm, TestFailure, Timeout, TEST_DIR

ORDER = 9
COST = 120   # seconds on CI, for run.py --shard
DEFAULT_RUNS = 30


def run(ctx):
    runs = ctx.runs or DEFAULT_RUNS
    base = os.path.join(TEST_DIR, ctx.name)
    shutil.rmtree(base, ignore_errors=True)
    prev_log = ""
    fails = []
    for n in range(1, runs + 1):
        with Vm(ctx.name, subdir="boot", keep_dir=False) as vm:
            try:
                m = vm.wait_serial(r"\[FAT(?:16|32)\] Initializing\.\.\. (OK|.*no FAT16 or FAT32 disk)", 60)
                ok, why = m.group(1) == "OK", "no disk"
            except Timeout:
                ok, why = False, "timeout before the FAT16 line"
            log = vm.serial()
        if not ok:
            d = os.path.join(base, "fail_%d" % n)
            os.makedirs(d, exist_ok=True)
            with open(os.path.join(d, "serial.log"), "w") as f:
                f.write(log)
            with open(os.path.join(d, "serial.prev.log"), "w") as f:
                f.write(prev_log)
            with open(os.path.join(d, "ata.txt"), "w") as f:
                f.write("\n".join(l for l in log.splitlines() if "[ATA]" in l) + "\n")
            fails.append((n, why))
        prev_log = log
    ctx.note("%d failure(s) in %d boots%s" % (len(fails), runs,
             (": " + ", ".join("#%d %s" % f for f in fails)) if fails else ""))
    if fails and not ctx.runs:
        raise TestFailure("%d/%d boots without a disk (see %s/fail_*)" % (len(fails), runs, base))
