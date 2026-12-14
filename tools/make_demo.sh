#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
# The demo for the site's "Try It" (ROADMAP, v1.0.0-rc.1): a BooleOS ISO and
# a separate disk with the whole Freedoom, Phase 1 and Phase 2, censored.
#
# Usage: make_demo.sh <freedoom-0.13.0 dir> <out dir>
#
# Writes to <out dir>:
#   booleos-demo.iso   BooleOS without the cut-down WAD in the boot image
#                      (the disk has the whole game under the same name, and
#                      the boot image's file would come first)
#   freedoom-disk.img  80 MB FAT32: freedoom1.wad and freedoom2.wad, censored
#                      by tools/freedoom/censor_wad.py, freedoom-license.txt
#   parts/             freedoom-disk.img cut in 1 MB files, named the way
#                      v86 asks for them with use_parts and fixed_chunk_size
#                      (freedoom-disk-0-1048576.img, ...), for a site that
#                      cannot answer HTTP range requests
#   SHA256SUMS
#
# The page boots the ISO as a CD and gives the disk as the first hard disk;
# v86 can read the disk in parts as they are needed (docs/demo.md). Raster's
# DOOM tile then offers both WADs. The release ISO is not this one.
set -e

FD="$1"
OUT="$2"
if [ -z "$FD" ] || [ -z "$OUT" ] || [ ! -f "$FD/freedoom1.wad" ] || [ ! -f "$FD/freedoom2.wad" ]; then
    echo "usage: make_demo.sh <freedoom dir with freedoom1.wad and freedoom2.wad> <out dir>" >&2
    exit 1
fi
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
TMP="$(mktemp -d)"
trap 'rm -r "$TMP"' EXIT

# BooleOS: a build of its own, so the release build is not touched.
make -C "$ROOT/tools" all BUILD="$OUT/build" NO_FREEDOOM=1
cp "$OUT/build/booleos.iso" "$OUT/booleos-demo.iso"

# The game, censored.
python3 "$ROOT/tools/freedoom/censor_wad.py" "$FD/freedoom1.wad" "$TMP/freedoom1.wad"
python3 "$ROOT/tools/freedoom/censor_wad.py" "$FD/freedoom2.wad" "$TMP/freedoom2.wad"
{
    cat <<'TXT'
Freedoom (BooleOS demo disk)
============================

freedoom1.wad and freedoom2.wad on this disk are MODIFIED versions of
Freedoom 0.13.0 Phase 1 and Phase 2 (https://freedoom.github.io):
censored (no blood, remains, corpses or gore decorations; deaths fade
out in a blue fog). They are not the Freedoom project's release; get the
real game from the Freedoom site. How they were made:
tools/freedoom/README.md in the BooleOS source.

TXT
    sed -n '/^Freedoom.s licence follows\./,$p' "$ROOT/tools/freedoom/freedoom-license.txt"
} > "$TMP/freedoom-license.txt"
grep -q "Redistribution and use" "$TMP/freedoom-license.txt"

# 80 MB FAT32, one sector per cluster (as make_disk.sh's fat32): the two
# WADs are 57 MB. Sector 1 stays free for the kernel's boot config.
IMG="$OUT/freedoom-disk.img"
rm -f "$IMG"
truncate -s 80M "$IMG"
mkfs.vfat -F 32 -s 1 -R 32 -n FREEDOOM "$IMG" >/dev/null
for f in freedoom1.wad freedoom2.wad freedoom-license.txt; do
    mcopy -i "$IMG" "$TMP/$f" "::/$f"
done

# The disk in 1 MB parts: the page downloads only the parts BooleOS reads.
rm -rf "$OUT/parts"
mkdir "$OUT/parts"
python3 - "$IMG" "$OUT/parts" <<'PY'
import os, sys
img, out = sys.argv[1], sys.argv[2]
chunk = 1048576
size = os.path.getsize(img)
assert size % chunk == 0, "the disk must be a whole number of parts"
with open(img, "rb") as f:
    for start in range(0, size, chunk):
        with open(os.path.join(out, "freedoom-disk-%d-%d.img" % (start, start + chunk)), "wb") as p:
            p.write(f.read(chunk))
PY

(cd "$OUT" && sha256sum booleos-demo.iso freedoom-disk.img > SHA256SUMS)
echo "  demo: $OUT/booleos-demo.iso + $OUT/freedoom-disk.img"
