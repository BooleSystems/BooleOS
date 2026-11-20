"""Boot RUNS times (default 30), looking for the intermittent "no disk" of
the ATA probe (docs/TODO.md). Each boot only runs until the FAT16 init line.
On a failure, the serial log of that boot and of the boot before it go to
build/test/boot_flake/fail_<n>/ (with the [ATADBG] lines pulled out).

Informative with an explicit RUNS=; with the default count, any failure
fails the case."""

import os
import shutil

from qemu_driver import Vm, TestFailure, Timeout, TEST_DIR

ORDER = 9
DEFAULT_RUNS = 30
XFAIL = ("docs/TODO.md: ATA probe() reports no disk in ~3-20% of headless "
         "boots (altstatus 0x00 before the soft reset)")
# Intermittent: 0 failures in 30 boots happens by chance at a ~3% rate, so a
# clean run reports PASS with a note, never XPASS (see run.py).
XFAIL_STRICT = False


def run(ctx):
    runs = ctx.runs or DEFAULT_RUNS
    if ctx.runs:
        ctx.xfail = None   # explicit RUNS=: informative, never fails
    base = os.path.join(TEST_DIR, ctx.name)
    shutil.rmtree(base, ignore_errors=True)
    prev_log = ""
    fails = []
    for n in range(1, runs + 1):
        with Vm(ctx.name, subdir="boot", keep_dir=False) as vm:
            try:
                m = vm.wait_serial(r"\[FAT16\] Initializing\.\.\. (OK|no FAT16 disk)", 60)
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
            with open(os.path.join(d, "atadbg.txt"), "w") as f:
                f.write("\n".join(l for l in log.splitlines() if "ATADBG" in l) + "\n")
            fails.append((n, why))
        prev_log = log
    ctx.note("%d failure(s) in %d boots%s" % (len(fails), runs,
             (": " + ", ".join("#%d %s" % f for f in fails)) if fails else ""))
    if fails and not ctx.runs:
        raise TestFailure("%d/%d boots without a disk (see %s/fail_*)" % (len(fails), runs, base))
