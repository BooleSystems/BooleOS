# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""A process killed with Ctrl+C in the middle of disk I/O must not leave the
disk dead (docs/TODO.md, "stale ATA waiter"). `run selftest` is mostly disk
work; it is killed after its 1st, 2nd, ... PASS line, so the kill lands in a
different file operation each time. After every kill the shell must still list
the disk (`ls`, a FAT16 read through the ATA gate) within a few seconds, with
no `[ATA] IRQ timeout` on the serial port and the heap and PMM unchanged.
Before the fix, a kill inside an ATA command left the gate held and the next
disk access blocked for good."""

import re

from qemu_driver import booted_vm, TestFailure

ORDER = 4
COST = 14   # seconds on CI, for run.py --shard
KILLS = 12


def fetch(vm):
    out = vm.command("fetch")
    pmm = re.search(r"Mem PMM: (\d+) KB free", out)
    heap = re.search(r"Heap: (\d+) B free", out)
    if not pmm or not heap:
        raise TestFailure("could not parse fetch output: %r" % out)
    return int(pmm.group(1)), int(heap.group(1))


def run(ctx):
    kills = ctx.runs or KILLS
    with booted_vm(ctx) as vm:
        vm.command("cat readme.txt")   # warm-up, as in pmm_leak
        pmm0, heap0 = fetch(vm)
        for i in range(kills):
            vm.type_line("run selftest")
            for _ in range(1 + i % 8):
                vm.wait_serial(r"\[PASS\]", 60)
            vm.press("ctrl", "c")
            vm.wait_prompt(15)
            out = vm.command("ls", timeout=20)
            if "README" not in out.upper():
                raise TestFailure("kill #%d: `ls` after Ctrl+C printed no README: %r" % (i + 1, out))
        log = vm.serial()
        if "[ATA] IRQ timeout" in log:
            raise TestFailure("an ATA IRQ timeout after a killed process (stale waiter or gate)")
        resets = log.count("process killed holding the gate")
        pmm1, heap1 = fetch(vm)
        ctx.note("%d kills, %d of them while holding the ATA gate; PMM %d -> %d KB, Heap %d -> %d B"
                 % (kills, resets, pmm0, pmm1, heap0, heap1))
        if pmm1 != pmm0 or heap1 != heap0:
            raise TestFailure("PMM or heap moved after %d kills (PMM %d -> %d KB, Heap %d -> %d B)"
                              % (kills, pmm0, pmm1, heap0, heap1))
