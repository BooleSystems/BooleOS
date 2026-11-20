"""`run selftest` in the shell: every test passes. The shell has no bare
`selftest` command; programs are started with `run <name>`, which does not
wait, so the summary line is the synchronization point."""

from qemu_driver import booted_vm, TestFailure

ORDER = 2
EXPECTED_TOTAL = 34   # docs/testing.md; bump when a selftest is added
# Wall-clock limit for the whole run. Under TCG it takes a few seconds when
# nothing is lost; ~143 s means the ATA lost-wakeup stall is back.
LIMIT_S = 60
XFAIL = ("docs/TODO.md: ATA lost wakeup, selftest takes ~143 s headless "
         "(steps of ~2.7 s) and sometimes never finishes")
XFAIL_FAST = False   # -icount hides the stall (make test-fast)


def run(ctx):
    with booted_vm(ctx) as vm:
        start = vm.cursor
        vm.type_line("run selftest")
        m = vm.wait_serial(r"Selftest: (\d+)/(\d+) passed", LIMIT_S)
        out = vm.serial()[start:m.end()]
        fails = [l for l in out.splitlines() if "[FAIL]" in l]
        passed, total = int(m.group(1)), int(m.group(2))
        ctx.note("Selftest: %d/%d passed" % (passed, total))
        if fails:
            raise TestFailure("%d FAIL line(s), first: %s" % (len(fails), fails[0].strip()))
        if passed != total or total != EXPECTED_TOTAL:
            raise TestFailure("Selftest: %d/%d, expected %d/%d"
                              % (passed, total, EXPECTED_TOTAL, EXPECTED_TOTAL))
