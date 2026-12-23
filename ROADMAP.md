# Roadmap

What is planned. What already shipped is in [CHANGELOG.md](CHANGELOG.md), and how each system works is in [docs/](docs/README.md).

## v1.0.0

`v1.0.0-rc.4` carries the ABI 1.0 candidate ([docs/abi-review-1.0.md](docs/abi-review-1.0.md)) and DOOM ready to run.

- The owner tests the release candidate on a real PC, DOOM included. A problem found goes out as `v1.0.0-rc.5` and so on; while the candidates are tested, the ABI may still change.
- `v1.0.0` is tagged only after the owner has tested it and said so. From then on a change follows Phase 29: a new number, the old call kept and marked `obsolete`, and the stored `compat` programs (`tools/compat/1.0/`) are the suite every 1.x kernel must pass in CI.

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
