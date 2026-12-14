# DOOM

`run doom` starts the DOOM engine (Phase 34). No game data ships with BooleOS: put a WAD on the disk as `doom1.wad` (the shareware one), `doom.wad` or `doom2.wad`, in the directory you start the game from. Since 0.35 the disk takes long names, but the game still looks only for those three names, so copy `freedoom1.wad` to the disk as `doom1.wad`.

    make -C tools inject FILE=/path/to/doom1.wad NAME=doom1.wad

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

## What is missing

- No sound and no music (there is no audio driver).
- No mouse.
- Needs a framebuffer: in VGA text mode it says so and exits.
- A large WAD takes long to start (about a minute for Freedoom under QEMU): every seek walks the FAT chain from the start of the file.

## Tests

The `doom` case boots, runs the game without a WAD and checks that the shell comes back. With `DOOM_WAD=/path/to/file.wad make test CASE=doom` it also waits for the title screen, starts a game, turns and quits.
