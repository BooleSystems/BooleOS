# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""`run selftest` on a machine with no hard disk at all, as on a laptop whose
only disk is NVMe or sits behind Intel VMD, booted from a USB stick the kernel
has no driver for. Every test that needs the FAT volume must be a SKIP there
(not counted), not a FAIL: before this case such a machine showed 27/50 and
22 failures that were all "no disk". What does not need a disk must still
run and pass, and the summary must say how many were skipped and why.

The QEMU -machine pc host bridge check still runs here (QEMU sets the
hypervisor bit), so it must pass as usual.

A second VM, -machine q35 and no disk, has exactly one failure: the 440FX
check (q35 has another host bridge, and QEMU sets the hypervisor bit). The
run must end with the list of failed tests, that one name in it, and print
nothing after it, so the list is what stays on the screen to be
photographed (Raster then waits for a key under it)."""

import re
import time

from qemu_driver import Vm, boot_to_shell, TestFailure

DRIVERS = ("qemu",)
ORDER = 3
COST = 12   # seconds on CI, for run.py --shard

SUMMARY_RE = r"Selftest: (\d+)/(\d+) passed"
SKIPPED_RE = r"(\d+) skipped: no FAT disk mounted, file tests not run"
# Tests that never touch the disk: if fewer than this many ran, a skip
# swallowed a test that should have run.
MIN_RUN = 25


def run(ctx):
    with Vm(ctx.name, disk=None) as vm:
        boot_to_shell(vm, require_disk=False)
        if re.search(r"\[FAT(16|32)\] Initializing\.\.\. OK", vm.serial()):
            raise TestFailure("a FAT volume was mounted on a VM with no disk")
        start = vm.cursor
        vm.type_line("run selftest")
        m = vm.wait_serial(SUMMARY_RE, 120)
        sk = vm.wait_serial(SKIPPED_RE, 5)
        out = vm.serial()[start:]
        problems = []
        fails = [l.strip() for l in out.splitlines() if "[FAIL]" in l]
        if fails:
            problems.append("%d FAIL line(s), first: %s" % (len(fails), fails[0]))
        if "Failed:" in out:
            problems.append("the list of failed tests was printed")
        passed, total = int(m.group(1)), int(m.group(2))
        if passed != total:
            problems.append("Selftest: %d/%d" % (passed, total))
        if total < MIN_RUN:
            problems.append("only %d tests ran, want at least %d" % (total, MIN_RUN))
        if int(sk.group(1)) < 15:
            problems.append("only %s file tests skipped" % sk.group(1))
        if "FILE skipped: no FAT disk mounted" not in out:
            problems.append("the C library test did not say FILE was left out")
        if "KERNEL EXCEPTION" in out.upper() or "Restarting into Safe Mode" in out:
            problems.append("the crash path ran during the selftest")
        if problems:
            raise TestFailure("; ".join(problems))
        ctx.note("%d/%d passed, %s skipped for lack of a disk" % (passed, total, sk.group(1)))

    with Vm(ctx.name, subdir="q35", disk=None, machine="q35") as vm:
        boot_to_shell(vm, require_disk=False)
        start = vm.cursor
        vm.type_line("run selftest")
        m = vm.wait_serial(SUMMARY_RE, 120)
        time.sleep(1.5)   # the list follows the summary; then nothing more
        out = vm.serial()[start:]
        fails = [l for l in out.splitlines() if l.startswith("[FAIL]")]
        if len(fails) != 1 or "440FX" not in fails[0]:
            raise TestFailure("q35: expected only the 440FX check to fail, got: %s" % fails)
        lst = out[out.index("Failed:"):] if "Failed:" in out else ""
        if not re.search(r"Failed:\s*\n\s+PCI: Intel 440FX host bridge", lst):
            raise TestFailure("q35: the list of failed tests at the end is missing or wrong: %r" % lst[:300])
        if int(m.group(1)) + 1 != int(m.group(2)):
            raise TestFailure("q35: summary %s, want one failure" % m.group(0))
        # Nothing after the list but the shell's prompt (`run` waits for the
        # program, so the prompt comes back once it ends): the list is the
        # last thing the selftest printed, and it has ended (gone from `ps`).
        tail = out.rstrip()
        if tail.endswith("\n>"):
            tail = tail[:-2].rstrip()
        if not tail.endswith("PCI: Intel 440FX host bridge (8086:1237) present [QEMU -machine pc only]"):
            raise TestFailure("q35: something was printed after the list of failed tests: %r" % tail[-200:])
        ps_start = vm.cursor = len(vm.serial())
        vm.type_line("ps")
        vm.wait_prompt(10)
        if "selftest" in vm.serial()[ps_start:]:
            raise TestFailure("q35: the selftest was still running after its summary")
        ctx.note("q35: one failure (440FX), listed last")
