#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Make a censored copy of a Freedoom IWAD (Phase 1 or Phase 2).

    censor_wad.py [-v] IN.wad OUT.wad

What changes (the rest of the WAD is copied byte for byte):

- Deaths: every death frame of every monster and of the player becomes a
  short blue fog that fades out (the item fog, IFOG), and the frame that
  stays on the floor (the corpse) becomes an empty picture. Nothing is
  left behind when something dies. The frames come from the engine's own
  state table (user/doom/engine/info.c), listed in DEATH below.
- Blood: the blood spray (BLUD) becomes the grey bullet puff (PUFF).
- Gore decorations (hanging and impaled bodies, pools of blood and
  remains, Commander Keen hanging in MAP32): empty pictures, so the
  things are still there but nothing is drawn.
- The heart column (COL5) becomes the plain red column (COL6).
- Status bar face: the two most hurt looks and the dead look become the
  middle look, which has no open wounds.
- Wall pictures with bodies, remains or guts become a plain wall picture
  of the same size from the same WAD (the closest colours, and almost
  no red in it).
- The BLOOD floors become the LAVA floors.

The output is a modified version of Freedoom, so it ships with Freedoom's
license (COPYING) and says it is modified; see tools/freedoom/README.md.
"""
import struct
import sys

# Death frames, from the death states in user/doom/engine/info.c. The last
# letter of each run is the corpse (tics -1). Frames that are also the
# pain pose (SKEL L, SPID J) are rotated pictures and are left alone, and
# so are deaths that are only an explosion (PAIN, SKUL).
DEATH = {
    "PLAY": ["HIJKLMN", "OPQRSTUVW"],
    "POSS": ["HIJKL", "MNOPQRSTU"],
    "SPOS": ["HIJKL", "MNOPQRSTU"],
    "CPOS": ["HIJKLMN", "OPQRST"],
    "TROO": ["IJKLM", "NOPQRSTU"],
    "SARG": ["IJKLMN"],
    "HEAD": ["GHIJKL"],
    "BOSS": ["IJKLMNO"],
    "BOS2": ["IJKLMNO"],
    "BSPI": ["JKLMNOP"],
    "SKEL": ["MNOPQ"],
    "FATT": ["KLMNOPQRST"],
    "VILE": ["QRSTUVWXYZ"],
    "CYBR": ["HIJKLMNOP"],
    "SPID": ["KLMNOPQRS"],
    "SSWV": ["IJKLM", "NOPQRSTUV"],
}
FOG = "IFOG"            # frames A..E
FOG_FRAMES = "ABCDE"

GORE_SPRITES = ["POL1", "POL5", "POL6", "GOR1", "GOR2", "GOR3", "GOR4",
                "GOR5", "HDB1", "HDB2", "HDB3", "HDB4", "HDB5", "HDB6",
                "POB1", "POB2", "BRS1", "KEEN"]

GORE_PATCHES = ["WALL50_1", "WALL50_2", "WALL51_1", "WALL51_2", "WALL51_3",
                "W108_1", "BODY_1", "BODY_2", "BODIES", "RW47_3", "RW47_4"]

FLATS = {"BLOOD1": "LAVA1", "BLOOD2": "LAVA2", "BLOOD3": "LAVA3"}

# 1x1 picture whose one column has no posts: draws nothing.
EMPTY = struct.pack("<hhhhi", 1, 1, 0, 0, 12) + b"\xff"


def read_wad(path):
    data = open(path, "rb").read()
    kind, count, off = struct.unpack("<4sii", data[:12])
    lumps = []
    for i in range(count):
        pos, size, name = struct.unpack("<ii8s", data[off + 16 * i:off + 16 * i + 16])
        lumps.append([name.rstrip(b"\0").decode("latin1"), data[pos:pos + size]])
    return kind, lumps


def write_wad(path, kind, lumps):
    body = b""
    table = b""
    pos = 12
    for name, data in lumps:
        table += struct.pack("<ii8s", pos, len(data), name.encode("latin1"))
        body += data
        pos += len(data)
    with open(path, "wb") as f:
        f.write(struct.pack("<4sii", kind, len(lumps), pos) + body + table)


def section(lumps, start, end):
    """Indexes of the lumps between the markers (S_START/SS_START...)."""
    out, inside = [], False
    for i, (name, _) in enumerate(lumps):
        if name in start:
            inside = True
        elif name in end:
            inside = False
        elif inside:
            out.append(i)
    return out


def decode(pic):
    w, h, lo, to = struct.unpack("<hhhh", pic[:8])
    px = [[None] * h for _ in range(w)]
    for x in range(w):
        p = struct.unpack("<i", pic[8 + 4 * x:12 + 4 * x])[0]
        top = -1
        while pic[p] != 0xFF:
            t, n = pic[p], pic[p + 1]
            top = t if t > top else top + t      # tall patches (DeePsea)
            for k in range(n):
                if 0 <= top + k < h:
                    px[x][top + k] = pic[p + 3 + k]
            p += n + 4
    return w, h, px


def edge_colour(pic, pal):
    """Average colour of the leftmost and rightmost 8 columns."""
    w, h, px = decode(pic)
    tot, n = [0, 0, 0], 0
    for x in list(range(min(8, w))) + list(range(max(0, w - 8), w)):
        for c in px[x]:
            if c is not None:
                for k in range(3):
                    tot[k] += pal[3 * c + k]
                n += 1
    return [t / max(n, 1) for t in tot], (w, h)


def red_share(pic, pal):
    """Share of the drawn pixels that are blood red."""
    w, h, px = decode(pic)
    red = n = 0
    for col in px:
        for c in col:
            if c is not None:
                r, g, b = pal[3 * c:3 * c + 3]
                red += r > 90 and r > 2 * g and r > 2 * b
                n += 1
    return red / max(n, 1)


def censor(lumps, log):
    index = {}
    for i, (name, _) in enumerate(lumps):
        index.setdefault(name, i)
    def data(name):
        return lumps[index[name]][1] if name in index else None
    def put(name, new, why):
        if name in index:
            lumps[index[name]][1] = new
            log.append("%-8s %s" % (name, why))

    sprites = section(lumps, ("S_START", "SS_START"), ("S_END", "SS_END"))
    sprite_names = {lumps[i][0] for i in sprites}

    # Deaths
    for spr, runs in DEATH.items():
        for run in runs:
            for k, frame in enumerate(run):
                name = spr + frame + "0"
                if k == len(run) - 1:
                    put(name, EMPTY, "corpse, empty")
                else:
                    fog = FOG + FOG_FRAMES[min(len(FOG_FRAMES) - 1,
                                              k * len(FOG_FRAMES) // (len(run) - 1))] + "0"
                    put(name, data(fog), "death, " + fog)
                # A death frame stored with rotations would be missed above.
                for other in sprite_names:
                    if other.startswith(spr) and other != name and \
                       any(other[j] == frame and other[j + 1] != "0"
                           for j in (4, 6) if len(other) > j + 1):
                        if spr + frame + "0" not in index:
                            raise SystemExit("death frame with rotations: " + other)

    # Blood spray
    for a, b in zip("ABC", "BCD"):
        put("BLUD" + a + "0", data("PUFF" + b + "0"), "blood, PUFF" + b + "0")

    # Gore decorations
    for i in sprites:
        if lumps[i][0][:4] in GORE_SPRITES:
            lumps[i][1] = EMPTY
            log.append("%-8s gore, empty" % lumps[i][0])
    if data("COL6A0"):
        for f in "AB":
            put("COL5" + f + "0", data("COL6A0"), "heart column, COL6A0")

    # Status bar face
    for name in [n for n, _ in lumps if n.startswith("STF")]:
        for hurt in "34":
            for kind in ("STFST" + hurt, "STFTL" + hurt, "STFTR" + hurt,
                         "STFOUCH" + hurt, "STFEVL" + hurt, "STFKILL" + hurt):
                if name.startswith(kind):
                    calm = name[:len(kind) - 1] + "2" + name[len(kind):]
                    put(name, data(calm), "face, " + calm)
    put("STFDEAD0", data("STFST21"), "face, STFST21")

    # Wall pictures: closest plain picture of the same size
    pal = data("PLAYPAL")
    patches = section(lumps, ("P_START", "PP_START"), ("P_END", "PP_END"))
    cands = {}
    for i in patches:
        name = lumps[i][0]
        if name in GORE_PATCHES or name.endswith("_START") or name.endswith("_END"):
            continue
        try:
            if red_share(lumps[i][1], pal) < 0.02:
                cands[name] = edge_colour(lumps[i][1], pal)
        except (struct.error, IndexError):
            pass
    for name in GORE_PATCHES:
        if name not in index:
            continue
        colour, size = edge_colour(data(name), pal)
        best = min((sum((a - b) ** 2 for a, b in zip(colour, c)), n)
                   for n, (c, s) in cands.items() if s == size)
        put(name, data(best[1]), "wall, " + best[1])

    # Floors
    for a, b in FLATS.items():
        if data(b):
            put(a, data(b), "floor, " + b)


def main():
    args = [a for a in sys.argv[1:] if a != "-v"]
    if len(args) != 2:
        raise SystemExit(__doc__)
    kind, lumps = read_wad(args[0])
    log = []
    censor(lumps, log)
    write_wad(args[1], kind, lumps)
    print("%s: %d lumps changed" % (args[1], len(log)))
    if "-v" in sys.argv:
        print("\n".join(log))


if __name__ == "__main__":
    main()
