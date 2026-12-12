# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""PMM free memory is unchanged after many exec()+exit cycles through the
shell. Then kill `selftest` with Ctrl+C mid-run: Heap and PMM must come back
to the same values (a kill inside sys_write_file() used to leak its 44-byte
kernel buffer, docs/TODO.md; ata_kill covers more kill points)."""

import re
import time

from qemu_driver import booted_vm, TestFailure

ORDER = 3
COST = 70   # seconds on CI, for run.py --shard
CYCLES = 100
LOOP_LIMIT_S = 120   # a few seconds when the disk path does not stall


def fetch(vm):
    out = vm.command("fetch")
    pmm = re.search(r"Mem PMM: (\d+) KB free", out)
    heap = re.search(r"Heap: (\d+) B free", out)
    if not pmm or not heap:
        raise TestFailure("could not parse fetch output: %r" % out)
    return int(pmm.group(1)), int(heap.group(1))


def run(ctx):
    cycles = ctx.runs or CYCLES
    with booted_vm(ctx) as vm:
        # One warm-up cycle first: anything allocated once and kept (caches)
        # is not a leak.
        out = vm.command("cat readme.txt")
        if "BooleOS" not in out and len(out.strip()) < 10:
            raise TestFailure("cat readme.txt printed nothing: %r" % out)
        pmm0, heap0 = fetch(vm)
        deadline = time.monotonic() + LOOP_LIMIT_S
        for i in range(cycles):
            if time.monotonic() > deadline:
                raise TestFailure("only %d/%d exec cycles in %ds" % (i, cycles, LOOP_LIMIT_S))
            vm.command("cat readme.txt")
        pmm1, heap1 = fetch(vm)
        ctx.note("%d x exec(cat)+exit: PMM %d -> %d KB, Heap %d -> %d B"
                 % (cycles, pmm0, pmm1, heap0, heap1))
        if pmm1 != pmm0:
            raise TestFailure("PMM free went %d -> %d KB after %d exec cycles"
                              % (pmm0, pmm1, cycles))

        # Ctrl+C in the middle of selftest.
        vm.type_line("run selftest")
        vm.wait_serial(r"\[PASS\] file create", 120)
        vm.press("ctrl", "c")
        vm.wait_prompt(10)
        finished = re.search(r"Selftest: \d+/\d+ passed", vm.serial()) is not None
        pmm2, heap2 = fetch(vm)
        ctx.note("Ctrl+C during selftest%s: Heap %d -> %d B (%+d), PMM %d -> %d KB (%+d)"
                 % (" (it had already finished!)" if finished else "",
                    heap1, heap2, heap2 - heap1, pmm1, pmm2, pmm2 - pmm1))
        if heap2 != heap1 or pmm2 != pmm1:
            raise TestFailure("Heap or PMM moved after killing selftest (Heap %+d B, PMM %+d KB)"
                              % (heap2 - heap1, pmm2 - pmm1))
