# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""A program far bigger than the old 192 KB limit loads from disk and runs
(Phase 27-A, docs/memory.md "Address space"). user/bigprog.c carries 1 MB of
initialized data and a 4 MB .bss and checks both itself; the harness copies
it to the VM's disk as BIGPROG.BAPP, so exec() reads the whole file into the
kernel heap (which has to grow well past its first 256 KB to hold it).

One warm-up run first: the heap keeps the pages it grew into, which is not a
leak. Then RUNS more runs (3 by default), and Heap and PMM free must come
back to the warm-up values after each one."""

import os
import re
import time

from qemu_driver import booted_vm, BUILD, TestFailure

ORDER = 3
COST = 9   # seconds on CI, for run.py --shard
RUNS = 3
RUN_LIMIT_S = 60          # a few seconds under TCG
RESULT_RE = r"bigprog: (OK|FAIL)[^\n]*"


def fetch(vm):
    out = vm.command("fetch")
    pmm = re.search(r"Mem PMM: (\d+) KB free", out)
    heap = re.search(r"Heap: (\d+) B free", out)
    if not pmm or not heap:
        raise TestFailure("could not parse fetch output: %r" % out)
    return int(pmm.group(1)), int(heap.group(1))


def run_once(vm):
    vm.type_line("run bigprog.bapp")
    t0 = time.monotonic()
    m = vm.wait_serial(RESULT_RE, RUN_LIMIT_S)
    if m.group(1) != "OK":
        raise TestFailure(m.group(0))
    # No prompt to wait for: `run` starts the program in the background
    # and the shell printed its prompt before the program's output.
    return time.monotonic() - t0, m.group(0)


def settled(vm, want=None):
    """fetch() until the program's exit has been processed: the shell does
    not wait for `run`, so the first fetch can come before the exit. With
    `want`, until the values equal it; without, until two fetches in a row
    agree. Five tries (each a full shell command) are far more than the exit
    takes."""
    prev = None
    for _ in range(5):
        got = fetch(vm)
        if got == (want if want is not None else prev):
            return got
        prev = got
    return got


def run(ctx):
    elf = os.path.join(BUILD, "user", "bigprog.bapp")
    if not os.path.exists(elf):
        raise TestFailure("%s not built" % elf)
    runs = ctx.runs or RUNS
    with booted_vm(ctx, disk_files=[(elf, "BIGPROG.BAPP")]) as vm:
        secs, line = run_once(vm)
        ctx.note("%s (%d KB file, warm-up %.1fs)" % (line, os.path.getsize(elf) // 1024, secs))
        base = settled(vm)
        for i in range(runs):
            run_once(vm)
            got = settled(vm, base)
            if got != base:
                raise TestFailure("run %d: PMM %d -> %d KB, Heap %d -> %d B"
                                  % (i + 1, base[0], got[0], base[1], got[1]))
        ctx.note("%d more runs: PMM %d KB, Heap %d B free, unchanged" % (runs, base[0], base[1]))
