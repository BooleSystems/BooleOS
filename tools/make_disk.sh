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
*)
echo "make_disk.sh: unknown kind $KIND (fat16, fat32, fat32-big)" >&2
exit 1
;;
esac

# Copy readme.txt to the root of the disk
if [ -f "$README" ]; then
    mcopy -i "$IMG" "$README" "::/readme.txt"
fi

echo "  disk: $SIZE $KIND → $IMG"
