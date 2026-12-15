# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""An app directory runs the ELF built for this machine (Phase 29,
docs/compatibility.md "Apps with more than one architecture").

tools/mkapp.py makes APPTEST.APP from the current user/abicheck.bapp, and the
disk also gets OTHER.APP, which holds a manifest and an ELF for another
architecture only:
  run apptest.app   loads APPTEST.APP/I686.BAPP, which prints all of abicheck
  run other.app     "no build for this computer in app: other.app", nothing runs
  run missing.app   "not found: missing.app"
mkapp.py must also write the manifest with the ABI read from the ELF note."""

import os
import re
import subprocess
import sys
import tempfile

from qemu_driver import booted_vm, BUILD, ROOT, TestFailure

ORDER = 4
COST = 8   # seconds on CI, for run.py --shard


def run(ctx):
    elf = os.path.join(BUILD, "user", "abicheck.bapp")
    if not os.path.exists(elf):
        raise TestFailure("%s not built" % elf)
    tmp = tempfile.mkdtemp(prefix="app_dir.")
    subprocess.run([sys.executable, os.path.join(ROOT, "tools", "mkapp.py"), tmp,
                    "apptest", "1.0", "i686=" + elf], check=True, stdout=subprocess.DEVNULL)
    app = os.path.join(tmp, "APPTEST.APP")
    manifest = open(os.path.join(app, "MANIFEST"), encoding="ascii").read()
    with open(os.path.join(ROOT, "kernel", "abi_note.h")) as f:
        h = f.read()
    abi = "%s.%s" % (re.search(r"BOOLEOS_ABI_MAJOR (\d+)", h).group(1),
                     re.search(r"BOOLEOS_ABI_MINOR (\d+)", h).group(1))
    want = "name=APPTEST\nversion=1.0\narches=i686\nabi=%s\n" % abi
    if manifest != want:
        raise TestFailure("mkapp.py wrote MANIFEST %r, expected %r" % (manifest, want))

    other = os.path.join(tmp, "other")
    os.makedirs(other)
    with open(os.path.join(other, "MANIFEST"), "w") as f:
        f.write("name=OTHER\nversion=1.0\narches=x86_64\nabi=1.0\n")
    with open(os.path.join(other, "X86_64.BAPP"), "wb") as f:
        f.write(b"\x7fELF" + b"\0" * 60)       # never read: not this machine's file

    files = [(os.path.join(app, "I686.BAPP"), "APPTEST.APP/I686.BAPP"),
             (os.path.join(app, "MANIFEST"), "APPTEST.APP/MANIFEST"),
             (os.path.join(other, "MANIFEST"), "OTHER.APP/MANIFEST"),
             (os.path.join(other, "X86_64.BAPP"), "OTHER.APP/X86_64.BAPP")]
    with booted_vm(ctx, disk_files=files) as vm:
        start = vm.cursor
        vm.type_line("run apptest.app")
        vm.wait_serial(r"(?m)^(?:> )?abicheck: done\r?$", 60)
        out = vm.serial()[start:]
        if "FAILED" in out or "abicheck: clock ok" not in out:
            raise TestFailure("apptest.app did not run abicheck cleanly:\n%s" % out[-1500:])

        out = vm.command("run other.app")
        if "no build for this computer in app: other.app" not in out:
            raise TestFailure("run other.app printed:\n%s" % out)
        if "spawned" in out:
            raise TestFailure("run other.app started something:\n%s" % out)

        out = vm.command("run missing.app")
        if "not found: missing.app" not in out:
            raise TestFailure("run missing.app printed:\n%s" % out)
    ctx.note("APPTEST.APP ran its I686.BAPP; an app with no i686 build and a missing app are refused")
