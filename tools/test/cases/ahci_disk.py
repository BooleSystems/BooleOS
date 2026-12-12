# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 25: the AHCI (SATA) disk driver. The disk sits behind QEMU's ICH9 AHCI
controller and there is no IDE disk, so the kernel has to find the controller
on the PCI bus, bring up the port and mount FAT16 through it.

1. Boot: the serial log has the `[AHCI] port N: SATA disk, 65536 sectors`
   line and `[FAT16] Initializing... OK` (or `[FAT32]`), and `ls` lists readme.txt.
2. `run selftest` passes every selftest on it (file create, write, read, delete and
   directories all go through the AHCI driver).
3. Persistence: `mkdir`, `touch`, a clean power-off, and a second boot of the
   same image lists both.
4. With an IDE disk AND an AHCI disk, the IDE disk is the one used (no
   `[AHCI]` line), so a machine that always booted keeps its disk.
5. `-machine q35`: QEMU puts a plain `-drive if=ide` disk on the chipset's
   AHCI controller there, so the same kernel boots on that machine too."""

import os
import re
import shutil

from qemu_driver import Vm, booted_vm, boot_to_shell, full_marker_file, TestFailure, TEST_DIR

ORDER = 3
COST = 30   # seconds on CI, for run.py --shard


def selftest_total():
    """EXPECTED_TOTAL of the selftest case, so the two never disagree."""
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "selftest.py")) as f:
        return int(re.search(r"^EXPECTED_TOTAL = (\d+)", f.read(), re.M).group(1))


def run(ctx):
    keep = os.path.join(TEST_DIR, ctx.name, "persist.img")
    os.makedirs(os.path.dirname(keep), exist_ok=True)

    # FULLTEST.OK: the selftest's disk-full test runs on the AHCI disk too
    with booted_vm(ctx, subdir="ahci", ahci=True,
                   disk_files=[(full_marker_file(), "FULLTEST.OK")]) as vm:
        log = vm.serial()
        m = re.search(r"\[AHCI\] port (\d+): SATA disk, (\d+) sectors", log)
        if not m:
            raise TestFailure("no [AHCI] disk line on serial")
        if int(m.group(2)) != 65536:
            raise TestFailure("AHCI reports %s sectors, want 65536 (32 MB)" % m.group(2))
        ctx.note("AHCI: %s" % m.group(0))
        out = vm.command("ls")
        if "readme.txt" not in out.lower():
            raise TestFailure("ls does not list readme.txt on the AHCI disk: %r" % out)

        start = vm.cursor
        vm.type_line("run selftest")
        mm = vm.wait_serial(r"Selftest: (\d+)/(\d+) passed", 150)
        if mm.group(1) != mm.group(2) or int(mm.group(2)) != selftest_total():
            raise TestFailure("selftest on AHCI: %s/%s" % (mm.group(1), mm.group(2)))
        if "[FAIL]" in vm.serial()[start:]:
            raise TestFailure("[FAIL] line during the selftest on AHCI")
        ctx.note("selftest %s/%s on the AHCI disk, disk-full test included"
                 % (mm.group(1), mm.group(2)))

        vm.command("mkdir ahcidir")
        vm.command("touch ahci.txt")
        if "[AHCI] command failed" in vm.serial():
            raise TestFailure("an AHCI command failed")
        vm.quit()
        shutil.copyfile(vm.disk_path, keep)

    old = os.environ.get("TEST_DISK")
    os.environ["TEST_DISK"] = keep
    try:
        with booted_vm(ctx, subdir="again", ahci=True) as vm:
            out = vm.command("ls").lower()
            if "ahcidir" not in out or "ahci.txt" not in out or "readme.txt" not in out:
                raise TestFailure("after the reboot ls shows %r" % out)
            ctx.note("directory and file written through AHCI survived a power-off")
    finally:
        if old is None:
            os.environ.pop("TEST_DISK", None)
        else:
            os.environ["TEST_DISK"] = old

    with booted_vm(ctx, subdir="both", ahci="both") as vm:
        if "[AHCI]" in vm.serial():
            raise TestFailure("AHCI was initialised although an IDE disk exists")
        ctx.note("IDE disk wins when both exist")

    old = os.environ.get("QEMU_EXTRA")
    os.environ["QEMU_EXTRA"] = "-machine q35 " + (old or "")
    try:
        with booted_vm(ctx, subdir="q35") as vm:
            if "[AHCI] port" not in vm.serial():
                raise TestFailure("q35: no [AHCI] disk line (the disk should be on the chipset's AHCI)")
            if "readme.txt" not in vm.command("ls").lower():
                raise TestFailure("q35: ls does not list readme.txt")
            ctx.note("boots on -machine q35 through the chipset's AHCI controller")
    finally:
        if old is None:
            os.environ.pop("QEMU_EXTRA", None)
        else:
            os.environ["QEMU_EXTRA"] = old
