## Verification rules

- **Automatic harness (`make test`, see docs/testing.md).** What it covers
  (boot, network at boot, selftest, PMM leak, ATA probe flake) is validated by
  running `cd tools && make test`, without asking the user. Running `make
  test` is part of the done criterion of every feature (Definition of Done,
  A). A new case becomes mandatory whenever the feature has behavior that is
  observable over serial, screen or pcap. `make test-fast` (-icount) is only
  for quick iteration: it is not faithful and hides timing bugs, and never
  counts as "done".
- **`make test` NEVER runs `make clean` and never writes to the dev's
  `build/`.** It builds from scratch in its own directory (`build-test/`, via
  `make BUILD=...`) and copies a clean disk per case. This already cost the
  owner's `build/disk.img` once (a `make clean` run in their tree by mistake).
  Any automatic verification command follows the same rule: its own directory
  or a disposable worktree, never the dev's `build/`.
- The Safe Mode menu and restricted shell (case `safemode`) and the GRUB
  "previous release" entry (case `prev_release`) have had a harness case since
  0.24.0. Outside what the harness covers (the `edit` UI, the crash screen
  and reboot, real hardware, anything without a case in
  `tools/test/cases/`), the old rule still applies: NEVER run QEMU
  automatically to verify boot or capture a screenshot; give the exact
  command (e.g. "cd tools && make run", then the shell commands to type) and
  wait for the user to run it and paste the output.
- NEVER use long sleeps (>2s) in verification commands; the harness waits on a
  condition with a timeout, never for a fixed time.
- After any code change, ALWAYS run "make clean && make" (not just "make")
  before asking the user to test (`make test` already does the equivalent in
  its own `build-test/`), and confirm in the output that the relevant files
  were actually recompiled (look for the line "CC ../kernel/file.c" in the
  build log). A "make" without "clean" can silently skip recompiling if the
  dependency is not correctly declared in the Makefile, making the user test
  an old binary without knowing it.
- Never assume a test "passed" or "failed" without seeing the real output
  (from `make test` or pasted by the user). Do not infer from the fact that it
  compiled without errors that the runtime behavior is correct.

## Definition of Done (mandatory checklist — read before committing and before closing a phase)

Two things were systematically forgotten in earlier phases, and again in
Phase 19: the `CHANGELOG.md` entry under `[Unreleased]` and the pending-work
trail in `docs/TODO.md`. The phase was implemented and tested properly, and
the closing work (changelog and docs) was skipped without anyone noticing.
That is why this section is a literal checklist, not prose: every item must
actually be done, none is optional, and none may be skipped silently. The
sections "Documentation", "Mandatory CHANGELOG entry" and "End-of-phase
conventions" below detail HOW; this section says WHAT must be done and WHEN.

### A) During development — in every commit that closes a real subtask
(not in every changed line)

- [ ] If the formal technical documentation for it does not exist yet, leave
  a minimal trail in `docs/TODO.md`, in one of these two formats:
  ```
  WIP: document <feature> (files: path/a.c, path/b.h)
  TODO later doc. Related files: path/a.c, path/b.h
  ```
  Mandatory EVEN when what was done seems obvious — whoever writes the code
  has the freshest context, and recovering it later is expensive.
- [ ] Leave an entry in `CHANGELOG.md`, section `[Unreleased]` (Added /
  Changed / Fixed), describing the subtask. It applies to every task that
  edits any file in the repository, pure docs included. Do not leave it "for
  the polish".
- [ ] If the subtask touched code (`kernel/`, `user/`, `boot/`, Makefile),
  `cd tools && make test` was run with no FAIL and no XPASS (XFAIL is a known
  failure, with an item in `docs/TODO.md`). Report the PASS/FAIL table with
  the durations.

### B) In the final polish commit of any phase (the one that closes the phase, before the promotion `nightly` -> `current` -> `stable`)

All the items below, none skipped silently:

- [ ] **CHANGELOG.md — BLOCKING item, the most forgotten so far.** The
  `[Unreleased]` section really contains, in the file, ONE consolidated entry
  (Added/Changed/Fixed) covering the whole phase — not one entry per
  sub-phase, and without narrating a bug that was born and died inside the
  phase itself — and it is renamed to `## [X.Y.Z]` at closing. **The phase is
  NOT closed without that entry existing in the file.** Confirm by opening the
  file, not from memory.
- [ ] README.md banner edited by hand, its text still true; docs/README.md
  (docs index and source layout) up to date.
- [ ] `translations/` up to date with `README.md` and `ROADMAP.md`, stamps
  included (see "Translations"). Due before the push to `current`.
- [ ] ROADMAP.md in sync: finished work removed, what is left still accurate.
- [ ] `kernel/version.h` updated (`-nightly` suffix removed, phase and
  description).
- [ ] Every `docs/TODO.md` item belonging to the phase became real
  documentation in the right `docs/*.md` and LEFT `TODO.md` (the file keeps
  only the headers when the version closes).
- [ ] PROGRESS.md updated (current phase, technical debt, next phase).
- [ ] `docs/syscalls.md` checked against `kernel/syscall.h` (see the syscall
  numbers section).
- [ ] `tools/compat/<X.Y>/ABICHECK.BAPP` (`.ELF` up to 0.34) and `ABICHECK.out` in the closing
  commit (from 0.29, `tools/compat/README.md`): the `user/abicheck.bapp` of the
  closing build and a copy of `tools/compat/abicheck.out` whose first line
  names the release's ABI version. `release_checklist` fails without them,
  and the `compat` case runs every stored copy on each new kernel.
- [ ] A new or changed system call has its *since* and *status* in
  `docs/syscalls.md`, and a failure returns a code from `kernel/nos_errno.h`,
  never a bare -1 (docs/compatibility.md R6, R12).
- [ ] `make test` (faithful mode, not `test-fast`) with no FAIL and no XPASS,
  and selftest 100% passing in it. If the `selftest` case is still XFAIL, the
  user runs the selftest in QEMU and pastes the output. This is the
  `current` gate; the `stable` gate is the next item.
- [ ] The release gate `cd tools && make test-stable` passed on the closing
  commit (see "Promotion gates" in the Branch strategy section): it builds the
  release zip, then runs every `make test` case plus the `stable`-only ones
  against that zip. Do not skip it, and do not treat the CI run on `stable` as
  a substitute for running it before the tag.
- [ ] The closing commit promoted `nightly` -> `current` (it passed `make test`
  and its CI run on `nightly` is green, see "Branch strategy"), then `current`
  -> `stable`, with `make test` and the CI run on each of them green.
- [ ] After the `current` -> `stable` merge: annotated tag `vX.Y.Z` created and
  pushed to `origin` (see "Release tag" in End-of-phase conventions).
- [ ] `make snapshot` run IN THE TAG'S TREE and the resulting `tools/prev/`
  committed to `nightly` (see "Previous release snapshot").
- [ ] **GitHub Release published (`gh release create`) — blocking like the
  others: the version is NOT released with the tag alone; the Release must
  exist on GitHub.** With:
  - `booleos-X.Y.Z.zip` containing: the bootable ISO (built from the TAG's
    tree, in a clean worktree), a **CLEAN blank** disk image (32 MB FAT16
    regenerated from scratch via `tools/make_disk.sh`, with only the default
    `readme.txt` — NEVER the `build/disk.img` left over from running selftest,
    `make inject` or the SDK) and a `README.txt` inside the zip with the exact
    QEMU command to run without compiling anything (no `-display` and no
    `-no-reboot`; no text specific to one operating system — the audience is
    "people who don't want to compile"). Check with `mdir` that the zip's disk
    only has `readme.txt`.
  - The zip is the one `make test-stable` built and tested
    (`build-test/release/booleos-X.Y.Z.zip`, made by `tools/make_release.sh`):
    publish THAT file, never rebuild a second one by hand.
  - A second asset, `booleos-demo-X.Y.Z.zip`, made by `tools/make_demo.sh`
    from the TAG's tree: the site's "Try It" boots it (docs/demo.md). A
    release candidate (`X.Y.Z-rc.N`) is published as a GitHub pre-release.
  - Release title: `BooleOS X.Y.Z - <phase name>`. Description, in this order:
    the first line in bold `BooleOS X.Y.Z - Phase N: <phase name>`, the "Don't
    want to compile?" paragraph with the zip name and the QEMU link, the
    "Changes" section (header `## Changes`, subsections `####`) taken straight
    from the CHANGELOG `[X.Y.Z]` entry (Added/Changed/Fixed) and the link to
    the full CHANGELOG. Follow the format of the previous version's Release
    (`gh release view vA.B.C`).
  - Then run `tools/verify_release.sh vX.Y.Z` (tag annotated and on `stable`,
    Release not a draft, title and body format, zip asset with exactly ISO +
    clean disk + README, UEFI entry in the ISO) and `gh release view vX.Y.Z`.
- [ ] After the Release is published: update the website with
  `gh api -X POST repos/BooleSystems/BooleSystems.github.io/actions/workflows/update.yml/dispatches -f ref=<its default branch>`
  (same as `gh workflow run update.yml -R BooleSystems/BooleSystems.github.io`).
  If the token has no permission on that repository, note it in the release
  report and go on; the site catching up later does not block the release.

**Before closing ANY version (a PATCH counts, and so does a docs-only one),
read this whole file again (CLAUDE.md, not a summary of it), do the whole
release checklist, and verify it item by item against the real files before
saying it is done.** Standing rule from the owner: never check a version
without having read CLAUDE.md first and done what it prescribes for the stable
branch. The `release_checklist` case of `make test-stable` automates the
mechanical items (version, CHANGELOG, banner, SECURITY.md, PROGRESS.md,
syscalls table, TODO stubs, `tools/prev`, docs links, English text), but it
does not replace reading this section.

## Debug and temporary instrumentation

- Debug prints added during an investigation MUST write ONLY to serial
  (serial_putchar/serial_puts/serial_u32/etc), NEVER to VGA
  (vga_putchar/vga_puts), unless explicitly asked otherwise. The shell's
  "edit" command draws its own UI directly on the VGA screen (status bar,
  cursor, text), and any debug print to VGA mixes visually with the interface
  and breaks the test. This has happened multiple times in this project.
- Note: vga_putchar() already mirrors every character to serial
  automatically. NEVER write to serial manually AFTER calling a function that
  already uses vga_puts()/vga_putchar() internally — that duplicates the
  output on serial (it already caused a "duplicated print" bug that wrongly
  looked like a symptom of a syscall running twice). The same rule applies, in
  the future, to console_putc() and to msg() (see the sections on abstraction
  layers and on language/text output below): the mirroring to serial must
  live inside the abstract function, never duplicated by hand on top of it.
- Whenever you investigate a bug, prefer surgical counters/instrumentation
  (e.g. a global call counter, printing the exact value in one specific
  function) over rewriting logic "in the dark". Report the values found
  BEFORE applying any fix.
- At the end of an investigation, remove ALL the temporary debug prints added
  during it, but keep 100% of the fix logic. Run "make clean && make" to
  confirm the removal did not break the build, and list explicitly which
  files had debug removed.
- Never conclude "there is no bug" without first reproducing the exact
  reported scenario (including on a clean disk/state, if relevant — e.g.
  "rm -f build/disk.img && make disk" before testing FAT16 bugs).

## Technical conventions

- Strict C99, no libc (bare metal)
- NASM for assembly
- No dynamic allocation that does not go through the existing heap manager
  (kmalloc/kfree)
- Preserve compatibility with the FAT16/VFS already implemented
- Any change to the scheduler, interrupts, or hardware timing (e.g. probing
  ATA devices) deserves extra care with race conditions — never assume a
  fixed delay is enough where real status polling is the correct approach
  (e.g. the historical ATA probe bug that used a fixed 400ns delay instead of
  polling the BSY bit)
- Be careful with fixed-size arrays in disk structs (e.g. name[8]/ext[3]
  separate in FAT16 dirents): never index past the declared array size even if
  the memory layout looks contiguous — that is undefined behavior in C and
  already caused bugs where the debug print showed correct values but the
  logical comparison failed (the compiler may generate different code for a
  read outside the declared bounds). Always build an explicit buffer of the
  right size before comparing/combining fields like this.
- Be careful with duplicated logic: if a search/comparison function (e.g.
  fat16_find/dir_lookup) has an equivalent inline copy somewhere else in the
  code, a bug fixed in one copy is not automatically fixed in the other. When
  fixing a bug of this kind, look for identical patterns in other files before
  considering the problem solved.
- Functions that do low-level I/O (e.g. ata_write_sector) must clearly
  distinguish "the main operation failed" from "the subsequent
  confirmation/flush failed" — do not return a generic error that makes the
  higher-level caller (fat16_create, etc.) think nothing was written when
  something actually was.
- When adding a parameter that changes the behavior of a whole call chain
  (e.g. cwd_cluster in Phase 15, stdin_redirect/stdout_redirect in Phase 16),
  thread it explicitly through the whole chain (syscall → exec()/fork() →
  scheduler_spawn_* → process_spawn_*) instead of assuming implicit
  inheritance. exec() in BooleOS does NOT replace the calling process's image
  like POSIX exec() — it creates an entirely new, independent process_t via
  process_spawn_user(), so no field of the calling process reaches it
  automatically; only fork() copies fields directly parent→child, and even
  then each field must be copied explicitly in process_fork(), never as a
  "side effect". When planning any new feature that depends on process state
  (cwd, redirection, a future environment variable, etc.), check explicitly
  whether it has to go through both the fork() path and the exec() path before
  implementing — this already produced a real bug (Phase 15: cwd_cluster had
  only been thought out for fork(), exec() always reset to root) and almost
  produced another (Phase 16: the original pipe plan assumed POSIX-style
  fork()+exec() for the shell to launch pipeline commands, which would have
  created extra processes and never propagated the redirections, because
  exec() here does not replace any process).
- Any code that runs as part of Safe Mode (see the dedicated section below)
  must NEVER depend on process_spawn_user/fork/exec or on anything that goes
  through the scheduler — the purpose of Safe Mode is to survive bugs in
  exactly those subsystems.

## Portability rules (Phase 28, docs/compatibility.md)

These hold for every commit; `make test` fails when one is broken.

- Machine code lives only in `arch/` (the kernel, split in 27-B) and in
  `user/lib/arch/<arch>/` (libnos). No inline assembly and no `.asm` file
  anywhere else, in the kernel, `user/` or `sdk/` (case `source_rules`).
- Programs reach the kernel only through libnos: no hand-made `int $0x80`,
  no syscall numbers used directly in a program. A test that needs a raw
  call or a CPU fault on purpose uses `nos_syscall()` or `nos_debug_fault()`.
  Porting the programs to another architecture is then porting libnos.
- Every structure a system call exchanges (today `kernel/input_event.h` and
  `kernel/fb_info.h`) uses fixed-size fields only (`uint32_t`, `int16_t`
  and so on): no `int`, `long`, `size_t`, enum or pointer in the layout, no
  implicit padding. Its size and every field's offset are stated with
  `ABI_SIZE`/`ABI_OFFSET` (`kernel/abi.h`) right after the definition, so
  a change to the layout fails the build. A field is never moved or
  removed; a new one goes at the end, in a new version of the call.
- libnos passes system call arguments as `uintptr_t`, never `uint32_t`, so a
  pointer keeps its width. Programs never keep a pointer in a 32-bit integer.
- libnos, every program and the SDK sample also build for x86-64 with the
  host gcc and `-Werror` (case `portable_build`), against
  `user/lib/arch/x86_64/`, even though no 64-bit kernel exists yet. That
  build also uses `-funsigned-char` (plain `char` is unsigned on ARM and
  RISC-V) and fails on casts that raise alignment or change pointer width.
- A system call refuses what it does not know: an unknown number returns -1
  (logged on serial only, never on the screen), an unknown flag bit makes
  the call return -1. A new call that takes flags does the same from day one
  and gets a selftest for it.
- Every program carries the BooleOS ABI note (`kernel/abi_note.h`, defined
  once in libnos) and `exec()` checks it before loading. The ABI has its own
  version number. When a change adds, removes or changes a system call, a
  flag, a note key or a shared structure, move `BOOLEOS_ABI_MAJOR`/
  `BOOLEOS_ABI_MINOR` in the same commit: the minor number for a compatible
  addition and the major number only for a break. 35-C set the ABI to the
  1.0 candidate, `BOOLEOS_ABI_NOTE_REQUIRED` to 1 and the oldest accepted ABI
  to 1.0 (no pre-1.0 programs). The candidate is not final: while the
  release candidates are tested (`v1.0.0-rc.N`) it may still change, in
  place, if a test finds a problem; such a change is written in
  `docs/abi-review-1.0.md` and the stored 1.0 `compat` programs are rebuilt.
  It is frozen for good only at `v1.0.0`, which the owner tags after his own
  test. From `v1.0.0` no call or structure changes in place: a change gets a
  new number, and the old call stays, marked `obsolete` in
  `docs/syscalls.md`. Numbers 6 and 37 (removed in 35-C) are never reused.
- Integer code only, kernel and programs (`-mno-sse -mno-mmx -mno-80387` in
  every Makefile), until the kernel saves the FPU/SSE registers on a context
  switch. Do not remove those flags before that change.

The full list (R1 to R13), the reasons behind each rule and the phase that
applies the ones not enforced yet are in `docs/compatibility.md`. A rule
there that a check enforces belongs in this list too.

## Hardware abstraction layers (HAL)

- General principle: a hardware access function becomes a candidate for
  abstraction (e.g. `console_putc()`, `input_poll_key()`,
  `block_read_sector()`/`block_write_sector()`, `power_reboot()`/
  `power_shutdown()`, `boot_get_memory_map()`) when at least ONE of these
  conditions holds: (a) the code behind it is going to be rewritten anyway in
  this same task (the cost of wrapping it is ~zero), or (b) a second real,
  concrete implementation is already expected soon (not hypothetical).
- Do NOT abstract "in the dark": if there is only ONE implementation and no
  second one is planned with a concrete date/phase (e.g. PIC→APIC without SMP
  on the roadmap, PIT→RTC without a need for real time, a serial port with no
  real use beyond the debug mirror, PCI legacy I/O vs MMCONFIG), do NOT create
  the abstract interface yet — the risk of guessing the interface shape wrong
  outweighs the benefit. Wait for the second real implementation to appear.
- Every new HAL function must be pure C, architecture-neutral in its
  signature — the architecture-specific part stays hidden inside the
  implementation, never leaking to the caller. This matters especially for the
  day of a port to another architecture (e.g. ARM has no Multiboot2/port
  I/O/PIC — only the high-level C logic survives such a port, not the
  implementation behind the HAL function).

## Code language and text output

- Since v0.10.1, ALL new code (comments, boot messages, error strings, help
  text, identifier names) must be written in ENGLISH, without exception — do
  not reintroduce Portuguese in any new or edited file.
- This holds even if an existing file still has untouched stretches in
  Portuguese: when editing any part of a file, take the chance to translate
  nearby comments/strings that are still in Portuguese, if it is within the
  reasonable scope of the task.
- User prompts in the planning chat may still be in Portuguese (that does not
  change); only the code/output of the system itself must be 100% English from
  now on. Everything committed to the repository (code, docs, this file) is
  in English, except the files in `translations/` and the language links in
  `README.md` (see "Translations").
- **Centralized text output (from the phase that introduces the hardware
  abstraction layer):** every string that appears to the person using the
  system (boot message, shell error, Safe Mode menu text, etc.) must go
  through one central point (e.g. `msg(MSG_ID)`) instead of a loose string
  literal scattered through printf/vga_puts directly in the middle of the
  code. This is NOT a translation system — the table today has a single
  column, in English, which is the default and only language of BooleOS for an
  indefinite time (the system is already 100% English, this is just moving
  the text that already exists into a central table, not translating
  anything). The only goal now is to have a single output point, cheap to do
  early (it is pure repositioning of what already exists) and expensive to do
  late (new strings spread every phase). Do not build support for a second
  language, a language selector, or an extra table column until there is an
  explicit request for it — without a confirmed real need, it is a recurring
  cost in every future phase with no matching benefit.

## Documentation

- Documentation structure (since 0.35):
  README.md is for people who have never seen the project: what BooleOS is,
  what you can do with it, how to try it, what it is not. Short, no technical
  detail, no table of completed phases, no list of files or docs, few links.
  The version banner stays. docs/README.md is the technical index: one line per
  docs/<subject>.md and the source layout. ROADMAP.md holds only what is still
  to be done (goal/approach/risk/dependencies); what shipped is in
  CHANGELOG.md, not repeated there or in the README. docs/<subject>.md (one
  file per technical system, e.g. docs/memory.md, docs/syscalls.md,
  docs/testing.md, docs/setup.md) holds the detailed description of each
  system.
- **(Mandatory item of the "Definition of Done", A — not optional.)
  Documentation written DURING development on `nightly`, not only in the final
  polish:** every relevant code change leaves, at the very least, a
  pointer/stub in docs/TODO.md (or an equivalent centralized section) like
  "WIP: document <feature> (files: X, Y, Z)" — it does not need to be 100%
  complete at every commit, but it cannot be left without any trace until the
  final polish. Reason: whoever wrote the code has the freshest context;
  recovering that context later is expensive.
- WHENEVER a new phase/feature is completed and I confirm the test passed,
  update the documentation as part of the SAME task (do not wait for a
  separate request): the version banner in README.md (and its text, only if
  what a user can do changed); the relevant docs/<subject>.md (create a new
  file if the feature does not fit any existing one, and link it from
  docs/README.md); docs/syscalls.md if a new syscall was added; the source
  layout in docs/README.md if a new file was added; and remove the finished
  item from ROADMAP.md.
- This holds even if the original request does not mention the README or
  docs/ explicitly — updating the documentation is an implicit part of "phase
  completed", not a separate task that has to be requested.
- Never invent a new docs/ file or a documentation reorganization on your own
  outside this end-of-phase flow — if it is not clear which docs/<subject>.md
  a new piece of information should go in, ask before deciding.
- Before writing/updating any piece of technical documentation (build
  commands, setup, architecture, toolchain), verify it against the real
  code/scripts instead of assuming the old text is still right — this project
  has already had multiple rounds of outdated docs (wrong cross-compiler
  architecture in setup.md, a ramfs tool referenced as "to be implemented"
  long after it existed, a PMM size diverging from the real constant, a
  nonexistent make command documented as if it existed, a script that does not
  attach a disk being confused with the one that does). When auditing
  documentation, check every technical claim against the relevant source file
  (Makefile, script, header) before declaring the doc correct.

## Working memory (PROGRESS.md)

- EVERY new session must read PROGRESS.md BEFORE starting any task. It exists
  because the session has no memory of what was decided or discovered in
  earlier sessions beyond what is in the code and the git log — PROGRESS.md
  fills that gap with non-obvious architecture decisions and known technical
  debt.
- PROGRESS.md must be updated as part of the SAME task whenever a new
  architecture decision is made, or a new technical debt is identified or
  resolved — the same convention already applied to README.md for completed
  phases (it is not a separate task that has to be requested).
- PROGRESS.md must also reflect, at any moment, which sub-phase (letter) of
  the current phase is in progress — since a phase can now take several
  `nightly` pushes before closing (see the branch section below).
- PROGRESS.md must not duplicate README.md/ROADMAP.md/docs/ content (phase
  descriptions, syscall tables, etc.) — only reference the relevant
  file/section. README/ROADMAP/docs remain the project's public
  documentation; PROGRESS.md is internal working memory for future sessions.
- If PROGRESS.md grows past ~200-300 lines, the next session that notices
  must consolidate it before adding more content: technical debt that is
  already resolved must be removed (not stacked up as history — that is what
  the git log is for), and old but still relevant architecture decisions must
  be made more concise instead of accumulating indefinitely.

## Branch strategy

Three layers, from the least to the most trusted. Code only moves up, one layer
at a time: `nightly` -> `current` -> `stable`. The repository's default branch
is `stable`.

- `stable` = always only the last released/tagged version (it was `main` until
  0.24.2). It only receives a commit when a version really closes (release, or
  an urgent patch — see below), and only from `current`. Every release tag
  `vX.Y.Z` and every release zip comes out of it.
- `current` = only what passed. A commit gets here only if `cd tools && make
  test` passed on it (faithful mode, no FAIL, no XPASS) AND the CI run of that
  same commit on `nightly` is green. The AI promotes it, never by hand-editing
  or rewriting: a fast-forward of `current` to that exact `nightly` commit
  (`git push origin <sha>:current`), so `current` holds commits that were
  tested as they are. `current` is pushed to at the end of a unit of work whose
  tests passed, not at every session end; nothing broken or untested lands
  there. Its CI run (same workflow) confirms the promotion.
- `nightly` = all day-to-day work, tested or not. Free to push, build/selftest
  may be temporarily broken between pushes — but that is a last resort, not a
  default excuse: a bug found during the work must be fixed on the spot as the
  default behavior; leave it broken only when time has really run out.
- Push cadence to `nightly`: at the end of every completed item, AND at the
  end of every work session whether or not the item is finished — never end a
  session without a push to `nightly`.
- Critical bug found in the middle of large work: fix it on a branch cut from
  `stable`, run `make test`, merge it into `stable`, tagged as a patch (e.g.
  v1.0.1), then merge `stable` back into `current` and `nightly` before
  continuing the work. Never delete or force-push any of the three branches.
- **Releases of a maintenance branch (`release-0.X`, for example 0.34.4) are
  copied into the changelog of `nightly` too.** There is one CHANGELOG, ordered
  by version and not by date: the entry of each maintenance release is copied
  from its branch with its date and the mark `[release-0.X]`, below the
  entries of the main line (so 0.34.4 sits under the 1.0 release candidates
  although it came out later). Every release candidate of the main line gets
  a line, right after its first paragraph, saying which maintenance releases
  it includes ("Includes the fixes of 0.34.4"). When 1.0.0 closes, its entry
  summarizes the changes since 0.34.0, the point where the two lines split,
  and says that everything from 0.34.1 to the last 0.34.x is included. A
  security entry keeps the details out until the advisory, as everywhere
  else. Do this in the same task as the maintenance release.
- When the work on `nightly` is feature-complete to close a version: final
  polish (README, CHANGELOG, version.h, ROADMAP up to date) → `make test`
  passing → push to `nightly` → CI green → promote to `current` (fast-forward
  to that commit) → CI green on `current` → merge `current` → `stable` (merge
  commit) → CI green on `stable` → tag and release from `stable`. After the
  release, merge `stable` back into `nightly` (and `current`) so the three
  share history again, then the snapshot commit below.
- **Promotion gates (all automatic, nothing is left for the owner to run).**
  `nightly` has no gate. Each layer up adds checks on top of the layer below:
  - `current` = the full `cd tools && make test` (faithful mode) with no FAIL
    and no XPASS, plus a green CI run of that commit on `nightly`.
  - `stable` = everything `current` needs, plus `cd tools && make test-stable`
    (docs/testing.md, "Release gate"), which builds the release zip
    (`tools/make_release.sh`) and runs, against the zip's ISO and clean disk:
    1. `zip_artifact`: the zip holds exactly ISO + blank disk + README.txt,
       the disk only has the default `readme.txt`, the ISO has BIOS and UEFI
       boot entries, README.txt has the title and a QEMU command without
       `-display`/`-no-reboot`;
    2. `zip_uefi`: the ISO boots under UEFI (OVMF) to the shell;
    3. `stability`: 300 boots, any one without the disk fails the gate;
    4. `release_checklist`: the mechanical part of the Definition of Done (B)
       against the files (version without `-nightly`, CHANGELOG, banner,
       SECURITY.md, PROGRESS.md, syscalls table, `tools/prev`, English text);
    5. the previous version (`tools/prev`) still boots from GRUB
       (`prev_release`) and Safe Mode works (`safemode`: menu and restricted
       shell), both on the zip's ISO, as are `boot_ok`, `selftest`, `pmm_leak`,
       `ata_kill`, `ata_timeout`, `net_*`.
    The CI run on `stable` runs `make test-stable` (the workflow picks it by
    branch). After the release, `tools/verify_release.sh vX.Y.Z` checks the
    published tag and Release.
- Every `stable` release also becomes an extra, permanent entry in the GRUB boot
  menu, as the "previous" kernel — see the Safe Mode section below for why.

## Critical security fixes

A critical flaw (a way for a program or the network to take over the kernel, or
to reach what it must not) is fixed in private. This overrides the branch
strategy and the push rules below and above.

- Never push the fix, its test or a description of the flaw to the public
  `nightly`, `current` or `stable` before the release that carries it. Work in
  the private fork of a GitHub security advisory, or in a local branch.
- GitHub runs no CI in an advisory's private fork: run `cd tools && make
  test-stable` locally. A failed gate publishes nothing, as always.
- Code, tag and ISO go out together as a new version. Never publish an ISO
  without its source: the DOOM engine and other parts are GPL, and the old and
  new images can be compared anyway.
- The explanation of the flaw (advisory, CHANGELOG detail) is published a few
  days after the release.
- After the release, merge `stable` back into `current` and `nightly`.

## End-of-phase conventions (versioning)

- kernel/version.h is the ONLY source of truth for the project's version
  number (`BOOLEOS_VERSION`, `BOOLEOS_PHASE`, `BOOLEOS_PHASE_DESC`, and the
  composed strings `BOOLEOS_BANNER`/`BOOLEOS_SHORT_BANNER`).
- `MAJOR.MINOR.PATCH` scheme (since v0.14.1): MINOR is reserved EXCLUSIVELY
  for the number of a completed phase — never skip, never invent a MINOR that
  does not match a real completed phase recorded in CHANGELOG.md (`BOOLEOS_PHASE` follows the same number). PATCH is for
  intermediate work that is NOT a new phase — documentation reorganization,
  test tooling, small additive functions that do not change user-visible
  behavior, documentation fixes — and does NOT touch
  MINOR/`BOOLEOS_PHASE`/`BOOLEOS_PHASE_DESC`.
- **`-nightly` suffix (replaces the old, already discarded idea of a letter
  suffix `-a`/`-b`/`-c` per sub-phase):** while a version is being worked on in
  `nightly`, the number in version.h is `X.Y.Z-nightly`, where `X.Y.Z` is the
  NEXT version being built (e.g. after releasing v0.16.0, the work in progress
  is `0.17.0-nightly`). When it closes and merges into `stable`, the suffix
  drops and it becomes a clean `X.Y.Z`. NEVER use a sub-phase letter in the
  version number — the split into sub-phases (18-A, 18-B, etc.) is tracked
  only by commit/CHANGELOG text and by CHANGELOG.md, never in version.h.
- **"Unreleased" flow inside the CHANGELOG:** small intermediate work goes
  into CHANGELOG.md under a `## [Unreleased]` section at the top of the file
  (following the standard Keep a Changelog subsections: Added/Changed/Fixed/
  Security etc.), WITHOUT touching kernel/version.h. This can accumulate over
  several tasks and several `nightly` pushes — there is no need to "close" it
  each time. `kernel/version.h` is only updated when the user explicitly asks
  to "close" that version. Closing a version means: rename the CHANGELOG
  `## [Unreleased]` section to `## [MAJOR.MINOR.PATCH] - <summary>` (one entry
  per closed version, covering ALL the sub-phases that went into it — not one
  entry per sub-phase), remove the `-nightly` suffix from version.h, and only
  then promote `nightly` → `current` → `stable`. From now on, NEVER bump `kernel/version.h`
  automatically at the end of a small task — wait for the explicit request to
  "close" the version. This does not change the phase rule: a completed phase
  (MINOR bump) still triggers the full end-of-phase checklist below, including
  the version.h bump in the same commit.
- NO other file should have a hardcoded version string from now on — not
  kernel/main.c (uses `BOOLEOS_BANNER` from version.h), not user/shell.c (uses
  `BOOLEOS_SHORT_BANNER`, included via `-I` in user/'s Makefile, since
  version.h only has text macros, no kernel types/functions — safe to include
  in userland code), not tools/grub.cfg (generated at build time from
  tools/grub.cfg.in + kernel/version.h by the "GEN grub.cfg" rule in the
  Makefile — never edit build/grub.cfg directly, it is overwritten on every
  build; the generation script also decides, in that same step, whether the
  "GUI debug" menu entry goes in or not — see the Safe Mode section below). If
  you find a hardcoded version string anywhere new, it is a duplication bug
  and must be replaced with a reference to version.h (or, if it is a non-C
  file, generated at build time from it), not fixed by hand every time the
  version changes.
- Before finalizing any phase, fulfill the "Definition of Done" (B) at the
  start of this file AND go through this explicit checklist: kernel/version.h
  updated (`-nightly` suffix removed)? README (banner) and docs/README.md
  updated? the relevant docs/<subject>.md updated with the feature's detail?
  ROADMAP.md with the finished phase removed? CHANGELOG updated
  (a single entry, covering all the sub-phases)? PROGRESS.md updated (if
  applicable)? syscall.h checked against docs/syscalls.md's syscall table (see
  the rule below)? PROGRESS.md checked as the primary source of the phase
  number (see the rule below)? the hardcoded ASCII banner block in README.md
  (the code block right at the top, with "BooleOS vX.Y.Z - Phase N: ...")
  checked and updated to the new version — it is NOT generated automatically
  from version.h like the real boot banner or the grub.cfg, it has to be
  edited by hand every time (this has caused the same problem more than once)?
  `nightly` promoted through `current` into `stable`? Only consider the phase "completed" when all
  these points are in sync in the same commit.
- **Release tag (formal convention, no need to ask case by case):** every
  version closed and merged into `stable` gets an annotated tag `vX.Y.Z` (`git
  tag -a`, short message with the version and phase name) at the same moment
  as the merge, pointing at the closing commit on `stable`, and the tag is
  pushed to `origin`.
- **Previous release snapshot (`tools/prev/`):** right after creating the
  tag, and BEFORE starting the next phase, run `make snapshot` IN THE TAG'S
  TREE (a clean worktree or checkout of the tag, with `make clean && make`
  beforehand — never in the `nightly` working tree) and commit the resulting
  `tools/prev/` back to `nightly`. That way the GRUB "previous release" entry
  of the next version really is the previous release and not a build of the
  version in progress itself (this already happened when closing 0.18.0:
  `tools/prev/` held a nightly of itself and had to be redone from the v0.17.1
  tag). If the `snapshot` target does not exist yet in the tag (releases
  before 0.18.0), copy `build/booleos.elf` and `build/ramfs.img` to the same
  layout by hand.
- NEVER invent a version number for a phase that does not exist or was not
  requested — if you are not sure of the correct phase number, ask before
  deciding, do not assume.
- **MAJOR philosophy (from the day v1.0.0 exists):** MAJOR (e.g. 2.0) is
  reserved EXCLUSIVELY for a real compatibility break of the public interface
  (a removed syscall or one with incompatible behavior, an incompatible disk
  format) — never for a "big milestone" (support for a new architecture, GUI,
  networking, package manager — all of that is additive, so it is MINOR, no
  matter how large the implementation effort).

## Sub-phases inside a phase

- A phase becomes a candidate for splitting into letters (18-A, 18-B, ...)
  when it accumulates items too heterogeneous to close all at once in
  `nightly` without turning into a giant, risky push.
- When splitting, each sub-phase must be the SAME kind of work as the others
  inside the same phase (e.g. "fix something that exists and is wrong" is one
  kind; "build a new capability that did not exist" is another). If two
  sub-phases have fundamentally different "done" criteria (one only runs
  `selftest`, the other requires manual UI testing, for example) or one
  structurally depends on the other to make sense, consider separating them
  into different PHASES instead of sub-phases of the same phase — a sub-phase
  is for scope variation inside the same kind of work, not for stacking
  different categories just because they came up together in the conversation.
- Each sub-phase can become one or more `nightly` pushes (build/test may be
  broken between its pushes). Only when ALL the phase's sub-phases are ready
  AND tested together does the phase close as a single version (see the
  versioning section above).

## Push rule

- SCOPE: the rules in this section (including the pure-documentation
  exception below) only decide what justifies a push to `stable` (and to
  `current`, which also needs the tests described in the branch section), and
  never apply to `nightly`. `nightly` always accepts a push at the end of each
  completed unit of work or at the end of the session, with any content, pure
  documentation included.
- PUSH RULE: only recommend/do `git push` (to `stable`, see the branch section
  above) when at least one code file (`.c`, `.h`, `.asm`) was modified in this
  task — even if the change is non-functional (comment only, formatting only,
  a refactor with no behavior change). A code change always allows a push.
  Also, never end a work session without making that push, regardless of
  whether the item closed (cadence rule of the branch section).
- EXCEPTION: pure documentation (`README.md`, `ROADMAP.md`, `CHANGELOG.md`,
  `docs/*.md`, `PROGRESS.md`) alone does NOT allow a push — the work stays
  committed locally but is not pushed to the remote — UNLESS the documentation
  change fixes an omission from a code version ALREADY pushed earlier (for
  example: discovering that the README never documented a syscall that has
  existed in the code since an earlier version, and fixing that now). In that
  specific case, the documentation fix "retroactively updates" an already
  released version and therefore allows a push even without a code change in
  this task.
- When unsure whether a documentation change qualifies for the exception, ask
  the user before suggesting a push, instead of assuming.
- A push to `stable` only happens when closing/merging a version, or for an
  urgent critical patch (see the branch section) — never as part of the
  ordinary flow of a small task.

## End-of-phase conventions (syscall numbers)

- kernel/syscall.h is the ONLY source of truth for syscall numbers (the
  `#define SYS_*`). Whenever docs/syscalls.md's syscall table is written or
  updated, run a `grep` on syscall.h and check EVERY number in the table
  against the real value of the corresponding `#define` before writing —
  never restate a number "from memory" (from what was discussed in the
  conversation) nor copy it from an earlier version of the file without
  checking, even if it seems obvious that it did not change.
- When completing any phase that adds, removes, or renumbers a syscall, the
  end-of-phase checklist (see the versioning section above) MUST explicitly
  include: "grep syscall.h to confirm the current numbers match what
  docs/syscalls.md documents" — this is as mandatory as updating the version
  banner, not an optional check.
- If the grep finds any divergence (a number that changed, a new syscall with
  no table entry, or a table entry with no matching `#define`), fix
  docs/syscalls.md immediately as part of the same task — do not leave the
  divergence documented "for later".

## End-of-phase conventions (phase number / roadmap)

- PROGRESS.md is the PRIMARY source of which phase (and sub-phase) was the last
  one completed — not README.md, not CHANGELOG.md. This is deliberate:
  PROGRESS.md is the context file read at the start of every new session (see
  the "Working memory" section above), so if it is right, a future session
  already starts with the correct information even if it has not read the
  README/CHANGELOG yet.
- Whenever you need to confirm or update "what is the current phase" — whether
  to decide the next phase number or to review whether the banner/roadmap/
  changelog are up to date — check FIRST what PROGRESS.md → "Current status"
  says, and treat README.md/CHANGELOG.md as needing to be checked AGAINST that
  value, never the other way around. If the three diverge, PROGRESS.md is the
  tie-breaker (and the divergence itself is already a sync bug to be fixed in
  the other two).
- This exists because it already happened in this project: the version banner
  stayed 4 phases behind (stuck on "Phase 10" with Phases 11-13 already
  completed) without anyone noticing until an explicit audit asked for the
  check. A session that blindly trusts the README/CHANGELOG without checking
  against PROGRESS.md can silently repeat that same mistake.

## Mandatory CHANGELOG entry

(This section details the CHANGELOG item of the "Definition of Done", A and B,
at the start of this file: the entry cannot be postponed to the polish, and
the phase does not close without the consolidated entry existing in the
file.)

- EVERY task completed in this session — even if it is pure documentation,
  even if it does not allow a `git push` under the push rule already
  established — must get an entry in `CHANGELOG.md` under `[Unreleased]`, in
  the appropriate subsection (Added/Changed/Fixed/etc).
- This holds even for small tasks of reorganization, text correction, or
  adjustment of a `.md` file that change no system behavior — the goal is not
  to track "behavior change", it is to track "what was done in this session",
  so that future sessions (and the user themself) have a complete history of
  what has already been touched, without having to dig through the
  conversation history to find out.
- Skipping the CHANGELOG entry is only acceptable when the task is purely
  exploratory/read-only (e.g. "read this file and tell me what you think",
  with no real file edit) — any task that results in editing any repository
  file needs a matching CHANGELOG entry.
- When closing a version, `[Unreleased]` becomes ONE SINGLE `## [X.Y.Z]` entry
  — do not create one entry per sub-phase (18-A, 18-B, ...) inside the
  CHANGELOG; sub-phases are told apart in commit messages, not here.

## System configuration (key=value file)

- Format: plain text, one line per entry, `key=value` (e.g.
  `boot_fail_count=0`). No sophisticated parser, no structured format
  (JSON/XML) — splitting on `=` is enough.
- A single file, reused by everything that needs to persist simple state
  between boots (boot failure counter, keyboard layout, GUI background color
  when it exists, default text mode, etc.) — do not create one config file per
  feature.
- KEEP IT SMALL ON PURPOSE: the file must fit entirely in a single disk
  sector. This is not just economy — it is the write-atomicity guarantee (a
  sector is written whole or not at all, with no "half corrupted" state from a
  power loss midway). If this file ever grows to need more than one sector,
  THAT is the sign that the time has come to solve atomic writes for real
  (temporary file + rename) — do not add that complexity before it is a real
  problem.
- Read very early in `kernel_main()`, directly through a FAT16 function call —
  never via `exec`/a process (same restriction as Safe Mode).

## Safe Mode

- **Where it lives:** inside the SAME kernel binary, not a separate kernel nor
  a user process. Very early in `kernel_main()` — after only the indispensable
  minimum (PS/2, VGA text, ATA PIO) — a check of a boot flag (coming from the
  Multiboot command-line parameter, on x86; the function that reads that flag
  is the only point that needs reimplementation per architecture in the future,
  e.g. the `bootargs` Device Tree argument on ARM) decides whether to divert
  into the Safe Mode monitor loop. Safe Mode runs entirely in ring 0, BEFORE
  the scheduler, `process_spawn_user`, the switch to user mode, or
  `syscall.c`/`int 0x80` are initialized — never after. This is deliberate:
  the purpose of Safe Mode is to survive bugs in exactly those subsystems, so
  it cannot depend on them. This architecture (an early branch inside the same
  binary, instead of a second binary loaded via a separate Multiboot module)
  is also the most portable for a future architecture port, since it is not
  tied to the specific x86/GRUB boot protocol.
- **Automatic trigger:** a `boot_fail_count` counter in the config file (see
  the section above), incremented at the start of boot and reset only when the
  system confirms it reached a state considered "it worked" (shell or GUI
  loaded without hanging). After N consecutive failures (value to be defined
  in the implementation), it enters Safe Mode on its own.
- **TUI:** numbered menu with submenus for any action that needs more than one
  step — a destructive action (deleting a file) ALWAYS goes through explicit
  confirmation on its own screen, never straight from the main menu; an
  operation with a "check only" vs "check and repair" mode (fsck) also becomes
  a submenu, never an implicit decision.
- **Restricted shell:** BUILT-IN commands only — each one calls the low-level
  function (FAT16, VGA, PS/2) directly as an ordinary C function call, NEVER
  via `process_spawn_user`/`exec`. This holds even for a command with the same
  name as an existing userland program (e.g. `cat`) — if the normal `cat` is a
  separate binary launched via `exec`, Safe Mode's `cat` is its own minimal
  reimplementation, not a call to the usual `cat.elf`. No `run` command (or
  any way of launching an external process). `help` is a STATIC string (not
  generated dynamically from a dispatch table) — the Safe Mode command set is
  small and deliberately frozen, so the cost of keeping the string in sync is
  low; when adding/removing a Safe Mode command, updating the `help` string by
  hand is a mandatory part of the same task.
- **GRUB menu:** 4 entries — Default (GUI), GUI debug (the GUI with a
  universal terminal already open, which is the "system console" and mirrors
  to serial — only exists in a `nightly` build, decided at build time by the
  same script that already generates `tools/grub.cfg`, never detected at
  runtime), Text mode (the current VGA text mode), and Safe Mode. Restarting
  into GUI debug is also an option inside Safe Mode's "Reboot" submenu, always
  available there regardless of whether the main GRUB entry is visible.
- **Fallback beyond Safe Mode:** every time `current` is merged into `stable`
  (closing a version), the previous `stable` kernel binary must be preserved and
  become an extra, permanent GRUB entry ("BooleOS vX.Y.Z (previous)") — this
  covers the scenario Safe Mode alone does not cover (a bug in the boot/
  paging/GDT/IDT code itself, which runs before any Safe Mode flag is read).

## License

- Since `0.25.0-nightly` the code is GPL-3.0-or-later with a system call
  exception (kernel, tools, user programs) and MIT in `user/lib/` (from 0.27.0;
  LGPL-3.0-or-later in 0.25.0 and 0.26.0) and `sdk/`; up to 0.24.2 it was MIT
  (those releases stay MIT). `LICENSE` is the overview, the texts are `COPYING`
  and `LICENSES/`.
- Every new source file (`.c`, `.h`, `.asm`, `.py`, `.sh`, `.ld`, Makefile, `.in`)
  starts with the `SPDX-License-Identifier:` line of its directory (copy it from
  a neighbour). The `release_checklist` case fails a file without one. Do not
  copy code from a project with an incompatible license into the tree.

## Translations

- `README.md` and `ROADMAP.md` have translations in `translations/` (pt-BR,
  es, zh-CN, hi, fr), and so has `CHANGELOG.md`. The website builds its
  translated pages from them. `docs/` stays English only (Simplified Chinese
  docs may come later). The English file is always the source.
- **Translate before pushing** (owner's rule): before any push to `current`,
  `stable` or a `release-*` branch, every change to an English source file is
  translated into all the other languages. `nightly` has no such duty.
- A translation starts with `<!-- translation-source-sha256: HASH -->`, the
  first 16 characters of the SHA-256 of the English file it was made from
  (`sha256sum README.md | cut -c1-16`). Change the stamp only after
  translating the change. The website shows a translation only when the stamp
  matches, and `release_checklist` fails when it does not.
- The CHANGELOG is stamped entry by entry, so a new release only needs its
  new entry translated. Each translated entry (and the preamble) has the line
  `<!-- entry-sha256: HASH -->` above it. HASH is the first 16 characters of
  the SHA-256 of the English entry, from its `## ` line to the next one,
  without any `[release-X]` mark and without leading or trailing blank space:
  `release_checklist` prints the hash of every entry that has no translation.
  A changed English entry gets a new hash, so translate it again. An entry
  copied from a maintenance branch is translated on `nightly`; the website
  matches it to the release tag from there.
- A translation keeps the structure of the source (same headings in the same
  order), keeps code and commands as they are, and has links relative to
  `translations/`. The line of language links under the title of each README
  stays.

## Writing discipline: no AI-generated look

All public project text (README, CHANGELOG, CONTRIBUTING, code comments,
social media posts, issue templates) goes through the skill
`.claude/skills/de-ai-writing/` before it is considered final. This is not
about hiding that the project is made by AI (the project is literally 100% AI
and that is public), it is about the text itself not regressing into the
generic, inflated phrasing that any "AI slop" detector spots from afar. Facts,
numbers and claims never change, only how they are said.
