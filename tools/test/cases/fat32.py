# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 32-A: FAT32. The same driver mounts FAT16 and FAT32, picked from the
cluster count (docs/filesystem.md, "FAT32").

1. A 64 MB FAT32 disk (512-byte clusters) on AHCI (IDE on Bochs, Phase 33): the boot line says
   `[FAT32] Initializing... OK`, `ls` lists readme.txt, and `run selftest`
   passes every test on it, the disk-full test included (it checks the free
   count the driver keeps).
2. On the same disk: 20 new files in the root, more than its first cluster
   holds (16 entries), so the root directory's cluster chain has to grow (a
   FAT16 root cannot), a directory with a file copied into it, then a clean
   power-off. On the host, `fsck.vfat -n` finds nothing wrong with the image
   (FAT copies equal, no lost clusters, FSInfo free count right) and mtools
   lists the files and reads the copy back byte for byte.
3. A second boot of that image: the boot config sector is on LBA 2 (FSInfo
   is LBA 1 on FAT32), and boot_fail_count is back to 0 there.
4. A 3 GB FAT32 volume (past FAT16's 2 GB limit; a sparse file on the host)
   on IDE: it mounts, a file and a directory are written, and fsck is clean.
5. Phase 32-B: a partitioned disk, as the installer makes one (an MBR with
   one FAT32 partition at LBA 2048) on AHCI: the volume is found through the
   partition table, a file written on it is seen by mtools, fsck of the
   partition is clean, the boot config lands in the partition's LBA 2 (disk
   LBA 2050) with boot_fail_count=0, and the MBR sector and the gap before
   the partition (where the installer puts GRUB's core.img) are untouched."""

import os
import re
import shutil
import subprocess

from qemu_driver import booted_vm, full_marker_file, make_disk_template, mtools_target, TestFailure, TEST_DIR

ORDER = 3
COST = 60   # seconds on CI, for run.py --shard

FAT32_OK = "[FAT32] Initializing... OK"


def _selftest_total():
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "selftest.py")) as f:
        return int(re.search(r"^EXPECTED_TOTAL = (\d+)", f.read(), re.M).group(1))


def _fsck(img, what):
    r = subprocess.run(["fsck.vfat", "-n", img], stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, universal_newlines=True)
    if r.returncode != 0:
        raise TestFailure("fsck.vfat -n on the %s image (exit %d):\n%s"
                          % (what, r.returncode, r.stdout[-2000:]))
    return r.stdout


def _bootcfg(img, lba):
    with open(img, "rb") as f:
        f.seek(lba * 512)
        return f.read(512).split(b"\0", 1)[0].decode("ascii", "replace")


def run(ctx):
    base = os.path.join(TEST_DIR, ctx.name)
    os.makedirs(base, exist_ok=True)
    keep = os.path.join(base, "persist.img")
    src = os.path.join(base, "COPYSRC.TXT")
    payload = "".join("fat32 line %04d, clusters are 512 bytes here\n" % i for i in range(200))
    with open(src, "w", newline="\n") as f:
        f.write(payload)

    with booted_vm(ctx, subdir="small", ahci="prefer", disk="fat32",
                   disk_files=[(full_marker_file(), "FULLTEST.OK"), (src, "COPYSRC.TXT")]) as vm:
        if FAT32_OK not in vm.serial():
            raise TestFailure("no %r line on serial" % FAT32_OK)
        out = vm.command("ls")
        if "readme.txt" not in out.lower():
            raise TestFailure("ls does not list readme.txt on the FAT32 disk: %r" % out)

        start = vm.cursor
        vm.type_line("run selftest")
        m = vm.wait_serial(r"Selftest: (\d+)/(\d+) passed", 300)
        if m.group(1) != m.group(2) or int(m.group(2)) != _selftest_total():
            fails = [l for l in vm.serial()[start:].splitlines() if "[FAIL]" in l]
            raise TestFailure("selftest on FAT32: %s/%s\n%s"
                              % (m.group(1), m.group(2), "\n".join(fails)))
        ctx.note("selftest %s/%s on a FAT32 disk, disk-full test included" % (m.group(1), m.group(2)))

        for i in range(20):
            vm.command("touch f%02d.txt" % i)
        vm.command("mkdir sub")
        out = vm.command("cp copysrc.txt sub/copy.txt")
        if out.strip():
            raise TestFailure("cp printed: %r" % out)
        out = vm.command("ls").upper()
        missing = [i for i in range(20) if "F%02d.TXT" % i not in out]
        if missing:
            raise TestFailure("root listing lacks f%02d.txt after the root grew:\n%s" % (missing[0], out))
        vm.quit()
        shutil.copyfile(vm.disk_path, keep)

    _fsck(keep, "64 MB FAT32")
    listing = subprocess.run(["mdir", "-b", "-i", keep, "::/"], stdout=subprocess.PIPE,
                             universal_newlines=True, check=True).stdout.upper()
    for i in range(20):
        if "F%02d.TXT" % i not in listing:
            raise TestFailure("mtools does not see F%02d.TXT:\n%s" % (i, listing))
    back = subprocess.run(["mtype", "-i", keep, "::/SUB/COPY.TXT"], stdout=subprocess.PIPE,
                          check=True).stdout.decode("latin-1")
    if back != payload:
        raise TestFailure("SUB/COPY.TXT read by mtools differs from the source (%d vs %d bytes)"
                          % (len(back), len(payload)))
    ctx.note("fsck.vfat is clean; mtools sees the 20 files and reads the copy back intact")

    old = os.environ.get("TEST_DISK")
    os.environ["TEST_DISK"] = keep
    try:
        with booted_vm(ctx, subdir="again", ahci="prefer") as vm:
            if FAT32_OK not in vm.serial():
                raise TestFailure("second boot: no %r line" % FAT32_OK)
            out = vm.command("ls sub").lower()
            if "copy.txt" not in out:
                raise TestFailure("second boot: ls sub shows %r" % out)
            vm.quit()
            cfg1, cfg2 = _bootcfg(vm.disk_path, 1), _bootcfg(vm.disk_path, 2)
    finally:
        if old is None:
            os.environ.pop("TEST_DISK", None)
        else:
            os.environ["TEST_DISK"] = old
    if "booleos-config" in cfg1:
        raise TestFailure("the boot config was written over the FSInfo sector (LBA 1)")
    if not re.search(r"^boot_fail_count=0$", cfg2, re.M):
        raise TestFailure("LBA 2 does not hold boot_fail_count=0 after a good boot:\n%s" % cfg2)
    ctx.note("boot config on LBA 2 with boot_fail_count=0; FSInfo on LBA 1 untouched")

    with booted_vm(ctx, subdir="big", disk="fat32-big") as vm:
        if FAT32_OK not in vm.serial():
            raise TestFailure("3 GB volume: no %r line" % FAT32_OK)
        vm.command("mkdir bigdir")
        out = vm.command("cp readme.txt bigdir/r.txt")
        if out.strip():
            raise TestFailure("cp on the 3 GB volume printed: %r" % out)
        out = vm.command("cat bigdir/r.txt")
        if not out.strip():
            raise TestFailure("cat of the copy on the 3 GB volume printed nothing")
        vm.quit()
        _fsck(vm.disk_path, "3 GB FAT32")
    ctx.note("a 3 GB FAT32 volume mounts, takes a directory and a file, and fsck is clean")

    with booted_vm(ctx, subdir="mbr", ahci="prefer", disk="fat32-mbr") as vm:
        if FAT32_OK not in vm.serial():
            raise TestFailure("partitioned disk: no %r line" % FAT32_OK)
        out = vm.command("ls").lower()
        if "readme.txt" not in out:
            raise TestFailure("partitioned disk: ls does not list readme.txt: %r" % out)
        out = vm.command("cp readme.txt part.txt")
        if out.strip():
            raise TestFailure("cp on the partitioned disk printed: %r" % out)
        vm.quit()
        img = vm.disk_path
        with open(make_disk_template("fat32-mbr"), "rb") as f:
            before = f.read(2048 * 512)
        with open(img, "rb") as f:
            after = f.read(2048 * 512)
        if after[:512] != before[:512]:
            raise TestFailure("the MBR sector changed")
        if after[512:] != before[512:]:
            raise TestFailure("the gap between the MBR and the partition was written")
        part = os.path.join(base, "partition.img")
        subprocess.run(["dd", "if=" + img, "of=" + part, "bs=1M", "skip=1", "status=none"], check=True)
        _fsck(part, "partitioned FAT32")
        listing = subprocess.run(["mdir", "-b", "-i", mtools_target(img, "fat32-mbr"), "::/"],
                                 stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout.upper()
        if "PART.TXT" not in listing:
            raise TestFailure("mtools does not see PART.TXT in the partition:\n%s" % listing)
        cfg = _bootcfg(img, 2048 + 2)
        if not re.search(r"^boot_fail_count=0$", cfg, re.M):
            raise TestFailure("partition LBA 2 (disk LBA 2050) lacks boot_fail_count=0:\n%s" % cfg)
    ctx.note("partitioned disk (MBR, FAT32 at LBA 2048): mounts, file seen by mtools, fsck clean, "
             "config on disk LBA 2050, MBR and gap untouched")
