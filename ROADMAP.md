# Roadmap

What is planned. What already shipped is in [CHANGELOG.md](CHANGELOG.md), and how each system works is in [docs/](docs/README.md).

## Phase 35: ABI review, freeze and release candidate

- **Goal:** 1.0 promises that a program built for it runs on every 1.x release, so everything in the ABI at that point stays for good. This phase checks the whole interface once more before that promise starts, instead of freezing it as it happens to be. Added on the owner's request on 2026-12-12, who also asked that it recheck everything and not only what DOOM touches.
- 35-A to 35-C are done (see [CHANGELOG.md](CHANGELOG.md) and [docs/abi-review-1.0.md](docs/abi-review-1.0.md)): the whole interface was reviewed and fixed, the gaps the DOOM port showed (`rename`, a `run` that waits) were filled, and the ABI is set to the 1.0 candidate with the note required. The candidate is final only at `v1.0.0`: while the owner tests the release candidates (DOOM and the rest), a problem they show may still change it. From `v1.0.0` a change follows Phase 29: a new number, the old call kept and marked `obsolete`, and the stored `compat` programs (`tools/compat/1.0/`) are the suite every 1.x kernel must pass, in CI, with no exceptions.
- 35-D: a guide to writing a BooleOS app (`docs/` and the site): setting up the SDK, building, the app directory format, the calls a program may use and the promise it gets. It is written after 35-C so it describes the ABI 1.0 candidate, and says that the promise starts at `v1.0.0`.
- 35-E: **release candidate, not 1.0.** The work stops at a pre-1.0 tag (`v1.0.0-rc.1`), which carries DOOM ready to run. The owner tests DOOM on a real PC. If something fails, the fix goes out as `v1.0.0-rc.2` and so on; `v1.0.0` is tagged only after the owner has tested it himself and said so.
- **Depends on:** Phase 34 (DOOM is the first large outside program on the ABI, which is where gaps show up) and the release gate.

**v1.0.0** closes after Phase 35, once the owner has tested the release candidate.

## Also in v1.0.0-rc.1: DOOM ready to run

Asked by the owner on 2026-12-13, after playing DOOM with a Freedoom WAD. It all goes in the first release candidate.

- **A cut-down Freedoom WAD** shipped with BooleOS, as small as it can be (even if the level is not the same as the original), and never most of the ISO. A CI test starts it and really plays: done. `freedoom1.wad` (5.7 MB, Phase 1's first level) is in the boot image, `run doom` and Raster start it, and the `doom` case walks and fires in it (tools/freedoom/README.md).
- **A censored build of Freedoom**, for that WAD and for the site's demo: blood, remains, corpses, gore decorations and very graphic deaths are removed or replaced, because a violent game does not belong next to an operating system. Sprites and textures the engine needs are replaced, not deleted. The licence notice (Freedoom is BSD) goes with it and says it is a modified version. A WAD the user brings is not touched: done for Phase 1 and Phase 2 (`tools/freedoom/censor_wad.py`; the `freedoom_wad` case checks the shipped WAD).
- **A demo ISO for the site's "Try It"**, separate from the release ISO, with the whole (censored) Freedoom, Phase 1 and Phase 2 (the owner asked for Phase 2 too on 2026-12-14; it reuses Phase 1's censoring and adds what only Doom II has). If it is easy, the site downloads it in parts as they are needed (v86 reads a disk image that way), so the page does not wait for the whole file. In progress: `tools/make_demo.sh` makes the demo ISO, the censored disk and its 1 MB parts, and the demo plays both phases under QEMU; still to check in v86 (docs/demo.md).
- Raster offers DOOM and lets the user choose the WAD (Phase 1 or Phase 2 on the demo disk): done. A Raster entry takes arguments, and `{.wad}` in them asks for a `.wad` file of the disk.
- A loading screen while the WAD is read, instead of a black screen, showing the "Keys" table of [docs/doom.md](docs/doom.md) so the player knows the controls before the game starts: done. It holds still, since the engine has no hook for progress.
- DOOM tested with both Freedoom phases, as a free check of Doom and Doom II (asked by the owner on 2026-12-14): done, the `doom` case takes both (`DOOM_WAD=freedoom1.wad:freedoom2.wad`).
- Faster seeking in large files: done (a read starts from a remembered place in the FAT chain; Freedoom under QEMU 85 s to 18 s). Reading several sectors per disk command would cut the rest; not needed for rc.1, since on a real laptop it already starts almost at once.
- DOOM checked playable on v86, the emulator the site uses.

## Not blocking

- Safe Mode: an erase action, and a disk check with "verify only" and "verify and repair".
- VirtualBox in the test suite, once a test host has hardware virtualization.
- Try [docs/setup.md](docs/setup.md) from start to end on Windows.

There is no package manager on this roadmap: it was considered and decided against.

## After 1.0: Anode, the SDK in its own repository

Anode is the name of the BooleOS SDK, chosen by the owner on 2026-12-12. Until 1.0 it stays in this repository (`sdk/`, libnos in `user/lib/`, `docs/sdk.md`), because the ABI changes with each version and a separate repository would need two matching releases every time. Once Phase 35 freezes the ABI, Anode moves to its own repository as a package ready to download: the cross-compiler, the libnos headers and library, and Balun to run programs on the developer's own system.

## After 1.0: windows

Moved out of Phase 28, which delivers a full-screen launcher (Raster) and the Super key. A window system is new API on top of the frozen ABI, so it is MINOR work, not a new MAJOR.

- Windows: several programs on screen at once, each drawing into its own rectangle; Cathode composes them.
- **Alt+Tab** switches between the open programs (the keyboard goes to the one in front, the others wait, as the Super key's Raster already does with the program underneath).
- The Super key keeps opening and closing Raster on top of the windows.

## After 1.0: other architectures

A short plan, not a commitment to dates. The order matters more than the list.

- **1.0 = the ABI frozen**, with compatibility for old programs: a program built for 1.0 keeps running on every 1.x release (Phase 29 sets the rules, including an ABI that does not depend on the architecture).
- **Ports come after that:** x86-64, ARM, LoongArch and RISC-V, each as a new directory next to `arch/x86` (Phase 27) behind the same interfaces. A port is MINOR work (additive), not a new MAJOR, as long as the syscall ABI does not change.
- **Near the end of 0.x, a minimal x86-64 that only boots in QEMU** (long mode, paging, serial output, the HAL answering) to prove that the separation of Phase 27 and the architecture-independent ABI of Phase 29 hold up before 1.0 freezes them. It is a test of the design, not a supported port.
- **A portable program format, in the spirit of WebAssembly.** One binary that runs on every architecture, compiled or interpreted by the system on first run, so a program does not need one build per architecture. Researched after 1.0; the multi-architecture package of Phase 29 covers the gap until then.
- **An x86-32 translator for the other ports**, so programs built for 32-bit x86 1.x keep running on x86-64, ARM, LoongArch and RISC-V (like Rosetta or FEX). x86-64 can run them natively in a compatibility mode first; the translator is for the rest.
- **The 32-bit x86 system becomes a frozen LTS** (security and bug fixes only) in the 1.x release in which the other ports are ready.
