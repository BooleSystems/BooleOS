# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""ata_wait_irq()'s safety net: with the ATA IRQ masked (IRQ14, bit 6 of the
slave PIC's IMR, written over QEMU's HMP `o` command, so every completion
IRQ is lost), a disk read must give up after ATA_IRQ_TIMEOUT_TICKS (5 s),
log "[ATA] IRQ timeout" on the serial port and return an error: the shell
gets its prompt back instead of hanging. With the IRQ unmasked again, the
same read works."""

import re

from qemu_driver import booted_vm, TestFailure

ORDER = 5
COST = 10   # seconds on CI, for run.py --shard


def pic(vm):
    return vm._qmp_cmd("human-monitor-command", **{"command-line": "info pic"})


def slave_imr(vm):
    m = re.search(r"pic1: irr=\w+ imr=(\w+)", pic(vm))
    if not m:
        raise TestFailure("cannot read the slave PIC IMR")
    return int(m.group(1), 16)


def run(ctx):
    with booted_vm(ctx) as vm:
        imr = slave_imr(vm)
        if imr & 0x40:
            raise TestFailure("IRQ14 already masked (IMR %02x)" % imr)
        vm._qmp_cmd("human-monitor-command", **{"command-line": "o /b 0xa1 0x%02x" % (imr | 0x40)})
        if not slave_imr(vm) & 0x40:
            raise TestFailure("could not mask IRQ14")
        vm.type_line("cat readme.txt")
        vm.wait_serial(r"\[ATA\] IRQ timeout: \w+ after \d+ ticks", 15)
        vm.wait_prompt(30)
        ctx.note("with IRQ14 masked: %s" % re.findall(r"\[ATA\] IRQ timeout: [^\n]*", vm.serial())[0])

        vm._qmp_cmd("human-monitor-command", **{"command-line": "o /b 0xa1 0x%02x" % imr})
        out = vm.command("cat readme.txt", timeout=30)
        if "[ATA] IRQ timeout" in out or len(out.strip()) < 10:
            raise TestFailure("read after unmasking failed: %r" % out)
