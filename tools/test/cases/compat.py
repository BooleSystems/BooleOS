# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Programs built by earlier releases still run (Phase 29,
docs/compatibility.md, tools/compat/README.md).

Every tools/compat/<X.Y>/NAME.ELF (NAME.BAPP from 0.35 on) goes on the test disk and is run from the
shell, and so is the current build's user/abicheck.bapp. What each prints on
the serial port must match its .out file: one regular expression per line,
matched in order against the program's output lines (other lines, like the
kernel's "spawned:" line, may come between them).

Since the freeze (35-C) the kernel's ABI is 1.0 and a program built before
1.0 (an ABI 0.x note, or none at all) must be refused with "recompile it"
and must not start; its .out is not used then. From 1.0 on, the stored
programs are the conformance suite every 1.x kernel must pass."""

import os
import re

from qemu_driver import booted_vm, BUILD, ROOT, TestFailure

ORDER = 4
COST = 25   # seconds on CI, for run.py --shard
COMPAT = os.path.join(ROOT, "tools", "compat")
# the shell's prompt is printed before a program's first line ("> Hello")
PROMPT = r"(?:> )?"


def programs():
    """(host path, 8.3 disk name, expected regexes, label), oldest first."""
    out = []
    key = lambda v: tuple(int(x) for x in v.split("."))
    versions = sorted((d for d in os.listdir(COMPAT)
                       if re.fullmatch(r"\d+\.\d+", d)), key=key)
    for v in versions:
        vdir = os.path.join(COMPAT, v)
        for f in sorted(os.listdir(vdir)):
            if f.endswith(".ELF"):          # up to 0.34
                name, ext = f[:-4], ".ELF"
            elif f.endswith(".BAPP"):       # from 0.35 on
                name, ext = f[:-5], ".BAPP"
            else:
                continue
            exp = os.path.join(vdir, name + ".out")
            if not os.path.exists(exp):
                raise TestFailure("tools/compat/%s/%s has no %s.out" % (v, f, name))
            major, minor = key(v)
            disk = "%s%d%02d%s" % (name[:5], major, minor, ext)
            if (major, minor) < (1, 0):
                # refused since the freeze; the screen's line reaches the serial log too
                expected = [r"\[EXEC\] this program is from an old version of BooleOS, "
                            r"recompile it: " + re.escape(disk.lower())]
            else:
                expected = read_expected(exp)
            out.append((os.path.join(vdir, f), disk, expected, "%s %s" % (v, name)))
    cur = os.path.join(BUILD, "user", "abicheck.bapp")
    if not os.path.exists(cur):
        raise TestFailure("%s not built" % cur)
    out.append((cur, "ABICHECK.BAPP", read_expected(os.path.join(COMPAT, "abicheck.out")),
                "current abicheck"))
    return out


def read_expected(path):
    with open(path, encoding="ascii") as f:
        return [l.rstrip("\n") for l in f if l.strip()]


def check(label, expected, text):
    lines = [l.rstrip("\r") for l in text.splitlines()]
    i = 0
    for want in expected:
        while i < len(lines) and not re.fullmatch(PROMPT + want, lines[i]):
            i += 1
        if i == len(lines):
            raise TestFailure("%s: no output line matches %r. Output was:\n%s"
                              % (label, want, "\n".join(lines[-20:])))
        i += 1


def run(ctx):
    progs = programs()
    with booted_vm(ctx, disk_files=[(p, d) for p, d, _, _ in progs]) as vm:
        for _, disk, expected, label in progs:
            start = vm.cursor
            vm.type_line("run %s" % disk.lower())
            vm.wait_serial(r"(?m)^" + PROMPT + expected[-1] + r"\r?$", 60)
            check(label, expected, vm.serial()[start:])
            if "FAILED" in vm.serial()[start:]:
                raise TestFailure("%s: a check printed FAILED" % label)
            if "recompile it" in expected[0] and "spawned: " + disk.lower() in vm.serial()[start:]:
                raise TestFailure("%s: a program built before 1.0 was started" % label)
        old = [l for _, _, e, l in progs if "recompile it" in e[0]]
        ctx.note("%d programs from before 1.0 refused (%s); %d ran: %s"
                 % (len(old), ", ".join(old), len(progs) - len(old),
                    ", ".join(l for _, _, e, l in progs if "recompile it" not in e[0])))
