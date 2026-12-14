#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Cut a Freedoom Phase 1 IWAD down to one map, for the BooleOS ISO.

    cut_wad.py IN.wad OUT.wad [MAP]        (MAP defaults to E1M1)

Run it on a censored WAD (censor_wad.py). What it keeps:

- One map. E1M2..E1M9 are other names for the same map lumps (one copy
  in the file), so finishing the level goes on to "the next one" instead
  of stopping the game with a missing map. The engine sees only episode
  1 maps, so it runs as the shareware game.
- The wall pictures that map's walls use, the sky, and every frame of a
  wall animation or switch that the map uses. Every other wall picture
  stays in the file with the same width but no pixels (a few hundred
  bytes), so the texture table loads as it is.
- The floors that map uses, with whole animation runs. Other floors and
  animation runs are left out (the engine skips a missing run).
- Music: the map's song and every song that is not a map's (title,
  end of level, end of episode); every other episode 1 map plays the
  map's song.
- Four title-screen demos, all the same: made here for this map (the
  player stands and looks around), so the title loop never plays a demo
  of a map that is not in the file.
- The sprites of the monsters the map holds; the other monsters' sprites
  stay with their size but no pixels.
- Everything else (other sprites, sounds, menus, status bar, fonts,
  palettes).
"""
import struct
import sys

MAP_LUMPS = ["THINGS", "LINEDEFS", "SIDEDEFS", "VERTEXES", "SEGS",
             "SSECTORS", "NODES", "SECTORS", "REJECT", "BLOCKMAP"]

# From user/doom/engine/p_spec.c (animdefs): (is_texture, last, first).
ANIMS = [(False, "NUKAGE3", "NUKAGE1"), (False, "FWATER4", "FWATER1"),
         (False, "SWATER4", "SWATER1"), (False, "LAVA4", "LAVA1"),
         (False, "BLOOD3", "BLOOD1"), (False, "RROCK08", "RROCK05"),
         (False, "SLIME04", "SLIME01"), (False, "SLIME08", "SLIME05"),
         (False, "SLIME12", "SLIME09"),
         (True, "BLODGR4", "BLODGR1"), (True, "SLADRIP3", "SLADRIP1"),
         (True, "BLODRIP4", "BLODRIP1"), (True, "FIREWALL", "FIREWALA"),
         (True, "GSTFONT3", "GSTFONT1"), (True, "FIRELAVA", "FIRELAV3"),
         (True, "FIREMAG3", "FIREMAG1"), (True, "FIREBLU2", "FIREBLU1"),
         (True, "ROCKRED3", "ROCKRED1"), (True, "BFALL4", "BFALL1"),
         (True, "SFALL4", "SFALL1"), (True, "WFALL4", "WFALL1"),
         (True, "DBRAIN4", "DBRAIN1")]

DEMO_TICS = 35 * 12

# Monsters by thing number, with the sprites only they use (their own and
# their missiles'). A monster the map does not hold gets blank pictures.
MONSTERS = {3004: ["POSS"], 9: ["SPOS"], 3001: ["TROO", "BAL1"],
            3002: ["SARG"], 58: ["SARG"], 3005: ["HEAD", "BAL2"],
            3003: ["BOSS", "BAL7"], 69: ["BOS2", "BAL7"], 3006: ["SKUL"],
            16: ["CYBR"], 7: ["SPID"], 65: ["CPOS"], 66: ["SKEL", "FATB"],
            67: ["FATT", "MANF"], 68: ["BSPI", "APLS", "APBX"],
            71: ["PAIN"], 64: ["VILE", "FIRE"], 84: ["SSWV"]}


def read_wad(path):
    data = open(path, "rb").read()
    kind, count, off = struct.unpack("<4sii", data[:12])
    lumps = []
    for i in range(count):
        pos, size, name = struct.unpack("<ii8s", data[off + 16 * i:off + 16 * i + 16])
        lumps.append((name.rstrip(b"\0").decode("latin1"), data[pos:pos + size]))
    return kind, lumps


def write_wad(path, kind, lumps):
    """Lumps that are the same object are stored once."""
    body, table, where = [], b"", {}
    pos = 12
    for name, data in lumps:
        if id(data) not in where:
            where[id(data)] = pos
            body.append(data)
            pos += len(data)
        table += struct.pack("<ii8s", where[id(data)], len(data), name.encode("latin1"))
    with open(path, "wb") as f:
        f.write(struct.pack("<4sii", kind, len(lumps), pos) + b"".join(body) + table)


def name8(b):
    return b.split(b"\0")[0].decode("latin1").upper()


def textures(d):
    """name -> (patch names, entries' order) from TEXTURE1/TEXTURE2."""
    pn = d["PNAMES"]
    n = struct.unpack("<i", pn[:4])[0]
    pnames = [name8(pn[4 + 8 * i:12 + 8 * i]) for i in range(n)]
    out, order = {}, []
    for t in ("TEXTURE1", "TEXTURE2"):
        if t not in d:
            continue
        lump = d[t]
        for i in range(struct.unpack("<i", lump[:4])[0]):
            o = struct.unpack("<i", lump[4 + 4 * i:8 + 4 * i])[0]
            name = name8(lump[o:o + 8])
            count = struct.unpack("<h", lump[o + 20:o + 22])[0]
            out[name] = [pnames[struct.unpack("<h", lump[o + 26 + 10 * j:o + 28 + 10 * j])[0]]
                         for j in range(count)]
            order.append(name)
    return out, order


def blank(pic):
    """Same width, no pixels: every column points at one end-of-column."""
    w, h, lo, to = struct.unpack("<hhhh", pic[:8])
    end = 8 + 4 * w
    return struct.pack("<hhhh", w, h, lo, to) + struct.pack("<%di" % w, *([end] * w)) + b"\xff"


def demo(episode, mapno):
    head = bytes([109, 2, episode, mapno, 0, 0, 0, 0, 0, 1, 0, 0, 0])
    tics = b""
    for t in range(DEMO_TICS):
        turn = 0
        phase = (t // 70) % 4
        if phase == 1:
            turn = 3      # angleturn high byte: a slow look around
        elif phase == 3:
            turn = -3 & 0xff
        tics += bytes([0, 0, turn, 0])
    return head + tics + b"\x80"


def cut(lumps, mapname):
    d = {}
    for name, data in lumps:
        d.setdefault(name, data)
    names = [n for n, _ in lumps]
    m = names.index(mapname)
    maplumps = lumps[m:m + 1 + len(MAP_LUMPS)]
    assert [n for n, _ in maplumps[1:]] == MAP_LUMPS, mapname + ": not a map"
    side = maplumps[1 + MAP_LUMPS.index("SIDEDEFS")][1]
    sect = maplumps[1 + MAP_LUMPS.index("SECTORS")][1]

    things = maplumps[1 + MAP_LUMPS.index("THINGS")][1]
    present = {struct.unpack("<h", things[i + 6:i + 8])[0] for i in range(0, len(things), 10)}
    keep_spr = {p for t, ps in MONSTERS.items() if t in present for p in ps}
    blank_spr = {p for ps in MONSTERS.values() for p in ps} - keep_spr

    tex, order = textures(d)
    used_tex = {"SKY1"}
    for i in range(0, len(side), 30):
        for o in (4, 12, 20):
            used_tex.add(name8(side[i + o:i + o + 8]))
    for t in list(used_tex):
        if t.startswith("SW1") or t.startswith("SW2"):
            used_tex.add(("SW2" if t.startswith("SW1") else "SW1") + t[3:])
    used_flat = {"F_SKY1"}
    for i in range(0, len(sect), 26):
        used_flat.add(name8(sect[i + 4:i + 12]))
        used_flat.add(name8(sect[i + 12:i + 20]))

    flats = []
    inside = False
    for n, _ in lumps:
        if n in ("F_START", "FF_START"):
            inside = True
        elif n in ("F_END", "FF_END"):
            inside = False
        elif inside and not n.endswith("_START") and not n.endswith("_END"):
            flats.append(n)
    for is_tex, last, first in ANIMS:
        seq = order if is_tex else flats
        if first in seq and last in seq:
            run = seq[seq.index(first):seq.index(last) + 1]
            used = used_tex if is_tex else used_flat
            if used & set(run):
                used |= set(run)
    used_patch = {p for t in used_tex for p in tex.get(t, [])}

    out = []
    inside = None
    skip_map = set(range(m, m + 1 + len(MAP_LUMPS)))
    for i, (n, data) in enumerate(lumps):
        if n in ("P_START", "PP_START"):
            inside = "P"
        elif n in ("F_START", "FF_START"):
            inside = "F"
        elif n in ("S_START", "SS_START"):
            inside = "S"
        elif n in ("P_END", "PP_END", "F_END", "FF_END", "S_END", "SS_END"):
            inside = None
        if i in skip_map:
            continue
        if len(n) == 4 and n[0] == "E" and n[2] == "M" or \
           len(n) == 5 and n.startswith("MAP"):
            # another map: drop its lumps (handled by skipping the next 10)
            skip_map |= set(range(i, i + 1 + len(MAP_LUMPS)))
            continue
        if n.startswith("DEMO"):
            continue
        if len(n) == 6 and n.startswith("D_E") and n[4] == "M" and n != "D_" + mapname:
            continue    # another map's song
        if inside == "P" and not n.endswith("_START") and not n.endswith("_END") \
           and n not in used_patch:
            data = blank(data)
        if inside == "S" and n[:4] in blank_spr:
            data = blank(data)
        if inside == "F" and not n.endswith("_START") and not n.endswith("_END") \
           and n not in used_flat:
            continue
        out.append((n, data))

    ep = int(mapname[1])
    for k in range(1, 10):
        mn = "E%dM%d" % (ep, k)
        out.append((mn, maplumps[0][1]))
        out.extend(maplumps[1:])
        if mn != mapname:
            out.append(("D_" + mn, d["D_" + mapname]))
    dem = demo(ep, int(mapname[3]))
    for k in range(1, 5):
        out.append(("DEMO%d" % k, dem))
    return out


def main():
    args = sys.argv[1:]
    if len(args) not in (2, 3):
        raise SystemExit(__doc__)
    kind, lumps = read_wad(args[0])
    out = cut(lumps, args[2] if len(args) == 3 else "E1M1")
    write_wad(args[1], kind, out)
    import os
    print("%s: %d KB (from %d KB)" % (args[1], os.path.getsize(args[1]) // 1024,
                                      os.path.getsize(args[0]) // 1024))


if __name__ == "__main__":
    main()
