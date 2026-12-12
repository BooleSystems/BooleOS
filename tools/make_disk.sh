#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
# Creates build/disk.img: 32 MB FAT16 with readme.txt at the root.
# Usage: make_disk.sh <disk.img> [fat16|fat32|fat32-big]
#   fat16      32 MB FAT16 (the default, what `make` and `make test` use)
#   fat32      64 MB FAT32, 512-byte clusters (Phase 32)
#   fat32-big  3 GB FAT32, 4 KB clusters, a sparse file (Phase 32: a volume
#              past FAT16's 2 GB; it takes a few MB on the host)
set -e

IMG="$1"
if [ -z "$IMG" ]; then
    echo "usage: make_disk.sh <img>" >&2
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
README="$SCRIPT_DIR/readme.txt"

KIND="${2:-fat16}"

case "$KIND" in
fat16)
# 32 MB = 65536 sectors of 512 bytes
dd if=/dev/zero of="$IMG" bs=512 count=65536 status=none

# Format as FAT16. -R 8 reserves 8 sectors before the first FAT (sector 0 is
# the boot sector): sectors 1..7 belong to no filesystem structure. The kernel
# keeps its boot config in sector 1 (kernel/bootcfg.c), outside FAT16, so it
# stays readable when the filesystem itself is what is broken. The value is
# explicit because mkfs.vfat's default varies by version.
mkfs.vfat -F 16 -R 8 -n BOOLEOS "$IMG" >/dev/null
SIZE="32MB"
;;
fat32)
# 64 MB, one sector per cluster: about 130000 clusters, past the 65525 that
# makes a volume FAT32 (the cluster count decides the type, not the label).
# -R 32 keeps sector 1 (the boot config) and the FSInfo/backup boot sectors
# mkfs.vfat puts at 1 and 6 apart: -i is not it, see below.
rm -f "$IMG"
truncate -s 64M "$IMG"
mkfs.vfat -F 32 -s 1 -R 32 -n BOOLEOS "$IMG" >/dev/null
SIZE="64MB"
;;
fat32-big)
rm -f "$IMG"
truncate -s 3G "$IMG"
mkfs.vfat -F 32 -s 8 -R 32 -n BOOLEOS "$IMG" >/dev/null
SIZE="3GB"
;;
blank)
# Phase 32-B: the installer's target, 64 MB of zeros (no partition table,
# no file system, so no readme either).
rm -f "$IMG"
truncate -s 64M "$IMG"
echo "  disk: 64MB blank → $IMG"
exit 0
;;
fat32-mbr)
# Phase 32-B: a partitioned disk, as the installer makes one. An MBR with
# one FAT32 partition (type 0x0C) from LBA 2048 to the end, no boot code;
# the FAT volume starts at that sector (kernel/fs/volume.c finds it).
rm -f "$IMG"
truncate -s 64M "$IMG"
python3 - "$IMG" <<'PY'
import struct, sys
total = 64 * 1024 * 1024 // 512
start = 2048
entry = struct.pack("<B3sB3sII", 0, b"\xfe\xff\xff", 0x0C, b"\xfe\xff\xff", start, total - start)
mbr = bytearray(512)
mbr[446:462] = entry
mbr[510:512] = b"\x55\xaa"
with open(sys.argv[1], "r+b") as f:
    f.write(mbr)
PY
mkfs.vfat --offset=2048 -F 32 -s 1 -R 32 -n BOOLEOS "$IMG" $(( (131072 - 2048) / 2 )) >/dev/null
SIZE="64MB"
IMG_AT="$IMG@@1M"
;;
*)
echo "make_disk.sh: unknown kind $KIND (fat16, fat32, fat32-big, fat32-mbr, blank)" >&2
exit 1
;;
esac

# Copy readme.txt to the root of the disk
if [ -f "$README" ]; then
    mcopy -i "${IMG_AT:-$IMG}" "$README" "::/readme.txt"
fi

echo "  disk: $SIZE $KIND → $IMG"
