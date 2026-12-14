# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""The kernel heap grows past its first 256 KB, gives the space back, reuses
it, and does not keep growing under process load (Phase 27-A,
docs/memory.md "Kernel heap").

exec() reads a program file whole into one kmalloc() buffer, so running
user/bigprog.c (a file of about 1 MB, copied to the disk as BIGPROG.BAPP)
makes the heap grow by about 1 MB and then frees that buffer. After that:

- Heap free must be above 1 MB: the grown space came back as one free
  block (before 0.27 the heap could not grow at all once processes existed).
- LOOPS rounds of CYCLES short programs (`cat readme.txt`) and one more
  bigprog run must leave Heap and PMM free exactly where they were: the big
  buffer is reused instead of the heap growing again, and nothing leaks.

bigprog.py checks the program itself (every byte of its data and .bss)."""

import os
import re

from qemu_driver import booted_vm, BUILD, TestFailure

ORDER = 3
COST = 50   # seconds on CI, for run.py --shard
LOOPS = 3
CYCLES = 20
RESULT_RE = r"bigprog: (OK|FAIL)[^\n]*"
GROWN_MIN = 1024 * 1024


def fetch(vm):
    out = vm.command("fetch")
    pmm = re.search(r"Mem PMM: (\d+) KB free", out)
    heap = re.search(r"Heap: (\d+) B free", out)
    if not pmm or not heap:
        raise TestFailure("could not parse fetch output: %r" % out)
    return int(pmm.group(1)), int(heap.group(1))


def settled(vm, want=None):
    """fetch() until the last program's exit has been processed (the shell
    does not wait for `run`): until the values equal `want`, or without it
    until two fetches in a row agree."""
    prev = None
    for _ in range(5):
        got = fetch(vm)
        if got == (want if want is not None else prev):
            return got
        prev = got
    return got


def bigprog(vm):
    vm.type_line("run bigprog.bapp")
    m = vm.wait_serial(RESULT_RE, 60)
    if m.group(1) != "OK":
        raise TestFailure(m.group(0))
    # No prompt to wait for: `run` starts the program in the background
    # and the shell printed its prompt before the program's output.


def run(ctx):
    elf = os.path.join(BUILD, "user", "bigprog.bapp")
    if not os.path.exists(elf):
        raise TestFailure("%s not built" % elf)
    loops = ctx.runs or LOOPS
    with booted_vm(ctx, disk_files=[(elf, "BIGPROG.BAPP")]) as vm:
        before = settled(vm)
        bigprog(vm)
        vm.command("cat readme.txt")   # warm-up for the short program too
        base = settled(vm)
        ctx.note("Heap %d -> %d B free after one %d KB exec(), PMM %d -> %d KB"
                 % (before[1], base[1], os.path.getsize(elf) // 1024, before[0], base[0]))
        if base[1] < GROWN_MIN:
            raise TestFailure("Heap free is %d B after bigprog, want at least %d: "
                              "the heap did not grow or did not give the space back"
                              % (base[1], GROWN_MIN))
        for i in range(loops):
            for _ in range(CYCLES):
                vm.command("cat readme.txt")
            bigprog(vm)
            got = settled(vm, base)
            if got != base:
                raise TestFailure("round %d: PMM %d -> %d KB, Heap %d -> %d B"
                                  % (i + 1, base[0], got[0], base[1], got[1]))
        ctx.note("%d rounds of %d x cat + bigprog: PMM %d KB, Heap %d B, unchanged"
                 % (loops, CYCLES, base[0], base[1]))
