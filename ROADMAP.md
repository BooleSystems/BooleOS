# Roadmap

What is planned. What already shipped is in [CHANGELOG.md](CHANGELOG.md), and how each system works is in [docs/](docs/README.md).

## Phase 35: ABI review, freeze and release candidate

- **Goal:** 1.0 promises that a program built for it runs on every 1.x release, so everything in the ABI at that point stays for good. This phase checks the whole interface once more before that promise starts, instead of freezing it as it happens to be. Added on the owner's request on 2026-12-12, who also asked that it recheck everything and not only what DOOM touches.
- 35-A: **full review of the ABI before the freeze.** Every system call and every structure in the shared headers, not only the ones DOOM used. Each one is checked against:
  - the rules of [compatibility.md](docs/compatibility.md) (R1 to R13), one by one;
  - its error codes: named, Linux's numbers (R6), and every failure path documented;
  - its flags and reserved fields: unknown bits rejected (R5), room left where a later version may need it;
  - sizes and layout: fixed-width types, explicit padding, sizes pinned by `_Static_assert` (R2);
  - 64-bit readiness: pointers inside structures as 64-bit integers (R3), times, sizes and offsets as 64-bit (R4), nothing that depends on `int 0x80` beyond the x86 32-bit binding;
  - naming: one style for calls, structures, constants and libnos functions;
  - documentation: `docs/syscalls.md` matches the code, with its *since* and *status* columns right (R12), and no behavior programs can rely on that is not written down (R11).
  The findings go in a written list (`docs/abi-review-1.0.md`), each one with what was found and what was done, and every one is fixed or explicitly kept with a reason before 35-C. The obsolete calls that Phase 29 marked to leave at 1.0 (`SYS_UPTIME`, `SYS_PING`) leave here.
- 35-B: fix what the DOOM port showed is missing or badly shaped: a call DOOM needed that does not exist, one it had to work around, a structure it had to convert. Same rules as 35-A.
- 35-C: **the freeze.** The system call table and the structures are locked; from here, a change follows Phase 29 (a new number, the old one kept and marked deprecated). The `compat` programs of the release candidate become the conformance suite that every 1.x release must pass, in CI, with no exceptions. R10's policy switches to required (a program without the ABI note, or built before 1.0, is refused with a "recompile" message, as already decided in 0.28).
- 35-D: a guide to writing a BooleOS app (`docs/` and the site): setting up the SDK, building, the app directory format, the calls a program may use and the promise it gets. It is written after the freeze so it describes the ABI that stays.
- 35-E: **release candidate, not 1.0.** The work stops at a pre-1.0 tag (`v1.0.0-rc.1`), which carries DOOM ready to run. The owner tests DOOM on a real PC. If something fails, the fix goes out as `v1.0.0-rc.2` and so on; `v1.0.0` is tagged only after the owner has tested it himself and said so.
- **Depends on:** Phase 34 (DOOM is the first large outside program on the ABI, which is where gaps show up) and the release gate.

**v1.0.0** closes after Phase 35, once the owner has tested the release candidate.

## Also in v1.0.0-rc.1: DOOM ready to run

Asked by the owner on 2026-12-13, after playing DOOM with a Freedoom WAD. It all goes in the first release candidate.

- **A cut-down Freedoom WAD** shipped with BooleOS, as small as it can be (even if the level is not the same as the original), and never most of the ISO. A CI test starts it and really plays.
- **A censored build of Freedoom**, for that WAD and for the site's demo: blood, remains, corpses, gore decorations and very graphic deaths are removed or replaced, because a violent game does not belong next to an operating system. Sprites and textures the engine needs are replaced, not deleted. The licence notice (Freedoom is BSD) goes with it and says it is a modified version. A WAD the user brings is not touched.
- **A demo ISO for the site's "Try It"**, separate from the release ISO, with the whole (censored) Freedoom. If it is easy, the site downloads it in parts as they are needed (v86 reads a disk image that way), so the page does not wait for the whole file.
- If it can be done, Raster offers DOOM and lets the user choose the WAD.
- A loading screen while the WAD is read, with progress if possible, instead of a black screen. It shows the "Keys" table of [docs/doom.md](docs/doom.md), so the player knows the controls before the game starts.
- Faster seeking in large files: today every seek walks the FAT chain from the start, and a 28 MB WAD takes about a minute to start.
- DOOM checked playable on v86, the emulator the site uses.

## Also before 1.0

Left by the DOOM port:

- `rename` as a system call.
- A shell `run` that waits for the program.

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
