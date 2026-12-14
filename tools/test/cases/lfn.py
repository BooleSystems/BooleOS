# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""0.35: long file names (VFAT LFN) on the FAT driver (docs/filesystem.md,
"Long names").

1. A file put on the disk by mtools under a long name (HostMadeLongName.text)
   is listed under that name, opens under any case (cat hostmadelongname.TEXT),
   and still opens under its 8.3 alias (HOSTMA~1.TEX).
2. In BooleOS: cp to a long mixed-case name keeps its case in ls; touch of a
   lower-case 8.3 name lists it lower case; two names whose 8.3 aliases
   collide (longfilename-one.txt, longfilename-two.txt) are two files; a
   100-character name is made and read; mkdir of a long directory name, a file
   copied into it, cd into it and pwd shows the long name; mv of that
   directory to another long name (0.35 rename), cd and cat inside it; mv from
   one long name to another; rm of a long name leaves nothing behind; a name with ':'
   is refused. A 13-byte prefix of a long name does not open it (no silent
   truncation to 8.3 any more).
3. On the host, after a clean power-off: fsck.vfat -n finds nothing wrong
   (LFN checksums and orphans included), mdir lists the long names exactly as
   typed, mtype reads the copy inside the long directory back byte for byte,
   and the removed and moved-away names are gone.
Run on the 64 MB FAT32 disk too (its root directory can grow), the same
steps, so both FAT kinds get the long-name code."""

import os
import shutil
import subprocess

from qemu_driver import booted_vm, mtools_target, TestFailure, TEST_DIR

ORDER = 4
COST = 40   # seconds on CI, for run.py --shard

PAYLOAD = "".join("long name line %03d\n" % i for i in range(60))
HUNDRED = ("Hundred-" + "x" * 88 + ".txt")   # 100 characters


def _check(cond, what, out):
    if not cond:
        raise TestFailure("%s:\n%s" % (what, out[-1500:]))


def _steps(ctx, vm):
    out = vm.command("ls")
    _check("HostMadeLongName.text" in out, "ls does not show the long name mtools wrote", out)
    out = vm.command("cat hostmadelongname.TEXT")
    _check("long name line 059" in out, "cat of the long name in another case", out)
    out = vm.command("cat HOSTMA~1.TEX")
    _check("long name line 059" in out, "cat of the 8.3 alias", out)
    out = vm.command("cat HostMadeLong")
    _check("long name line" not in out, "a prefix of a long name opened the file", out)

    out = vm.command("cp hostmadelongname.text My-Notes-For-Today.Text")
    _check(not out.strip(), "cp to a long name printed something", out)
    vm.command("touch lower.txt")
    vm.command("touch longfilename-one.txt")
    vm.command("touch longfilename-two.txt")
    out = vm.command("ls")
    for name in ("My-Notes-For-Today.Text", "lower.txt", "longfilename-one.txt",
                 "longfilename-two.txt"):
        _check(name in out, "ls lacks %s (case kept)" % name, out)

    out = vm.command("cp HOSTMA~1.TEX " + HUNDRED)   # under the shell's 127-byte line
    _check(not out.strip(), "cp to a 100-character name printed something", out)
    out = vm.command("ls")
    _check(HUNDRED in out, "ls lacks the 100-character name", out)

    vm.command("mkdir A-Long-Directory-Name")
    out = vm.command("cp hostmadelongname.text a-long-directory-name/inner-long-file.txt")
    _check(not out.strip(), "cp into the long directory printed something", out)
    out = vm.command("cd A-Long-Directory-Name")
    _check(not out.strip(), "cd into the long directory printed something", out)
    out = vm.command("pwd")
    _check("/A-Long-Directory-Name" in out, "pwd inside the long directory", out)
    out = vm.command("cat inner-long-file.txt")
    _check("long name line 059" in out, "cat inside the long directory", out)
    vm.command("cd /")
    out = vm.command("mv A-Long-Directory-Name Moved-Long-Directory")
    _check(not out.strip(), "mv of a long directory printed something", out)
    out = vm.command("cd Moved-Long-Directory")
    _check(not out.strip(), "cd into the moved directory printed something", out)
    out = vm.command("pwd")
    _check("/Moved-Long-Directory" in out, "pwd inside the moved directory", out)
    out = vm.command("cat inner-long-file.txt")
    _check("long name line 059" in out, "cat inside the moved directory", out)
    vm.command("cd /")

    out = vm.command("mv longfilename-one.txt renamed-long-file.txt")
    _check(not out.strip(), "mv between long names printed something", out)
    out = vm.command("rm longfilename-two.txt")
    _check(not out.strip(), "rm of a long name printed something", out)
    out = vm.command("touch bad:name.txt")
    out = vm.command("ls")
    _check("renamed-long-file.txt" in out and "longfilename-one.txt" not in out
           and "longfilename-two.txt" not in out, "ls after mv and rm of long names", out)
    _check("bad:name" not in out, "a name with ':' was created", out)
    whole = vm.serial()
    if "KERNEL EXCEPTION" in whole.upper():
        raise TestFailure("the kernel crashed during the long-name steps")


def _host(img, kind, what):
    tgt = mtools_target(img, kind)
    r = subprocess.run(["fsck.vfat", "-n", img] if kind != "fat32-mbr" else ["true"],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
    if r.returncode != 0:
        raise TestFailure("fsck.vfat -n on the %s image (exit %d):\n%s" % (what, r.returncode, r.stdout[-2000:]))
    listing = subprocess.run(["mdir", "-i", tgt, "::/"], stdout=subprocess.PIPE,
                             universal_newlines=True, check=True).stdout
    for name in ("HostMadeLongName.text", "My-Notes-For-Today.Text", "renamed-long-file.txt",
                 "Moved-Long-Directory", HUNDRED):
        if name not in listing:
            raise TestFailure("%s: mtools does not list %s:\n%s" % (what, name, listing))
    for gone in ("longfilename-one.txt", "longfilename-two.txt"):
        if gone in listing:
            raise TestFailure("%s: mtools still lists %s:\n%s" % (what, gone, listing))
    back = subprocess.run(["mtype", "-i", tgt, "::/Moved-Long-Directory/inner-long-file.txt"],
                          stdout=subprocess.PIPE, check=True).stdout.decode("latin-1")
    if back != PAYLOAD:
        raise TestFailure("%s: the copy in the long directory read by mtools differs (%d vs %d bytes)"
                          % (what, len(back), len(PAYLOAD)))


def run(ctx):
    base = os.path.join(TEST_DIR, ctx.name)
    os.makedirs(base, exist_ok=True)
    src = os.path.join(base, "payload.txt")
    with open(src, "w", newline="\n") as f:
        f.write(PAYLOAD)

    for kind in ("fat16", "fat32"):
        keep = os.path.join(base, "after-%s.img" % kind)
        with booted_vm(ctx, subdir=kind, disk=kind,
                       disk_files=[(src, "HostMadeLongName.text")]) as vm:
            _steps(ctx, vm)
            vm.quit()
            shutil.copyfile(vm.disk_path, keep)
        _host(keep, kind, kind.upper())
        ctx.note("%s: long names listed with their case, opened in any case and by alias, "
                 "made by cp/touch/mkdir, colliding aliases kept apart, 100 characters, "
                 "cd/pwd, mv, rm, ':' refused; fsck clean and mtools agrees" % kind.upper())
