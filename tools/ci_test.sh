#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
# booleos/tools/ci_test.sh
# Runs `make test` (or, with STAGE=stable, the release gate `make test-stable`)
# inside the cross-compiler image of docs/setup.md
# (randomdude/gcc-cross-i686-elf, Debian 12, already has i686-elf-gcc).
# Used by .github/workflows/test.yml; run it by hand the same way:
#   docker run --rm -v "$PWD":/booleos:z -w /booleos \
#       randomdude/gcc-cross-i686-elf bash tools/ci_test.sh
# Installs the rest of the build and test dependencies, then runs the
# faithful harness (TCG, no KVM needed). Artifacts: build-test/test/.
# DRIVER=bochs runs the same cases on Bochs (Phase 33, make test-bochs);
# its artifacts are in build-test/test-bochs/.
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive

apt-get update -q
apt-get install -y -q --no-install-recommends \
    make nasm grub-pc-bin grub-efi-amd64-bin grub-common xorriso mtools dosfstools \
    qemu-system-x86 ovmf zip unzip python3
if [ "${DRIVER:-qemu}" = "bochs" ]; then
    # Bochs with its debugger and RFB display, Bochs' VGA BIOS and SeaBIOS
    # (tools/test/bochs_driver.py says why SeaBIOS).
    apt-get install -y -q --no-install-recommends bochs bochsbios vgabios seabios
fi

# tools/Makefile calls the Fedora name; Debian ships grub-mkrescue.
if ! command -v grub2-mkrescue >/dev/null 2>&1; then
    ln -s "$(command -v grub-mkrescue)" /usr/local/bin/grub2-mkrescue
fi

cd "$(dirname "$0")"
# The release gate (docs/testing.md, "Release gate") needs the BIOS+UEFI ISO,
# OVMF, zip, and `-machine pc` under qemu-system-x86_64 for the UEFI case.
if [ "${STAGE:-current}" = "stable" ]; then
    make test-stable ${CASE:+CASE=$CASE} ${RUNS:+RUNS=$RUNS} ${DRIVER:+DRIVER=$DRIVER}
else
    make test ${CASE:+CASE=$CASE} ${RUNS:+RUNS=$RUNS} ${SHARD:+SHARD=$SHARD} ${DRIVER:+DRIVER=$DRIVER}
fi
