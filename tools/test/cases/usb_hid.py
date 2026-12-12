# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 26: USB keyboard and mouse through the xHCI driver, and the Deflection
input queue they share with the PS/2 keyboard.

The VM gets QEMU's xHCI controller with a USB keyboard and a USB mouse. The
USB keyboard is bound to the VGA console, so keys sent to that console reach
only the USB keyboard, while send-key keeps reaching only the PS/2 one.

1. Boot: serial shows the controller and both devices enumerated and active.
2. `lsusb` lists a keyboard and a mouse.
3. A whole shell command typed on the USB keyboard runs, Shift included.
4. `inputmon` shows the USB key with the USB device id and a PS/2 key with
   device id 1, the same key code from both.
5. A held USB key repeats (host-side repeat: the device only reports changes).
6. Mouse movement and a left click arrive as move and button events.
7. Esc on the USB keyboard ends inputmon, and none of the keys it read leak
   into the shell afterwards."""

import re
import time

from qemu_driver import booted_vm, TestFailure, USB

ORDER = 6
COST = 7   # seconds on CI, for run.py --shard

KEY_A = 1
KEY_X = 24


def events(text):
    return re.findall(r"ev (\w+) (?:code=(-?\d+)|dx=(-?\d+) dy=(-?\d+)) dev=(\d+) mods=(\d+)", text)


def run(ctx):
    with booted_vm(ctx, usb=True) as vm:
        log = vm.serial()
        if not re.search(r"\[USB\] xHCI 1b36:000d at 0x[0-9a-f]+, \d+ ports", log):
            raise TestFailure("no xHCI controller line on serial")
        kb = re.search(r"\[USB\] slot (\d+) port \d+: 0627:0001 HID keyboard, active", log)
        ms = re.search(r"\[USB\] slot (\d+) port \d+: 0627:0001 HID mouse, active", log)
        if not kb or not ms:
            raise TestFailure("USB keyboard or mouse not enumerated:\n%s" %
                              "\n".join(l for l in log.splitlines() if "[USB]" in l))
        kb_dev = 16 + int(kb.group(1))
        ms_dev = 16 + int(ms.group(1))
        ctx.note("enumerated: keyboard dev %d, mouse dev %d" % (kb_dev, ms_dev))

        out = vm.command("lsusb")
        if "keyboard" not in out or "mouse" not in out:
            raise TestFailure("lsusb does not list both devices: %r" % out)

        out = vm.command_on(USB, "echo UsbTyped")
        if "UsbTyped" not in out.replace("echo UsbTyped", ""):
            raise TestFailure("command typed on the USB keyboard: %r" % out)
        ctx.note("shell command typed on the USB keyboard, with Shift")

        vm.type_line("inputmon")
        vm.wait_serial(r"inputmon: printing input events", 10)
        start = vm.cursor
        vm.press("a", device=USB)
        vm.wait_serial(r"ev key_up code=%d dev=%d" % (KEY_A, kb_dev), 5)
        vm.press("a")
        vm.wait_serial(r"ev key_up code=%d dev=1 " % KEY_A, 5)

        vm.key_events(USB, ["x"], True)
        time.sleep(0.8)
        vm.key_events(USB, ["x"], False)
        vm.wait_serial(r"ev key_up code=%d dev=%d" % (KEY_X, kb_dev), 5)

        vm.mouse_move(10, 5)
        vm.wait_serial(r"ev move dx=-?\d+ dy=-?\d+ dev=%d" % ms_dev, 5)
        vm.mouse_button("left", True)
        vm.mouse_button("left", False)
        vm.wait_serial(r"ev button_up code=1 dev=%d" % ms_dev, 5)

        vm.press("esc", device=USB)
        vm.wait_serial(r"inputmon: done", 5)
        vm.wait_prompt(10)
        evs = events(vm.serial()[start:])

        downs_x = [e for e in evs if e[0] == "key_down" and e[1] == str(KEY_X)]
        if len(downs_x) < 3:
            raise TestFailure("held USB key: %d key_down events in 0.8 s, want repeat (>= 3)"
                              % len(downs_x))
        ctx.note("held key: %d key_down events in 0.8 s" % len(downs_x))
        dx = sum(int(e[2]) for e in evs if e[0] == "move" and e[4] == str(ms_dev))
        dy = sum(int(e[3]) for e in evs if e[0] == "move" and e[4] == str(ms_dev))
        if dx != 10 or dy != 5:
            raise TestFailure("mouse moved (%d, %d), want (10, 5)" % (dx, dy))

        out = vm.command("echo after")
        if not re.search(r"^after\s*$", out.replace("echo after", "").strip(), re.M):
            raise TestFailure("keys read by inputmon leaked into the shell: %r" % out)
