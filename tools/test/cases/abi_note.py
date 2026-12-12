# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""The kernel reads the BooleOS ABI note of a program before it loads it
(Phase 28, kernel/abi_note.h, docs/compatibility.md R10).

Two patched copies of user/forktest.elf go on the VM's disk:
  NEWABI.ELF  its note says ABI 255.0, newer than this kernel. `run` must
              print "this program needs BooleOS 255.0 or later" and the
              program must not start.
  NONOTE.ELF  its note's owner name is changed, so the program has no
              BooleOS note (what every program built before 0.28 looks like).
              Before 1.0 it must still run, with one warning on the serial
              log only.
The unpatched build carries the current note: the elf_load case checks that
on every built program (tools/test_elf_load.c)."""

import os
import re
import struct
import tempfile

from qemu_driver import booted_vm, BUILD, TestFailure

ORDER = 3
COST = 8   # seconds on CI, for run.py --shard
NOTE_NAME = b"BooleOS\x00"
NT_BOOLEOS_ABI = 1


def note_offset(data):
    """Offset of our note's header (namesz, descsz, type, name, desc)."""
    hdr = struct.pack("<III", len(NOTE_NAME), 8, NT_BOOLEOS_ABI) + NOTE_NAME
    i = data.find(hdr)
    if i < 0 or data.find(hdr, i + 1) >= 0:
        raise TestFailure("forktest.elf does not carry exactly one BooleOS ABI note")
    return i


def run(ctx):
    elf = os.path.join(BUILD, "user", "forktest.elf")
    if not os.path.exists(elf):
        raise TestFailure("%s not built" % elf)
    with open(elf, "rb") as f:
        data = f.read()
    off = note_offset(data)
    major, minor = struct.unpack_from("<II", data, off + 20)

    tmp = tempfile.mkdtemp(prefix="abi_note.")
    newer = bytearray(data)
    struct.pack_into("<II", newer, off + 20, 255, 0)
    nonote = bytearray(data)
    nonote[off + 12] = ord("X")               # "XooleOS": not our note any more
    paths = []
    for name, blob in (("newabi.elf", newer), ("nonote.elf", nonote)):
        p = os.path.join(tmp, name)
        with open(p, "wb") as f:
            f.write(blob)
        paths.append((p, name.upper()))

    with booted_vm(ctx, disk_files=paths) as vm:
        out = vm.command("run newabi.elf")
        if "this program needs BooleOS 255.0 or later: newabi.elf" not in out:
            raise TestFailure("newer ABI not refused as expected: %r" % out)
        if "spawned: newabi.elf" in out:
            raise TestFailure("a program built for a newer ABI was started")
        ctx.note("note %d.%d in the build; a copy marked 255.0 is refused" % (major, minor))

        vm.type_line("run nonote.elf")
        vm.wait_serial(r"warning: no BooleOS ABI note \(built before 0\.28\?\): nonote\.elf", 30)
        vm.wait_serial(r"spawned: nonote\.elf", 30)
        vm.wait_serial(r"forktest: ", 60)
        # The warning is for the log; it must never reach the screen.
        if "no BooleOS ABI note" in vm.screen_text():
            raise TestFailure("the no-note warning was drawn on the screen")
        ctx.note("a copy with no note still runs, warning on serial only")
    for p, _ in paths:
        os.remove(p)
    os.rmdir(tmp)
