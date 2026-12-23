# Compatibility

This file is the long-term plan for keeping programs working: across BooleOS
versions, and across the architectures BooleOS will run on after 1.0. It has
three parts. The rules that apply now (section 3), the work each remaining
phase does for compatibility (section 4), and what other systems ran into,
mapped to what it means here (section 5).

Status: applied in part from 0.28.0. Each rule in section 3 says what checks
it today; [where each rule stands](#where-each-rule-stands) gives the phase for
the rest. Phase 29 turns most of what is left into code and tests. The rules
that a check enforces are also in `CLAUDE.md` ("Portability rules"), which
every change follows.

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

*Done in 0.28:* the shell's `crash` command and `selftest`'s raw-call test
use the libnos helpers `nos_debug_fault()` and `nos_syscall()` (both documented
as for tests), and every wrapper in `user/lib/booleos.c` goes through
`nos_arch_syscall()` in `user/lib/arch/x86/nos_arch.h`.

*Check:* the `source_rules` case fails on an assembly file or inline assembly
in `user/` or `sdk/` outside `user/lib/arch/`.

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

*Check (0.28):* each shared structure states its size and every field's
offset with `ABI_SIZE` and `ABI_OFFSET` (`kernel/abi.h`), which fail the
compile when the layout differs. The i686 build and the x86-64 build of R9 both
include the headers, so one layout holds in 32 and 64 bits. `fb_rect_t` got a
`reserved` field in 0.28 to make its size a multiple of 8 (24 bytes).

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

*Done in 0.29:* `SYS_CLOCK` returns nanoseconds since boot as a `uint64_t`
through a pointer, from a 64-bit tick count that does not wrap, and
`SYS_ICMP_ECHO` takes its timeout in milliseconds and gives the round trip in
nanoseconds. `SYS_UPTIME` and `SYS_PING` are obsolete. The realtime clock id
exists and returns `-ENODEV` until there is an RTC driver.

*Done in 0.31 and 0.32:* `SYS_SEEK` takes and returns the position as an
`int64_t` through a pointer, and the disk calls of 0.32 carry sector numbers
and sizes as `uint64_t` in their structures. Inside the kernel, block sector
numbers are still 32-bit (2 TB); that can widen without an ABI change.

### R5. Reject what is not known

- An unknown syscall number returns an error, quietly. Today the kernel also
  prints a yellow line on the console, which a program can then trigger at
  will; the message moves to serial only.
- Unknown flag bits make the call fail. Today `SYS_INPUT_EVENT` ignores bits it
  does not know.
- `reserved` fields in structures the program passes in must be zero, or the
  call fails.
- A structure that may grow carries its own size as its first field, and one
  rule holds for every call that has one (`user_struct_extra()` in
  `kernel/syscall.c`): a size smaller than the structure the kernel knows is
  `-EINVAL`, a larger one is accepted only if every byte past the known end
  is zero (and the whole thing is at most 4096 bytes), and the kernel reads
  and writes only the bytes it knows. This is the rule for a structure the
  program **fills in** (the input class). A structure the kernel **only
  fills** (the output class: `stat`, `dir_read`, `sysinfo`, `wait_status`,
  since `1.0.0-rc.5`) takes any size from the known one up to 4096 bytes and
  asks nothing about the bytes past the end, so a program built for a later
  1.x that passes its bigger structure does not fail on 1.0 because of what
  its stack held; the kernel writes the known part and the `size` field comes
  back as the number of bytes written. ABI 1.0 has one size of each structure,
  so no older program can send a smaller one; a later minor version that adds
  fields keeps the old size working by filling in defaults, and the rule for
  an older size is written then. Since `1.0.0-rc.2` the calls that compared
  the size with `==` (`disk_info`, `disk_io`, `disk_format`, `icmp_echo`)
  follow it too.

*Why:* Linux `openat()` ignores unknown flag bits, so for years new flags could
not be added safely to it; `openat2()` was added to fix that, with a size field
and a hard error for unknown bits. Doing it from the start costs nothing.

*Done in 0.28:* an unknown number is logged on the serial port only;
`SYS_INPUT_EVENT` fails on an unknown flag bit; `SYS_FB_TAKE` takes only 0 or
1; `SYS_FB_BLIT` fails when `fb_rect_t.reserved` is not 0. Phase 29 goes through
every other call and adds the size field where a structure may grow.

*Check:* selftest 42 (unknown flag bits and reserved fields); every new call
that takes flags gets the same test (`CLAUDE.md`).

*Done in 0.29:* the sweep of the other calls. `SYS_SET_RAW_MODE` takes only 0
and 1, `SYS_SETCOLOR` only colors 0 to 15, `SYS_CLOCK` only the two clock ids,
and `nos_echo_t` (`SYS_ICMP_ECHO`) carries its size as its first field. The
rest take no flags, sizes or ids that could be unknown: file descriptors,
pids, paths and pointers already fail when they are bad. `SYS_GOTOXY` keeps
clipping to the screen, because the console size depends on the screen, not
on the program.

Since 1.0.0-rc.3: the size a structure had in 1.0 is the smallest the kernel accepts, for good. When a later 1.x appends fields, a program built before passes the old size and keeps working: the kernel reads and writes only that many bytes, and takes a field the program does not have as 0 (`kernel/syscall.c`, `*_SIZE_V1`).

### R6. One error convention, written down

Results from -4095 to -1 are errors, each with a named constant in a shared
header (`NOS_ENOENT`, `NOS_EINVAL`, ...). Today most calls return a bare -1, and
`SYS_PING` uses -1 to -5 with its own meanings. The numbers are frozen with
the rest at 1.0; new errors may be added, existing ones keep their number.

*Done in 0.29:* `kernel/nos_errno.h`, with Linux's numbers so a port and Balun
map them one to one. Every call returns a code, listed in
[syscalls.md](syscalls.md#errors), except the two obsolete ones, which keep
their old results until 1.0. A program that tested `< 0` keeps working (the
old -1 is `-NOS_EPERM`). Selftest 43 checks a sample.

### R7. Assembly lives only in `arch/` and one libnos file per architecture

The libnos syscall stubs move to `user/lib/arch/x86/` (one small file), so
`user/lib/booleos.c` is plain C. Same for the startup code of programs
(`crt0`), when there is one.

*Done in 0.28.* There is no `crt0` yet; programs start in C at `_start`.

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
  Since 0.30 the syscall handlers hold user addresses as `uaddr_t`
  (pointer-sized), and MMIO addresses and the kernel heap's end are
  `uintptr_t`. Drivers that hand low-memory frames to a device still rely on
  i686's 1:1 map of the first 8 MB; each such place says so in a comment
  (`low_frame()` in e1000, `phys()` in xHCI), and a 64-bit port replaces those
  few helpers with `phys_to_virt()`/`virt_to_phys()`.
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
  slow. Network headers use `net_get_be16()`/`net_get_be32()` and their `put`
  pair; on-disk FAT16 and ELF structures are `packed`, so the compiler reads
  their fields byte-wise where needed; the ramfs reads its entry count byte by
  byte and refuses an image that is not 4-byte aligned. A cast that raises
  alignment (a framebuffer row as 32-bit pixels, a heap header) goes through
  `void *` with the reason written next to it, and `-Wcast-align=strict`
  catches any other.

*Check:* the second-architecture build (R9) with `-funsigned-char`,
`-Wcast-align=strict`, `-Wpointer-to-int-cast` and `-Wint-to-pointer-cast` as
errors: libnos and the programs since 0.28, every kernel C file since 0.30.
Done in 0.30: the page size from `include/arch/page.h` (`PAGE_SIZE`, used by
the PMM, the ELF loader, the syscall copy helpers and the drivers; the xHCI's
own 4 KB unit stays a literal and says so), the barrier helpers on the AHCI,
xHCI and e1000 rings, `uaddr_t`, and the kernel heap aligned to the pointer
size (its old `& ~3U` mask would have cut a 64-bit size down).

### R9. CI builds the portable code for a second architecture

A CI job builds libnos, every user program, the SDK template and the portable
kernel files (everything outside `arch/`) for x86-64 (`gcc -m64 -ffreestanding
-nostdlib`), with the warnings of R8 as errors, and runs the R2 layout test.
Later a RISC-V or ARM64 cross compiler joins it. Nothing is linked or booted;
the job only proves the code is not tied to i386.

*Why:* this is the cheapest way to keep "portable" true. Every source that only
ever built for one architecture turns out to depend on it somewhere.

*Done in 0.28* as the `make test` case `portable_build` (CI runs it on every
push): libnos, every program and the SDK examples, against a stand-in
`user/lib/arch/x86_64/nos_arch.h` that is not an ABI. The portable kernel
files join it in Phase 30, once `uaddr_t` exists; an ARM64 or RISC-V compiler
joins it when one is in the CI image.

### R10. Executables say which ABI they need

**Done in 0.28, key/value since 0.35.** Every program built with libnos or the
SDK carries a small ELF note with the lowest ABI version it needs. libnos
defines it (`user/lib/booleos.c`), so a program gets it by linking libnos and
does nothing itself; the linker scripts keep it as a `PT_NOTE` segment.

A note is laid out like every ELF note, little-endian, owner `"BooleOS"`, type
2 (`NT_BOOLEOS_APP`), and its description is a list of entries
(`kernel/abi_note.h`, sizes checked with `ABI_SIZE`/`ABI_OFFSET`):

| Offset | Size | Field | Value |
|---|---|---|---|
| 0 | 4 | `namesz` | 8 |
| 4 | 4 | `descsz` | bytes of entries |
| 8 | 4 | `type` | 2 (`NT_BOOLEOS_APP`) |
| 12 | 8 | `name` | `"BooleOS\0"` |
| 20 | ... | entries | each: key (2 bytes), length (2 bytes), the value, zeros up to a multiple of 4 |

| Key | Name | Value |
|---|---|---|
| 1 | `NOS_NOTE_ABI` | 4 bytes: major and minor, 16 bits each. Required. |
| 2 | `NOS_NOTE_NAME` | the program's name, text, at most 64 bytes |
| 3 | `NOS_NOTE_VERSION` | the program's own version, text, at most 32 bytes |
| 4 | `NOS_NOTE_REQUIRES` | 4 bytes of `NOS_REQ_*` bits: 1 a graphical screen, 2 SSE2 |

libnos adds a note with only the ABI entry. A program adds its name, version
and needs with one line, `NOS_APP_INFO("DOOM", "1.10", NOS_REQ_SCREEN);`, which
puts a second note in the same segment. The kernel reads the entries of every
BooleOS note in the file. It skips a key it does not know, so a later key never
breaks an older kernel. A key given twice, an entry that runs past its note, a
known key with the wrong length, or BooleOS notes without an ABI entry make the
note damaged. Programs built from 0.28 to 0.34 carry the older note, type 1
(`NT_BOOLEOS_ABI`, two 32-bit numbers); the kernel still reads it.

The ABI version is its own number, not the release's (decided 2026-12-14).
Before 35-C it was 0.<the release that last changed the interface>. 35-C set
it to 1.0, as a candidate: during the release candidates (`v1.0.0-rc.N`) 1.0
may still change if testing finds a problem, and it is frozen only at
`v1.0.0`. From then on a compatible addition (a system call, a note key, a
`REQUIRES` bit) moves the minor number, and only a break moves the major one.

**Required since 35-C.** `BOOLEOS_ABI_NOTE_REQUIRED` is 1 and the
oldest ABI the kernel takes is 1.0: a program with no BooleOS note (built
before 0.28) or with a 0.x ABI (0.28 to 0.35) is refused with "this program
is from an old version of BooleOS, recompile it". Before 35-C such a
program loaded with a warning on the serial log. Rebuilding it with the
current SDK is all it needs.

`exec()` reads the notes before it loads anything (`elf_abi_check_req()` in
`kernel/elf.c`, with every offset checked against the file size):

| Program | Before 1.0 | From 1.0 |
|---|---|---|
| ABI equal to the kernel's | runs | runs |
| ABI older than the kernel's | runs, one line on the serial log | runs if 1.0 or later, else refused: "this program is from an old version of BooleOS, recompile it" |
| No note (built before 0.28) | runs, one line on the serial log | refused with the same "recompile it" message |
| ABI newer than the kernel's | refused: "this program needs a newer BooleOS (ABI X.Y)" | the same |
| Needs what the machine lacks | refused: "needs a graphical screen", "needs a processor with SSE2", or for a bit this kernel does not know, "needs something this BooleOS does not have" | the same |
| Damaged note | refused | refused |

A refused program makes `exec` and `spawn` return `-ENOEXEC`. The warnings go
to the serial log only, so a program's screen is never written over. In 35-C
the policy constants in `kernel/abi_note.h` change
(`BOOLEOS_ABI_NOTE_REQUIRED` 1, oldest accepted 1.0): BooleOS keeps no
compatibility with programs built before 1.0.

Tests: `elf_load` checks that every built program carries the current note and
runs the policy on hand-built notes (newer, older, missing, damaged) of both
types, with unknown keys, repeated keys and `REQUIRES`; the `abi_note` case
boots and checks that a copy marked 255.0 is refused, a copy with no note still
runs, Raster is refused on a text screen and an unknown `REQUIRES` bit is
refused.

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
  *Done in 0.31:* `jump_to_usermode` (`arch/x86/usermode.asm`) enters a new
  program with EFLAGS 0x202 (interrupt flag only, so the direction flag is
  clear as the C ABI expects) and `eax`, `ebx`, `ecx`, `edx`, `esi`, `edi`,
  `ebp` zero. A `fork()` child still starts with its parent's registers, as
  `fork()` promises. `argc`, `argv` and an empty `envp` are on the stack as
  if `_start` had been called with them ([sdk.md](sdk.md) "Starting a
  program"), and the `SYS_GETARG` argument is per process instead of one
  global the next `exec()` overwrote.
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
  *Done in 0.28:* the kernel, every program and the SDK build with
  `-mno-sse -mno-mmx -mno-80387`, so floating point is a build error rather
  than silent corruption. The FPU state and the defined start state come in
  Phase 31.
  *Done in 0.31:* the kernel saves the x87 and SSE registers of each process
  on every switch ([scheduler.md](scheduler.md) "Floating point"), and
  programs and the SDK build without `-mno-sse -mno-mmx -mno-80387`. The
  baseline is now i686 with the x87 unit: the default build uses x87 for
  `float` and `double`, and a program that wants SSE builds with
  `-msse2 -mfpmath=sse` and needs a CPU that has it.
- *Done in 0.29:* the printing calls are documented as output for people,
  free to change and not to be parsed ([syscalls.md](syscalls.md)). Data
  versions come when a program needs one; none does today.
- *Written down in 1.0.0-rc.5* (the reasons are in
  [abi-review-1.0.md](abi-review-1.0.md), "Review of 1.0.0-rc.4"):
  - FS and GS are zero at every entry and reserved: a program must not set or
    use them, and a later 1.x that adds thread-local storage does it through a
    new call.
  - Descriptor 0 is input and 1 and 2 are output. The numbers `open`,
    `create` and `pipe` return are opaque: a program does not assume the first
    one is 3, and does not close one it did not open. Eight are open at once.
  - A `read` or `write` that moved bytes and then met an error returns the
    bytes; the error shows at the next call. A transfer of 0 bytes returns 0.
  - The list of errors in a call's row of [syscalls.md](syscalls.md) is the
    contract for that call. `-EPERM` may come from `kill`, `reboot`,
    `shutdown`, `disk_io` and `disk_format` in a later 1.x.
  - `SYS_PAGEREF` and the `nos_debug_*` helpers are outside the promise.

### R12. Every ABI change is recorded

`docs/syscalls.md` gets two columns: *since* (the version that added the call)
and *status* (stable, testing, obsolete), the same three states Linux's
`Documentation/ABI` uses. An obsolete call keeps working; it only stops being
recommended. Every change to a call is a CHANGELOG line.

*Check:* `release_checklist` already compares `docs/syscalls.md` with
`kernel/syscall.h`; it gains the two columns.

*Done in 0.29:* both columns, filled from the git history of
`kernel/syscall.h`. Every call is `testing` or `obsolete` until 1.0 makes the
current ones `stable`; `release_checklist` fails a row without the columns, a
*since* newer than the release, an unknown status, or `stable` before 1.0.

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

### Apps with more than one architecture

Decided and built in 0.29. An app that ships for more than one architecture is
a directory named `NAME.APP` (an 8.3 name until 0.35; the disk takes long names since) that
holds one program (a `.bapp`, ELF inside) per architecture and a manifest:

```
HELLO.APP/
  MANIFEST      name=HELLO
                version=1.2
                arches=i686
                abi=0.29
  I686.BAPP     32-bit x86, the only build today
  X86_64.BAPP   later, when the x86-64 port exists (and AARCH64.BAPP,
  RISCV64.BAPP  RISCV64.BAPP, LOONG64.BAPP, one per port)
```

- `run hello.app` (and `exec()`) load `HELLO.APP/I686.BAPP` (`I686.ELF` before 0.35) on a 32-bit x86
  system. The file name comes from one constant per architecture,
  `ARCH_APP_FILE` in `arch/x86/include/arch_cpu.h`. Files for other
  architectures are never opened.
- An app with no file for this architecture fails with `-ENOEXEC` and the line
  "no build for this computer in app: NAME.APP"; a missing app fails with
  `-ENOENT` like a missing program.
- The kernel reads no part of the manifest. It is for people, the installer of
  Phase 32 and tools: `name` and `version` say what the app is, `arches` lists
  the builds inside, `abi` is the oldest ABI note among them. Whether a build
  may run is decided by that ELF's own ABI note (R10), the same check every
  program goes through, so the manifest cannot claim something the file does
  not. Keeping a text parser out of the kernel follows R13.
- Fields are `key=value`, one per line, ASCII. A reader ignores a key it does
  not know, so later fields (an icon, a description for Raster) can be added
  without breaking older tools. A manifest is never required for a plain ELF:
  a single-architecture program can stay one file.
- `tools/mkapp.py` makes the directory and the manifest from built ELF files,
  reading the ABI from them. The `app_dir` test case checks it.
- An archive form (one file to download) is left for when there is something
  to download it with; it would hold exactly this directory.

## 4. Plan by phase

**Phase 28 (GUI).** The framebuffer and window calls follow R2 from day one:
pixel format, width, height and stride as `uint32_t` in fixed structures, no
pointers to kernel memory handed to programs. Input already does this.
Done in 0.28: `fb_info_t` and `fb_rect_t` (with a `reserved` field), plus R1,
R7, R9 and the parts of R2, R5, R8 and R11 marked "Done in 0.28" above.

**Phase 29 (syscall compatibility).** This is where most of section 3 becomes
code:

- go through every syscall: keep, rename, replace or remove, while removal is
  still free;
- R4 (64-bit time), R5 (unknown flags and reserved fields fail, size field in
  growable structures), R6 (error codes);
- R1 and R7 (stubs into `user/lib/arch/x86/`, `source_rules` covers `user/` and
  `sdk/`), R9 (second-architecture CI job and the layout test);
- R10 is done (0.28), and its policy is required since the freeze; R12 (*since* and
  *status* columns);
- split `docs/syscalls.md` into the call list, which is the same everywhere,
  and a short "x86 32-bit binding" section: `int 0x80`, number in `eax`,
  arguments in `ebx`, `ecx`, `edx`, result in `eax`;
- the `compat` case already planned in ROADMAP: stored binaries from each
  release, run on the current kernel;
- **multi-architecture programs.** An app is a directory (or an archive of one)
  with one ELF per architecture and a `key=value` manifest: name, version, the
  architectures it contains, the minimum ABI. A 32-bit-only system ignores the
  other ELF files. This is a file layout, not a package manager (the ROADMAP
  already decided against one). Done in 0.29: "Apps with more than one
  architecture" above.

**Phase 30 (audit fixes).** Per-process fault isolation: a fault in one program
kills that program, not the system. Compatibility depends on it; an old program
with a bug must not take down a new system.

**Phase 31 (polish).** 64-bit `lseek`, `argc`/`argv` and the defined start state
of R11, FPU state saving.

**Phase 32 (FAT32 and installer).** 64-bit sizes and LBAs in every call and
structure that touches the disk. Done for the installer's calls in 0.32:
`SYS_DISK_INFO`, `SYS_DISK_IO` and `SYS_DISK_FORMAT` take structures that start
with their own size, carry sector numbers, sizes and the buffer address as
`uint64_t`, and have a reserved field that must be zero (R1, R4, R8).

**Phase 33 (tests outside QEMU).** Run the `compat` programs on Bochs and
VirtualBox too. Emulators differ in exactly the undefined corners (start
registers, FPU state, timing) that programs end up depending on.

**Phase 34 (DOOM).** DOOM is the model of a portable program: no assembly,
all platform code in its `i_*` files, those written only against libnos. Use an
engine base that already builds as 64-bit on a normal host, and add DOOM to the
second-architecture CI build (R9). If it builds there without changes, the
rules work.

**Phase 35 (review and freeze, 1.0).** Before anything is frozen, every
system call and structure is checked against R1 to R13, its errors, flags,
reserved fields, sizes, 64-bit readiness, naming and documentation, and what
the check finds is fixed. Then the ABI is frozen, the `compat` programs of the
release candidate become the suite every 1.x passes, and R10 becomes required.
The owner tests the release candidate with DOOM before `v1.0.0` is tagged.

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

## Where each rule stands

As of 0.34.0. A phase named here is where the rule is applied; the ROADMAP
entry of that phase points back to this file.

| Rule | State | What is left, and where |
|---|---|---|
| R1 libnos only | enforced (`source_rules`) | nothing |
| R2 fixed layouts | enforced (`ABI_SIZE`/`ABI_OFFSET`) | every new shared structure |
| R3 64-bit pointers in structures | no structure holds a pointer today | Phase 29, when one does |
| R4 64-bit time and sizes | time in 0.29 (`SYS_CLOCK`, `SYS_ICMP_ECHO` in nanoseconds; `SYS_UPTIME`, `SYS_PING` obsolete, removed at the freeze); file positions in 0.31 (`SYS_SEEK`, `int64_t`); disk sectors and sizes in 0.32 (calls 46 to 48, `uint64_t`) | a call that returns a file's size, when one is added (64-bit from the start) |
| R5 unknown means error | numbers, every flag, mode, color and clock id (0.29), `fb_rect_t.reserved`, size field in `nos_echo_t` | every new call (`CLAUDE.md`) |
| R6 error codes | done in 0.29: `nos_errno.h`, every call but the two obsolete ones | frozen at 1.0 |
| R7 assembly in `arch/` | enforced (`source_rules`) | `crt0`, when there is one |
| R8 machine assumptions | done in 0.30 for the kernel: page size constant, barriers, `uaddr_t`, checked casts (`portable_build`) | a port replaces the low-memory 1:1 helpers in the drivers |
| R9 second architecture | x86-64 build of libnos and programs, and every kernel C file checked for x86-64 (0.30, `portable_build`) | an `arch/x86_64` directory so the kernel links; later ARM64 or RISC-V |
| R10 ABI note in programs | done in 0.28, key/value in 0.35, required since the freeze (35-C): a program with no note or a 0.x ABI is refused with "recompile it" | nothing |
| R11 documented behavior | printing calls documented as for people only (0.29); zeroed start registers and EFLAGS 0x202, `argc`/`argv`, FPU state saved per process (0.31) | frozen at 1.0 |
| R12 ABI change record | done in 0.29: *since* and *status* in `docs/syscalls.md`, checked by `release_checklist` | at 1.0, `testing` becomes `stable` |
| R13 compat code is attack surface | no compatibility path exists | when one is added (after 1.0) |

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
- **Programs built before 1.0** (no R10 note, or a note older than 1.0). From
  1.0 the loader refuses them with "recompile it".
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
