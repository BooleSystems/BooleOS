# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 28: libnos and every program also build for a second architecture.

There is only a 32-bit x86 kernel, but the programs must not depend on it
(docs/compatibility.md). Checked on the host, no QEMU:

1. libnos (user/lib), every program in user/ and the SDK sample build with
   the host gcc in 64-bit mode (-m64) against user/lib/arch/x86_64, with
   warnings as errors: a pointer kept in a 32-bit integer, an integer
   cast to a pointer of another size, a cast that raises a pointer's
   alignment, or code that assumes plain char is signed (it is built with
   -funsigned-char, as on ARM and RISC-V) fails here.
2. The ABI checks of kernel/abi.h (size and field offsets of every structure
   a system call exchanges) hold in that build too, so the layout is the
   same in 32 and 64 bits.
3. Phase 30: every C file of the kernel passes the same checks in 64-bit
   mode (-fsyntax-only, with the x86 arch headers, since there is no
   x86_64 arch directory yet and its inline assembly is i686). This is the
   C half of R8: no user address, MMIO address or heap pointer kept in a
   32-bit integer, no raised alignment without a reason written next to it.

What runs is still only the i686 build; this one is compiled and thrown
away."""

import glob
import os
import subprocess
import tempfile

from qemu_driver import ROOT, TestFailure

# Host only, no VM: the same on every driver, so it runs once, on QEMU.
DRIVERS = ("qemu",)
ORDER = 0
COST = 5   # seconds on CI, for run.py --shard

# The last four are R8 of docs/compatibility.md: plain char is unsigned on
# ARM and RISC-V, a cast that raises alignment faults there, and pointer and
# integer casts of different sizes.
CFLAGS = ["-m64", "-std=c99", "-ffreestanding", "-fno-builtin", "-fno-stack-protector",
          "-nostdlib", "-O2", "-Wall", "-Wextra", "-Werror",
          "-funsigned-char", "-Wcast-align=strict", "-Wpointer-to-int-cast",
          "-Wint-to-pointer-cast"]


def run(ctx):
    inc = ["-I" + os.path.join(ROOT, d) for d in
           ("kernel", "user", os.path.join("user", "lib"),
            os.path.join("user", "lib", "include"),
            os.path.join("user", "lib", "arch", "x86_64"))]
    srcs = sorted(glob.glob(os.path.join(ROOT, "user", "lib", "*.c"))
                  + glob.glob(os.path.join(ROOT, "user", "*.c"))
                  + glob.glob(os.path.join(ROOT, "sdk", "*.c")))
    if not srcs:
        raise TestFailure("no sources found under user/ and sdk/")
    failed = []
    with tempfile.TemporaryDirectory() as tmp:
        for src in srcs:
            out = os.path.join(tmp, os.path.basename(src) + ".o")
            p = subprocess.run(["gcc", *CFLAGS, *inc, "-c", "-o", out, src],
                               capture_output=True, text=True)
            if p.returncode != 0:
                failed.append("%s:\n%s" % (os.path.relpath(src, ROOT), p.stderr.strip()))
    kinc = ["-I" + os.path.join(ROOT, d) for d in
            ("kernel", "include", os.path.join("arch", "x86", "include"))]
    ksrcs = sorted(glob.glob(os.path.join(ROOT, "kernel", "**", "*.c"), recursive=True))
    if not ksrcs:
        raise TestFailure("no sources found under kernel/")
    for src in ksrcs:
        p = subprocess.run(["gcc", *CFLAGS, *kinc, "-fsyntax-only", src],
                           capture_output=True, text=True)
        if p.returncode != 0:
            failed.append("%s:\n%s" % (os.path.relpath(src, ROOT), p.stderr.strip()))
    # DOOM (Phase 34): the machine layer with the same flags as every other
    # program; the engine is third-party code, so it only has to compile.
    engine = os.path.join(ROOT, "user", "doom", "engine")
    loose = [f for f in CFLAGS if f not in ("-std=c99", "-Wall", "-Wextra", "-Werror", "-funsigned-char")
             and not f.startswith("-Wcast") and "-cast" not in f] + ["-std=gnu99", "-w"]
    doom = [(os.path.join(ROOT, "user", "doom", "dg_booleos.c"), CFLAGS)]
    doom += [(src, loose) for src in sorted(glob.glob(os.path.join(engine, "*.c")))]
    with tempfile.TemporaryDirectory() as tmp:
        for src, flags in doom:
            p = subprocess.run(["gcc", *flags, *inc, "-I" + engine, "-c",
                                "-o", os.path.join(tmp, "doom.o"), src],
                               capture_output=True, text=True)
            if p.returncode != 0:
                failed.append("%s:\n%s" % (os.path.relpath(src, ROOT), p.stderr.strip()))
    ctx.note("%d files of the DOOM port build for x86_64" % len(doom))
    if failed:
        raise TestFailure("the 64-bit portability build fails (docs/compatibility.md):\n"
                          + "\n".join(failed))
    ctx.note("%d files of libnos, user/ and sdk/ build for x86_64 with -Werror, "
             "ABI layout checks included" % len(srcs))
    ctx.note("%d kernel C files pass the same 64-bit checks" % len(ksrcs))
