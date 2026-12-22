# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 32-B: the installer (docs/install.md).

1. Boot the ISO with a blank 64 MB disk on AHCI (IDE on Bochs, Phase 33) as the only disk: no volume
   is mounted. `run install` on it writes GRUB to the MBR and the gap,
   one FAT32 partition from sector 2048, formats it and copies the kernel,
   the ramfs image and the menu.
2. A second `run install` is refused: the new volume is mounted.
3. On the host: the MBR has GRUB's code and one active 0x0C partition at
   2048 to the end of the disk, the partition is clean for fsck.vfat, and
   mtools reads /boot/booleos.elf, /boot/ramfs.img and /boot/grub/grub.cfg
   back equal to the build's files (the ramfs image byte for byte).
4. Boot that disk alone, with no install media (-boot c): GRUB from the
   disk loads the kernel from the partition, the shell starts with the
   FAT32 volume mounted, and `run selftest` passes every test on it (the
   disk-full test included: its marker file is copied in first).
5. A disk whose FAT16 volume is mounted is refused ("in use"), and so is
   a disk with data in sector 0 but no volume the kernel can mount ("not
   empty", without --force); its sector 0 is left as it was."""

import hashlib
import os
import re
import struct
import subprocess

from qemu_driver import (booted_vm, boot_to_shell, full_marker_file, mtools_target, Vm, TestFailure,
                         TEST_DIR, BUILD)

ORDER = 4
COST = 90   # seconds on CI, for run.py --shard

FAT32_OK = "[FAT32] Initializing... OK"


def _selftest_total():
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "selftest.py")) as f:
        return int(re.search(r"^EXPECTED_TOTAL = (\d+)", f.read(), re.M).group(1))


def _sha(data):
    return hashlib.sha256(data).hexdigest()[:16]


def _mread(img, path):
    return subprocess.run(["mtype", "-i", mtools_target(img, "fat32-mbr"), "::" + path],
                          stdout=subprocess.PIPE, check=True).stdout


def run(ctx):
    base = os.path.join(TEST_DIR, ctx.name)
    os.makedirs(base, exist_ok=True)
    installed = os.path.join(base, "installed.img")

    with Vm(ctx.name, subdir="install", ahci="prefer", disk="blank") as vm:
        boot_to_shell(vm, require_disk=False)
        if FAT32_OK in vm.serial() or "[FAT16] Initializing... OK" in vm.serial():
            raise TestFailure("a volume was mounted from the blank disk")
        start = vm.cursor
        vm.type_line("run install")
        # 7 MB through 64 KB writes: under QEMU about a minute, on Bochs close to
        # five (its CPU is an interpreter and its clock slows down on a busy
        # runner), so the wait leaves room for a slower runner.
        m = vm.wait_serial(r"BooleOS is installed\.[^\n]*\n|install: [^\n]*\n", 600)
        out = vm.serial()[start:]
        if not m.group(0).startswith("BooleOS is installed"):
            raise TestFailure("install failed: %s\n%s" % (m.group(0), out[-1500:]))
        for f in ("/boot/booleos.elf", "/boot/ramfs.img", "/boot/grub/grub.cfg"):
            if f not in out:
                raise TestFailure("install did not report copying %s:\n%s" % (f, out[-1500:]))
        ctx.note("run install on a blank %s disk: done" % ("IDE" if vm.driver == "bochs" else "AHCI"))

        vm.type_line("run install --force")
        out = vm.wait_serial(r"install: [^\n]*\n|BooleOS is installed", 30).group(0)
        if "in use" not in out:
            raise TestFailure("a second install over the mounted volume was not refused: %r" % out)
        ctx.note("a second install is refused while the new volume is mounted")
        vm.quit()
        subprocess.run(["cp", "--sparse=always", vm.disk_path, installed], check=True)

    with open(installed, "rb") as f:
        mbr = f.read(512)
    boot = open(os.path.join(BUILD, "install-boot.img"), "rb").read()
    if mbr[:0x66] != boot[:0x66] or mbr[0x68:440] != boot[0x68:440] or mbr[0x66:0x68] != b"\x90\x90":
        raise TestFailure("the MBR's boot code is not GRUB's boot.img (drive check off)")
    status, ptype, lba, count = mbr[446], mbr[450], *struct.unpack("<II", mbr[454:462])
    total = os.path.getsize(installed) // 512
    if (status, ptype, lba, count) != (0x80, 0x0C, 2048, total - 2048) or mbr[462:510] != bytes(48) \
            or mbr[510:512] != b"\x55\xaa":
        raise TestFailure("partition table: status %#x type %#x start %d count %d (disk %d)"
                          % (status, ptype, lba, count, total))
    part = os.path.join(base, "partition.img")
    subprocess.run(["dd", "if=" + installed, "of=" + part, "bs=1M", "skip=1", "status=none"], check=True)
    r = subprocess.run(["fsck.vfat", "-n", part], stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, universal_newlines=True)
    if r.returncode != 0:
        raise TestFailure("fsck.vfat -n on the installed partition (exit %d):\n%s"
                          % (r.returncode, r.stdout[-2000:]))
    for disk_path, build_name in (("/boot/booleos.elf", "booleos.elf"),
                                  ("/boot/ramfs.img", "ramfs.img"),
                                  ("/boot/grub/grub.cfg", "install-grub.cfg")):
        got = _mread(installed, disk_path)
        want = open(os.path.join(BUILD, build_name), "rb").read()
        if got != want:
            raise TestFailure("%s on the disk differs from the build's %s (%d vs %d bytes)"
                              % (disk_path, build_name, len(got), len(want)))
    ctx.note("MBR: GRUB code + one active FAT32 partition at 2048; fsck clean; kernel, ramfs "
             "(sha %s) and menu equal to the build's" % _sha(open(os.path.join(BUILD, "ramfs.img"), "rb").read()))

    # the disk-full selftest runs only on a disk that carries its marker
    subprocess.run(["mcopy", "-i", mtools_target(installed, "fat32-mbr"), full_marker_file(),
                    "::/FULLTEST.OK"], check=True)
    with booted_vm(ctx, subdir="boot", ahci="prefer", cdrom=False, disk_image=installed) as vm:
        if FAT32_OK not in vm.serial():
            raise TestFailure("the installed system did not mount its FAT32 volume")
        start = vm.cursor
        vm.type_line("run selftest")
        m = vm.wait_serial(r"Selftest: (\d+)/(\d+) passed", 600)
        if m.group(1) != m.group(2) or int(m.group(2)) != _selftest_total():
            fails = [l for l in vm.serial()[start:].splitlines() if "[FAIL]" in l]
            raise TestFailure("selftest on the installed system: %s/%s\n%s"
                              % (m.group(1), m.group(2), "\n".join(fails)))
        vm.quit()
    ctx.note("booted from the installed disk alone (GRUB from the MBR), selftest %s/%s"
             % (m.group(1), m.group(2)))

    # The FAT16 template is mounted at boot, so the refusal is the "in use" one.
    with booted_vm(ctx, subdir="refuse", ahci="prefer", disk="fat16") as vm:
        vm.type_line("run install")
        out = vm.wait_serial(r"install: [^\n]*\n|BooleOS is installed", 30).group(0)
        if "in use" not in out:
            raise TestFailure("install on a disk with a mounted FAT16 volume was not refused: %r" % out)
        vm.quit()
    ctx.note("install refuses a disk whose FAT16 volume is mounted")

    # A disk with data the kernel cannot mount (sector 0 not blank, no FAT
    # volume): refused without --force, and sector 0 is left as it was.
    junk = os.path.join(base, "junk.img")
    with open(junk, "wb") as f:
        f.write(b"NOT A BLANK DISK".ljust(512, b"\xa5"))
        f.truncate(64 * 1024 * 1024)
    with Vm(ctx.name, subdir="notempty", ahci="prefer", disk_image=junk) as vm:
        boot_to_shell(vm, require_disk=False)
        vm.type_line("run install")
        out = vm.wait_serial(r"install: [^\n]*\n|BooleOS is installed", 30).group(0)
        if "not empty" not in out:
            raise TestFailure("install on a disk with data in sector 0 was not refused: %r" % out)
        vm.quit()
        with open(vm.disk_path, "rb") as f:
            if f.read(512) != b"NOT A BLANK DISK".ljust(512, b"\xa5"):
                raise TestFailure("the refused install changed sector 0")
    ctx.note("install refuses a disk whose sector 0 holds data, and leaves it untouched")
