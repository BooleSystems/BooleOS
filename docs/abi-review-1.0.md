# ABI review before the 1.0 freeze (Phase 35-A)

The interface is checked against [compatibility.md](compatibility.md) (R1 to
R13) before it is frozen. Each finding says what was found, what is proposed
and where it stands. Every finding is fixed, or kept with a reason, before the
freeze (35-C).

*Status*: **open** (not done yet), **fixed**, **kept** (with the reason).

## What was reviewed

| pass | scope | state |
|------|-------|-------|
| 1 | the dispatcher and every handler in `kernel/syscall.c` | done |
| 2 | error paths below the dispatcher (`fs/`, `pipe`, `exec`, `elf`, `net`) | done |
| 3 | shared headers, structure by structure, and the libnos API | done |
| 4 | `docs/syscalls.md` against the code (R11, R12) | done |

## Findings

### Would be frozen as a limit: fix before 1.0

| # | finding | proposal | status |
|---|---------|----------|--------|
| A1 | Path and program names longer than 63 bytes are cut without an error (`copy_user_str`), so `open`, `create`, `unlink`, `rmdir`, `mkdir`, `chdir`, `readdir` and `exec` can act on a different name than the one asked for (R5). | Fail with `ENAMETOOLONG` (36). | fixed |
| A2 | The argument of `exec` is cut at 63 bytes without an error, and a bad argument pointer is ignored: the program starts with a part of the argument. | `E2BIG` or `EFAULT`, and do not start the program. | fixed |
| A3 | `exit(code)` drops the code, and `wait(pid)` has nowhere to put it. A program cannot know whether its child worked. | A new wait call that returns the exit status and takes flags; keep `SYS_WAIT`. | fixed: `SYS_WAIT_STATUS` (52) fills a sized `nos_wait_status_t` (pid, how it ended, code) and takes `NOS_WAIT_NOHANG`; the kernel keeps the last 64 exits, since there is no zombie state |
| A4 | `wait` of a pid that does not exist returns 0, the same as a child that ended. | Decide together with A3 (`ESRCH` or `ECHILD`). | fixed: `SYS_WAIT_STATUS` returns `-ESRCH` (there is no parent and child rule to make `ECHILD` mean anything); `SYS_WAIT` keeps returning 0, written in its row, so older programs see no change |
| A5 | There is no way to list a directory or the processes from a program: `readdir`, `ps`, `pci_list` and `usb_list` only print. There is no call for a file's size or type either. | At least a `readdir` that fills a structure (size field, 64-bit size, a name field that holds more than 8.3) and a `stat`. The printing calls stay. | fixed for files: `SYS_STAT` (53) and `SYS_DIR_READ` (54) fill sized structures with the type, a 64-bit size, a boot-image flag and a 256-byte name field. Processes, PCI and USB devices keep only their printing calls for 1.0: no program needs them as data yet, and a later call can add them without changing these |
| A6 | `exec` takes one argument string and `exec_pipe` takes none, because the three registers are used up. | A spawn call that takes a structure with a size field: name, arguments, the three standard fds. | fixed: `SYS_SPAWN` (55), `nos_spawn_t` with 64-bit address fields; it shares its code with `exec_pipe`, which also stopped leaking the duplicated stdin when the stdout one could not be placed |
| A7 | `meminfo` returns 32-bit counts in pages of a size it does not say, and heap bytes, through three pointers. It cannot grow (R2, R4, R5). | A new call with a sized structure and bytes in 64 bits; `meminfo` becomes obsolete. | fixed: `SYS_SYSINFO` (56); `meminfo` is obsolete since the freeze (35-C), and the shell's `mem` and `fetch` read `sysinfo` |
| A8 | `read_raw` returns PS/2 scancodes, a property of one machine (R8). | Document which codes it returns on every keyboard, or mark it obsolete in favor of `input_event`; the shell and the editor must move first. | fixed by documenting it: the value already comes from one fixed table that every keyboard goes through, USB included (`kernel/input.c`), not from the machine; the `read_raw` row lists the codes and says the table is frozen |
| A9 | `fb_info_t` and `input_event_t` have no size field and no reserved room. | Keep if they are complete; otherwise add the successor now. Decide in pass 3. | kept: `fb_info_t` says all a program needs to draw 32-bit pixels, and a screen with more to say gets a new call. `input_event_t` grows by new event types and key codes, not by new fields: [input.md](input.md) now says a program ignores a type or code it does not know, and reads the time with `clock` (pass 3) |

### Errors and unknown values (R5, R6)

| # | finding | proposal | status |
|---|---------|----------|--------|
| B1 | `reboot` and `shutdown` fail with a bare -1, which now reads as `EPERM`. | `ENODEV` or `EIO`. | fixed |
| B2 | `gotoxy` accepts any value and keeps the low 8 bits. | `EINVAL` outside the screen. | fixed |
| B3 | `pci_find` keeps the low 16 bits of the vendor and device ids. | `EINVAL` above `0xFFFF`. | fixed |
| B4 | `read` of 0 bytes is `EINVAL` and `write` of 0 bytes is 0; a null buffer is `EINVAL` in `read` and `EFAULT` in `write`. | 0 bytes returns 0 in both; null is `EFAULT`. | fixed |
| B5 | `getarg` cuts the argument without saying so, and returns success when only the final NUL could not be written. | `ERANGE` for a small buffer, `EFAULT` for a bad one. | fixed |
| B6 | `write_file` of length 0 returns the file system's result as it is, unlike the other paths. | Check in pass 2 and map it the same way. | fixed |
| B7 | The comments in `kernel/syscall.h` still say "-1" for calls that return error codes. The header is part of the interface. | Rewrite them from `docs/syscalls.md`. | fixed |
| B8 | A full disk comes back from `write` and `write_file` as `EIO`: FAT16 answered a bare -1 for every failure. | `ENOSPC`, and named codes for every FAT16 write failure. | fixed |
| B9 | A stream `write` that fills the disk part way loses the count of the bytes that did go to disk. | Return the bytes written; the next `write` returns `ENOSPC`. | fixed |
| B10 | A write to a file deleted since it was opened is `EIO`. | `ENOENT` (`EISDIR` if a directory took its name). | fixed |
| B11 | A write to a pipe with no reader left is `EIO`, the same as a disk error, so a program cannot tell the two apart. | A new code, `EPIPE` (32). | fixed |
| B12 | A write to a pipe's read end or to a ramfs file, and a read from a pipe's write end, are `EIO`. | `EBADF`. | fixed |
| D1 | Seven libnos wrappers (`nos_meminfo`, `nos_ps`, `nos_gotoxy`, `nos_clear`, `nos_kbd_flush`, `nos_wait`, `nos_readdir`) return `void` and drop the kernel's error, so `gotoxy` off the screen or `readdir` of a missing path cannot be seen by a program. libnos is frozen with the ABI. | Return `int`, what the kernel returned. A program that ignores the result still compiles. | fixed |
| D2 | The comments in `user/lib/booleos.h` still say "-1" for calls that return error codes. | Name the codes. | fixed |
| E1 | 29 rows of `docs/syscalls.md` (calls 1 to 42) still give "-1" as the error, or no error at all, while the code returns named codes since 0.29. R11: a program can rely on what the table says. | Each row names the codes its handler returns, read from `kernel/syscall.c` and the file system below it. | fixed |

### Behavior to write down or decide (R11)

| # | finding | proposal | status |
|---|---------|----------|--------|
| C1 | Any process can `kill` any other, the shell included. There is no user or permission model. | Keep for 1.0 and document it; a later check can only refuse, so `EPERM` is reserved for it now. | fixed: written in the `kill` row of [syscalls.md](syscalls.md) |
| C2 | Raw mode belongs to one process at a time: a second caller takes it over. | Document it. | fixed: the `set_raw_mode` row |
| C3 | Ctrl+C in a keyboard `read` returns one byte `0x03` and drops what was typed on the line. | Document it. | fixed: the `read` row |
| C4 | `pageref` exists for the selftest. Freezing it promises it forever. | Keep it out of the promise: stays `testing`, documented as a test call. | fixed: the `pageref` row; `release_checklist` lets it alone stay `testing` from 1.0, when every other call must be `stable` or `obsolete` |
| C5 | `uptime` and `ping` are obsolete and leave at 1.0 (already decided). | Remove them; their numbers stay unused. | fixed in the freeze (35-C): both calls and their libnos wrappers are gone, numbers 6 and 37 stay unused, and the selftest reads the clock instead. The `compat` case now expects every program from before 1.0 to be refused with "recompile it" |

### Looked at and kept

- `boot_image` takes a 32-bit offset: it reads the ramfs image in memory,
  which cannot pass 4 GB on any machine that loads it.
- Process ids are not reused, so a stale pid in `wait`, `kill` or the raw
  mode owner cannot reach another process.
- `clock`, `icmp_echo`, `seek`, `disk_info`, `disk_io`, `disk_format`,
  `mem_reserve`, `sleep`, `fb_take`, `set_color` and `set_raw_mode` reject
  what they do not know and return named errors.
- Pass 3: `nos_echo_t`, `nos_disk_info_t`, `nos_disk_io_t` and
  `nos_disk_format_t` start with a size field and end with a reserved one
  that must be 0, so each can grow; their 64-bit fields are 8-byte aligned
  and `abi.h` checks every offset. `fb_rect_t` has its reserved field. The
  limits that are constants in headers (`NOS_MEM_RESERVE_MAX`,
  `NOS_DISK_IO_MAX`, `FB_BLIT_MAX_W`) only tell a program what it may ask
  for; a later kernel may accept more without breaking an older program.
- Pass 2: `exec` and the ELF loader (`exec_err`) already give each refusal
  its own code (`ENOENT`, `ENOEXEC`, `ENOMEM`, `EAGAIN`, `EMFILE`), and so
  do FAT16's create, mkdir, unlink and rmdir and the network calls. A disk
  read error is `EIO`, which is what it is.
- The program ABI number was 0.35 in `kernel/abi_note.h` until the freeze,
  which set it to 1.0 (decision 3 below). It had stayed at 0.34 when the
  calls 52 to 56 were added; that is fixed in the same change as decision 1.

### Not part of the ABI, noted for a port

The handlers take user addresses as `uint32_t` (and `fb_blit` computes with
them), which a 64-bit kernel must widen. Nothing a program sees changes.

## Decided before the freeze

Approved by the owner on 2026-12-14. All three change what a program or a user
sees, so they land before the ABI is frozen.

1. **The ELF note becomes key/value entries.** The kernel ignores keys it does
   not know. Only two things are added: the program's name and version, and the
   features it requires (a graphical screen, CPU instructions), with a clear
   refusal when one is missing. The rule that refuses pre-1.0 programs stays.
   The SDK, the toolchain, Balun's loader (if it reads the note) and the
   documentation follow.
   **Done in 0.35:** note type 2 (`NT_BOOLEOS_APP`) with keys ABI, NAME,
   VERSION and REQUIRES (`kernel/abi_note.h`, docs/compatibility.md R10). A
   program adds its name, version and needs with `NOS_APP_INFO()`; Raster and
   DOOM ask for a graphical screen. A missing need is refused with its own
   message ("needs a graphical screen", "needs a processor with SSE2", "needs
   something this BooleOS does not have"). Old type 1 notes are still read.
   Balun's loader is a follow-up.
2. **Programs are renamed from `.elf` to `.bapp`** (still ELF inside): build
   and SDK output, the installer, Raster (launcher, file associations, the DOOM
   entry), the shell's `run`, Balun's loader, the tests, CI, the documentation
   and the site's "Try It" where it names files. Still to decide: whether the
   kernel also accepts the `.elf` names.
   The owner chose (14 Dec) to give the disk long names first, so a name like
   `notes-viewer.bapp` is possible. **Done in 0.35:** VFAT long names on FAT16
   and FAT32 (docs/filesystem.md, "Long names"); paths and the `exec`
   argument go up to 255 bytes. **Done in 0.35:** programs are `.bapp`: the
   build, the SDK (`make inject PROG=hello`, `run hello.bapp`), app
   directories (`NAME.APP/I686.BAPP`, `ARCH_APP_FILE`), the tests and the
   docs. The kernel never looked at a program's name ending and still does
   not, so a file named `.elf` still runs if its note allows it; since 1.0
   refuses every program built before 1.0, an `.elf` program from an older
   release is refused anyway. The kernel image stays `booleos.elf`: GRUB
   loads it, it is not a BooleOS program. Balun and the site follow.
3. **The ABI gets its own version number,** separate from the system's. ABI 1
   is the one frozen at 1.0. The major number changes only on a break (2);
   compatible additions, such as a new system call or note key, are 1.1, 1.2.
   A program declares in the note the lowest ABI version it needs. Versions
   before 1.0 keep their old names in the history. Balun's compatibility table
   shows "ABI 1" from 1.0 on.
   **Done in 0.35:** the ABI number is its own (`BOOLEOS_ABI_MAJOR`/`MINOR`,
   carried as two 16-bit numbers in the note). It was 0.35 until the freeze
   commit set it to 1.0 together with the 1.0 policy, so a program built
   before the freeze is refused as decided in 0.28.

## The freeze (35-C)

Done on the nightly after every finding above was fixed or kept: the ABI is
the 1.0 candidate (`kernel/abi_note.h`), the note is required and the oldest
ABI taken is 1.0, `uptime` and `ping` are removed (C5), and `meminfo` is
obsolete (A7).

**It is a candidate, not yet final.** The owner tests the release
candidates (`v1.0.0-rc.N`, DOOM and the rest) on real machines. If a test
shows a problem in the interface, the candidate may still change, in place:
the change is written in this file, `kernel/abi_note.h` stays at 1.0, and
the stored 1.0 `compat` programs are rebuilt. The ABI is frozen for good at
`v1.0.0`, which the owner tags after his own test. From then on a change
follows Phase 29: a new number, and the old call kept and marked `obsolete`;
the `compat` programs stored for 1.0 (`tools/compat/1.0/`) become the suite
every 1.x kernel must pass, and the ones from before 1.0 are checked to be
refused.

## Review of 1.0.0-rc.1 (decided for rc.2, 2026-12-20)

A second review of the candidate found the items below. The ABI stays at 1.0
(the candidate may change in place until `v1.0.0`); the stored `compat`
programs are rebuilt where a call changed. Each item says what was decided.

| # | finding | decision |
|---|---------|----------|
| R-A1 | Boot image files: `unlink` and `rename` said `ENOENT`, `create` of one returned an fd and `write` on it `EBADF`. No code said "read only". | fixed: new code `EROFS` (30). A write to a boot image fd, and an `unlink` or `rename` of a name that exists only in the boot image, return it. `create` of an existing name still opens it, as for a disk file. |
| R-A2 | The structure size rule differed: the docs promised "smaller accepted, larger if the extra bytes are zero", `stat`, `dir_read` and `sysinfo` refused smaller and did not look at the extra bytes, and `disk_info`, `disk_io`, `disk_format` and `icmp_echo` wanted the size to be exactly the kernel's. | fixed: one rule for all of them, written in [compatibility.md](compatibility.md) R5 (`user_struct_extra()`): smaller is `EINVAL` (1.0 has no smaller size), larger needs zero extra bytes. |
| R-A3 | `fb_info_t`, `fb_rect_t` and `input_event_t` have no size field or room to grow (no pitch, pixel format or timestamp). | kept, as A9: `fb_rect_t` has its reserved field; a screen or an event with more to say gets a new call or a new event type and code, and a program ignores a type it does not know. The pixel format is always 32-bit `0x00RRGGBB` and the program asks the size, which is all a program needs to draw. |
| R-A4 | `boot_image` with `len` 0 returned `EFAULT` for a bad pointer; `read` and `write` return 0. | fixed: 0, whatever the pointer. |
| R-A5 | Remove `SYS_PAGEREF`, `SYS_MEMINFO` and `nos_meminfo` before the freeze; `gotoxy` and `setcolor` are tied to VGA; `ps`, `readdir`, `pci_list` and `usb_list` print in the kernel. | `SYS_MEMINFO` (7) and `nos_meminfo` removed: already obsolete, `SYS_SYSINFO` covers it, the number is never reused. `SYS_PAGEREF` (34) kept as a `testing` call outside the promise (C4): the copy-on-write selftests are the only check of the page reference counts, and they run on the shipped kernel. A program must not use it; a later 1.x may drop it, since a `testing` call promises nothing. The VGA-tied and printing calls stay as the text console's interface (A5 of the first review). |
| R-A6 | `clock` has 10 ms resolution in nanoseconds; libnos takes a pid as `int` in some calls and `uint32_t` in others, lengths as `unsigned` and not `size_t`; `nos_seek` takes the offset by pointer. | kept and written down. The clock advances in 10 ms steps and says so in [syscalls.md](syscalls.md); a finer clock is a new `which` value. A pid is a small positive number, so `int` and `uint32_t` are the same bits in the register. `unsigned` is 32 bits as `size_t` is on this port, a 64-bit port widens it in libnos (the note for a port above). The offset travels by pointer because a 64-bit value does not fit one 32-bit register (R8). |
| R-A7 | ELF note and loader: keys of 32 and up escaped the duplicate check; `NOS_APP_INFO` was a `static` (two units made two NAME keys, a damaged note), had literal sizes, and a 32-character name lost its 0 without the warning the comment promised; the note check did not look at class, type or machine; `e_entry` was not checked against a segment; `p_flags` were ignored. | fixed: later keys are checked for repeats (the first 16 are remembered); `NOS_APP_INFO` is a global (a second one is a link error) and a name over 31 or a version over 15 characters is a build error; the note check refuses a file `elf_load()` would refuse; `e_entry` must lie in the file data of a loaded segment. `p_flags` stay ignored, kept: 32-bit paging without PAE has no no-execute bit, and every user page is writable. `docs/security.md` says so. |

### Smaller items

| item | decision |
|------|----------|
| `stat("/")` failed without a disk while `dir_read("/")` worked | fixed: the root is a directory with or without a disk |
| `input_event` with the flush bit cleared the queue of the process that has the focus, from one that has not | fixed: only a process that may read flushes |
| `chdir` and `rmdir` of the same directory could cross | fixed: `fat16_chdir()` finds and stores the directory under the file system lock |
| `wait` for the caller's own pid never returned | fixed: `-EINVAL` |
| the unknown-call log on the serial port had no limit | fixed: the first 32 are logged |
| the 32-bit tick wraps in about 497 days | kept: `clock` reads the 64-bit tick; the other users subtract unsigned values, which is correct across a wrap |
| ATA polls of 0x10000000 reads (minutes on a dead drive) | fixed: 0x1000000 reads, some 16 seconds |
| `vmm_map_mmio64` writes the kernel's page directory only | kept: only drivers call it, during boot, before the first process exists (comment in `arch/x86/vmm.c`) |
| `linker.ld` assumes `_low_reserved` is at most 4 MB | already covered: the link fails if it passes 2 MB (`ASSERT`) |
| an incremental `make` may not rebuild `ramfs.img` and the ISO | kept, in `docs/TODO.md`: `make test`, `make test-stable` and CI build from scratch |

### Security fixes of rc.2

The memory-safety and race fixes of this release (screen blit clipping, heap
and FAT bounds, the exec argument, fork, exit, kill, pipe and installer
ordering, the kernel and user stacks) are described in
[security.md](security.md) after the release, as `SECURITY.md` asks: the
details follow a few days after the code, the tag and the ISO.

## Review of 1.0.0-rc.4 (decided for rc.5, 2026-12-23)

Two more reviews of the candidate (one by ChatGPT, one by Claude) found some
defects in the kernel and ten questions about the interface. The first are
security fixes: they are described in [security.md](security.md) after the
release, as `SECURITY.md` asks. The ABI stays at 1.0 (the candidate may change
in place until `v1.0.0`). The author is a machine; it decided each question by
one rule: **what would we regret after the freeze**, thinking of the x86-64,
ARM and RISC-V ports. A decision either changes the interface now or writes
down, with the reason, that it is fixed as it is.

| # | question | decision |
|---|----------|----------|
| B1 | An input-class size rule (zero bytes past the end) was also applied to structures the kernel only *fills* (`stat`, `dir_read`, `sysinfo`, `wait_status`): a program built for a later 1.x with a bigger structure and garbage on its stack failed at random on 1.0. | **changed.** Two classes in [compatibility.md](compatibility.md) R5: input structures keep the rule; output structures take any size from the known one up, ignore the bytes past it, write the known part and set `size` to the bytes written. `wait_status` used to write back the caller's size and now writes its own. |
| B2 | The x86-64 placeholder of libnos returned the call's result as 32 bits, and `nos_mem_reserve()` returns an address through it. | **changed.** `nos_arch_syscall()` returns a register-wide `uintptr_t`; the wrappers that return an `int` cast it, `nos_mem_reserve()` does not. The real 64-bit entry stays for the port, but the type no longer cuts an address. |
| B3 | `fb_info_t` and `input_event_t` have no size field (no pitch, pixel format or event time); `open` and `create` have no flags. | **kept, written down** (it was decided in rc.3 and rc.2, R-A3): the pixel format is always `0x00RRGGBB`, a program draws with the size it asks; an event with more to say is a new event type, a screen with more to say is a new call, and a call that needs flags is a new call (`open2`), because a number once given is never changed. A program ignores an event type it does not know. Putting a size field in now would change both structures and every program for a promise the system calls already make. |
| B4 | File descriptors 0, 1 and 2 are not table entries: a redirect takes one of the 8 real descriptors, so a pipeline opens 4 and 5, and `close(3)` can cut a program's own input. | **kept, written down.** What a program may rely on: 0 is input, 1 and 2 are output; descriptors from `open`, `create` and `pipe` are small numbers that it must treat as opaque and must not guess or close unless it opened them; the first number is not promised to be 3, and 8 open files per program is the 1.0 limit. Making 0, 1 and 2 real entries is a change in every program that redirects, for a gain no program asked for. A 1.x may raise the limit (`sysinfo` would carry it in a new field). |
| B5 | `SYS_PAGEREF` and the `nos_debug_*` calls are in the ABI; `ps`, `readdir`, `pci_list` and `usb_list` print on the console and ignore a redirect. | **kept, written down.** `SYS_PAGEREF` and every `nos_debug_*` helper are outside the promise (C4): a program that ships must not use them. The four printing calls are the text console's interface: a program that wants the data uses `dir_read`, `stat` and `sysinfo`; `ps`, `pci_list` and `usb_list` get a data call in a 1.x when a program needs one. |
| B6 | Errors differ between calls that look alike (`getcwd` of a null pointer is `-EINVAL`, `getarg` and `read` say `-EFAULT`; `wait(0)` returns 0 while `wait_status(0)` is `-EINVAL`; `write` of 0 bytes to a bad descriptor is 0; pids are `int` in some libnos calls and `uint32_t` in others). | **kept, written down.** Each call's row in [syscalls.md](syscalls.md) lists its errors and that list is the contract, not a likeness between calls. `write` and `read` of 0 bytes return 0 for every descriptor (it is what POSIX does). A pid is a small positive number, so `int` and `uint32_t` are the same bits. |
| B7 | The program note exists in two forms: the `NT_BOOLEOS_ABI` note with 32+32 bits and the key/value entry `NOS_NOTE_ABI` with 16+16. | **kept, written down.** Both are the same version number: the entry form is what the build tools write; the plain note is the shortest valid file. A major or minor above 65535 does not fit the entry form and is refused there; no version comes near it. |
| B8 | FS and GS are zero in every program at every entry. | **written down.** They are reserved: a program must not set or depend on them, and a 1.x that adds thread-local storage uses them (a new call to set the base), so that today's programs do not change. |
| B9 | No permission model: any process can kill the shell, reboot, write the raw disk and format; the 8 pipes are shared by the whole machine. | **changed in part.** `kill` of the system shell by anyone but itself returns `-EPERM` (it was possible to end the one process the machine needs). The rest stays as a documented rule: `kill`, `reboot`, `shutdown`, `disk_io` and `disk_format` may return `-EPERM` in a later 1.x, so a program must handle it. The pipes are a limit (8), not a permission. |
| B10 | A `read` or `write` that moved some bytes and then met an error returns the bytes and hides the error. | **written down.** It is the same as POSIX: the bytes moved are returned, the error shows at the next call. |

Rejected on the spot: widening any structure or adding a field to `sysinfo`
(the output rule above makes a later field free), and making descriptors 0 to 2
real table entries.

The kernel defects of this review are fixed in rc.5; their details follow in the advisory.
