# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""`run selftest` in the shell: every test passes. The shell has no bare
`selftest` command; programs are started with `run <name>`, which does not
wait, so the summary line is the synchronization point.

With RUNS=N it boots N fresh VMs and runs the selftest once in each, to hunt
rare stalls. A run is SLOW when it takes more than SLOW_FACTOR x the median
of the runs before it (FIRST_SLOW_S until MIN_SAMPLES runs exist), or never
finishes within LIMIT_S. The moment a run crosses that line, while the VM is
still stuck, the harness saves the state (HMP info status/registers/pic,
ticks, ATA wait globals, process table) to <case dir>/slow_<n>/state.txt,
then keeps waiting up to LIMIT_S and saves serial.log, screen.txt, the
[ATA] IRQ timeout lines and timeline.txt (arrival time of each serial line,
50 ms resolution) there too. summary.txt has the time distribution."""

import os
import re
import shutil
import statistics
import time

from qemu_driver import booted_vm, full_marker_file, TestFailure, Timeout, TEST_DIR

ORDER = 2
COST = 16   # seconds on CI, for run.py --shard
EXPECTED_TOTAL = 49   # docs/testing.md; bump when a selftest is added
# Test 40 waits 50 ticks (500 ms at 100 Hz) between these two lines; the host
# clock must see 0.3 to 3 s between them. Loose on purpose (TCG, a busy host,
# 50 ms polling): it catches a timer programmed at the wrong rate, not jitter.
TIMER_START_RE = r"timer: waiting 50 ticks"
TIMER_END_RE = r"timer: 50 ticks done"
TIMER_MIN_S, TIMER_MAX_S = 0.3, 3.0
# Wall-clock limit for one run. Under plain TCG it took ~6 s up to 0.26.0 and
# ~25 s since 0.27.0 (the disk-full test writes ~2 MB twice through ATA PIO);
# the idle-loop lost wakeup (fixed, docs/scheduler.md "Idle loop") made it
# ~120 s.
LIMIT_S = 120
SLOW_FACTOR = 2.0
MIN_SAMPLES = 5
FIRST_SLOW_S = 50.0   # 2 x the ~25 s measured, until there is a median

SUMMARY_RE = r"Selftest: (\d+)/(\d+) passed"
ATA_TIMEOUT_RE = r"\[ATA\] IRQ timeout[^\n]*|\[ATA\] channel reset[^\n]*"


def one_run(ctx, n, threshold, base, runs_note=None):
    """Returns (seconds or None, problems, slow_dir or None)."""
    problems = []
    slow_dir = None
    # FULLTEST.OK lets test 41 fill this VM's throwaway disk copy
    with booted_vm(ctx, subdir="run", disk_files=[(full_marker_file(), "FULLTEST.OK")]) as vm:
        start = vm.cursor
        vm.type_line("run selftest")
        t0 = time.monotonic()
        m = None
        try:
            m = vm.wait_serial(SUMMARY_RE, threshold)
        except Timeout:
            # Slow: dump now, while it is still stuck, then wait for the rest.
            slow_dir = os.path.join(base, "slow_%d" % n)
            vm.dump_state(slow_dir)
            with open(os.path.join(slow_dir, "dumped_at.txt"), "w") as f:
                f.write("state dumped %.1f s after Enter (threshold %.1f s)\n"
                        % (time.monotonic() - t0, threshold))
            try:
                m = vm.wait_serial(SUMMARY_RE, max(0.1, LIMIT_S - (time.monotonic() - t0)))
            except Timeout:
                problems.append("no summary within %d s" % LIMIT_S)
                vm.dump_state(os.path.join(slow_dir, "at_limit"))
        dt = time.monotonic() - t0 if m else None
        out = vm.serial()[start:]
        if m:
            vm.track()
            t_start = [t for t, l in vm.timeline if re.search(TIMER_START_RE, l)]
            t_end = [t for t, l in vm.timeline if re.search(TIMER_END_RE, l)]
            if not t_start or not t_end:
                problems.append("timer test lines missing from the serial log")
            else:
                waited = t_end[-1] - t_start[-1]
                if not TIMER_MIN_S <= waited <= TIMER_MAX_S:
                    problems.append("50-tick wait took %.2f s by the host clock, want %.1f-%.1f s"
                                    % (waited, TIMER_MIN_S, TIMER_MAX_S))
                elif runs_note is not None:
                    runs_note.append(waited)
        # test 44: three children fault in ring 3, each ends alone with one line
        faults = re.findall(r"\[FAULT\] stopped selftest \(pid \d+\): ", out)
        if m and len(faults) != 3:
            problems.append("%d '[FAULT] stopped selftest' lines, expected 3 (test 44)" % len(faults))
        if "KERNEL EXCEPTION" in out.upper() or "Restarting into Safe Mode" in out:
            problems.append("the crash path ran during the selftest")
        fails = [l.strip() for l in out.splitlines() if "[FAIL]" in l]
        if fails:
            problems.append("%d FAIL line(s), first: %s" % (len(fails), fails[0]))
        if m:
            passed, total = int(m.group(1)), int(m.group(2))
            if passed != total or total != EXPECTED_TOTAL:
                problems.append("Selftest: %d/%d, expected %d/%d"
                                % (passed, total, EXPECTED_TOTAL, EXPECTED_TOTAL))
        if slow_dir:
            vm.screen_text_safe()
            with open(os.path.join(slow_dir, "serial.log"), "w", encoding="latin-1") as f:
                f.write(vm.serial())
            with open(os.path.join(slow_dir, "screen.txt"), "w") as f:
                f.write((vm.last_screen or "") + "\n")
            # time of arrival of each serial line from the Enter on
            # (seconds since QEMU started, delta to the previous line)
            vm.write_timeline(os.path.join(slow_dir, "timeline.txt"), since=t0 - vm.t_start)
            ata = re.findall(ATA_TIMEOUT_RE, vm.serial())
            with open(os.path.join(slow_dir, "ata_timeouts.txt"), "w") as f:
                f.write("\n".join(ata) + ("\n" if ata else "(none)\n"))
            with open(os.path.join(slow_dir, "result.txt"), "w") as f:
                f.write("run %d: %s; problems: %s\n"
                        % (n, "%.1f s" % dt if dt else "did not finish", problems or "none"))
        elif dt is not None and not os.path.exists(os.path.join(base, "baseline_timeline.txt")):
            # the first normal run: what a timeline.txt of a slow run is compared with
            vm.write_timeline(os.path.join(base, "baseline_timeline.txt"), since=t0 - vm.t_start)
    return dt, problems, slow_dir


def run(ctx):
    runs = ctx.runs or 1
    base = os.path.join(TEST_DIR, ctx.name)
    shutil.rmtree(base, ignore_errors=True)
    os.makedirs(base, exist_ok=True)
    times, bad, slow, timer_waits = [], [], [], []
    for n in range(1, runs + 1):
        if len(times) >= MIN_SAMPLES:
            threshold = SLOW_FACTOR * statistics.median(times)
        else:
            threshold = FIRST_SLOW_S
        threshold = min(threshold, LIMIT_S)
        dt, problems, slow_dir = one_run(ctx, n, threshold, base, timer_waits)
        if dt is not None:
            times.append(dt)
        if problems:
            bad.append((n, problems))
        if slow_dir:
            ata = open(os.path.join(slow_dir, "ata_timeouts.txt")).read().strip()
            slow.append((n, dt, ata))
            ctx.note("run %d SLOW: %s (threshold %.1f s), ATA timeouts: %s"
                     % (n, "%.1f s" % dt if dt else "did not finish", threshold,
                        ata.replace("\n", "; ")))
        if problems:
            ctx.note("run %d: %s" % (n, "; ".join(problems)))
        elif runs > 1 and n % 25 == 0:
            ctx.note("%d/%d runs done, median so far %.2f s" % (n, runs, statistics.median(times)))

    summary = summarize(times, runs, slow, bad)
    with open(os.path.join(base, "summary.txt"), "w") as f:
        f.write(summary + "\n")
    for line in summary.splitlines():
        ctx.note(line)
    if timer_waits:
        ctx.note("50-tick wait by the host clock: %.2f s" % statistics.median(timer_waits))
    if bad:
        raise TestFailure("%d/%d run(s) failed, first: run %d: %s"
                          % (len(bad), runs, bad[0][0], "; ".join(bad[0][1])))


def summarize(times, runs, slow, bad):
    if not times:
        return "no run finished"
    ts = sorted(times)

    def pct(p):
        return ts[min(len(ts) - 1, int(round(p / 100.0 * (len(ts) - 1))))]

    lines = ["Selftest: %d/%d passed" % (EXPECTED_TOTAL, EXPECTED_TOTAL) if runs == 1 and not bad
             else "%d runs, %d finished, %d slow, %d failed" % (runs, len(times), len(slow), len(bad))]
    if runs > 1:
        lines.append("time (s): min %.2f  median %.2f  p90 %.2f  p99 %.2f  max %.2f"
                     % (ts[0], statistics.median(ts), pct(90), pct(99), ts[-1]))
        edges = [20, 25, 30, 40, 50, 60, 90, 120]
        hist, lo = [], 0
        for e in edges:
            c = sum(1 for t in ts if lo <= t < e)
            if c:
                hist.append("%g-%gs: %d" % (lo, e, c))
            lo = e
        c = sum(1 for t in ts if t >= edges[-1])
        if c:
            hist.append(">=%gs: %d" % (edges[-1], c))
        lines.append("histogram: " + ", ".join(hist))
    return "\n".join(lines)
