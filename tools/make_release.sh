#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
# booleos/tools/make_release.sh
# Builds the release zip (docs/testing.md, "Release gate"):
#   booleos-X.Y.Z.zip = booleos.iso (the one in BUILD_DIR, built from this
#   tree) + a CLEAN blank disk.img (tools/make_disk.sh, never a build/disk.img
#   that selftest or `make inject` used) + README.txt (tools/release_readme.txt
#   with the title filled in).
# Usage: make_release.sh <build_dir> <out_dir>
# X.Y.Z comes from kernel/version.h, the title from the newest `## [X.Y.Z]`
# heading of CHANGELOG.md. Prints the path of the zip on the last line.
set -euo pipefail

BUILD_DIR="${1:?usage: make_release.sh <build_dir> <out_dir>}"
OUT_DIR="${2:?usage: make_release.sh <build_dir> <out_dir>}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

VERSION="$(sed -n 's/^#define BOOLEOS_VERSION *"\(.*\)"/\1/p' "$ROOT/kernel/version.h")"
case "$VERSION" in
    *-nightly) echo "make_release: version.h says $VERSION; a release has no -nightly suffix" >&2; exit 1 ;;
esac
# "## [0.24.2] - 2026-12-12 - Patch: known bugs fixed" -> "BooleOS 0.24.2 - Patch: known bugs fixed"
TITLE="$(sed -n "s/^## \[$VERSION\] - [0-9-]* - \(.*\)$/BooleOS $VERSION - \1/p" "$ROOT/CHANGELOG.md" | head -n 1)"
[ -n "$TITLE" ] || { echo "make_release: no '## [$VERSION] - <date> - <name>' heading in CHANGELOG.md" >&2; exit 1; }
[ -f "$BUILD_DIR/booleos.iso" ] || { echo "make_release: $BUILD_DIR/booleos.iso does not exist (build first)" >&2; exit 1; }

STAGE_DIR="$OUT_DIR/stage"
rm -rf "$OUT_DIR"
mkdir -p "$STAGE_DIR"
cp "$BUILD_DIR/booleos.iso" "$STAGE_DIR/booleos.iso"
bash "$ROOT/tools/make_disk.sh" "$STAGE_DIR/disk.img" >/dev/null
sed "s|@TITLE@|$TITLE|" "$ROOT/tools/release_readme.txt" > "$STAGE_DIR/README.txt"

ZIP="$OUT_DIR/booleos-$VERSION.zip"
(cd "$STAGE_DIR" && zip -q -X "$ZIP" booleos.iso disk.img README.txt)
echo "$ZIP"
