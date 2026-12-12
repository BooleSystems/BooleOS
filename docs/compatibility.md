# Compatibility

This file is the long-term plan for keeping programs working: across BooleOS
versions, and across the architectures BooleOS will run on after 1.0. It has
three parts. The rules that apply now (section 3), the work each remaining
phase does for compatibility (section 4), and what other systems ran into,
mapped to what it means here (section 5).

Status: plan. Nothing in this file is enforced yet unless the rule says which
check enforces it. Phase 29 turns most of it into code and tests.

## 1. What is promised, and from when

**Before 1.0: nothing.** Any syscall, structure or behavior can change in any
0.x release, as `CHANGELOG.md` already says. Programs built for 0.x are not
expected to run on 1.0. The rules below still apply now, because every one of
them is cheap before the freeze and expensive after it.

**From 1.0:** a program built for BooleOS 1.x on an architecture keeps running,
unchanged, on every later 1.x release on that architecture. Only a 2.0 may
break that, and only with the notice described in section 4.

**What the contract covers.** Three things, per architecture:

- the system call interface: numbers, arguments, results, error values,
  structure layouts, and the documented behavior of each call;
- the executable format the loader accepts (ELF, the address range, the
  process start state);
- the documented behavior of the system as seen from a program (file system
  semantics, what `exec()` passes, what the console does with control bytes).

**What the contract does not cover:** anything not written down in
`docs/syscalls.md` or another `docs/*.md` file, kernel internals, and the kernel
driver interface (see section 6).

**Why the kernel ABI is the contract, not libnos.** Every BooleOS program links
libnos statically. The `int 0x80` stubs are copied into each program at build
time, so a 1.0 program carries its own copy of the 1.0 syscall numbers and
calling convention. Fixing libnos later does not reach programs that are
already built. This is the Linux model, where the kernel promises the syscall
interface itself ("not breaking user space"). It is not the macOS or Windows
model, where the stable interface is a shared library and the kernel is free to
change: Apple says plainly that a statically linked binary "assumes binary
compatibility at the kernel system call interface, and we do not make any
guarantees on that front" (QA1118). BooleOS has chosen static linking, so it
has to make the Linux promise.

**Two kinds of compatibility, kept apart:**

- *Binary compatibility*: the same compiled file runs. Promised per
  architecture, from 1.0.
- *Source compatibility*: the same source builds for another architecture and
  works there. This is what lets ports happen without rewriting every program.
  It depends on the rules in section 3 (R1, R2, R7, R8), and is checked by the
  second-architecture build (R9).

## 2. Principles

1. **Do not break running programs.** After 1.0, a change that makes a working
   program stop working is a bug, whatever the change fixes. The exception is a
   security hole that cannot be closed any other way; then the change is the
   smallest one that closes it, and it is listed in the CHANGELOG under
   Security.
2. **Add, do not change.** New behavior gets a new syscall number, a new flag
   or a new field. Old numbers keep their old behavior (this is already the
   direction of Phase 29).
3. **One layout everywhere.** Every structure and value that crosses the
   syscall boundary has the same size, offsets and meaning on every
   architecture. Only the instruction that enters the kernel and the registers
   that carry arguments differ.
4. **Unknown means error.** A syscall number, flag bit or reserved field the
   kernel does not know is rejected, never ignored. Ignoring it is what makes a
   bit impossible to give a meaning later.
5. **A promise is only as good as its test.** Each rule here has a check in
   `make test`, `release_checklist` or CI, or it is listed as not enforced yet.
6. **Architecture code stays in `arch/`.** Everything else is plain C that
   builds for any target.
7. **Native first, translation last.** A new architecture gets native builds
   of the programs (from the same sources). A binary translator for old x86-32
   programs is the last resort, for programs whose source is gone.

## 3. Rules that apply now

Each rule says why, then how it is (or will be) checked.

### R1. Programs call the kernel only through libnos

No `int 0x80`, no other inline assembly and no raw syscall numbers in `user/`
or `sdk/` outside `user/lib/`.

*Why:* it keeps the entry mechanism one file per architecture, so a port
replaces that file and nothing else. It also lets libnos change how a call is
made before 1.0 without touching every program.

*Today:* `user/shell.c` (the `crash` command) and `user/selftest.c` (the
invalid-syscall test) use inline assembly. Both become small libnos helpers
(for example `nos_debug_fault()` and `nos_syscall_raw()`, the second one
documented as "tests only"), or an explicit allowlist in the check.

*Check:* extend the `source_rules` case to `user/` and `sdk/` (it already fails
assembly outside `arch/` for `kernel/` and `include/`).

### R2. Shared ABI headers use fixed-width types and explicit layout

In every header that user programs and the kernel share (`kernel/syscall.h`,
`kernel/input_event.h`, the future framebuffer and stat structures):

- only `uint8_t` .. `uint64_t` and `int8_t` .. `int64_t` in structures; never
  `int`, `long`, `size_t`, `bool`, an `enum` type, a pointer or a bitfield;
- every field at an offset that is a multiple of its own size, and the
  structure size a multiple of 8, with padding written out as `reserved`
  fields;
- a compile-time size check next to each structure, C99 style:
  `typedef char input_event_size_check[(sizeof(input_event_t) == 16) ? 1 : -1];`.

*Why:* on i386 a `uint64_t` inside a structure is aligned to 4 bytes, on x86-64
to 8. The same C structure then has two layouts, and Linux needed a whole
"compat" translation layer for exactly that (the kernel's ioctl guide warns
against it by name). Natural alignment gives one layout on i386, x86-64, ARM
and RISC-V. `input_event_t` (16 bytes, fixed types) already follows this and is
the model.

*Check:* a host test builds each shared header with `gcc -m32` and `gcc -m64`
and compares `sizeof` and `offsetof` of every field (part of R9).

### R3. Pointers inside structures are 64-bit integers

A structure field that holds an address is `uint64_t`, filled with
`(uint64_t)(uintptr_t)p`. Pointers passed directly as syscall arguments stay
register-sized.

*Why:* the same rule Linux gives for ioctl structures. It keeps R2 true on a
64-bit kernel and makes a 32-bit program on a 64-bit kernel (section 4, after
1.0) a matter of zero-extending, not rewriting structures.

### R4. Time, sizes and offsets are 64-bit before the freeze

- Time crosses the ABI as `uint64_t` nanoseconds (monotonic since boot, and
  wall clock since 1970 when there is a clock). Never as a 32-bit second count
  and never as timer ticks.
- File sizes and offsets are `uint64_t` (`lseek`, Phase 31; FAT32, Phase 32).
- A 64-bit result is returned through a structure the program passes in, not
  split across two registers, so the convention is the same on every
  architecture.

*Why:* Linux had to add new 64-bit time syscalls to every 32-bit architecture
to fix the year 2038 problem, years after the fact, and old binaries on those
systems still break in 2038. `SYS_UPTIME` today returns 32-bit ticks at 100 Hz,
which wraps after about 497 days, and the ping timeout is given in ticks. Linux
also learned that exposing the tick rate is a trap: when the kernel tick
changed from 100 Hz, programs that had assumed 100 had to be shielded with a
fixed `USER_HZ` value. BooleOS should not expose its tick rate at all.

### R5. Reject what is not known

- An unknown syscall number returns an error, quietly. Today the kernel also
  prints a yellow line on the console, which a program can then trigger at
  will; the message moves to serial only.
- Unknown flag bits make the call fail. Today `SYS_INPUT_EVENT` ignores bits it
  does not know.
- `reserved` fields in structures the program passes in must be zero, or the
  call fails.
- A structure that may grow carries its own size as its first field. The
  kernel accepts a smaller size from an older program and fills in defaults; it
  accepts a larger size only if the extra bytes are zero.

*Why:* Linux `openat()` ignores unknown flag bits, so for years new flags could
not be added safely to it; `openat2()` was added to fix that, with a size field
and a hard error for unknown bits. Doing it from the start costs nothing.

*Check:* selftest cases for each flag-taking syscall: an unknown bit fails, a
nonzero reserved field fails.

### R6. One error convention, written down

Results from -4095 to -1 are errors, each with a named constant in a shared
header (`NOS_ENOENT`, `NOS_EINVAL`, ...). Today most calls return a bare -1, and
`SYS_PING` uses -1 to -5 with its own meanings. The numbers are frozen with
the rest at 1.0; new errors may be added, existing ones keep their number.

### R7. Assembly lives only in `arch/` and one libnos file per architecture

The libnos syscall stubs move to `user/lib/arch/x86/` (one small file), so
`user/lib/booleos.c` is plain C. Same for the startup code of programs
(`crt0`), when there is one.

*Check:* `source_rules` (R1).

### R8. No hidden assumptions about the machine

- **Page size** comes from one constant in an `arch/` header, never a literal
  4096. Android had to move to 16 KB pages in 2025, and every library with a
  hard-coded 4096, or an ELF aligned to 4 KB, had to be rebuilt; Google set a
  store deadline for it. BooleOS programs should be linked with segments
  aligned to the largest page size any target may use (64 KB is a safe value
  that costs only address space), so a future port with bigger pages loads
  them unchanged.
- **Byte order:** BooleOS is little-endian on every target. This is written
  down, not assumed.
- **Pointers and integers:** no cast of a pointer to `uint32_t` outside `arch/`.
  The kernel's syscall handlers hold user addresses as `uint32_t`; they get a
  `uaddr_t` type from `include/arch/` instead.
- **`char` signedness:** plain `char` is signed on x86 and unsigned on ARM and
  RISC-V. Code that compares bytes uses `uint8_t`, or casts explicitly.
- **Memory ordering:** x86 keeps stores in order (TSO); ARM and RISC-V do not.
  Code that shares data with a device (AHCI, xHCI and e1000 rings) or between
  CPUs uses barrier helpers from `include/arch/cpu.h` (`cpu_wmb()`,
  `cpu_rmb()`, `cpu_mb()`), even where x86 would work without them. On x86 they
  compile to almost nothing. A missing barrier is invisible on x86 and becomes
  a random hang on ARM. Apple's Rosetta needed a hardware TSO mode in the M1
  for exactly this reason.
- **Unaligned access:** reading a 32-bit value from a byte buffer (network
  packets, disk structures) goes through byte-wise helpers, never a cast
  pointer. x86 forgives unaligned loads; some ARM and RISC-V cores fault or are
  slow.

*Check:* the second-architecture build (R9) with `-funsigned-char`,
`-Wcast-align`, `-Wpointer-to-int-cast` and `-Wint-to-pointer-cast` as errors.

### R9. CI builds the portable code for a second architecture

A CI job builds libnos, every user program, the SDK template and the portable
kernel files (everything outside `arch/`) for x86-64 (`gcc -m64 -ffreestanding
-nostdlib`), with the warnings of R8 as errors, and runs the R2 layout test.
Later a RISC-V or ARM64 cross compiler joins it. Nothing is linked or booted;
the job only proves the code is not tied to i386.

*Why:* this is the cheapest way to keep "portable" true. Every source that only
ever built for one architecture turns out to depend on it somewhere.

### R10. Executables say which ABI they need

From the ABI freeze, every program carries a small ELF note (`PT_NOTE`, owner
`"BooleOS"`) with the ABI version it was built for. The loader refuses a
program that needs a newer ABI with a clear message ("needs BooleOS X.Y or
later") instead of crashing later on an unknown syscall. Programs without the
note are pre-1.0 and are refused from 1.0 on.

The loader already checks `ELFCLASS32`, little-endian, `ET_EXEC` and `EM_386`;
a port adds its own machine type, and a 64-bit kernel that also runs 32-bit
programs picks the entry path by the ELF class.

### R11. No undocumented behavior that programs can rely on

People build on whatever works, documented or not. Raymond Chen's accounts of
Windows keeping old programs alive are mostly about programs that used
behavior nobody promised; a glibc change to `memcpy` broke Flash on Linux in
2010 because Flash copied overlapping memory, which `memcpy` never allowed.
Things to settle before 1.0:

- **Process start state.** Today `jump_to_usermode` enters a program with
  `eax` = entry point, `ecx` = stack, and whatever the kernel left in `ebx`,
  `esi`, `edi`, `ebp`, plus the kernel's EFLAGS. Something will come to depend
  on that. Define it: all general registers zero except the stack pointer and
  instruction pointer, EFLAGS with only the interrupt flag set, and `argc`,
  `argv` (and later the environment) on the stack in a documented layout
  (Phase 31).
- **Text meant for people is not an interface.** `SYS_PS`, `SYS_READDIR`,
  `SYS_PCI_LIST` and `SYS_USB_LIST` print to the console. Either their output
  is documented as human-readable and free to change, or they get data
  versions that fill a fixed-layout structure, and programs use those.
- **The CPU baseline is written down.** Today the kernel does not save x87 or
  SSE registers on a context switch, so two processes using floating point
  would corrupt each other. Until that changes, the documented baseline is
  "i686, integer only", and the SDK builds with `-mno-sse -mno-mmx`. Saving the
  FPU state (`fxsave`) comes before 1.0, because DOOM and anything else from
  outside will eventually use floating point.

### R12. Every ABI change is recorded

`docs/syscalls.md` gets two columns: *since* (the version that added the call)
and *status* (stable, testing, obsolete), the same three states Linux's
`Documentation/ABI` uses. An obsolete call keeps working; it only stops being
recommended. Every change to a call is a CHANGELOG line.

*Check:* `release_checklist` already compares `docs/syscalls.md` with
`kernel/syscall.h`; it gains the two columns.

### R13. Compatibility code is attack surface

Every translation or second entry path is a place where checks get forgotten.
CVE-2010-3081 was a privilege escalation in Linux's 32-bit compatibility layer,
used in the wild. In 2026 the Linux x32 ABI is being retired, partly because
almost nobody used it and it was still code to secure. So:

- one ABI per architecture, never a second "variant" like x32;
- a compatibility path (32-bit programs on a 64-bit kernel, an old syscall kept
  for old programs) calls the same validation (`validate_user_ptr` and
  friends) as the normal path, and gets its own cases in the syscall fuzzer;
- an old syscall kept for compatibility is implemented on top of the new one
  when possible, so there is one copy of the logic.

## 4. Plan by phase

**Phase 28 (GUI).** The framebuffer and window calls follow R2 from day one:
pixel format, width, height and stride as `uint32_t` in fixed structures, no
pointers to kernel memory handed to programs. Input already does this.

**Phase 29 (syscall compatibility).** This is where most of section 3 becomes
code:

- go through every syscall: keep, rename, replace or remove, while removal is
  still free;
- R4 (64-bit time), R5 (unknown flags and reserved fields fail, size field in
  growable structures), R6 (error codes);
- R1 and R7 (stubs into `user/lib/arch/x86/`, `source_rules` covers `user/` and
  `sdk/`), R9 (second-architecture CI job and the layout test);
- R10 (ELF note and loader message), R12 (*since* and *status* columns);
- split `docs/syscalls.md` into the call list, which is the same everywhere,
  and a short "x86 32-bit binding" section: `int 0x80`, number in `eax`,
  arguments in `ebx`, `ecx`, `edx`, result in `eax`;
- the `compat` case already planned in ROADMAP: stored binaries from each
  release, run on the current kernel;
- **multi-architecture programs.** An app is a directory (or an archive of one)
  with one ELF per architecture and a `key=value` manifest: name, version, the
  architectures it contains, the minimum ABI. A 32-bit-only system ignores the
  other ELF files. This is a file layout, not a package manager (the ROADMAP
  already decided against one).

**Phase 30 (audit fixes).** Per-process fault isolation: a fault in one program
kills that program, not the system. Compatibility depends on it; an old program
with a bug must not take down a new system.

**Phase 31 (polish).** 64-bit `lseek`, `argc`/`argv` and the defined start state
of R11, FPU state saving.

**Phase 32 (FAT32 and installer).** 64-bit sizes and LBAs in every call and
structure that touches the disk.

**Phase 33 (tests outside QEMU).** Run the `compat` programs on Bochs and
VirtualBox too. Emulators differ in exactly the undefined corners (start
registers, FPU state, timing) that programs end up depending on.

**Phase 34 (DOOM, 1.0).** DOOM is the model of a portable program: no assembly,
all platform code in its `i_*` files, those written only against libnos. Use an
engine base that already builds as 64-bit on a normal host, and add DOOM to the
second-architecture CI build (R9). If it builds there without changes, the
rules work.

**Before the freeze, minimal x86-64 boot** (already in ROADMAP): when it boots,
run the portable selftests on it, not only the boot banner.

**After 1.0:**

- **x86-64 native port**, plus a 32-bit entry path so x86-32 programs keep
  running on it. Windows does this with WOW64 and Linux with its ia32
  emulation. Thanks to R2 and R3 the structures need no translation; the entry
  path only widens 32-bit pointers to 64 bits and calls the same handlers.
- **ARM64, RISC-V, LoongArch native ports.** Programs are rebuilt from source
  for them; the app layout of Phase 29 carries one ELF per architecture.
- **An x86-32 translator for old programs** on those architectures only if real
  programs without source need it, and then for whole processes only. Apple's
  Rosetta and Windows on ARM do not let translated and native code share a
  process (ARM64EC is the exception, and it needed a special ABI to get there);
  a BooleOS translator would not either. It would also need the barrier work of
  R8, or very slow emulation of x86 memory ordering.
- **Portable code format.** For programs that should run everywhere without a
  rebuild, adopt WebAssembly with a pinned WASI version instead of inventing a
  bytecode. Compile it to native code at install time, the way Android's ART
  runs `dex2oat` when an app is installed, or start with an interpreter. Pin the
  version on purpose: WASI 0.1 to 0.2 was a redesign that needed an adapter.
- **32-bit becomes LTS** in the 1.x release where the other ports are ready.
  The LTS line keeps the same ABI and gets the `compat` suite on every fix.
  Anything that will be removed is announced at least one full release line
  ahead. Apple started warning about 32-bit apps more than a year before
  Catalina dropped them, and Rosetta itself is now on a schedule: Apple says
  it stays general through macOS 27 and then covers only a subset aimed at
  older games. Ubuntu announced in 2019 that it would drop i386, then took
  most of it back within days after Steam and Wine users objected. Old games
  are the programs nobody can rebuild.

## 5. Lessons from other systems

| What happened | Could it happen here? | Rule |
|---|---|---|
| Linux: struct layouts differ between i386 and x86-64 (`u64` alignment, `long`), so a compat layer translates them | Yes, as soon as there is a 64-bit kernel | R2, R3 |
| Linux: 32-bit `time_t` breaks in 2038; new time syscalls had to be added to all 32-bit architectures | Yes, `SYS_UPTIME` is 32-bit ticks and wraps in ~497 days | R4 |
| Linux: programs assumed the 100 Hz tick; `USER_HZ` had to stay fixed when the tick changed | Yes, tick units are visible today | R4 |
| Linux `openat()` ignores unknown flags, so new flags could not be added safely; `openat2()` fixed it with a size field | Yes, `SYS_INPUT_EVENT` ignores unknown bits | R5 |
| Linux: CVE-2010-3081, privilege escalation in the 32-bit compat path | Yes, once a 32-bit path exists on a 64-bit kernel | R13 |
| Linux x32: a second ABI on one architecture, little used, retired in 2026 | Only if we add one | R13, section 6 |
| glibc `memcpy` change broke Flash, which copied overlapping memory | Yes, programs will use whatever behavior they find | R11 |
| Windows: 64-bit Windows has no 16-bit support at all | Same shape: old x86-32 programs on non-x86 ports | Section 4 (entry path, translator) |
| Windows/WOW64, macOS/Rosetta: 32-bit and 64-bit (or x86 and ARM) code cannot share a process | Yes, for libraries loaded into a program | Section 6 |
| Windows on ARM: kernel-mode anti-cheat drivers cannot be emulated; vendors had to port them | Yes, for any driver | Section 6 |
| macOS: static binaries get no syscall guarantee, by policy | We chose static linking, so we must give it | Section 1 |
| macOS Catalina dropped 32-bit apps; abandoned apps and games died | Yes, when the 32-bit line ends | Section 4 (LTS, notice) |
| OpenBSD `pinsyscalls`: Go issued raw syscalls and had to move to libc, which took years | Yes, if programs skip libnos | R1 |
| Apple M1: x86 memory ordering had to be emulated with a hardware mode | Yes, for drivers and shared memory on ARM/RISC-V | R8 (barriers) |
| Android: 64-bit requirement found apps stuck on 32-bit-only SDKs (Unity, Adobe AIR) | Yes, for a library shipped only as x86-32 objects | R9, multi-arch apps |
| Android: 16 KB pages broke hard-coded 4096 and 4 KB-aligned ELF files | Yes, ARM64 kernels often use 16 or 64 KB pages | R8 (page size, 64 KB alignment) |
| Ubuntu 2019: i386 drop announced, reversed after Steam and Wine users objected | Yes | Section 4 (notice) |
| WASI 0.1 to 0.2 changed the interface and needed an adapter | Yes, if we pick an unpinned standard | Section 4 (pin the version) |
| Raymond Chen: one broken old program makes people skip the upgrade | Yes | Principle 1, `compat` case |

## 6. What will not be supported

Saying it now is cheaper than walking it back later.

- **A stable kernel driver or module interface.** Drivers live in the kernel
  tree and change with it. Programs get a stable ABI; drivers do not.
- **Mixing architectures in one process** (a 32-bit program loading 64-bit
  code, or translated code calling native code).
- **16-bit and virtual 8086 programs.**
- **Programs built before the ABI freeze** (anything without the R10 note).
- **A second ABI on the same architecture** (nothing like x32).
- **Programs that issue `int 0x80` themselves** for anything beyond the
  architecture they were built for. They keep working on x86-32 (and on the
  x86-64 32-bit path); a translator, if one ever exists, does not promise them.
- **Per-application compatibility patches** keyed on a program's name (the
  Windows "shim" database). If old programs break, the kernel is wrong.
- **Undocumented behavior.** If a program depends on it and it is reasonable,
  it gets documented and tested; otherwise it may change.
- **Big-endian targets.**

## 7. Open questions

- Wall-clock time needs a clock source (RTC, later network time); until then the
  wall-clock call returns an error. Decide whether it exists at 1.0.
- Whether the 32-bit entry path on x86-64 is part of the first 64-bit release
  or comes later.
- The exact name and fields of the ABI note (R10) and the app manifest (Phase
  29).
- Whether `SYS_PS` and the other console-printing calls get data versions
  before 1.0 or are declared "for people only".

## 8. Sources

- Linux ABI stability levels: https://www.kernel.org/doc/Documentation/ABI/README
- Linus Torvalds on not breaking user space (2012): https://lkml.iu.edu/hypermail/linux/kernel/1211.1/02016.html
- `openat2()` and extensible structures: https://man7.org/linux/man-pages/man2/openat2.2.html
- Linux ioctl ABI guidance (fixed types, `u64` alignment, compat_ioctl): https://docs.kernel.org/driver-api/ioctl.html
- Year 2038 work on 32-bit Linux: https://lwn.net/Articles/777152/
- CVE-2010-3081: https://www.cve.org/CVERecord?id=CVE-2010-3081
- Retiring the x32 ABI (2026): https://lwn.net/Articles/1074897/
- `USER_HZ` and the kernel tick: https://man7.org/linux/man-pages/man7/time.7.html
- glibc `memcpy` and Flash: https://lwn.net/Articles/417287/
- WOW64: https://learn.microsoft.com/en-us/windows/win32/winprog64/wow64-implementation-details
- 64-bit Windows and 16-bit programs: https://learn.microsoft.com/en-us/windows/win32/winprog64/running-32-bit-applications
- ARM64EC: https://learn.microsoft.com/en-us/windows/arm/arm64ec
- Windows on Arm and anti-cheat drivers (2024): https://devblogs.microsoft.com/directx/step-forward-for-gaming-on-arm-devices-2024
- Raymond Chen on application compatibility (2003): https://devblogs.microsoft.com/oldnewthing/20031224-00/?p=41363
- Rosetta limits: https://developer.apple.com/documentation/apple-silicon/about-the-rosetta-translation-environment
- Apple QA1118, static linking: https://developer.apple.com/library/archive/qa/qa1118/_index.html
- 32-bit app compatibility with macOS: https://support.apple.com/en-us/103076
- OpenBSD `pinsyscalls` and Go: https://lwn.net/Articles/959883/
- Apple M1 TSO mode in Linux (2024): https://lore.kernel.org/asahi/20240411-tso-v1-1-754f11abfbff@marcan.st/T/
- Android 64-bit requirement: https://android-developers.googleblog.com/2019/01/get-your-apps-ready-for-64-bit.html
- Android 16 KB pages: https://developer.android.com/guide/practices/page-sizes
- Android ART and `dex2oat`: https://source.android.com/docs/core/runtime/configure
- WASI 0.2: https://bytecodealliance.org/articles/WASI-0.2
