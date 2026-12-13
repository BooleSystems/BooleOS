# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""0.33: a spurious IRQ 7 or 15 does not crash the kernel.

The bug (found by the Bochs driver of Phase 33, real for PCs too): the 8259
PIC reports its lowest line, IRQ 7 on the master and IRQ 15 on the slave,
when a request goes away before the CPU acknowledges it. Before 0.33 the IDT
had gates only for the five lines with a driver (0, 1, 12, 14, 15), so a
spurious IRQ 7 hit an empty entry: #GP with error code 0x13B, kernel crash.
In Bochs that happened right after the PS/2 mouse came up. Now every PIC
line has a gate, and irq_handler() reads the PIC's in-service register: a
spurious 7 or 15 is counted in g_spurious_irqs and gets no EOI (a spurious
15 gets the master's EOI only).

How the case makes it happen. QEMU's PIC never raises a spurious interrupt,
so the CPU is made to take vectors 0x27 and 0x2F itself, which is what it
does on a spurious IRQ 7 or 15: the in-service bit is not set. With the
shell at its prompt, QEMU's gdb stub stops the CPU at syscall_handler
(the shell's next system call, after Enter), a 6-byte stub written there
runs `int 0x27; int 0x2f; jmp $`, and once the CPU reaches the jump the
original bytes and every register are put back. g_spurious_irqs must have
grown by 2, and the shell must still answer, with no crash banner. An old
kernel never reaches the jump."""

from qemu_driver import Vm, TestFailure, Timeout, grub_boot, elf_symbols

ORDER = 4
COST = 15   # seconds on CI, for run.py --shard

STOP_AT = "syscall_handler"
COUNTER = "g_spurious_irqs"
STUB = bytes([
    0xCD, 0x27,        # int 0x27   ; IRQ 7's vector, ISR bit not set
    0xCD, 0x2F,        # int 0x2f   ; IRQ 15's vector, ISR bit not set
    0xEB, 0xFE,        # jmp $      ; the stub's end, a breakpoint here
])
SPIN = len(STUB) - 2


def counter(gdb, addr):
    return int.from_bytes(gdb.read_mem(addr, 4), "little")


def run(ctx):
    syms = elf_symbols()
    addr, caddr = syms.get(STOP_AT), syms.get(COUNTER)
    if addr is None:
        raise TestFailure("no %s symbol in the kernel ELF" % STOP_AT)
    if caddr is None:
        raise TestFailure("no %s symbol in the kernel ELF (a kernel before 0.33 "
                          "has no spurious IRQ handling)" % COUNTER)
    with Vm(ctx.name, gdb=True) as vm:
        gdb = vm.gdb_stub()
        gdb.cont()                              # the VM starts stopped (-S)
        grub_boot(vm, r"\(text mode\)")
        vm.wait_serial(r"Shell started!", 60)
        vm.wait_prompt(15)

        gdb.sock.sendall(b"\x03")               # stop the CPU
        gdb.wait_stop(10)
        gdb.hbreak(addr)
        gdb.cont()
        vm.press("ret")   # read() returns only at Enter: the next system call
        try:
            gdb.wait_stop(20)
        except Timeout:
            raise TestFailure("the CPU never stopped at %s after Enter" % STOP_AT)
        if gdb.pc() != addr:
            raise TestFailure("stopped at %#x, not at %s (%#x)" % (gdb.pc(), STOP_AT, addr))

        before = counter(gdb, caddr)
        regs = gdb.regs()
        orig = gdb.read_mem(addr, len(STUB))
        gdb.delete_hbreak(addr)
        gdb.write_mem(addr, STUB)
        gdb.hbreak(addr + SPIN)
        gdb.cont()
        try:
            gdb.wait_stop(10)
        except Timeout:
            raise TestFailure("the kernel did not come back from int 0x27 / int 0x2f "
                              "(serial tail %r)" % vm.serial()[-300:])
        pc = gdb.pc()
        if pc != addr + SPIN and "KERNEL EXCEPTION" in vm.serial():
            raise TestFailure("int 0x27 / int 0x2f crashed the kernel (serial tail %r)"
                              % vm.serial()[-300:])
        if pc != addr + SPIN:
            raise TestFailure("the stub stopped at %#x, not at its end %#x" % (pc, addr + SPIN))
        after = counter(gdb, caddr)
        gdb.delete_hbreak(addr + SPIN)
        gdb.write_mem(addr, orig)
        if gdb.read_mem(addr, len(STUB)) != orig:
            raise TestFailure("could not put back the bytes of %s" % STOP_AT)
        gdb.set_regs(regs)
        gdb.detach()
        if after - before != 2:
            raise TestFailure("%s went from %d to %d, not up by 2" % (COUNTER, before, after))

        if "KERNEL EXCEPTION" in vm.serial():
            raise TestFailure("crash banner on serial after the spurious interrupts")
        try:
            out = vm.command("echo spurok", timeout=15)
        except Timeout:
            raise TestFailure("the shell does not answer after the spurious interrupts "
                              "(serial tail %r)" % vm.serial()[-200:])
        if out.strip() != "spurok":
            raise TestFailure("\"echo spurok\" printed %r" % out)
        if vm.red_cells():
            raise TestFailure("red cells on the screen (crash banner)")
        ctx.note("int 0x27 and int 0x2f taken at %s: %s %d -> %d, shell still answers"
                 % (STOP_AT, COUNTER, before, after))
