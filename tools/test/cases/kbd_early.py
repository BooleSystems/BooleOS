# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""0.30: a key that arrives while the kernel boots does not kill the keyboard.

The bug (found on the site's "Try BooleOS" page, real for PCs too): Enter
picks a GRUB entry and is released while the kernel sets up its interrupts.
The byte of that key waits in the PS/2 controller, and the PIC's reset drops
the IRQ1 edge it raised. The controller raises IRQ1 again only after that
byte is read, so nothing ever reads it and the keyboard is silent until a
reboot. keyboard_init() now reads such leftover bytes (and reports them on
the boot screen), and the IRQ1 handler ignores an interrupt with nothing to
read.

How the case makes that moment exact. QEMU's gdb stub stops the CPU at
arch_interrupts_init, before the PIC is reset. A key sent through QMP while
the CPU is stopped is thrown away by QEMU, so the byte is put in the
controller from the guest instead: a 10-byte stub written over the start of
arch_interrupts_init sends the controller's "write keyboard output buffer"
command (0xD2) with the make code of X, as if the key had just been pressed,
then spins on a jump to itself. Once the CPU reaches that jump, the original
bytes and every register are put back and the kernel runs on as if nothing
happened, with a byte waiting in the controller.

QEMU's PIC re-arms IRQ1 on the next key, so in QEMU an old kernel gets its
keyboard back at the next press (reading the stale X first); v86 and real
PCs stay silent. So the case checks the drain itself:

1. The kernel reports at least one dropped byte ("[KB] N byte(s) left in
   the controller from before the kernel, dropped"). An old kernel prints
   no such line, and the case fails there.
2. The shell prompt comes up (text mode entry, no key needed to reach it).
3. "echo kbok" typed afterwards prints "kbok": typing works, and the early
   X was not typed (it would make the command "xecho", unknown)."""

from qemu_driver import Vm, TestFailure, Timeout, grub_boot, elf_symbols

ORDER = 4
COST = 15   # seconds on CI, for run.py --shard

STOP_AT = "arch_interrupts_init"
MAKE_X = 0x2D   # set-1 make code of X
STUB = bytes([
    0xB0, 0xD2,        # mov al, 0xD2   ; i8042: write keyboard output buffer
    0xE6, 0x64,        # out 0x64, al
    0xB0, MAKE_X,      # mov al, 0x2D
    0xE6, 0x60,        # out 0x60, al   ; the byte, as if from the keyboard
    0xEB, 0xFE,        # jmp $          ; the stub's end, a breakpoint here
])
SPIN = len(STUB) - 2
DROPPED_RE = r"\[KB\]\s+(\d+) byte\(s\) left in the controller from before the kernel, dropped"


def stop_in_kernel(vm, gdb, addr):
    """Run until the CPU stops at addr with the kernel started. GRUB runs
    code at the same low addresses before it loads the kernel, so a stop
    counts only once the kernel's [IDT] line is on serial."""
    for _ in range(20):
        gdb.wait_stop(60)
        pc = gdb.pc()
        if pc == addr and "[IDT]" in vm.serial():
            return
        if pc == addr:
            gdb.step_over(addr)   # GRUB's code at that address, not the kernel's
        gdb.cont()
    raise TestFailure("the CPU never stopped at %s in the kernel" % STOP_AT)


def put_byte_in_controller(gdb, addr):
    regs = gdb.regs()
    orig = gdb.read_mem(addr, len(STUB))
    gdb.delete_hbreak(addr)
    gdb.write_mem(addr, STUB)
    gdb.hbreak(addr + SPIN)
    gdb.cont()
    gdb.wait_stop(10)
    pc = gdb.pc()
    if pc != addr + SPIN:
        raise TestFailure("the stub stopped at %#x, not at its end %#x" % (pc, addr + SPIN))
    gdb.delete_hbreak(addr + SPIN)
    gdb.write_mem(addr, orig)
    if gdb.read_mem(addr, len(STUB)) != orig:
        raise TestFailure("could not put back the bytes of %s" % STOP_AT)
    gdb.set_regs(regs)
    if gdb.pc() != addr:
        raise TestFailure("EIP not put back at %s" % STOP_AT)


def run(ctx):
    addr = elf_symbols().get(STOP_AT)
    if addr is None:
        raise TestFailure("no %s symbol in the kernel ELF" % STOP_AT)
    with Vm(ctx.name, gdb=True) as vm:
        gdb = vm.gdb_stub()
        gdb.hbreak(addr)
        gdb.cont()
        grub_boot(vm, r"\(text mode\)")
        stop_in_kernel(vm, gdb, addr)
        put_byte_in_controller(gdb, addr)
        gdb.detach()

        try:
            m = vm.wait_serial(DROPPED_RE, 30)
        except Timeout:
            raise TestFailure("no \"[KB] ... dropped\" line: the byte put in the PS/2 "
                              "controller before the PIC reset was left there")
        if int(m.group(1)) < 1:
            raise TestFailure("the kernel reports %s dropped bytes" % m.group(1))
        vm.wait_serial(r"Shell started!", 60)
        vm.wait_prompt(15)
        try:
            out = vm.command("echo kbok", timeout=15)
        except Timeout:
            raise TestFailure("the keyboard is dead after a key pressed during the boot: "
                              "\"echo kbok\" never echoed (serial tail %r)" % vm.serial()[-200:])
        if out.strip() != "kbok":
            raise TestFailure("\"echo kbok\" printed %r, not kbok" % out)
        ctx.note("stopped at %s (%#x), X put in the controller there; %s byte(s) dropped"
                 % (STOP_AT, addr, m.group(1)))
