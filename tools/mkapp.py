#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Makes an app directory (Phase 29, docs/compatibility.md "Apps with more
than one architecture").

    tools/mkapp.py OUT_DIR NAME VERSION ARCH=FILE.bapp [ARCH=FILE.bapp ...]

writes OUT_DIR/NAME.APP/ with one <ARCH>.BAPP per architecture (I686.BAPP for
32-bit x86, the only one today) and a MANIFEST:

    name=NAME
    version=VERSION
    arches=i686
    abi=0.29

`abi` is the lowest ABI note of the ELF files in it, read from the files
themselves (kernel/abi_note.h). The kernel reads none of the manifest; exec()
loads <ARCH>.BAPP for the machine it runs on and checks that file's own note.
NAME is the 8.3 base name, up to 8 characters A-Z, 0-9, '_' or '-'."""

import os
import re
import struct
import sys

ARCHES = ("i686",)          # the architectures BooleOS builds for today
# The ABI note libnos adds (kernel/abi_note.h): owner "BooleOS", type 2,
# one entry: key 1 (ABI), length 4, then major and minor as 16-bit numbers.
NOTE = struct.pack("<III", 8, 8, 2) + b"BooleOS\x00" + struct.pack("<HH", 1, 4)
# Programs built from 0.28 to 0.34: type 1, major and minor as 32-bit numbers.
OLD_NOTE = struct.pack("<III", 8, 8, 1) + b"BooleOS\x00"


def abi_of(path):
    data = open(path, "rb").read()
    if data[:4] != b"\x7fELF":
        sys.exit("%s: not an ELF file" % path)
    i = data.find(NOTE)
    if i >= 0:
        return struct.unpack_from("<HH", data, i + len(NOTE))
    i = data.find(OLD_NOTE)
    if i >= 0:
        return struct.unpack_from("<II", data, i + len(OLD_NOTE))
    sys.exit("%s: has no BooleOS ABI note (built before 0.28?)" % path)


def main(argv):
    if len(argv) < 5:
        sys.exit(__doc__)
    out, name, version = argv[1], argv[2].upper(), argv[3]
    if not re.fullmatch(r"[A-Z0-9_-]{1,8}", name):
        sys.exit("name must be 1-8 characters A-Z, 0-9, _ or -")
    if not re.fullmatch(r"[0-9A-Za-z.+-]{1,32}", version):
        sys.exit("version must be 1-32 characters 0-9, A-Z, a-z, . + or -")
    builds = []
    for spec in argv[4:]:
        arch, _, path = spec.partition("=")
        if arch not in ARCHES or not path:
            sys.exit("%r: expected ARCH=FILE with ARCH one of %s" % (spec, ", ".join(ARCHES)))
        builds.append((arch, path, abi_of(path)))
    if len({a for a, _, _ in builds}) != len(builds):
        sys.exit("an architecture is given twice")
    app = os.path.join(out, name + ".APP")
    os.makedirs(app, exist_ok=True)
    for arch, path, _ in builds:
        with open(path, "rb") as src, open(os.path.join(app, arch.upper() + ".BAPP"), "wb") as dst:
            dst.write(src.read())
    lowest = min(abi for _, _, abi in builds)
    with open(os.path.join(app, "MANIFEST"), "w", encoding="ascii", newline="\n") as f:
        f.write("name=%s\nversion=%s\narches=%s\nabi=%d.%d\n"
                % (name, version, ",".join(a for a, _, _ in builds), lowest[0], lowest[1]))
    print(app)


if __name__ == "__main__":
    main(sys.argv)
