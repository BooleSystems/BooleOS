# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""rc.1: the Freedoom WAD BooleOS ships (tools/freedoom/freedoom1.wad) is
censored, small, and carries its licence. Checked on the host, no QEMU:

1. Size: under 8 MB, and under half of the ISO when the build has one, so
   the game is never most of the download.
2. Censored: every death frame of censor_wad.py's table is the blue fog or
   an empty picture, never the original; the gore decorations draw nothing;
   the blood spray is the bullet puff; the most hurt status bar faces are
   the calmer ones; the wall pictures with bodies have almost no red; the
   BLOOD floors are the LAVA floors.
3. One level: only episode 1 map names, all the same map, and four demos.
4. The licence file says the WAD is a modified Freedoom and holds
   Freedoom's BSD licence text.
5. With FREEDOOM_DIR naming Freedoom 0.13.0's unzipped release, the two
   scripts make the same bytes again from freedoom1.wad.

Whether the WAD really plays is the doom case."""

import importlib.util
import os
import subprocess
import sys
import tempfile

from qemu_driver import ISO, ROOT, TestFailure

DRIVERS = ("qemu",)
ORDER = 0
COST = 2   # seconds on CI, for run.py --shard

DIR = os.path.join(ROOT, "tools", "freedoom")
WAD = os.path.join(DIR, "freedoom1.wad")


def load(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(DIR, name + ".py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def run(ctx):
    censor = load("censor_wad")
    cut = load("cut_wad")

    size = os.path.getsize(WAD)
    if size > 8 << 20:
        raise TestFailure("freedoom1.wad is %d KB, over 8 MB" % (size >> 10))
    if os.path.exists(ISO) and size * 2 > os.path.getsize(ISO):
        raise TestFailure("freedoom1.wad is half the ISO or more")
    ctx.note("freedoom1.wad: %d KB" % (size >> 10))

    kind, lumps = censor.read_wad(WAD)
    d = {}
    for n, data in lumps:
        d.setdefault(n, data)
    fogs = {d[censor.FOG + f + "0"] for f in censor.FOG_FRAMES}
    for spr, runs in censor.DEATH.items():
        for run_ in runs:
            for k, frame in enumerate(run_):
                name = spr + frame + "0"
                if name not in d:
                    continue
                pic = d[name]
                if k == len(run_) - 1 and pic != censor.EMPTY:
                    w, h, px = censor.decode(pic)
                    if any(c is not None for col in px for c in col):
                        raise TestFailure("%s (a corpse) still draws something" % name)
                elif k < len(run_) - 1 and pic not in fogs:
                    w, h, px = censor.decode(pic)
                    if any(c is not None for col in px for c in col):
                        raise TestFailure("%s (a death frame) is not the fog" % name)
    for n, data in lumps:
        if n[:4] in censor.GORE_SPRITES:
            w, h, px = censor.decode(data)
            if any(c is not None for col in px for c in col):
                raise TestFailure("%s (gore) still draws something" % n)
    for a, b in zip("ABC", "BCD"):
        if d.get("BLUD" + a + "0") != d.get("PUFF" + b + "0"):
            raise TestFailure("BLUD%s0 is not the bullet puff" % a)
    for hurt in "34":
        for base in ("STFST%s0", "STFOUCH%s", "STFKILL%s"):
            if d.get(base % hurt) != d.get(base % "2"):
                raise TestFailure("%s is not the calmer face" % (base % hurt))
    pal = d["PLAYPAL"]
    for name in censor.GORE_PATCHES:
        if name in d and censor.red_share(d[name], pal) >= 0.02:
            raise TestFailure("wall picture %s is still mostly red" % name)
    for a, b in censor.FLATS.items():
        if a in d and d[a] != d.get(b):
            raise TestFailure("floor %s is not %s" % (a, b))
    ctx.note("censored: deaths, corpses, gore, blood, faces, walls and floors")

    maps = [n for n, _ in lumps if (len(n) == 4 and n[0] == "E" and n[2] == "M")
            or (len(n) == 5 and n.startswith("MAP"))]
    if sorted(maps) != ["E1M%d" % k for k in range(1, 10)]:
        raise TestFailure("map names %s, not E1M1..E1M9" % maps)
    things = {bytes(lumps[i + 1][1]) for i, (n, _) in enumerate(lumps) if n in maps}
    if len(things) != 1:
        raise TestFailure("the map names hold %d different maps, not one" % len(things))
    demos = [n for n, _ in lumps if n.startswith("DEMO")]
    if len(demos) != 4:
        raise TestFailure("%d demos, not 4" % len(demos))
    ctx.note("one level (E1M1..E1M9 are the same map) and four demos")

    text = open(os.path.join(DIR, "freedoom-license.txt"), encoding="utf-8").read()
    for need in ("MODIFIED version of Freedoom", "Redistribution and use in source and binary forms",
                 "Contributors to the Freedoom project"):
        if need not in text:
            raise TestFailure("freedoom-license.txt lacks %r" % need)
    ctx.note("the licence file says it is modified and holds Freedoom's licence")

    src = os.environ.get("FREEDOOM_DIR")
    if not src:
        ctx.note("FREEDOOM_DIR not set: did not make the WAD again")
        return
    with tempfile.TemporaryDirectory() as tmp:
        mid = os.path.join(tmp, "censored.wad")
        out = os.path.join(tmp, "freedoom1.wad")
        subprocess.check_call([sys.executable, os.path.join(DIR, "censor_wad.py"),
                               os.path.join(src, "freedoom1.wad"), mid], stdout=subprocess.DEVNULL)
        subprocess.check_call([sys.executable, os.path.join(DIR, "cut_wad.py"), mid, out],
                              stdout=subprocess.DEVNULL)
        if open(out, "rb").read() != open(WAD, "rb").read():
            raise TestFailure("the scripts do not make freedoom1.wad again from %s" % src)
    ctx.note("the scripts make the same freedoom1.wad again from Freedoom 0.13.0")
