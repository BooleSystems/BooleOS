# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""0.31: the PS/2 mouse on the i8042's second port (kernel/drivers/ps2_mouse.c),
feeding Deflection like the USB mouse does. v86, which runs the site's Try It,
has only a PS/2 mouse, so this is the mouse most people see first.

The VM has no USB controller, so QMP pointer events reach QEMU's PS/2 mouse.

1. Boot: the boot log says "PS/2 mouse... OK".
2. `inputmon` reports a mouse move with device id 2 whose deltas add up to
   what was sent (Y down is positive, as for USB), and a left click as a
   button down and up with code 1 and device id 2.
3. A right click arrives as code 2: the three button bits are read in order.
4. While the mouse moves, PS/2 keys still arrive (the keyboard's IRQ 1 must
   not take mouse bytes, and the mouse's IRQ 12 must not take key bytes).
5. Esc ends inputmon and nothing leaks into the shell."""

import re

from qemu_driver import booted_vm, TestFailure

ORDER = 6
COST = 6   # seconds on CI, for run.py --shard

KEY_A = 1
DEV = 2


def events(text):
    return re.findall(r"ev (\w+) (?:code=(-?\d+)|dx=(-?\d+) dy=(-?\d+)) dev=(\d+) mods=(\d+)", text)


def run(ctx):
    with booted_vm(ctx) as vm:
        log = vm.serial()
        if not re.search(r"PS/2 mouse\.\.\. OK", log):
            line = [l for l in log.splitlines() if "PS/2 mouse" in l]
            raise TestFailure("no 'PS/2 mouse... OK' at boot: %r" % line)

        vm.type_line("inputmon")
        vm.wait_serial(r"inputmon: printing input events", 10)
        start = vm.cursor

        # A key first: inputmon's first read empties the event queue (it drops
        # the Enter that started it), so a move sent before that read would
        # be dropped too. The key's event proves the read has happened. On a
        # slow host that first read can land between this key's down and up,
        # so its key_down may be dropped; only events after its key_up count.
        vm.press("a")
        vm.wait_serial(r"ev key_up code=%d dev=1 " % KEY_A, 5)
        vm.mouse_move(10, 5)
        vm.wait_serial(r"ev move dx=-?\d+ dy=-?\d+ dev=%d" % DEV, 5)
        vm.press("a")
        vm.mouse_move(-7, -3)
        vm.mouse_button("left", True)
        vm.mouse_button("left", False)
        vm.wait_serial(r"ev button_up code=1 dev=%d" % DEV, 5)
        vm.mouse_button("right", True)
        vm.mouse_button("right", False)
        vm.wait_serial(r"ev button_up code=2 dev=%d" % DEV, 5)

        vm.press("esc")
        vm.wait_serial(r"inputmon: done", 5)
        vm.wait_prompt(10)
        text = vm.serial()[start:]
        warm = re.search(r"ev key_up code=%d dev=1 [^\n]*\n" % KEY_A, text)
        evs = events(text[warm.end():])

        moves = [e for e in evs if e[0] == "move" and e[4] == str(DEV)]
        dx = sum(int(e[2]) for e in moves)
        dy = sum(int(e[3]) for e in moves)
        if (dx, dy) != (3, 2):
            raise TestFailure("mouse moved (%d, %d), want (3, 2) from (10, 5) then (-7, -3)"
                              % (dx, dy))
        ctx.note("moves add up to (3, 2) over %d events" % len(moves))
        for kind, code in (("button_down", "1"), ("button_up", "1"),
                           ("button_down", "2"), ("button_up", "2")):
            if not any(e[0] == kind and e[1] == code and e[4] == str(DEV) for e in evs):
                raise TestFailure("no %s code=%s dev=%d: %r" % (kind, code, DEV, evs))
        if any(e[4] == str(DEV) and e[0].startswith("key") for e in evs):
            raise TestFailure("a key event carries the mouse's device id: %r" % evs)
        keys_a = [e[0] for e in evs if e[0] in ("key_down", "key_up") and e[1] == str(KEY_A)]
        if keys_a != ["key_down", "key_up"]:
            raise TestFailure("key 'a' pressed during mouse traffic should give one down "
                              "and one up: %r" % keys_a)

        out = vm.command("echo after")
        if not re.search(r"^after\s*$", out.replace("echo after", "").strip(), re.M):
            raise TestFailure("events read by inputmon leaked into the shell: %r" % out)
