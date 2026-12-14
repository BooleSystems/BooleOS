# The Freedoom WAD BooleOS ships

`freedoom1.wad` here goes into the boot image (`tools/Makefile`, `FREEDOOM_WAD`), so `run doom` and Raster's DOOM tile have a game to start without a disk. It is [Freedoom](https://freedoom.github.io) 0.13.0 Phase 1, **modified**: censored and cut down to its first level. It is not the Freedoom project's release. `freedoom-license.txt` goes with it in the boot image; it says the WAD is modified and holds Freedoom's BSD licence, which the licence asks for.

A WAD the user puts on the disk is never changed.

## Why censored

A violent game does not belong next to an operating system that anyone may try (the owner's ask for 1.0.0-rc.1). So blood, remains, corpses, gore decorations and very graphic deaths are removed or replaced. Every picture the engine looks up stays in the file under its name, only its pixels change, because the engine stops on a missing one.

## How it is made

    python3 censor_wad.py freedoom-0.13.0/freedoom1.wad /tmp/censored.wad
    python3 cut_wad.py /tmp/censored.wad freedoom1.wad

`freedoom-0.13.0/` is Freedoom's release zip, unzipped (sha256 of the zip: `3f9b264f3e3ce503b4fb7f6bdcb1f419d93c7b546f4df3e874dd878db9688f59`). The output is the same bytes every time; the `freedoom_wad` test case checks that when `FREEDOOM_DIR` names that directory.

**`censor_wad.py`** works on Phase 1 and Phase 2 (`freedoom2.wad`, for the site's demo disk). Its docstring lists every change:

- Deaths of monsters and the player: the frames become the blue item fog fading out, the last frame (the corpse) an empty picture. The frames come from the engine's state table (`user/doom/engine/info.c`).
- Blood spray: the grey bullet puff.
- Gore decorations (hanging and impaled bodies, pools of blood and remains, Commander Keen in Phase 2's MAP32): empty pictures.
- The heart column: the plain red column.
- Status bar face: the two most hurt looks and the dead look become the middle one.
- Wall pictures with bodies, remains or guts: a plain wall picture of the same size from the same WAD, the closest in colour with almost no red.
- BLOOD floors: the LAVA floors.

**`cut_wad.py`** keeps E1M1 (E1M2 to E1M9 are other names for it, so ending the level goes on instead of stopping the game), the wall pictures and floors it uses, the sprites of the monsters it holds, all songs that are not another map's, and four title demos made for this map (the player looks around). Other wall pictures stay with their size but no pixels, other monsters' sprites too. From 27 MB to 5.7 MB.

## Updating Freedoom

Download the new release, run the two scripts, and run `FREEDOOM_DIR=... make test CASE=freedoom_wad` and `make test CASE=doom`. A new Freedoom may add gory pictures under new names: look at its sprites and wall pictures before shipping it, and add them to the lists in `censor_wad.py`.
