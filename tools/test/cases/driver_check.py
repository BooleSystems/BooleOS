# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 33: the test driver itself works, on whichever driver runs the suite
(QEMU by default, Bochs with --driver bochs). It boots a tiny Multiboot2
kernel (tools/test/drivercheck/check.asm, not BooleOS) built here into three
ISOs and checks both directions, so a driver that cannot see a failure is
caught before it reports BooleOS as passing:

- a working kernel: its serial line arrives, the word it writes into the
  VGA text memory is on screen_text(), and a key pressed with press() comes
  back as its PS/2 scancode on the serial port ("a" = 1E, Enter = 1C);
- a kernel that triple-faults: the driver reports the VM as dead
  (a TestFailure that is not a Timeout) within the wait, never a pass;
- a kernel that prints nothing: a wait for output fails with Timeout."""

import os
import shutil
import subprocess

from qemu_driver import Vm, TestFailure, Timeout, TEST_DIR, ROOT

ORDER = 2
COST = 20   # seconds on CI, for run.py --shard

SRC = os.path.join(ROOT, "tools", "test", "drivercheck")


def _linker():
    if shutil.which("i686-elf-ld"):
        return ["i686-elf-ld"]
    return ["ld", "-m", "elf_i386"]


def build_iso(variant, out_dir):
    """check-<variant>.iso in out_dir; variant is "", "TRIPLE" or "SILENT"."""
    name = "check-%s" % (variant.lower() or "ok")
    work = os.path.join(out_dir, name)
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(os.path.join(work, "iso", "boot", "grub"))
    obj = os.path.join(work, "check.o")
    elf = os.path.join(work, "iso", "boot", "check.elf")
    defs = ["-D" + variant] if variant else []
    for cmd in (["nasm", "-f", "elf32", *defs, "-o", obj, os.path.join(SRC, "check.asm")],
                [*_linker(), "-Ttext", "0x100000", "-e", "_start", "-o", elf, obj]):
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise TestFailure("%s failed:\n%s" % (" ".join(cmd), r.stderr.strip()))
    shutil.copy(os.path.join(SRC, "grub.cfg"), os.path.join(work, "iso", "boot", "grub", "grub.cfg"))
    iso = os.path.join(work, name + ".iso")
    r = subprocess.run(["grub2-mkrescue", "-o", iso, os.path.join(work, "iso")],
                       capture_output=True, text=True)
    if r.returncode:
        raise TestFailure("grub2-mkrescue failed:\n%s" % r.stderr.strip()[-2000:])
    return iso


def run(ctx):
    out = os.path.join(TEST_DIR, ctx.name)
    os.makedirs(out, exist_ok=True)
    good, triple, silent = (build_iso(v, out) for v in ("", "TRIPLE", "SILENT"))

    with Vm(ctx.name, subdir="ok", keep_dir=True, iso=good) as vm:
        vm.wait_serial(r"DRIVERCHECK: alive", 60)
        vm.wait_screen(r"DRIVERCHECK", 10)
        vm.press("a")
        vm.wait_serial(r"KEY 1E", 10)
        vm.press("ret")
        vm.wait_serial(r"KEY 1C", 10)
    ctx.note("working kernel: serial, screen and keys all seen")

    with Vm(ctx.name, subdir="triple", keep_dir=True, iso=triple) as vm:
        vm.wait_serial(r"DRIVERCHECK: alive", 60)
        try:
            vm.wait_serial(r"never printed", 30)
        except Timeout:
            raise TestFailure("the driver did not see the triple fault: the wait timed out "
                              "on a dead VM instead of failing on it")
        except TestFailure as e:
            ctx.note("triple fault reported as a failure: %s" % str(e).split(",")[0])
        else:
            raise TestFailure("a wait on a triple-faulted VM matched")

    with Vm(ctx.name, subdir="silent", keep_dir=True, iso=silent) as vm:
        try:
            vm.wait_serial(r"DRIVERCHECK", 15)
        except Timeout:
            ctx.note("silent kernel: the wait timed out, as it has to")
        else:
            raise TestFailure("a wait matched output that the silent kernel never wrote")
