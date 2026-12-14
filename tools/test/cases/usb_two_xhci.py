# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Two xHCI controllers, the USB keyboard and mouse behind the second (0.35).

A laptop with Thunderbolt has an xHCI next to the Thunderbolt controller,
first in bus order, and the chipset's, where the USB-A ports usually are. Up
to 0.34.0 the driver took only the first, so a mouse on the chipset's ports
was never seen. Here the first controller has nothing on it: the driver must
say so, release it, bring up the second and use its keyboard and mouse."""

import re

from qemu_driver import booted_vm, TestFailure, USB

ORDER = 6
COST = 8   # seconds on CI, for run.py --shard


def run(ctx):
    with booted_vm(ctx, usb="two") as vm:
        log = vm.serial()
        usb_lines = "\n".join(l for l in log.splitlines() if "[USB]" in l)
        skipped = re.search(r"\[USB\] xHCI ([0-9A-F]{2}:[0-9A-F]{2}\.\d): no keyboard or mouse, "
                            r"trying the next controller", log)
        if not skipped:
            raise TestFailure("the empty first controller was not reported and skipped:\n%s" % usb_lines)
        ups = re.findall(r"\[USB\] xHCI 1b36:000d at 0x[0-9a-f]+, \d+ ports", log)
        if len(ups) != 2:
            raise TestFailure("expected both controllers brought up, one after the other:\n%s" % usb_lines)
        kb = re.search(r"\[USB\] slot \d+ port \d+: 0627:0001 HID keyboard, active", log)
        ms = re.search(r"\[USB\] slot \d+ port \d+: 0627:0001 HID mouse, active", log)
        if not kb or not ms:
            raise TestFailure("keyboard or mouse behind the second controller not enumerated:\n%s"
                              % usb_lines)
        # the console line (the serial port gets a copy of it)
        if not re.search(r"\[USB\] xHCI [0-9A-F]{2}:[0-9A-F]{2}\.\d: up, devices: 2", log):
            raise TestFailure("the boot log does not say which controller came up with 2 devices")

        out = vm.command("lsusb")
        if "keyboard" not in out or "mouse" not in out:
            raise TestFailure("lsusb does not list both devices: %r" % out)
        out = vm.command_on(USB, "echo UsbTwoTyped")
        if "UsbTwoTyped" not in out.replace("echo UsbTwoTyped", ""):
            raise TestFailure("command typed on the USB keyboard of the second controller: %r" % out)
        ctx.note("first controller %s skipped; keyboard and mouse work on the second" % skipped.group(1))
