# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Every GRUB entry of the ISO boots under UEFI firmware (OVMF) to a screen
that shows something (0.35.0).

0.34.0 showed a black screen after GRUB on a real UEFI laptop: GRUB's
`set gfxpayload=text` has no VGA text mode to give under UEFI, so the text
mode and Safe Mode entries left the kernel writing to 0xB8000, which nothing
displays there (only GRUB's cursor stayed). The BIOS cases never saw it. Here
each entry is picked on the UEFI menu (read off the serial port, where OVMF
copies the firmware console), and the case checks that:

- the kernel got a framebuffer ("[FB]   Framebuffer" on serial, never
  "VGA text mode", which under UEFI is the black screen);
- the entry reached its own end point: Raster for the default entry, the
  shell for GUI debug and text mode, the Safe Mode menu for Safe Mode, the
  previous release's shell for that entry;
- QEMU's screen (a screendump, what a monitor would show) has text on it,
  not a black screen with a cursor.

On the Safe Mode entry the restricted shell (option 5) is opened too: it turns
paging on, after which the framebuffer is reached through a mapping. Writing
to the physical address there reset the machine (up to 1.0.0-rc.7).

A framebuffer above 4 GB (what UEFI firmware on newer laptops can hand out,
mapped with PSE-36 pages, docs/graphics.md) cannot be made in QEMU: its VGA
BAR is 32-bit. That path is checked only on real hardware."""

import os
import re

from qemu_driver import TestFailure, Vm, uefi_grub_boot, RASTER_AT_BOOT_RE

DRIVERS = ("qemu",)
ORDER = 49
COST = 45   # seconds on CI, for run.py --shard

# (title regex, what proves the entry booted, where to look for it)
ENTRIES = [
    (r"^BooleOS v[0-9][^ ]*$", RASTER_AT_BOOT_RE, "serial"),
    (r"\(GUI debug\)", r"Shell started!", "serial"),
    (r"\(text mode\)", r"Shell started!", "serial"),
    (r"\(Safe Mode\)", r"\*\*\* BooleOS SAFE MODE \*\*\*[\s\S]*Select an option", "screen"),
    (r"\(previous release\)", r"Shell started!", "serial"),
]

# A black screen with GRUB's cursor gave 4 non-black samples (one in every
# 7 pixels of 1024x768); the 80x25 console gives several thousand.
MIN_LIT = 1000


def _lit_samples(rgb):
    return sum(1 for k in range(0, len(rgb) - 3, 3 * 7) if rgb[k:k + 3] != b"\0\0\0")


def _boot_entry(ctx, title_re, done_re, where):
    sub = re.sub(r"[^a-z]+", "_", title_re.lower()).strip("_") or "default"
    with Vm(ctx.name, subdir=sub, uefi=True) as vm:
        title = uefi_grub_boot(vm, title_re)
        if where == "serial":
            vm.wait_serial(done_re, 60)
        else:
            vm.wait_screen(done_re, 60)
        log = vm.serial()
        if re.search(r"\[FB\]\s+VGA text mode", log):
            raise TestFailure("%s: the kernel fell back to VGA text mode under UEFI "
                              "(a black screen on real hardware)" % title)
        if not re.search(r"\[FB\]\s+Framebuffer \d+x\d+", log):
            raise TestFailure("%s: no framebuffer line on serial" % title)
        shot = os.path.join(vm.dir, "screen.ppm")
        lit = _lit_samples(vm.screendump(shot)[2])
        if lit < MIN_LIT:
            raise TestFailure("%s: the screen is black under UEFI (%d lit samples, want >= %d; %s)"
                              % (title, lit, MIN_LIT, shot))
        if "Safe Mode" in title_re:
            vm.type_text("5")
            vm.wait_screen(r"safe>\s*$", 30)
            vm.type_text("ls")
            vm.press("ret")
            vm.wait_screen(r"(?i)readme\.txt[\s\S]*safe>\s*$", 10)
            after = _lit_samples(vm.screendump(shot)[2])
            if after < MIN_LIT:
                raise TestFailure("%s: the screen is black in the restricted shell "
                                  "(%d lit samples; %s)" % (title, after, shot))
        return title, lit


def run(ctx):
    booted = []
    for title_re, done_re, where in ENTRIES:
        try:
            title, lit = _boot_entry(ctx, title_re, done_re, where)
        except TestFailure as e:
            if "previous release" in title_re and "no UEFI GRUB entry" in str(e):
                ctx.note("no previous release entry in this build (no snapshot)")
                continue
            if "GUI debug" in title_re and "no UEFI GRUB entry" in str(e):
                ctx.note("no GUI debug entry (not a nightly build)")
                continue
            raise
        booted.append("%s (%d)" % (title, lit))
    ctx.note("UEFI: " + ", ".join(booted))
