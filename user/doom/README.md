# DOOM on BooleOS

`engine/` is the engine of [doomgeneric](https://github.com/ozkl/doomgeneric), commit `e257a09527062bfb986b6e5e0780839b6cbd5b71`, a Chocolate Doom fork made for porting. It is under the GPL, version 2 or later ([LICENSES/GPL-2.0-or-later.txt](../../LICENSES/GPL-2.0-or-later.txt)); copyright id Software, Simon Howard and the doomgeneric authors.

Only the files the engine is built from were copied (the `SRC_DOOM` list of its Makefile without the platform file, and the headers). Changes made here:

- an `SPDX-License-Identifier` line at the top of each file;
- `m_config.c`: the default configuration directory is `""` (the current one), so the files are `default.cfg`, `bdoom.cfg` and `doomsav0.dsg` and no `.savegame/` directory is made;
- `config.h`: `PROGRAM_PREFIX` is `"b"`, so the second configuration file is `bdoom.cfg` (8.3 names).

`dg_booleos.c` is the BooleOS part. The game data in the repository is one censored, cut-down Freedoom Phase 1 level (`tools/freedoom/`, shipped in the boot image as `freedoom1.wad`); for the whole game put your own `doom1.wad` (the shareware one) or a Freedoom WAD on the disk.
