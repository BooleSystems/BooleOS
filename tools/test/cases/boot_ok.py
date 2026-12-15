# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Boot to the shell prompt with no error, no panic, no crash screen, and
the e1000 driver's boot line present (the ARP boot self-test is gone since
24-C; ping is checked by the net_* cases). Whether the disk was found is
boot_flake's job (known intermittent "no disk", docs/TODO.md); here it is
only reported.

Phase 31: the kernel prints "[BOOT] Kernel ready in N ms" before the
shell starts (ticks since the PIT started). This case checks the line is
there and notes it next to the host's wall time from the VM start to the
prompt. Both are information, never a pass or fail threshold: CI runs
QEMU without KVM, where guest time and host time differ.

Phase 33: the shell's banner has to be on the screen too, not only on the
serial port. On a VGA without VBE (Bochs' default here) GRUB's `vga`
module used to set a 640x480 16-color mode for the framebuffer request,
the kernel turned it down and wrote VGA text into a card that was not in
text mode: the serial port looked fine and the screen was black.

Phase 34: the ramfs module has to be above 4 MB, clear of the kernel's fixed
structures at 2 and 3 MB (arch/x86/boot/linker.ld); loaded under them, a
ramfs that grows past 2 MB is corrupted.

rc.1: the ramfs (near 7 MB with the shipped game file) is moved out of the
low 8 MB before the drivers start, or the e1000 finds no frames there for
its descriptor rings: when the module starts below 8 MB, the "moved" line
has to be there, and the e1000 line below proves the drivers got theirs."""

import re
import time

from qemu_driver import Vm, boot_to_shell, TestFailure

ORDER = 1
COST = 4   # seconds on CI, for run.py --shard


def run(ctx):
    t0 = time.monotonic()
    with Vm(ctx.name) as vm:
        boot_to_shell(vm, require_disk=False)
        wall = time.monotonic() - t0
        log = vm.serial()
        mod = re.search(r"\[BOOT\] ramfs module: (0x[0-9A-Fa-f]+)", log)
        if not mod or int(mod.group(1), 16) < 0x400000:
            raise TestFailure("the ramfs module is missing or below 4 MB: %s"
                              % (mod.group(0) if mod else "no [BOOT] line"))
        if int(mod.group(1), 16) < 0x800000:
            moved = re.search(r"\[BOOT\] ramfs module moved above 8 MB, to (0x[0-9A-Fa-f]+)", log)
            if not moved or int(moved.group(1), 16) < 0x800000:
                raise TestFailure("the ramfs module starts below 8 MB and was not moved "
                                  "above it (the drivers need that memory for DMA)")
        m = re.search(r"Kernel ready in (\d+) ms", log)
        if not m:
            raise TestFailure("missing boot line: 'Kernel ready in N ms'")
        ctx.note("kernel ready in %s ms (guest timer); host wall time to the prompt %.1f s"
                 % (m.group(1), wall))
        if not re.search(r"\[FAT(16|32)\] Initializing\.\.\. OK", log):
            ctx.note("this boot found no disk (known intermittent, see boot_flake)")
        bad = [l for l in log.splitlines() if "ERROR" in l or "PANIC" in l]
        if bad:
            raise TestFailure("error line on serial: %r" % bad[0])
        red = vm.red_cells()
        if red:
            raise TestFailure("%d red-background cells on screen (crash handler?)" % red)
        if "ERROR" in vm.screen_text() or "PANIC" in vm.last_screen:
            raise TestFailure("error text on screen")
        if "BooleOS shell" not in vm.last_screen:
            raise TestFailure("the shell's banner is on serial but not on the screen "
                              "(screen read from %s)" % getattr(vm, "screen_source", "?"))
        for want in ("[NET] e1000: MAC 52:54:00:12:34:56, link up",):
            if want not in log:
                raise TestFailure("missing boot line: %r" % want)
