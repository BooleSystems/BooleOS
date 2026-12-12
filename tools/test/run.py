#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""BooleOS test runner. Runs tools/test/cases/*.py in order (or one case),
one line PASS/FAIL per case with its duration, a summary, exit 1 on failure.

Usage: run.py [CASE] [--runs N]
A case is a module with `run(ctx)`. It fails by raising (TestFailure,
AssertionError, anything); `ctx.note(text)` adds informative lines to the
report; `ctx.runs` is the repetition count (RUNS=, default chosen per case).

A case with a module-level `XFAIL = "reason (docs/TODO.md item)"` is a known
failure: failing reports XFAIL and does not fail the run; PASSING reports
XPASS and DOES fail the run, so the mark gets removed once the bug is fixed.
A case can drop the mark at run time with `ctx.xfail = None`.
`XFAIL_FAST = False` drops it under `make test-fast` (BOOLEOS_TEST_FAST=1),
for a known failure that the -icount mode hides by construction.
`XFAIL_STRICT = False` is for an INTERMITTENT known failure: a clean run is
not evidence of a fix, so it reports PASS (with a note) instead of XPASS.
"""

import argparse
import glob
import importlib.util
import os
import sys
import time
import traceback

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import qemu_driver  # noqa: E402

FAST = os.environ.get("BOOLEOS_TEST_FAST", "") not in ("", "0")
# Cases with `STAGE = "stable"` are the release gate (docs/testing.md,
# "Release gate"): they run only with BOOLEOS_TEST_STAGE=stable (make
# test-stable) or when named explicitly.
STAGE = os.environ.get("BOOLEOS_TEST_STAGE", "current")


class Ctx:
    def __init__(self, name, runs, xfail=None):
        self.name = name
        self.runs = runs
        self.xfail = xfail
        self.notes = []

    def note(self, text):
        self.notes.append(text)
        print("    " + text, flush=True)


def shard_cases(mods, n):
    """Split the cases into n groups of about the same time: the longest case
    first, each into the group with the least time so far (COST in a case is
    its time on CI, in seconds; 10 when missing). Depends only on the case
    names and COSTs, so every job of a CI run computes the same groups."""
    groups = [set() for _ in range(n)]
    load = [0] * n
    for cost, name in sorted(((getattr(m, "COST", 10), name) for _, name, m in mods),
                             key=lambda c: (-c[0], c[1])):
        i = load.index(min(load))
        groups[i].add(name)
        load[i] += cost
    return groups


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("case", nargs="?", default="")
    ap.add_argument("--runs", type=int, default=0)
    ap.add_argument("--shard", default=os.environ.get("BOOLEOS_TEST_SHARD", ""),
                    help="K/N: run only the K-th of N groups of cases (CI runs the "
                         "groups as parallel jobs; every case is in exactly one group)")
    a = ap.parse_args()

    files = sorted(glob.glob(os.path.join(HERE, "cases", "*.py")))
    names = [os.path.splitext(os.path.basename(f))[0] for f in files]
    if a.case:
        if a.case not in names:
            print("no such case: %s (have: %s)" % (a.case, ", ".join(names)))
            return 2
        files = [files[names.index(a.case)]]

    # Fresh pristine disk template for this run.
    if os.path.exists(qemu_driver.DISK_TEMPLATE):
        os.remove(qemu_driver.DISK_TEMPLATE)
    qemu_driver.make_disk_template()

    mods = []
    for f in files:
        name = os.path.splitext(os.path.basename(f))[0]
        spec = importlib.util.spec_from_file_location("case_" + name, f)
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        if not a.case and getattr(mod, "STAGE", "current") == "stable" and STAGE != "stable":
            continue
        mods.append((getattr(mod, "ORDER", 100), name, mod))
    mods.sort(key=lambda m: (m[0], m[1]))
    if a.shard and not a.case:
        try:
            k, n = (int(x) for x in a.shard.split("/"))
            assert 1 <= k <= n
        except (ValueError, AssertionError):
            print("bad --shard %r, want K/N with 1 <= K <= N" % a.shard)
            return 2
        groups = shard_cases(mods, n)
        mods = [m for m in mods if m[1] in groups[k - 1]]
        print("shard %d/%d: %s" % (k, n, " ".join(m[1] for m in mods)), flush=True)

    results = []
    t_all = time.monotonic()
    for _, name, mod in mods:
        xfail = getattr(mod, "XFAIL", None)
        if FAST and not getattr(mod, "XFAIL_FAST", True):
            xfail = None
        ctx = Ctx(name, a.runs, xfail)
        print("RUN  %s" % name, flush=True)
        t0 = time.monotonic()
        try:
            mod.run(ctx)
            ok, why = True, ""
        except Exception as e:  # noqa: BLE001 - any exception is a failure
            ok, why = False, "%s: %s" % (type(e).__name__, e)
            tb = traceback.format_exc()
            d = os.path.join(qemu_driver.TEST_DIR, name)
            os.makedirs(d, exist_ok=True)
            with open(os.path.join(d, "failure.txt"), "w") as fh:
                fh.write(tb)
        dt = time.monotonic() - t0
        if ctx.xfail and ok and not getattr(mod, "XFAIL_STRICT", True):
            status = "PASS"
            ctx.note("intermittent known failure did not show this run; not a fix (%s)" % ctx.xfail)
        elif ctx.xfail:
            status = "XPASS" if ok else "XFAIL"
            if ok:
                why = "known failure passed, remove XFAIL (%s)" % ctx.xfail
        else:
            status = "PASS" if ok else "FAIL"
        results.append((name, status, dt, why))
        print("%-5s %-12s %7.1fs%s" % (status, name, dt, "  " + why if why else ""), flush=True)
        if status != "PASS":
            print("      artifacts: %s" % os.path.join(qemu_driver.TEST_DIR, name), flush=True)

    total = time.monotonic() - t_all
    count = {k: sum(1 for r in results if r[1] == k) for k in ("PASS", "FAIL", "XFAIL", "XPASS")}
    print("")
    if FAST:
        print("(test-fast: -icount mode, NOT faithful; see docs/testing.md)")
    print("Summary: %d passed, %d failed, %d xfail, %d xpass (%d cases, %.1fs total)"
          % (count["PASS"], count["FAIL"], count["XFAIL"], count["XPASS"], len(results), total))
    for name, status, _, why in results:
        if status in ("FAIL", "XPASS"):
            print("  %s %s: %s" % (status, name, why))
    return 1 if count["FAIL"] or count["XPASS"] else 0


if __name__ == "__main__":
    sys.exit(main())
