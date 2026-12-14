# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""The kernel reads the BooleOS ABI note of a program before it loads it
(Phase 28, kernel/abi_note.h, docs/compatibility.md R10).

Patched copies of built programs go on the VM's disk:
  NEWABI.BAPP  forktest, its note says ABI 255.0, newer than this kernel.
              `run` must print "this program needs a newer BooleOS (ABI
              255.0)" and the program must not start.
  NONOTE.BAPP  its note's owner name is changed, so the program has no
              BooleOS note (what every program built before 0.28 looks like).
              Before 1.0 it must still run, with one warning on the serial
              log only.
  NEEDX.BAPP   Raster, its REQUIRES entry asks for a bit no kernel has yet:
              refused as "needs something this BooleOS does not have".
Then a second VM boots the "text mode" GRUB entry, where the `raster` command
must be refused with "needs a graphical screen" (Raster asks for one with
NOS_APP_INFO()). The unpatched build carries the current note: the elf_load case checks that
on every built program (tools/test_elf_load.c)."""

import os
import re
import struct
import tempfile
import time

from qemu_driver import booted_vm, grub_boot, Vm, BUILD, TestFailure

ORDER = 3
COST = 8   # seconds on CI, for run.py --shard
NOTE_NAME = b"BooleOS\x00"
NT_BOOLEOS_APP = 2
NOS_NOTE_ABI = 1
NOS_NOTE_REQUIRES = 4
NOS_REQ_SCREEN = 1


def note_offset(data, what):
    """Offset of the ABI note libnos adds: header (namesz, descsz, type,
    name), then one entry: key, len (16 bits each), major, minor (16 bits)."""
    hdr = (struct.pack("<III", len(NOTE_NAME), 8, NT_BOOLEOS_APP) + NOTE_NAME
           + struct.pack("<HH", NOS_NOTE_ABI, 4))
    i = data.find(hdr)
    if i < 0 or data.find(hdr, i + 1) >= 0:
        raise TestFailure("%s does not carry exactly one BooleOS ABI note" % what)
    return i


def requires_offset(data, what):
    """Offset of the value of the REQUIRES entry NOS_APP_INFO() wrote."""
    entry = struct.pack("<HHI", NOS_NOTE_REQUIRES, 4, NOS_REQ_SCREEN)
    i = data.find(entry)
    if i < 0 or data.find(entry, i + 1) >= 0:
        raise TestFailure("%s does not carry exactly one REQUIRES entry for the screen" % what)
    return i + 4


def run(ctx):
    elf = os.path.join(BUILD, "user", "forktest.bapp")
    if not os.path.exists(elf):
        raise TestFailure("%s not built" % elf)
    with open(elf, "rb") as f:
        data = f.read()
    off = note_offset(data, "forktest.bapp")
    major, minor = struct.unpack_from("<HH", data, off + 24)
    with open(os.path.join(BUILD, "user", "raster.bapp"), "rb") as f:
        raster = f.read()
    needx = bytearray(raster)
    struct.pack_into("<I", needx, requires_offset(raster, "raster.bapp"), 0x80000000)

    tmp = tempfile.mkdtemp(prefix="abi_note.")
    newer = bytearray(data)
    struct.pack_into("<HH", newer, off + 24, 255, 0)
    nonote = bytearray(data)
    nonote[off + 12] = ord("X")               # "XooleOS": not our note any more
    paths = []
    for name, blob in (("newabi.bapp", newer), ("nonote.bapp", nonote), ("needx.bapp", needx)):
        p = os.path.join(tmp, name)
        with open(p, "wb") as f:
            f.write(blob)
        paths.append((p, name.upper()))

    with booted_vm(ctx, disk_files=paths) as vm:
        out = vm.command("run newabi.bapp")
        if "this program needs a newer BooleOS (ABI 255.0): newabi.bapp" not in out:
            raise TestFailure("newer ABI not refused as expected: %r" % out)
        if "spawned: newabi.bapp" in out:
            raise TestFailure("a program built for a newer ABI was started")
        ctx.note("note %d.%d in the build; a copy marked 255.0 is refused" % (major, minor))

        vm.type_line("run nonote.bapp")
        vm.wait_serial(r"warning: no BooleOS ABI note \(built before 0\.28\?\): nonote\.bapp", 30)
        vm.wait_serial(r"spawned: nonote\.bapp", 30)
        vm.wait_serial(r"forktest: I'm the parent", 60)
        vm.wait_serial(r"forktest: I'm the child", 60)
        time.sleep(1)   # forktest's last lines out before the next command is typed
        # The warning is for the log; it must never reach the screen.
        if "no BooleOS ABI note" in vm.screen_text():
            raise TestFailure("the no-note warning was drawn on the screen")
        ctx.note("a copy with no note still runs, warning on serial only")

        out = vm.command("run needx.bapp")
        if "this program needs something this BooleOS does not have: needx.bapp" not in out:
            raise TestFailure("an unknown REQUIRES bit was not refused: %r" % out)
        if "spawned: needx.bapp" in out:
            raise TestFailure("a program whose requirements are missing was started")
        ctx.note("an unknown REQUIRES bit is refused")

    with Vm(ctx.name, subdir="text", keep_dir=True, framebuffer=True) as vm:
        grub_boot(vm, r"\(text mode\)")
        vm.wait_serial(r"Shell started!", 60)
        vm.wait_prompt(15)
        out = vm.command("raster")
        if "this program needs a graphical screen: raster" not in out:
            raise TestFailure("Raster not refused on the text screen: %r" % out)
        if "spawned: raster" in out:
            raise TestFailure("Raster started on the text screen")
        ctx.note("text mode: Raster refused, it needs a graphical screen")
    for p, _ in paths:
        os.remove(p)
    os.rmdir(tmp)
