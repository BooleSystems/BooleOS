# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Release gate (stable only): the ISO of the zip boots under UEFI firmware
(OVMF, QEMU `-machine pc` so the IDE disk is visible) to the shell, with the
version of kernel/version.h on the serial banner and the FAT16 disk mounted.
The BIOS boot is what every other case does."""

import os
import re
import shutil
import subprocess
import time

from qemu_driver import ROOT, ISO, TEST_DIR, TestFailure, Timeout, make_disk_template


def version():
    with open(os.path.join(ROOT, "kernel", "version.h")) as f:
        return re.search(r'#define BOOLEOS_VERSION\s+"([^"]+)"', f.read()).group(1)

# OVMF through qemu-system-x86_64 itself, not through a driver.
DRIVERS = ("qemu",)
ORDER = 51
STAGE = "stable"

CODE_CANDIDATES = [
    "/usr/share/OVMF/OVMF_CODE.fd", "/usr/share/OVMF/OVMF_CODE_4M.fd",
    "/usr/share/edk2/ovmf/OVMF_CODE.fd", "/usr/share/edk2/x64/OVMF_CODE.fd",
    "/usr/share/qemu/OVMF_CODE.fd",
]


def find_ovmf():
    for code in CODE_CANDIDATES:
        vars_ = code.replace("OVMF_CODE", "OVMF_VARS")
        if os.path.exists(code) and os.path.exists(vars_):
            return code, vars_
    raise TestFailure("no OVMF firmware found (install ovmf / edk2-ovmf); tried %s" % ", ".join(CODE_CANDIDATES))


def run(ctx):
    ver = version()
    code, vars_ = find_ovmf()
    d = os.path.join(TEST_DIR, ctx.name)
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    serial = os.path.join(d, "serial.log")
    shutil.copyfile(vars_, os.path.join(d, "vars.fd"))
    disk = os.path.join(d, "disk.img")
    shutil.copyfile(make_disk_template(), disk)
    args = ["qemu-system-x86_64", "-machine", "pc",
            "-drive", "if=pflash,format=raw,readonly=on,file=" + code,
            "-drive", "if=pflash,format=raw,file=" + os.path.join(d, "vars.fd"),
            "-boot", "d", "-cdrom", ISO,
            "-drive", "file=%s,format=raw,if=ide" % disk,
            "-m", "256M", "-serial", "file:" + serial, "-display", "none", "-no-reboot"]
    with open(os.path.join(d, "cmdline.txt"), "w") as f:
        f.write(" ".join(args) + "\n")
    err = open(os.path.join(d, "qemu.stderr"), "wb")
    proc = subprocess.Popen(args, stdin=subprocess.DEVNULL, stdout=err, stderr=err)
    want = [r"BooleOS v%s - Phase" % re.escape(ver), r"\[FAT16\] Initializing\.\.\. OK", r"Shell started"]
    deadline = time.monotonic() + 90
    try:
        pos = 0
        for pat in want:
            while True:
                text = open(serial, "rb").read().decode("latin-1") if os.path.exists(serial) else ""
                m = re.compile(pat).search(text, pos)
                if m:
                    pos = m.end()
                    break
                if proc.poll() is not None:
                    raise TestFailure("QEMU exited (code %d) before %r under UEFI" % (proc.returncode, pat))
                if time.monotonic() > deadline:
                    raise Timeout("UEFI boot: no %r on serial within 90 s (see %s)" % (pat, serial))
                time.sleep(0.1)
    finally:
        proc.kill()
        proc.wait()
        err.close()
    ctx.note("UEFI (OVMF) boot reached the shell with v%s and the FAT16 disk" % ver)
