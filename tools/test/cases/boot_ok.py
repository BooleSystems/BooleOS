# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Boot to the shell prompt with no error, no panic, no crash screen, and
the e1000 driver's boot line present (the ARP boot self-test is gone since
24-C; ping is checked by the net_* cases). Whether the disk was found is
boot_flake's job (known intermittent "no disk", docs/TODO.md); here it is
only reported."""

from qemu_driver import Vm, boot_to_shell, TestFailure

ORDER = 1
COST = 4   # seconds on CI, for run.py --shard


def run(ctx):
    with Vm(ctx.name) as vm:
        boot_to_shell(vm, require_disk=False)
        log = vm.serial()
        if "[FAT16] Initializing... OK" not in log:
            ctx.note("this boot found no disk (known intermittent, see boot_flake)")
        bad = [l for l in log.splitlines() if "ERROR" in l or "PANIC" in l]
        if bad:
            raise TestFailure("error line on serial: %r" % bad[0])
        red = vm.red_cells()
        if red:
            raise TestFailure("%d red-background cells on screen (crash handler?)" % red)
        if "ERROR" in vm.screen_text() or "PANIC" in vm.last_screen:
            raise TestFailure("error text on screen")
        for want in ("[NET] e1000: MAC 52:54:00:12:34:56, link up",):
            if want not in log:
                raise TestFailure("missing boot line: %r" % want)
