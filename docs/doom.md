# DOOM

`run doom` starts the DOOM engine (Phase 34). Since 1.0.0-rc.1 BooleOS ships one game file, `freedoom1.wad` in the boot image: [Freedoom](https://freedoom.github.io) Phase 1, censored (no blood, remains, corpses or gore decorations; deaths fade out in a blue fog) and cut down to its first level, so it is about 6 MB of a 20 MB ISO. It is a modified Freedoom, not the Freedoom project's release; `freedoom-license.txt` beside it says so and holds Freedoom's BSD licence. How it is made: [tools/freedoom/README.md](../tools/freedoom/README.md).

For the whole game, put a WAD on the disk as `doom1.wad` (the shareware one), `doom.wad` or `doom2.wad`, in the directory you start the game from; a WAD on the disk comes before the shipped one, and BooleOS does not change it. Since 0.35 the disk takes long names, but `run doom` with no arguments looks only for the engine's own names, so copy Freedoom's `freedoom2.wad` (Phase 2, a Doom II game) as `doom2.wad`, or start it with `-iwad freedoom2.wad`. Both Freedoom phases are tested, as a free check of Doom and Doom II.

    make -C tools inject FILE=/path/to/doom1.wad NAME=doom1.wad

Raster has a DOOM tile too (since 1.0.0-rc.1). It looks for `.wad` files in the top directory, the shipped `freedoom1.wad` first and then the disk's: with one it starts the game with it, with more it shows them as tiles to pick from. It passes the name with `-iwad`, so there the WAD keeps its own name, but the engine still knows the game by that name: `freedoom1.wad`, `freedoom2.wad`, `doom1.wad`, `doom.wad` and `doom2.wad` work, another name does not.

A Freedoom WAD is 28 MB and does not fit next to much else on the default 32 MB disk; use a bigger one (`tools/make_disk.sh <image> fat32`).

## Keys

| key | does |
|-----|------|
| arrows | move and turn |
| Ctrl | fire |
| space | open, use |
| Shift | run |
| Alt + arrows | strafe |
| Esc | menu |
| F2, F3 | save, load |
| F10, then Y | quit |

## The port

The engine is [doomgeneric](../user/doom/README.md), unchanged except for two settings. Everything BooleOS-specific is `user/doom/dg_booleos.c`, the six `DG_` functions the engine asks of a platform, written against libnos only:

- the picture is 640x400, blitted centered on the framebuffer, zoomed by a whole factor when the screen is big enough (`SYS_FB_TAKE`, `SYS_FB_BLIT`);
- keys come from `SYS_INPUT_EVENT`;
- time is `SYS_CLOCK` and `SYS_SLEEP`;
- the engine's memory comes from `malloc` over `SYS_MEM_RESERVE`, its files from `FILE` (docs/sdk.md "The C library").

It builds for x86-64 too (`portable_build`), with no assembly and nothing x86 in it.

## Loading screen

Since 1.0.0-rc.1, while the WAD is read the game shows its name, "Loading the game file..." and the Keys table above, instead of a black screen. It is drawn only when a game file is there (one of the engine's names in the current directory, or `-iwad`), so a missing WAD still shows the engine's message on the console, and the game's first frame replaces it. It holds still: the engine has no hook to report how far the reading got.

## What is missing

- No sound and no music (there is no audio driver).
- No mouse.
- Needs a framebuffer: in VGA text mode it says so and exits.
- A large WAD takes a while to start under QEMU: about 18 s for Freedoom's 28 MB (85 s before 1.0.0-rc.1, when every seek walked the FAT chain from the start of the file). What is left is reading the disk one sector at a time; on a real laptop it started almost at once.

## Tests

The `doom` case boots, checks that `doom -iwad none.wad` says the file is not there and gives the shell back, then plays the shipped WAD: loading screen, title screen, new game, turning, walking, firing and quitting. The `freedoom_wad` case checks on the host that the shipped WAD is censored, small, one level and licensed (tools/freedoom/README.md). With `DOOM_WAD=/path/to/file.wad make test CASE=doom` it also checks the loading screen, waits for the title screen, starts a game, turns and quits. `DOOM_WAD` takes several files separated by `:`, each on a disk of its own; a Doom II WAD (one with a `MAP01` level) goes on the disk as `doom2.wad` and starts without the episode menu. Run it with both Freedoom phases before a release: `DOOM_WAD=freedoom1.wad:freedoom2.wad`.
