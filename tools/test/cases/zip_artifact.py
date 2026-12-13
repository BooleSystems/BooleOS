# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Release gate (stable only): the zip that will be published, not the build
folder. It must hold exactly booleos.iso, disk.img and README.txt; disk.img
must be a blank FAT16 disk with only the default readme.txt; the ISO must be
bootable by BIOS and by UEFI (El Torito entries); README.txt must carry the
title and a QEMU command without -display and -no-reboot. Every other case of
`make test-stable` boots THIS zip's ISO and disk (BOOLEOS_TEST_ISO,
TEST_DISK), so Safe Mode, the previous-release entry, the selftest and the
network cases all run on the artifact too."""

import os
import re
import subprocess
import tempfile
import zipfile

from qemu_driver import ROOT, TestFailure

# Host only, no VM: the same on every driver, so it runs once, on QEMU.
DRIVERS = ("qemu",)
ORDER = 50
STAGE = "stable"


def version():
    with open(os.path.join(ROOT, "kernel", "version.h")) as f:
        return re.search(r'#define BOOLEOS_VERSION\s+"([^"]+)"', f.read()).group(1)


def run(ctx):
    zpath = os.environ.get("BOOLEOS_TEST_ZIP")
    if not zpath or not os.path.exists(zpath):
        raise TestFailure("BOOLEOS_TEST_ZIP is not set: run this case through `make test-stable`")
    ver = version()
    if os.path.basename(zpath) != "booleos-%s.zip" % ver:
        raise TestFailure("zip is named %s, want booleos-%s.zip" % (os.path.basename(zpath), ver))

    with tempfile.TemporaryDirectory(prefix="booleos-zip-") as d:
        with zipfile.ZipFile(zpath) as z:
            names = sorted(z.namelist())
            if names != ["README.txt", "booleos.iso", "disk.img"]:
                raise TestFailure("zip holds %r, want exactly README.txt, booleos.iso, disk.img" % names)
            z.extractall(d)
        iso, disk, readme = (os.path.join(d, n) for n in ("booleos.iso", "disk.img", "README.txt"))

        # the ISO the harness boots is the one in the zip
        if os.path.abspath(os.environ.get("BOOLEOS_TEST_ISO", "")) == "" :
            raise TestFailure("BOOLEOS_TEST_ISO is not set: the other cases would test the build folder, not the zip")
        with open(iso, "rb") as a, open(os.environ["BOOLEOS_TEST_ISO"], "rb") as b:
            if a.read() != b.read():
                raise TestFailure("BOOLEOS_TEST_ISO is not the ISO of the zip")

        # disk.img: blank, only readme.txt, with the default content
        if os.path.getsize(disk) != 32 * 1024 * 1024:
            raise TestFailure("disk.img is %d bytes, want 32 MB" % os.path.getsize(disk))
        out = subprocess.run(["mdir", "-b", "-i", disk, "::"], stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, universal_newlines=True)
        files = [l.strip().lower() for l in out.stdout.splitlines() if l.strip()]
        if out.returncode != 0 or files != ["::/readme.txt"]:
            raise TestFailure("disk.img is not blank: mdir says %r" % out.stdout)
        got = subprocess.run(["mtype", "-i", disk, "::/readme.txt"], stdout=subprocess.PIPE).stdout
        with open(os.path.join(ROOT, "tools", "readme.txt"), "rb") as f:
            if got.replace(b"\r", b"") != f.read():
                raise TestFailure("disk.img's readme.txt is not tools/readme.txt")

        # ISO: BIOS and UEFI boot entries
        rep = subprocess.run(["xorriso", "-indev", iso, "-report_el_torito", "plain"],
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True).stdout
        plats = set(re.findall(r"El Torito boot img :\s+\d+\s+(\w+)", rep))
        if not {"BIOS", "UEFI"} <= plats:
            raise TestFailure("ISO boot entries are %s, want BIOS and UEFI (is grub-efi installed on the build host?)"
                              % sorted(plats))

        # README.txt
        with open(readme) as f:
            text = f.read()
        first = text.splitlines()[0]
        if not first.startswith("BooleOS %s - " % ver):
            raise TestFailure("README.txt starts with %r, want 'BooleOS %s - <name>'" % (first, ver))
        cmds = [l for l in text.splitlines() if "qemu-system" in l and "-cdrom" in l]
        if len(cmds) != 1:
            raise TestFailure("README.txt has %d QEMU command lines, want 1" % len(cmds))
        for bad in ("-display", "-no-reboot"):
            if bad in cmds[0]:
                raise TestFailure("README.txt's QEMU command has %s" % bad)
        if "@" in text:
            raise TestFailure("README.txt still has a template placeholder")
        ctx.note("zip: %s, %d bytes; ISO boots by %s; disk.img blank (readme.txt only)"
                 % (os.path.basename(zpath), os.path.getsize(zpath), "+".join(sorted(plats))))
