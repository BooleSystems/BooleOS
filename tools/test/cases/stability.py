# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Release gate (stable only): a long stability run. 300 boots (RUNS= changes
it), 4 VMs at a time, each to the shell prompt; every other boot also has the
xHCI controller with a USB keyboard and mouse. Any boot without the disk, or
that does not reach the prompt, fails. The ATA probe bug fixed in 0.24.2
showed in about 1 boot in 100, and the first-switch preemption race fixed in
0.26.0 (a triple fault right after "Shell started!") in about 1 in 200; 300
boots is where 0 failures starts to mean something. Up to 0.25 the boots
stopped at the FAT16 line, before the scheduler starts, which is why the race
was only seen once a USB case booted to the prompt under load.

On Bochs (Phase 33, `make test-stable DRIVER=bochs`) a boot takes about
twice as long and Bochs has no xHCI keyboard for the harness, so the run is
100 boots, none with USB."""

import os
import shutil
import threading

import qemu_driver
from qemu_driver import Vm, Timeout, TEST_DIR, TestFailure, PROMPT_RE, RASTER_AT_BOOT_RE

ORDER = 52
STAGE = "stable"
DEFAULT_RUNS = 300 if qemu_driver.DRIVER == "qemu" else 100
USB = qemu_driver.DRIVER == "qemu"
WORKERS = 4


def run(ctx):
    total = ctx.runs or DEFAULT_RUNS
    base = os.path.join(TEST_DIR, ctx.name)
    shutil.rmtree(base, ignore_errors=True)
    fails, lock, done = [], threading.Lock(), [0]
    per = (total + WORKERS - 1) // WORKERS

    def worker(w):
        for n in range(per):
            with lock:
                if done[0] >= total:
                    return
                done[0] += 1
                idx = done[0]
            log = ""
            try:
                with Vm(ctx.name, subdir="w%d" % w, keep_dir=False, usb=USB and idx % 2 == 0) as vm:
                    try:
                        m = vm.wait_serial(r"\[FAT(?:16|32)\] Initializing\.\.\. (OK|.*no FAT16 or FAT32 disk)", 60)
                        ok, why = m.group(1) == "OK", "no disk"
                        if ok:
                            vm.wait_serial(r"Shell started!", 30)
                            try:
                                # the shell's prompt, or Raster (the default entry's GUI)
                                vm.wait_serial(PROMPT_RE + "|" + RASTER_AT_BOOT_RE, 15)
                            except Timeout:
                                ok, why = False, "no prompt after \"Shell started!\""
                    except Timeout:
                        ok, why = False, "timeout before the FAT16 line or the shell"
                    log = vm.serial()
            except Exception as e:  # noqa: BLE001
                ok, why = False, "%s: %s" % (type(e).__name__, e)
            if not ok:
                with lock:
                    fails.append((idx, why))
                    os.makedirs(os.path.join(base, "fail"), exist_ok=True)
                    with open(os.path.join(base, "fail", "boot_%d.log" % idx), "w") as f:
                        f.write(log)

    ts = [threading.Thread(target=worker, args=(w,)) for w in range(WORKERS)]
    [t.start() for t in ts]
    [t.join() for t in ts]
    ctx.note("%d boots, %d failure(s)%s" % (done[0], len(fails),
             (": " + ", ".join("#%d %s" % f for f in sorted(fails))) if fails else ""))
    if fails:
        raise TestFailure("%d of %d boots failed (logs in %s/fail)" % (len(fails), done[0], base))
