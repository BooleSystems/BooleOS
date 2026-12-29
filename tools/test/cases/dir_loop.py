# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""FAT chains that are damaged (a corrupt disk, docs/filesystem.md).

The image is made on the host: LOOP/ holds three files, the rest of its
cluster is marked as deleted entries (so no end mark stops the walk) and its
FAT entry points back at itself. `ls LOOP` lists each file once and comes
back; a name that is not there fails instead of spinning; no new file is
made in it, though it has free slots; the shell goes on. LOOP2/ is two full
clusters that point at each other: each file is listed once there too.

Then `run selftest fsdamage` on three more damaged entries: LOOPF.BIN, a file
whose chain loops (a write and a rewrite return EIO); SHORT.BIN, a chain that
ends before the file's size (a read returns EIO, not the end of the file);
BAD, a directory whose first cluster is 1 (no file is made in it). The FAT and
the looping file's data are the same afterwards."""

import os
import struct
import subprocess
import tempfile

from qemu_driver import booted_vm, copy_disk, make_disk_template, TestFailure

ORDER = 4
COST = 20   # seconds on CI, for run.py --shard

FILES = ["AAA.TXT", "BBB.TXT", "CCC.TXT"]
TWO = "LOOP2"   # two clusters that lead to each other, both full of entries


def _make_image(path, tmp):
    copy_disk(make_disk_template("fat16"), path)
    subprocess.run(["mmd", "-i", path, "::/LOOP"], check=True, stdout=subprocess.DEVNULL)
    host = os.path.join(tmp, "f.txt")
    with open(host, "w") as f:
        f.write("in the loop\n")
    for name in FILES:
        subprocess.run(["mcopy", "-i", path, host, "::/LOOP/" + name],
                       check=True, stdout=subprocess.DEVNULL)

    with open(path, "rb") as f:
        bpb = f.read(512)
    bps, spc = struct.unpack_from("<HB", bpb, 11)
    many = ["F%03d.TXT" % i for i in range(spc * bps // 32 + 4)]   # into a second cluster
    subprocess.run(["mmd", "-i", path, "::/" + TWO], check=True, stdout=subprocess.DEVNULL)
    for name in many:
        subprocess.run(["mcopy", "-i", path, host, "::/%s/%s" % (TWO, name)],
                       check=True, stdout=subprocess.DEVNULL)

    with open(path, "r+b") as f:
        bpb = f.read(512)
        bps, spc, reserved, nfats, nroot = struct.unpack_from("<HBHBH", bpb, 11)
        fatsz = struct.unpack_from("<H", bpb, 22)[0]
        root = (reserved + nfats * fatsz) * bps
        data = root + (nroot * 32 + bps - 1) // bps * bps
        f.seek(root)
        entries = f.read(nroot * 32)
        def first_of(dirname):
            for off in range(0, len(entries), 32):
                if entries[off:off + 11] == dirname.ljust(11).encode():
                    return struct.unpack_from("<H", entries, off + 26)[0]
            raise TestFailure("no %s entry in the root directory of the image" % dirname)

        def next_of(c):
            f.seek(reserved * bps + c * 2)
            return struct.unpack("<H", f.read(2))[0]

        def loop_back(dirname):
            chain = [first_of(dirname)]
            while next_of(chain[-1]) < 0xFFF8:
                chain.append(next_of(chain[-1]))
            for c in chain:
                cluster = data + (c - 2) * spc * bps
                for off in range(0, spc * bps, 32):
                    f.seek(cluster + off)
                    if f.read(1) == b"\x00":
                        f.seek(cluster + off)
                        f.write(b"\xe5")
            for n in range(nfats):
                f.seek((reserved + n * fatsz) * bps + chain[-1] * 2)
                f.write(struct.pack("<H", chain[0]))
            return len(chain)

        if loop_back("LOOP") != 1 or loop_back(TWO) != 2:
            raise TestFailure("the image's directories do not have 1 and 2 clusters")
    _damage_files(path, tmp)
    return many


def _layout(f):
    f.seek(0)
    bps, spc, reserved, nfats, nroot = struct.unpack_from("<HBHBH", f.read(512), 11)
    f.seek(22)
    fatsz = struct.unpack("<H", f.read(2))[0]
    root = (reserved + nfats * fatsz) * bps
    data = root + (nroot * 32 + bps - 1) // bps * bps
    return bps, spc, reserved, nfats, nroot, fatsz, root, data


def _entry(f, name11):
    """Offset of a root directory entry."""
    nroot, root = [_layout(f)[i] for i in (4, 6)]
    for off in range(root, root + nroot * 32, 32):
        f.seek(off)
        if f.read(11) == name11:
            return off
    raise TestFailure("no %r entry in the root directory of the image" % name11)


def _damage_files(path, tmp):
    with open(path, "rb") as f:
        bps, spc = _layout(f)[:2]
    host = os.path.join(tmp, "three.bin")
    with open(host, "wb") as f:
        f.write(b"".join(bytes([c]) * (spc * bps) for c in b"abc"))
    for name in ("LOOPF.BIN", "SHORT.BIN"):
        subprocess.run(["mcopy", "-i", path, host, "::/" + name],
                       check=True, stdout=subprocess.DEVNULL)
    subprocess.run(["mmd", "-i", path, "::/BAD"], check=True, stdout=subprocess.DEVNULL)

    with open(path, "r+b") as f:
        _, _, reserved, nfats, _, fatsz, _, _ = _layout(f)

        def first_of(name11):
            f.seek(_entry(f, name11) + 26)
            return struct.unpack("<H", f.read(2))[0]

        def next_of(c):
            f.seek(reserved * bps + c * 2)
            return struct.unpack("<H", f.read(2))[0]

        def link(c, v):
            for n in range(nfats):
                f.seek((reserved + n * fatsz) * bps + c * 2)
                f.write(struct.pack("<H", v))

        first = first_of(b"LOOPF   BIN")
        link(next_of(next_of(first)), first)
        link(first_of(b"SHORT   BIN"), 0xFFFF)
        f.seek(_entry(f, b"BAD        ") + 26)
        f.write(struct.pack("<H", 1))


def _fat_and_loop_data(path):
    with open(path, "rb") as f:
        bps, spc, reserved, nfats, _, fatsz, _, data = _layout(f)
        f.seek(reserved * bps)
        fat = f.read(nfats * fatsz * bps)
        f.seek(_entry(f, b"LOOPF   BIN") + 26)
        c = struct.unpack("<H", f.read(2))[0]
        clusters = []
        for _ in range(3):
            f.seek(data + (c - 2) * spc * bps)
            clusters.append(f.read(spc * bps))
            c = struct.unpack_from("<H", fat, c * 2)[0]
    return fat, clusters


def run(ctx):
    tmp = tempfile.mkdtemp(prefix="dir_loop.")
    img = os.path.join(tmp, "loop.img")
    many = _make_image(img, tmp)

    with booted_vm(ctx, disk_image=img) as vm:
        out = vm.command("ls loop")
        for name in FILES:
            if out.upper().count(name) != 1:
                raise TestFailure("ls of a looping directory lists %s %d times:\n%s"
                                  % (name, out.upper().count(name), out[-1500:]))
        out = vm.command("cat loop/bbb.txt")
        if "in the loop" not in out:
            raise TestFailure("cat of a file in the looping directory:\n%s" % out[-500:])
        out = vm.command("cat loop/missing.txt")
        if "in the loop" in out:
            raise TestFailure("cat of a missing name printed a file:\n%s" % out[-500:])
        vm.command("touch loop/new.txt")   # refused: nothing is written there
        out = vm.command("ls loop")
        if "NEW.TXT" in out.upper():
            raise TestFailure("a file was made in the looping directory:\n%s" % out[-1500:])
        out = vm.command("ls loop2")
        for name in many:
            if out.upper().count(name) != 1:
                raise TestFailure("ls of a two-cluster loop lists %s %d times:\n%s"
                                  % (name, out.upper().count(name), out[-1500:]))
        before = _fat_and_loop_data(vm.disk_path)
        vm.type_line("run selftest fsdamage")
        verdict = vm.wait_serial(r"fsdamage: ([^\r\n]+)", 30).group(1)
        if verdict != "ok":
            raise TestFailure("damaged files: %s" % verdict)
        after = _fat_and_loop_data(vm.disk_path)
        if after[0] != before[0]:
            raise TestFailure("the FAT changed on a refused write")
        if after[1] != before[1]:
            raise TestFailure("the looping file's data changed on a refused write")
        out = vm.command("echo still here")
        if "still here" not in out:
            raise TestFailure("the shell did not answer:\n%s" % out[-500:])
    ctx.note("looping directories are listed once; damaged files are refused, nothing written")
