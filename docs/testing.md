# Selftest — automated regression suite

`user/selftest.c` is a standalone diagnostic tool, not a numbered phase.
It runs a small battery of checks across the kernel subsystems and prints
`[PASS]`/`[FAIL]` per check plus a final summary, so a change can be
sanity-checked with `run selftest` instead of manually typing
`touch`/`edit`/`ls`/`fork` by hand every time.

## Running it

From the shell:

```
run selftest
```

Expected output shape (exact wording may evolve as tests are added):

```
=== BooleOS selftest ===
[PASS] memory: SYS_SYSINFO reports pmm/heap/process stats
[PASS] fork() returns a valid child PID (> 0) to the parent
[PASS] file create (st_root.txt)
[PASS] file write/read roundtrip
[PASS] file duplicate-create regression (Phase 10)
[PASS] invalid pointer into kernel-only region (0x1000) rejected by syscall
[PASS] PCI enumeration found at least 1 device
[PASS] PCI: Intel 440FX host bridge (8086:1237) present [QEMU -machine pc only]
[PASS] mkdir (selftest_dir)
[PASS] file write/read roundtrip inside selftest_dir
[PASS] fork() child inherits cwd_cluster (marker created by child found in selftest_dir)
[PASS] subdirectory files do not leak into the root
[PASS] pipe write/read roundtrip
[PASS] pipe read returns EOF after writer closes
[PASS] SYS_WRITE >128 bytes accumulates in a FAT16 file
[PASS] two-process pipe (fork writer -> exec cat -> parent)
[PASS] waitpid with 3 children: each pid collected with its own result
[PASS] mkdir/cd 3 levels deep, file at the bottom, cd .. back to /
[PASS] exec() runs a program that exists only on FAT16
[PASS] exec() rejects a FAT16 file that is not a valid program
[PASS] printf family: %d %u %x %s %c %% and snprintf truncation
[PASS] copy-on-write fork: writes stay private (child first, then parent first)
[PASS] copy-on-write fork: 3 generations, refcount follows the live holders
[PASS] copy-on-write fork under preemption: 4 children rewrite 4 shared pages
[PASS] unlink() deletes a file; a second unlink of it fails
[PASS] unlink() refuses an open file, then succeeds after close
[PASS] rmdir() deletes an empty directory; a second rmdir of it fails
[PASS] rmdir() refuses a non-empty directory, then succeeds once emptied
[PASS] unlink()/rmdir() refuse the wrong kind, the root, "." and ".."
[PASS] rmdir() refuses a directory that is a live process's cwd
[PASS] cleanup: every test file and directory deleted
[PASS] concurrent console writers don't corrupt kernel state (vga race, 0.22.1)
[PASS] fork()+exit x30 returns every page to the PMM (23-B)
[PASS] exec()+exit x20 returns every page to the PMM (23-B)
[PASS] 12 MB program above the 8 MB mark: zeroed, written, read back, pages returned
[PASS] fork()+exec()+exit x200 leaks no page, heap byte or process slot
[PASS] unknown system call numbers return -ENOSYS
[PASS] syscalls refuse kernel addresses and buffers that cross into kernel space
[PASS] exec() of a program that does not exist fails cleanly
timer: waiting 50 ticks
timer: 50 ticks done
[PASS] timer: a 50-tick wait ends (500 ms, timed by the harness)
[PASS] disk full: writes fail cleanly, files stay intact, space comes back
[PASS] unknown flag bits and reserved fields rejected
[PASS] error codes and the nanosecond clock
[FAULT] stopped selftest (pid 7): #DE Divide Error at 0x...
[FAULT] stopped selftest (pid 8): #PF Page Fault at 0x..., address 0x...
[FAULT] stopped selftest (pid 9): #GP General Protection at 0x...
[PASS] a fault in a program ends only that program
[PASS] two processes writing files at once do not mix them up
[PASS] floating point survives a switch between programs
[PASS] a program starts with argc, argv and clean flags
[PASS] seek moves a file's position and refuses bad ones
[PASS] disk calls: info, and raw I/O and format refused while mounted (32)
Selftest: 56/56 passed
```

A `[FAIL] <name>: <reason>` line pinpoints which subsystem broke without
needing to reproduce the bug by hand first.

When something failed, the summary is followed by a short list of the failed
tests' names (`Failed:` and one name per line, cut at 95 characters), so on a
real machine, where the run scrolls past, one photo of the screen shows them.
Nothing is printed after the list, so it is what stays on the screen:
started from Raster, the selftest's output stays up under `raster: press a
key to go back` until a key. Case `selftest_nodisk` checks the list on
`-machine q35`, where the 440FX check fails.

On a machine with no FAT volume mounted (a laptop whose only disk is NVMe or
behind Intel VMD, booted from a USB stick the kernel has no driver for), the
tests that need the disk print `[SKIP] <name>: no FAT disk mounted (not
counted)` instead of failing, the summary is followed by
`N skipped: no FAT disk mounted, file tests not run`, and the C library test
leaves out its FILE part and says so. The PCI 440FX check is skipped on real
hardware (CPUID has no hypervisor bit), where there is no 440FX to find. Case
`selftest_nodisk`.

## What each test checks

**53 tests in total**; the cleanup (31) is a counted test too. Test 41
(disk full) runs only on a disk that carries the marker file `FULLTEST.OK`
(below); on any other disk it prints `[SKIP] disk full: ... (not counted)`
and the total is 52. The harness always gives it a marked test disk.

1. **Memory** — calls `SYS_SYSINFO` and checks it returns a plausible
   process count. There is no userland-facing syscall that allocates a
   raw heap block directly, so this exercises the closest available
   memory operation instead of a true `kmalloc()` call.
2. **Process** — calls `fork()` and checks the parent gets a PID > 0
   (the child exits immediately and silently so it doesn't re-run the
   rest of the suite); the parent then `wait()`s on the child to reap
   its process-table slot before continuing.
3. **File create** — `nos_create("st_root.txt")` (`SYS_CREATE`) succeeds.
4. **File write/read roundtrip** — writes known content, closes,
   reopens, reads it back, and compares byte-for-byte.
5. **File duplicate-create regression** — calls `nos_create()` again on
   the *same* existing filename (the Phase 10 bug: a second create used
   to add a duplicate directory entry instead of reusing it) and checks
   the original content still reads back unchanged. There's no
   directory-listing syscall that returns parsed entries (`SYS_READDIR`
   only prints via VGA), so this is the best observable symptom
   available rather than a literal duplicate-entry count.
6. **Security — invalid pointer** — calls `nos_write()` with a pointer
   into the kernel's shared 0–8MB identity map (`0x1000`, present in
   every process's page directory per `vmm_init()` but never
   `VMM_USER`) and checks the syscall returns `-1` instead of crashing.
   See [security.md](security.md) for why that region is rejected.
7. **PCI** — checks `SYS_PCI_LIST` reports at least 1 device. This
   syscall previously always returned `0`; it was changed (see
   [pci.md](pci.md) → `pci_device_count()`) specifically so this test
   could check the count without parsing VGA text output.
8. **`mkdir`** — `nos_mkdir("selftest_dir")` (`SYS_MKDIR`, Phase 15) succeeds.
9. **File write/read roundtrip inside a subdirectory** — same as test 4,
   but `cd`'d into `selftest_dir` first. This is the exact scenario
   that exposed the `exec()`-doesn't-inherit-cwd bug found during Phase
   15's own manual test (there it was `edit`'s exec'd process losing
   the cwd; here, `selftest` never `exec()`s, so this instead checks
   the FAT16/VFS side directly: that a relative create/write/read all
   land inside `selftest_dir`, not silently at the root).
10. **`fork()` inherits `cwd_cluster`** — while still `cd`'d into
    `selftest_dir`, `fork()`s; the child creates a marker file via a
    relative path with no `cd` of its own, and the parent (still in
    `selftest_dir`) opens that same relative name afterward — finding
    it proves the child's `cwd_cluster` matched the parent's at
    `fork()` time. Deliberately done in-process here (a real `fork()`,
    not `exec()`) rather than duplicating `forktest.c`'s exec-based
    marker-file check — `fork()`'s cwd inheritance was never the bug
    this phase found (only `exec()`'s was; see
    [scheduler.md](scheduler.md)), but it's cheap to keep covered by an
    actual regression test here too.
11. **Subdirectory files don't leak into the root** — `cd ..` back to
    the root, then checks that neither file created inside
    `selftest_dir` above can be opened by name at the root. This is the
    exact observable symptom the manual test caught (a file written
    inside a subdirectory showing up at the root instead) — see
    [filesystem.md](filesystem.md) → "Subdirectories" and
    CHANGELOG.md `[0.15.0]` for the bug this guards against. There's no
    parsed-directory-listing syscall to check against directly
    (`SYS_READDIR` only prints via VGA), so "can't be opened by this
    name at the root" is the next best observable proof of isolation.
    **All test filenames (`st_root.txt`, `st_sub.txt`, `st_mark.txt`)
    are deliberately given distinct FAT 8.3 encodings** (first 8 chars
    + 3-char extension) — an earlier revision used
    `selftest_root.txt`/`selftest_sub.txt`/`selftest_fork_marker.txt`,
    which all truncate to the identical packed name `SELFTESTTXT` and
    made this exact test falsely fail (test 3's *root* file, sharing
    that same 8.3 identity, was mistaken for a leaked subdirectory
    file). That was a test-naming bug, not a `dir_lookup()` bug — the
    kernel correctly scopes lookups by directory throughout.
12. **Pipe write/read roundtrip** — `nos_pipe()` gives both ends to
    this same process, so the roundtrip is fully testable without
    `fork()`/`SYS_EXEC_PIPE`: writes known content to the write end,
    reads it back from the read end, compares byte-for-byte. See
    [pipes.md](pipes.md).
13. **Pipe EOF after writer closes** — closes the write end (the last
    reference to it, since this process never forked or `dup`'d it),
    then reads from the (now permanently empty) read end and checks
    it returns `0` immediately instead of blocking. This is the same
    symmetric-close protocol [pipes.md](pipes.md) describes
    (`pipe_release_write()` waking a blocked reader), just observed
    here on an already-empty pipe rather than caught mid-block. A
    real two-process pipeline needs a second, independent process on
    the other end — that's the whole point of `SYS_EXEC_PIPE` — so
    it isn't something this single-process automated test can
    substitute for; see "Manual test: a real pipeline" below instead.
14. **`SYS_WRITE` > 128 bytes accumulates** — writes 2100 bytes as two
    `nos_write()` calls (600 + 1500, crossing the first 2048-byte
    cluster) to `st_big.txt` and reads them all back; the regression
    test for the chunked-write data loss (`fat16_write_at`).
15. **PCI: Intel 440FX host bridge** — `nos_pci_find(0x8086, 0x1237)`
    (`SYS_PCI_FIND`). It holds on QEMU's `-machine pc`
    (the default; Phase 25 added the AHCI controller to it instead of
    switching machines) and fails on `-machine q35` by design (different
    host bridge IDs); the generic "≥ 1 device" test (7) is unaffected.
16. **Two-process pipeline** — a `fork()`ed child writes a known string
    into pipe 1, `cat` is launched with `SYS_EXEC_PIPE` (stdin ← pipe 1,
    stdout → pipe 2), and the parent reads pipe 2 to EOF and compares.
    Each process closes the pipe ends it doesn't use, otherwise EOF never
    arrives (see [pipes.md](pipes.md)). Automates what `forktest | cat`
    only covered by hand.
17. **`waitpid` with 3 children** — three `fork()`s; child *i* yields a
    different number of times (child 0 longest) and reports
    `C<i>:<its pid>` through its own pipe. The parent waits for the
    slowest child first, then the others; for each pid it checks the
    process is really gone (`SYS_KILL` on it fails) and that the result
    read from that child's pipe matches the pid `fork()` returned. A pipe
    carries the result because there is no exit-code syscall.
18. **`mkdir`/`cd` 3 levels deep** — `/ST_D1/ST_D2/ST_D3`: `pwd`
    (`SYS_GETCWD`) checked after every step, a file created/read at the
    bottom, the file opened by its 3-component path from the root, and
    `cd ..` back to `/` one level at a time (cwd always restored to the
    root, even on failure).
19. **`exec()` runs a program that exists only on FAT16** (Phase 19) —
    copies the ramfs program `cat` to a FAT16 file (`st_cat.bapp`) and
    launches it from there with `SYS_EXEC_PIPE` (stdin ← pipe 1, stdout →
    pipe 2); the parent feeds a known string in and checks the same string
    comes back. Proves the whole path: `exec()` finds a program that is on
    the disk only, reads it by its directory-entry size, loads it and runs
    it. Runs from the root directory.
20. **`exec()` rejects a FAT16 file that is not a valid program** (Phase 19)
    — a file of garbage bytes, the first 100 bytes of a real ELF (valid
    header, program headers pointing past the end of the file) and a name
    that does not exist anywhere must all make `nos_exec()` return -1,
    without crashing the kernel. (A failed `exec()` frees the directory it
    had already created, since Phase 23-B.)
21. **The printf family** (Phase 19) — `snprintf`/`sprintf` with `%d %u %x
    %X %s %c %%`, width, zero-padding, left-justify, precision, negative
    numbers and `INT_MIN`, a NULL `%s`, bounded truncation with the C99
    return value. During development the same code was also compared with a
    host libc over ~9000 formats (a one-off harness that is not part of the
    repository); this test runs it on the real i386 target.
22. **Copy-on-write `fork()`, writes stay private** (Phase 21). A
    page-aligned global buffer, two rounds. After `fork()` the buffer's
    reference count (`nos_pageref()`) must be 2 in the parent. In round one
    the child writes first and the parent must still see its old byte, with
    the count back to 1; then the parent writes and the child must still see
    its own. Round two swaps the order. Pipes force the order between the
    two processes. Neither write may show up in the other process.
23. **Copy-on-write `fork()`, three generations** (Phase 21). This
    process forks a middle process, which forks a youngest one, all holding
    the same page. The count must be 3 in each while all three are alive,
    2 after the youngest exits without writing, and 1 after the middle one
    exits too, with the page content unchanged the whole time. The last
    holder must then be able to write its page.
24. **Copy-on-write `fork()` under preemption** (Phase 21). Four children,
    forked one after another while the earlier ones are already running,
    each rewriting every 64th byte of four shared pages for about 300 ms
    (many timer ticks) while the parent keeps rewriting its own copy between
    forks. Each child must see only its own bytes plus the untouched ones it
    inherited; the parent must end with its own content and a count of 1 on
    every page, so no reference is lost or left behind.
25. **`unlink()` of a file** (Phase 22) — creates `st_unl.txt`, deletes it,
    and checks it no longer opens and that a second `unlink()` of the name
    fails. Creating the name again must give an empty file, not the old
    data (the new entry reuses the `0xE5` slot).
26. **`unlink()` refuses an open file** (Phase 22) — with `st_open.txt` open
    in this process, `unlink()` must fail and leave the file in place; after
    `close()` the same call succeeds. The kernel checks the fds of every
    live process, this one included.
27. **`rmdir()` of an empty directory** (Phase 22) — `st_rmd` is created and
    removed; `cd` into it must fail afterwards, and so must a second
    `rmdir()`.
28. **`rmdir()` refuses a non-empty directory** (Phase 22) — `st_full`
    holds `st_in.txt`, so `rmdir()` must fail and keep the file. After
    `unlink("st_full/st_in.txt")` (a path through the directory) the
    `rmdir()` succeeds.
29. **Wrong kind and special names** (Phase 22) — `unlink()` of a directory,
    `rmdir()` of a file, and `rmdir()` of `/`, `.` and `..` must all fail
    without deleting anything.
30. **`rmdir()` refuses a live process's cwd** (Phase 22) — a forked child
    `cd`s into `st_cwd` and waits on a pipe; while it is alive `rmdir()`
    must fail. The parent also `cd`s into the directory and tries
    `rmdir("../st_cwd")` on its own cwd, which must fail too. Once the child
    has exited and been reaped, and the parent is back at `/`, the same
    `rmdir()` succeeds.
31. **Cleanup** (Phase 22) — deletes every file and directory the suite
    creates, deepest first: `st_root.txt`, `st_big.txt`, `st_cat.bapp`,
    `st_bad.bin`, `st_trunc.bapp`, `selftest_dir/` with its two files,
    `st_d1/st_d2/st_d3/` with `st_deep.txt`, and the names of tests 25–30
    in case one of them stopped halfway. A name that is already gone is
    fine; the test fails only if something is still there afterwards. The
    first run on a disk used by an older selftest also removes what that
    one left behind.
32. **Concurrent console writers don't corrupt kernel state** (0.22.1) —
    four children and this process all `SYS_WRITE` ~4000 bytes each at the
    same time (50+ screen-fuls apiece, forcing many scrolls), the exact
    race that used to corrupt `kernel/drivers/vga.c`'s shared cursor state
    (see "Known limitations" below for why this can't check the screen
    itself, and the manual test right after this list for the check that
    does). What it does check through syscalls alone: every child reaps
    cleanly (`SYS_KILL` on it fails afterward, the same pattern test 17
    uses), and an unrelated syscall (`SYS_PCI_LIST`) still behaves normally
    right after the storm. That checks the more serious failure mode of the
    original bug: `term_row` running past `VGA_ROWS` before being clamped, a
    write past the mapped VGA buffer into unrelated physical memory.
33. **`fork()` + exit returns every page** (Phase 23-B) — reads the free
    PMM page count through `SYS_SYSINFO`, then 30 times forks a child that
    writes a page shared copy-on-write with the parent (forcing a private
    copy) and exits, each one reaped with `nos_wait()`. After a few
    `nos_yield()`s the count must be exactly the same as before. Before
    23-B every exit leaked the child's page directory and page tables. The
    count is stable because nothing else allocates pages while the test
    runs: the heap stopped taking PMM pages at boot, pipes and fd tables
    are static, and the shell allocates nothing while it waits for a key.
    Typing a command into the shell during this test changes the count and
    fails it.
34. **`exec()` + exit returns every page** (Phase 23-B) — the same check
    over 20 runs of `cat` from the ramfs, started with `nos_exec_pipe()`
    with a pipe as stdin whose write end the parent closes at once, so
    `cat` reads EOF and exits. Each run has its own directory, page tables,
    ELF pages and stack pages.
35. **A 12 MB program above the 8 MB mark** (Phase 27): runs `bigmem`
    from the ramfs, a program with a 12 MB `.bss`. It checks the whole
    array is zero, writes a pattern over it, reads it back, and prints
    `bigmem: OK`. While it runs the free PMM count must drop by at least
    3072 pages (12 MB), and after it exits the count must be exactly what
    it was before. Before 27-A user memory and the kernel shared the first
    8 MB, so a program this size could not load.
36. **`fork()` + `exec()` + exit x200 leaks nothing** (Phase 27): 200
    times forks a child that runs `cat` with `nos_exec_pipe()`, waits for
    it and exits. Afterwards the free PMM count is exact, the kernel heap
    is within 256 bytes of where it started, and the process count is the
    same. A leak of one page or one slot per round shows up as 200.
37. **Invalid syscall numbers** (Phase 27): makes raw calls (libnos
    `nos_syscall()`, since 0.28) with 9999, `0xFFFFFFFF` and 0; each must
    return `-ENOSYS` (-1 before 0.29) without killing the process. Since 0.28 the kernel logs them
    on the serial port only, not on the screen.
38. **Kernel addresses are refused** (Phase 27): `write()` and
    `getcwd()` with buffers at `0xC0000000` (direct map), `0xC0001000`,
    `0xE0000000` (heap), `0xE4000000` (MMIO) and `0xFFFFF000`, plus a
    64-byte buffer at `0xBFFFFFF8` that starts in user space and ends in
    kernel space. Every call must fail.
39. **`exec()` of a missing program** (Phase 27): `exec("nosuchprog")`,
    `exec("")` and `nos_exec_pipe("nosuch.bapp")` all fail and the caller
    keeps running.
40. **Timer** (Phase 27): prints `timer: waiting 50 ticks`, yields until
    the monotonic clock has moved 50 ticks (10 ms each; `uptime()` left at
    1.0), then prints `timer: 50 ticks done`. In
    the guest the wait must not go past 60 ticks. The harness also times
    the two lines by the host clock (from the serial timeline) and wants
    0.3 to 3.0 s, so a timer running at the wrong rate fails even when the
    guest's own count looks right. The bounds are loose on purpose: QEMU
    TCG on a busy host can stretch it.
41. **Disk full** (Phase 27, marked disk only): in a directory `stfull`
    it writes `keep.txt`, then 64 KB files until the disk is full, then
    512-byte files until even those fail. Once full: another write fails
    with `-ENOSPC`, a stream write to the failed file returns `-ENOSPC`,
    rewriting `keep.txt` with 64 KB fails with `-ENOSPC` and leaves
    `keep.txt` as it was, and every file reads back
    byte for byte. It then deletes everything and does it again; the
    second round must fit exactly as many files as the first, or space
    leaked. This test found a real bug: `fat16_write_file()` used to free
    a file's old clusters before it knew the new content would fit, so a
    rewrite on a full disk corrupted the file and lost the space
    ([filesystem.md](filesystem.md)).
42. **Unknown flag bits and reserved fields are refused** (Phase 28,
    [compatibility.md](compatibility.md) R5): `input_event()` with flag bit
    2, bit 31, or `INPUT_EV_FLUSH` plus an unknown bit fails without
    blocking; `INPUT_EV_FLUSH` alone is accepted. On a framebuffer it also
    takes the screen for a moment: `fb_blit()` with a nonzero `reserved`
    field fails and with 0 works, and `fb_take(2)` fails.
43. **Error codes and the nanosecond clock** (Phase 29,
    [syscalls.md](syscalls.md) "Errors", [compatibility.md](compatibility.md)
    R4 and R6): `open()` and `exec()` of a missing name return `-ENOENT`,
    `close()` and `read()` of a bad fd `-EBADF`, `kill()` of a missing pid
    `-ESRCH`, `set_raw_mode(2)` `-EINVAL`, the realtime clock `-ENODEV`, an
    unknown clock `-EINVAL`, and the clock or `icmp_echo()` with a kernel
    address `-EFAULT`; `icmp_echo()` with size 0 or sequence 70000 is
    `-EINVAL`. Since 0.35 it also checks that names and arguments are not
    cut (`-ENAMETOOLONG`, `-E2BIG`), that a write to a pipe with no reader
    is `-EPIPE` and the wrong end of a pipe is `-EBADF`, and that `getarg()`
    into 0 bytes is `-ERANGE` and into a null buffer `-EFAULT`. It also
    checks `wait_status()`: a child's `exit(42)` arrives as `NOS_END_EXIT`
    and 42, a killed child as `NOS_END_KILLED`, `NOS_WAIT_NOHANG` on a
    running child returns 0, a pid that never ran is `-ESRCH`, and an
    unknown flag, the caller's own pid, a short size and a null pointer are
    refused. Then `stat()` and `dir_read()`: `/` lists a file of the boot
    image that `stat()` reports the same, a missing name is `-ENOENT`, a
    short size `-EINVAL` and a null pointer `-EFAULT`; on a disk, a
    1234-byte file and a new directory show with the right type and size,
    both by `stat()` and in the listing, and `dir_read()` of a file is
    `-ENOTDIR`. `spawn()` starts a second copy of the selftest with an
    argument (it ends with 7 when its argv is right) and `cat` between two
    pipes, and refuses a bad size, flag, name or fd; `sysinfo()` must agree
    with `meminfo()`. Then it reads the monotonic clock across a 30 ms
    `sleep()`: it must move forward by at least 30 ms (it was checked against
    `nos_uptime()` before that call left at 1.0). The selftest's tick helper
    divides the clock with a 64-bit division, so it also fails to link if
    libgcc is not linked into programs.
44. **A fault in a program ends only that program** (Phase 30,
    [scheduler.md](scheduler.md) "Faults in programs"): three forked children
    raise a divide error, a page fault on an unmapped address and a
    protection fault in ring 3. Each must end, `wait_status()` must report
    `NOS_END_FAULT` (since 0.35), `kill()` of its pid must then
    return `-ESRCH`, and the selftest must keep running. The `selftest` case
    also counts the three `[FAULT] stopped selftest` lines on the serial port
    and fails if the crash path (the kernel exception banner, "Restarting into
    Safe Mode") ran.
45. **Two processes writing files at once** (Phase 30,
    [filesystem.md](filesystem.md) "One operation at a time"): two forked
    children each create and write six 3000-byte files (`st_cw00.txt` to
    `st_cw15.txt`, more than one cluster each) at the same time. The parent
    reads every file back and compares all its bytes, then deletes them.
46. **Floating point survives a switch** (Phase 31,
    [scheduler.md](scheduler.md) "Floating point"): the parent and two forked
    children run x87 loops, and SSE loops when CPUID reports SSE2, with
    different seeds at the same time, long enough for the timer to switch in
    the middle. Each result, sent back through a pipe, must equal bit for bit
    the one the parent worked out alone before forking.
47. **Start state and argc/argv** (Phase 31, [sdk.md](sdk.md) "Starting a
    program"): the selftest itself must have started with `argc` 1, a
    non-empty `argv[0]`, `argv[1]` and `envp[0]` `NULL`, and EFLAGS with the
    interrupt flag set and the direction flag and IOPL clear. It then starts a
    second copy of itself with `argcheck a  b`, which checks that its `argv`
    is exactly `{ name, "argcheck", "a", "b", NULL }` and leaves `y` in
    `st_argv.txt`; the parent reads and deletes the file.
48. **Seeking in a file** (Phase 31, [syscalls.md](syscalls.md)
    `SYS_SEEK`): a 3000-byte `st_seek.txt` is read back after seeks from the
    start (2500), the current position (-2000, landing at 510) and the end
    (-5); `XYZ` written after a seek to 100 must land there and nowhere else;
    a seek past the end, before the start, with an unknown `whence`, on the
    screen (fd 1) and on a pipe must fail with `-EINVAL` or `-ESPIPE`.
49. **Disk calls of the installer** (Phase 32-B, [install.md](install.md),
    [syscalls.md](syscalls.md) 46 to 49): `disk_info` reports a present
    disk with a mounted FAT16 or FAT32 volume, its size and an ATA or AHCI
    backend, and refuses a wrong `size`; a raw read of sector 0 is refused
    with `-EBUSY` while the volume is mounted, and 0 sectors or an unknown
    op with `-EINVAL`; a format with unknown flags is refused with
    `-EINVAL`, and, on a disk with the `FULLTEST.OK` marker only, a valid
    format with `-EBUSY` (a kernel that broke that check would erase the
    volume); `boot_image` copies the start of the ramfs image.
50. **The C library** (Phase 34-A0, [sdk.md](sdk.md), `user/selftest_libc.c`),
    in a child with a 2 MB heap: string and ctype functions, `atoi`, `atof`,
    `sscanf` and `%f`; `malloc` reuses and joins freed blocks and refuses what
    does not fit; `FILE` reads, writes byte by byte, seeks, appends,
    overwrites, renames and removes.
51. **Memory reservation and sleep** (Phase 34-B): `mem_reserve` refuses 0
    and more than the maximum, gives a zeroed 4 MB block that holds what is
    written, refuses a second call, and a child's write does not reach the
    parent; `sleep(50)` lasts between 50 ms and 2 s.
52. **rename** (0.35, `SYS_RENAME`): a file renamed in place, by case only,
    to a long name and into a subdirectory keeps its data, and a directory
    moved to another parent is found there by `getcwd`; a taken name
    (`EEXIST`), a missing file, a directory into itself and an open file are
    refused.
53. **Reading a big file out of order** (1.0.0-rc.1): a 320 KB file is read
    backwards in 4 KB steps, at scattered offsets, and again after another
    file took clusters and the file grew; every byte must be the one
    written there (docs/filesystem.md, "Reading a big file out of order").

The disk-full test only runs when the root of the disk has a file
`FULLTEST.OK` whose first line is `BooleOS selftest may fill this disk`,
because it fills the disk to the last cluster. The harness writes that
file to its throwaway test disk (padded to 30 MB, so filling the rest
takes seconds and not minutes). Never put it on a disk you care about.

The input queue (keyboard and mouse events) has no path from user space
to inject an event, and adding a test-only syscall for it would put test
code in the kernel. It is tested on the host instead: `input_queue` below
builds the real `kernel/input.c` with `tools/test_input_queue.c`.

## Manual test: typing while a background process prints (0.22.1)

The automated test above forces the race that used to corrupt shared
console state, but nothing reads the screen back through a syscall, so it
can't confirm the screen itself looks right. That needs a human looking
at it. Run this by hand after any change to the console output path:

```
run selftest
```

Then, while it is still printing (roughly the first second or two), type
a short command and press Enter, for example:

```
help
```

Expected: the typed characters echo correctly and `help`'s output prints
once, right after `selftest` finishes its own output (both may still
visually interleave line-by-line while both processes are printing at
once; that is normal shared-terminal behavior, not a bug, see the note
on `vga_putchar()` in `kernel/drivers/vga.c`). What must NOT happen: a
whole line duplicating or vanishing, or `help` (or any command) appearing
to run a second time without being typed again. Repeat two or three times,
typing at a different moment in `selftest`'s output each time, since the
original bug depended on the exact timing of a preemption landing mid
console write.

## Manual test: a real pipeline (`cmd1 | cmd2`)

The automated two-process pipeline (test 16 above) covers a `fork()`
writer feeding an exec'd `cat`; the shell's `cmd1 | cmd2` additionally
exercises two processes both launched via `SYS_EXEC_PIPE`. None of the shell's builtins (`ps`, `echo`,
...) can sit on either side of a real pipe (they write straight to VGA
via syscalls that never touch fd 1), so `user/cat.c` was added
specifically as a minimal pipe sink, and `forktest` — which already
writes several lines via `nos_write(1, ...)` — works as an incidental
source. From the shell:

```
forktest | cat
```

Expected: the same lines `run forktest` alone would print (`forktest:
calling fork()...`, two `forktest: created fk<pid>.txt in cwd` lines,
one parent line, one child line — order may interleave, that's normal
scheduler behavior, not a bug), this time arriving via the pipe and
re-printed by `cat`. The shell's prompt only returns after **both**
processes have exited (`run_pipeline()` waits on both pids) — see
[pipes.md](pipes.md) for the full design, including why the shell
itself must close its own copies of both pipe fds for `cat` to ever
see EOF and exit.

## Known limitations

- Test 5 can't directly verify "no duplicate directory entry" since
  there's no syscall that returns parsed directory entries — it checks
  the closest observable symptom instead (see above). Test 11 has the
  same limitation for "does this file exist at the root" — it checks
  "can this name be opened at the root" instead.
- Test 1 doesn't perform a real heap allocation, since no syscall
  exposes `kmalloc()` to userland.
- Tests 12-13 are single-process; test 16 covers the two-process case.
- There is no exit-code syscall, so test 17 passes each child's result
  through a pipe.
- A failed `exec()` frees the page directory and pages it already built
  (Phase 23-B), so the failing-exec checks of test 20 no longer cost pages.
- No syscall reads back screen content, so test 32 can only check that
  concurrent console writers don't corrupt kernel state, not that the
  screen displays correctly; that needs the manual test right after the
  test list.

## Manual test: the crash handler (Phase 20)

The crash pipeline (an exception saves a record, the machine resets, Safe Mode shows it) cannot run inside `selftest` — it takes the machine down — so it is tested by hand with the shell's `crash <de|pf|gpf>` debug command, which faults on purpose (`#DE`, a read of `0xDEADBEEF`, `#GP`). **Use `make run-reboot-test`, not `make run`:** the normal `run` passes `-no-reboot` on purpose, which makes QEMU exit when the guest resets. The full procedure and what each step must show are in `docs/safemode.md` ("How to test"). It was run for all three exceptions in one QEMU session, including the reboot between them. Not covered: a crash inside the saving code (the re-entry guard), a crash before the disk is up (the halt path) and a fault in kernel mode.

## Host-side test of the ELF loader (`make test-elf`)

The kernel's ELF loader (`kernel/elf.c`) is also tested on the host, without
QEMU: `make test-elf` (in `tools/`) compiles the **real** `kernel/elf.c`
against stand-in page-allocator/page-mapper functions
(`tools/test_elf_load.c`) and runs it on every built user program. It checks
that each program loads and that every loadable byte lands where it should;
that a copy truncated at any length is rejected or still complete and is
**never read past its end** (the image sits flush against an unmapped guard
page, so an out-of-bounds read faults); that randomly corrupted headers never
crash; that a dozen crafted hostile headers are rejected (segment bigger than
its file data, offsets or addresses that wrap 32 bits, a segment reaching the
user stack, a program header table past the end, ...); and a hand-built
regression case: a pure `.bss` segment whose file offset is at or past the end
of the file (what the linker produces) must load. Run it after changing
`elf.c`, the linker script or the size of a user program. Linux only (it uses
`MAP_32BIT`).

## Headless QEMU harness (`make test`)

`make test` (in `tools/`) boots BooleOS in QEMU with no window, types into the
shell over QMP, reads the serial log, the VGA text memory and a pcap of the
network card, and prints one line per test case. Nobody has to sit in front of
the screen, so this is the check a change has to pass before it counts as done
(see the Definition of Done in `CLAUDE.md`). What it cannot see (the crash
screen after a reboot, `edit`'s full-screen UI, real hardware) still needs the
manual tests above.

### Running it

```
cd tools
make test                         # every case, faithful mode
make test CASE=selftest           # one case
make test CASE=boot_flake RUNS=50 # a repeating case with another count
make test SHARD=2/3               # only the 2nd of 3 groups of cases
make test-fast                    # -icount mode: fast, NOT faithful (below)
```

`SHARD=k/n` splits the cases into n groups of about the same time (each
case's `COST`, its time on CI in seconds) and runs group k. The CI workflow
on `nightly` and `current` runs `1/3`, `2/3` and `3/3` as three parallel
jobs, so every case runs once and the run is green only when all three are;
the release gate on `stable` stays one job. A case without `COST` counts as
10 s; give a new case its `COST` from the time its first CI run prints.

Output:

```
PASS  boot_ok          4.9s
PASS  selftest        11.4s
PASS  pmm_leak        67.8s
PASS  net_ping_out     5.2s
PASS  net_ping_in      5.1s
PASS  net_malformed    5.3s
PASS  ata_timeout     11.0s
PASS  boot_flake     112.0s
PASS  safemode         3.3s
PASS  prev_release     1.4s

Summary: 12 passed, 0 failed, 0 xfail, 0 xpass (12 cases, ~240s total)
```

The exit code is non-zero if any case is FAIL or XPASS.

**It never touches `build/`.** `make test` deletes and rebuilds its own tree,
`build-test/`, through a recursive `make BUILD=<abs path>/build-test all`
(`tools/Makefile` passes the same `BUILD` down to `user/`). It never runs
`make clean` in `build/`, never writes there, and never boots the developer's
`build/disk.img`. Each VM gets a copy of a pristine disk made by
`tools/make_disk.sh` at the start of the run. That rebuild from scratch is
also the "make clean && make" the verification rules ask for, so the binary
under test is never stale.

Requirements: `qemu-system-i386`, Python 3 (stdlib only) and the normal build
dependencies (`docs/setup.md`). Environment knobs:

| Variable | Effect |
|---|---|
| `QEMU` | QEMU binary (default `qemu-system-i386`) |
| `QEMU_EXTRA` | extra QEMU arguments, e.g. `-accel kvm` |
| `TEST_DISK` | use this image as the disk template (copied, never written) |
| `KEEP_ARTIFACTS=1` | keep each case's disk copy even when it passes |

### Faithful mode and `make test-fast`

`make test` runs the same machine as `make run` (plain TCG, `-display none`
instead of SDL). `make test-fast` adds `-icount shift=auto,sleep=off`: guest
time then advances by instruction count and jumps straight to the next timer
deadline whenever the CPU halts, so idle time costs nothing. This mode is
**not faithful**: it hides any bug where the guest misses an event and only
gets going again on a timer. The idle-loop lost wakeup fixed in 0.24.0
(docs/scheduler.md, "Idle loop") was one of those: it made the selftest take
~120 s under `make test` and ~2 s under `make test-fast`, where it did not
show at all. Use `test-fast` while iterating, never as the "done" check. A
case whose known failure the fast mode hides sets `XFAIL_FAST = False`, so it
reports a plain PASS/FAIL there instead of XPASS.

### Known failures (XFAIL / XPASS)

A case with `XFAIL = "<reason, docs/TODO.md item>"` is a known failure. When
it fails it reports XFAIL and does not fail the run. When it passes it
reports **XPASS and fails the run**, so somebody removes the mark once the
bug is fixed (that is how `selftest` lost its mark after the idle-loop fix).

For an intermittent bug a clean run proves nothing, so a case can set
`XFAIL_STRICT = False`: a clean run then reports PASS with a note, never
XPASS. No case carries a mark today: `boot_flake` (the intermittent "no
disk" of the ATA probe) lost it in 0.24.2 when the cause was fixed.

### The cases

| Case | What it checks |
|---|---|
| `kbd_early` | a key that arrives while the kernel sets up its interrupts must not kill the keyboard (0.30; found on the site's "Try BooleOS" page). The CPU is stopped at `arch_interrupts_init`, before the PIC reset, through QEMU's gdb stub (`Vm(gdb=True)`, a small client in `qemu_driver.py`, no gdb needed). QEMU throws away a QMP key sent while the CPU is stopped, so the case writes a 10-byte stub over the start of that function that sends the controller's "write keyboard output buffer" command (0xD2) with the make code of X, lets it run to its last instruction, then puts the bytes and every register back. The kernel must print `[KB]   N byte(s) left in the controller from before the kernel, dropped` with N >= 1, boot to the prompt, and run `echo kbok` typed afterwards. QEMU's PIC re-arms IRQ1 on the next key, so an old kernel gets its keyboard back in QEMU (v86 and PCs stay silent): the dropped-byte line is the check that fails on a kernel without the fix. |
| `driver_check` | the test driver itself (Phase 33), on whichever driver runs the suite. It builds a tiny Multiboot2 kernel (`tools/test/drivercheck/check.asm`, not BooleOS) into three ISOs. The working one: its serial line arrives, the word it writes into VGA text memory is on `screen_text()`, and keys sent with `press()` come back as their PS/2 scancodes (`a` = 1E, Enter = 1C). The triple-faulting one must be reported as a dead VM (a failure that is not a timeout). The silent one must make a wait time out. So a driver that cannot see a failure is caught before it reports BooleOS as passing. It also found that SeaBIOS on Bochs leaves COM1 at 5 data bits: the kernel sets the port up itself, the check kernel now does too. |
| `spurious_irq` | a spurious IRQ 7 or 15 does not crash the kernel (0.33, [arch.md](arch.md) "Spurious interrupts"). QEMU's PIC never raises one, so with the shell at its prompt QEMU's gdb stub stops the CPU at `syscall_handler`, a 6-byte stub written there runs `int 0x27; int 0x2f; jmp $` (what the CPU does on a spurious IRQ: the in-service bit stays clear), and once the CPU is at the jump the bytes and registers are put back. `g_spurious_irqs` must have grown by 2, the shell must answer `echo spurok` and no crash banner may appear. On a kernel built before the fix the stub never reaches the jump (checked: the case fails there). QEMU only (the gdb stub). |
| `boot_ok` | boots to the prompt; no line with `ERROR` or `PANIC` on the serial or the screen, no red-background cell (the crash banner); the `[NET] e1000: MAC 52:54:00:12:34:56, link up` line. A boot without the disk is only reported here (that is `boot_flake`'s job). The `[BOOT] Kernel ready in N ms` line must be there; the case notes it next to the host's wall time to the prompt, as information only (no KVM on CI, so guest and host time differ). Since 0.33 the shell's banner must also be on the screen, not only on serial: on a VGA without VBE (Bochs here) GRUB's `vga` module used to set a 640x480 16-color mode, the kernel turned it down and wrote VGA text into a card in graphics mode, a black screen (see "Test drivers"). |
| `selftest` | `run selftest` (the shell has no bare `selftest` command, and `run` does not wait, so the summary line is what it waits for); `Selftest: N/N passed` with N = 48, no `[FAIL]`, three `[FAULT] stopped selftest` lines (test 44), no crash banner, within 120 s. The test disk carries the `FULLTEST.OK` marker, so the disk-full test runs. It takes ~25 s, most of it filling the disk twice. The timer test's two lines must be 0.3 to 3.0 s apart by the host clock. With `RUNS=N` it boots N fresh VMs, one selftest each, and captures slow runs (below). |
| `selftest_nodisk` | `run selftest` on a VM with no hard disk at all (`Vm(disk=None)`), as on a laptop whose only disk is NVMe or behind Intel VMD, booted from a USB stick the kernel cannot read. Every test that needs the FAT volume must be a `[SKIP]` (not counted), not a `[FAIL]`; the rest must all pass (at least 25 of them), the summary must say `N skipped: no FAT disk mounted, file tests not run`, and the C library test must say its FILE part was left out. 0.34.0 showed 27/50 there, with 22 failures that were all "no disk" (0.35). |
| `pmm_leak` | the `Mem PMM` field of `fetch` is the same before and after 100 runs of `cat readme.txt` (each one an exec and an exit; one warm-up run first). Then kills `selftest` with Ctrl+C after `[PASS] file create`: `Heap` and `Mem PMM` must come back to the same values. A kill inside `sys_write_file()` used to leave its 44-byte kernel buffer behind (229344 to 229300 B, 0.24.2 fixed it). |
| `ata_kill` | starts `run selftest` 12 times and kills it with Ctrl+C after its 1st, 2nd, ... 8th `[PASS]`, so the kill lands in different disk operations (in practice every kill is inside an ATA command, and the case notes how many held the gate). After each one `ls` must list the disk within 20 s, and at the end there is no `[ATA] IRQ timeout` on the serial port and `Heap` and `Mem PMM` are unchanged. Before 0.24.2 a process killed inside an ATA command kept the gate, and the next disk access blocked for good. |
| `source_rules` | host only, no QEMU: every string literal in the C code of `kernel/`, `user/` and `sdk/` is plain ASCII (comments are skipped). VGA text mode draws code page 437, so a UTF-8 em dash in a message came out as three wrong characters in 0.26.0. Since 27-B it also checks the architecture split: no assembly file and no inline assembly in `kernel/` or `include/`, and no include of an `arch/` header outside `arch/` ([arch.md](arch.md)). |
| `portable_build` | host only, no QEMU: compiles libnos, every program in `user/` and the SDK examples with the host `gcc -m64 -Werror` against `user/lib/arch/x86_64/nos_arch.h`. It does not run them; it proves the C code has no hidden 32-bit assumption (a pointer kept in a `uint32_t`, an ABI struct whose size depends on the word size) before a second architecture exists. The x86_64 header is a stand-in for this check, not an ABI. Since 0.30 it also runs every kernel C file through the same 64-bit checks (`-fsyntax-only`, with the x86 arch headers, since there is no `arch/x86_64` yet). |
| `elf_load` | runs `make test-elf` (host `gcc`, `tools/test_elf_load.c` against the real `kernel/elf.c`): every built program loads, truncated and fuzzed images do not fault, hostile headers are rejected, two `PT_LOAD` segments that share a page map it once, keep both segments' bytes and leak no frame, every built program carries the current BooleOS ABI note (`kernel/abi_note.h`), and `elf_abi_check()` gives the expected answer for hand-built notes (newer, older, missing, damaged) under the pre-1.0 and the 1.0 policy, for the type 1 note of 0.28 to 0.34 and the key/value note of 0.35 (unknown keys skipped, a repeated key or a wrong length refused, `REQUIRES` read). Every truncated and fuzzed image also goes through `elf_abi_check()`. No QEMU. `bigprog.bapp` (5 MB in memory) is truncated in coarser steps and fuzzed 200 times instead of 5000, or the run takes minutes. |
| `input_queue` | runs `make test-input` (host `gcc`, `tools/test_input_queue.c` against the real `kernel/input.c`): event order, device ids, modifiers and the text a key gives (Shift+1 is `!`, Ctrl+C is 3), key and mouse events kept apart, a full queue dropping the newest events and counting them, 1000 rounds of wrap-around, and bad codes ignored. No QEMU. |
| `abi_note` | patched copies of built programs go on the VM's disk (`Vm(disk_files=...)`): `NEWABI.BAPP`, a `forktest.bapp` whose note says ABI 255.0, must be refused with "this program needs a newer BooleOS (ABI 255.0)" and not start; `NONOTE.BAPP`, whose note owner is changed (what a program built before 0.28 looks like), must still run before 1.0, with one warning on the serial log that never reaches the screen; a second boot from the "text mode" GRUB entry must refuse `raster` with "needs a graphical screen"; `NEEDX.BAPP`, a Raster whose `REQUIRES` asks for a bit no kernel has, must be refused with "needs something this BooleOS does not have". docs/compatibility.md R10. |
| `compat` | programs built by earlier releases still run (Phase 29, `tools/compat/README.md`): every `tools/compat/<X.Y>/NAME.ELF` (`NAME.BAPP` from 0.35) goes on the test disk, runs from the shell, and its output lines must match its `.out` file, one regular expression per line, in order. Today that is `sdk/hello.c` from 0.27 (no ABI note, obsolete `SYS_UPTIME`) and from 0.28, plus the current build's `user/abicheck.bapp` against `tools/compat/abicheck.out`: error codes as numbers, a file and a pipe round trip, the clock. From 0.29 each release adds its own `ABICHECK.ELF` (`ABICHECK.BAPP` from 0.35). docs/compatibility.md. |
| `shell_files` | the shell's file commands and long lines (Phase 31, docs/shell.md): `cp` copies a 1890-byte file and `cat` shows every line, `cp` onto the source itself (`SRC.TXT` for `src.txt`) is refused and leaves it whole, `mv` moves it and `ls` no longer lists the old name, `rm` and `rmdir` delete and report a missing file or directory, `cp` with one word prints its usage; `edit` on a 6000-byte file refuses to save and leaves it whole; then a command with 100 spaces and a 300-character line (longer than the shell's 128-byte buffer) each return to the prompt, the shell still answers `echo`, and no crash banner appears. |
| `dir_loop` | a directory whose FAT chain loops back on itself (made on the host): `ls` lists each file once and returns, a file in it reads, a missing name fails, `touch` there writes nothing, a loop of two clusters also lists each file once, and the shell goes on; `run selftest fsdamage` then gets `-EIO` from a write to a looping file and from a read past a cut chain, creates nothing in a directory on cluster 1, and leaves the FAT as it was. |
| `lfn` | long file names (0.35, docs/filesystem.md "Long names"), on a FAT16 and a FAT32 disk: a long name written by mtools is listed, opens in any case and by its 8.3 alias, and a prefix does not open it; `cp`, `touch`, `mkdir` make long and lower-case names that keep their case, two names with colliding aliases stay two files, a 100-character name works, `cd`/`pwd` inside a long directory, `mv` and `rm` of long names, `:` refused; after power-off `fsck.vfat -n` is clean and mtools lists the names and reads a copy back intact. |
| `app_dir` | an app directory runs the build for this machine (Phase 29, docs/compatibility.md "Apps with more than one architecture"): `tools/mkapp.py` makes `APPTEST.APP` from the current `abicheck.bapp` and its `MANIFEST` must carry the ABI read from the ELF note; `run apptest.app` must run `APPTEST.APP/I686.BAPP` to "abicheck: done", `run other.app` (only an `X86_64.BAPP` inside) must print "no build for this computer in app: other.app" and start nothing, and `run missing.app` must print "not found". |
| `bigprog` | `user/bigprog.c` (1 MB of initialized data, 4 MB of `.bss`) is copied to the VM's disk as `BIGPROG.BAPP` (`Vm(disk_files=...)`) and started with `run bigprog.bapp` four times. Each run must print `bigprog: OK`: the program checks every data byte against the generator the build used, that the `.bss` reads as zero, and that a pattern written over all of it reads back. After the first run (the heap keeps the pages it grew into), `Heap` and `Mem PMM` of `fetch` must not move. The file is far above the 192 KB that `exec()` accepted before 0.27 (docs/memory.md). |
| `heap` | runs `bigprog.bapp` once (its ~1 MB file is read into one `kmalloc()` buffer) and checks that `Heap` free in `fetch` is then above 1 MB, so the heap grew past its first 256 KB and gave the space back. Then 3 rounds of 20 `cat readme.txt` and one more `bigprog` run must leave `Heap` and `Mem PMM` exactly where they were: the freed space is reused, the heap does not grow again, nothing leaks. |
| `mem_sizes` | boots with `-m 32M` and with `-m 1G` (`Vm(mem=...)`, 256 MB otherwise): `[PMM] Total` must match the RAM (28 to 32 MB) and stop at the PMM's 512 MB limit (the direct map covers 0 to 512 MB), and `bigprog.bapp` must print `bigprog: OK` on both. |
| `net_ping_out` | `ping 10.0.2.2` over slirp (it answers ICMP echo for its gateway address itself). On the screen: four `Reply from` lines and `Packets: 4 sent, 4 received`. In `net.pcap` (plain pcap, read by hand): 1 to 3 who-has 10.0.2.2 from 10.0.2.15, broadcast, and the gateway's reply; four echo requests with seq 1 to 4, valid IPv4 and ICMP checksums, TTL 64, no options, no fragment bits, id `0x424F`, 32 data bytes, distinct IP identifications; exactly one matching reply per request, same data. |
| `net_ping_in` | the guest's NIC on a `dgram` socket backend, the test being the other end of the wire (slirp never delivers ICMP from outside, and tap needs root). The test injects an ARP who-has for 10.0.2.15 and checks the reply field by field, then three echo requests (seq 1 to 3, 0, 56 and 1472 data bytes) and checks each reply: MACs, IPs, both checksums, id, seq, TTL 64, total length, data. No other frame may come back, no red cell on screen. |
| `net_malformed` | same `dgram` setup. One valid echo request first (proves the path works), then 17 bad frames: bad IPv4 checksum, bad ICMP checksum, frame cut short, total length larger than the frame, MF set, non-zero offset, foreign destination, broadcast destination, IHL 4, version 6, total length below the header, ICMP shorter than 8 bytes, echo request with code 1, ICMP type 13, IP protocol 253, ethertype 0x88b5, an unsolicited echo reply. Then a valid request (seq 100). The only frame after the valid first one must be the reply to seq 100, and `uname` must still answer. Every wait is on the frame or the prompt, never on time. |
| `ahci_disk` | the AHCI driver (Phase 25, docs/ahci.md): a boot with the disk behind an ICH9 AHCI controller and no IDE disk (`[AHCI] port 0: SATA disk, 65536 sectors`, FAT16 mounted, `ls`), `run selftest` 56/56 on it (disk-full test included), a directory and a file written, power off, and both still there on the next boot, an IDE disk plus an AHCI disk (the IDE one is used), and `-machine q35`. `safemode` also walks Safe Mode with the AHCI disk. |
| `fat32` | FAT32 (Phase 32-A, docs/filesystem.md "FAT32"): a 64 MB FAT32 disk on AHCI mounts (`[FAT32] Initializing... OK`), `run selftest` passes every test on it (disk-full test included), 20 files in the root (its chain has to grow) and a copy in a subdirectory; after power-off `fsck.vfat -n` is clean and mtools reads the files back; a second boot finds the boot config on LBA 2 with `boot_fail_count=0`; a 3 GB sparse FAT32 volume on IDE mounts, takes a directory and a file, and fsck is clean. A disk with an MBR and one FAT32 partition at sector 2048 (Phase 32-B) mounts through the partition table; fsck of the partition is clean, the boot config is on disk LBA 2050, and the MBR and the gap before the partition are untouched. |
| `doom` | DOOM (Phase 34, docs/doom.md): `run doom -iwad none.wad` says the file is not there and the shell comes back; then the shipped `freedoom1.wad` shows the loading screen (it can be read in about a second, before a screenshot catches the screen; then the `doom: loading screen up` log line has to be there, a WAD on a disk has to be seen), reaches the title screen, starts a new game, turns, walks, fires and quits from the menu. With `DOOM_WAD=/path/to/file.wad` (several files separated by `:`, such as Freedoom Phase 1 and Phase 2) each file goes on a disk of its own and is played the same way. QEMU only (it needs the framebuffer) |
| `freedoom_wad` | rc.1, host only: the shipped `tools/freedoom/freedoom1.wad` is under 8 MB and under half the ISO, its death frames are the fog or empty, gore decorations draw nothing, blood is the bullet puff, the most hurt faces and the body walls are replaced, it holds one level (E1M1..E1M9 the same map) and four demos, and `freedoom-license.txt` says it is modified and holds Freedoom's licence. With `FREEDOOM_DIR` (Freedoom 0.13.0 unzipped) the two scripts must make the same bytes again |
| `installer` | the installer (Phase 32-B, docs/install.md): the ISO boots with a blank 64 MB AHCI disk and `run install` partitions, formats and fills it; a second `install` is refused (`in use`). On the host: GRUB's `boot.img` in the MBR (drive fix-up NOPs at 0x66), one active 0x0C partition from 2048 to the end, `fsck.vfat -n` clean, `/boot/booleos.elf`, `/boot/ramfs.img` and `/boot/grub/grub.cfg` equal to the build's. Then that disk boots alone (`Vm(cdrom=False)`, QEMU `-boot c`), mounts its FAT32 volume and passes `run selftest` with every test. Last, `install` refuses a disk with a mounted FAT16 volume and a disk with data in sector 0, and leaves sector 0 unchanged. |
| `usb_hid` | the xHCI driver and Deflection (Phase 26, docs/usb.md, docs/input.md): a boot with `qemu-xhci`, `usb-kbd` and `usb-mouse`. The serial log must show the controller and both devices enumerated; `lsusb` lists them; a shell command typed on the USB keyboard runs; `inputmon` reports key events with the USB device id (16 + slot) and PS/2 events with id 0; a key held for 0.8 s gives repeated key-down events; a mouse move and a button click arrive as one movement event and a button event; after `inputmon` exits, nothing typed during it shows up at the prompt. The USB keyboard is bound to the `vga0` display (`-vga none -device VGA,id=vga0`, `usb-kbd,display=vga0`), so QMP `input-send-event device=vga0` reaches only the USB keyboard while `send-key` reaches only PS/2. |
| `usb_two_xhci` | two xHCI controllers, the USB keyboard and mouse behind the second (`Vm(usb="two")`: an empty `qemu-xhci` first in bus order, as a laptop's Thunderbolt xHCI comes before the chipset's). The console must report the empty one (`no keyboard or mouse, trying the next controller`), both must be brought up one after the other, the second must end with 2 devices and say so, `lsusb` lists keyboard and mouse, and a command typed on the USB keyboard runs. 0.34.0 took only the first controller (0.35, docs/usb.md). |
| `ps2_mouse` | the PS/2 mouse (0.31, docs/input.md): a boot with no USB, so QMP pointer events reach QEMU's PS/2 mouse. The boot log must say `PS/2 mouse... OK`. In `inputmon`, after a key proves its first read has passed (that read empties the queue), a move of (10, 5) and one of (-7, -3) must add up to (3, 2) with device id 2, a left and a right click give button down and up with codes 1 and 2, a key pressed between the mouse events arrives once with device id 1, and nothing leaks into the shell after Esc. |
| `ata_timeout` | masks IRQ14 in the slave PIC through QEMU's monitor (HMP `o /b 0xa1 ...`), so every ATA completion IRQ is lost; `cat readme.txt` must log `[ATA] IRQ timeout: read after 500 ticks` and give the prompt back. Unmasked again, the same read must work (the timeout resets the channel). Tests the safety net in `ata_wait_irq()` (docs/filesystem.md). |
| `boot_flake` | boots `RUNS` times (default 30) up to the FAT16 init line and counts the boots where the ATA probe found no disk. For each one it keeps that boot's serial log, the previous boot's and the `[ATA]` lines in `build-test/test/boot_flake/fail_<n>/`. With the default count any failure fails the case; with an explicit `RUNS=` it only reports. The probe bug it measured (about 1 boot in 100 reported no disk) was fixed in 0.24.2: 0 in 300 boots afterwards, 4 VMs in parallel. |
| `safemode` | picks GRUB's Safe Mode entry with the arrow keys and drives Safe Mode key by key, reading the screen (Safe Mode writes nothing to the serial port): the menu gives the command-line reason; option 3 shows the boot sector (512 bytes per sector, `55 AA`); option 4 reads LBA 0 (the signature on the second page) and ESC leaves without reading; option 2 then 0 leaves the reboot submenu; option 5 mounts FAT16 and the restricted shell answers `help`, `pwd`, `ls`, `cat readme.txt`, an unknown command and `back`. Every key is checked on screen before the next is sent, so a key lost by `read_key()` fails the case. A boot where the ATA probe finds no disk fails the case. |
| `uefi_boot` | every GRUB entry of the ISO under UEFI firmware (OVMF, `qemu-system-x86_64 -machine pc`; `Vm(uefi=True)`): the entry is picked on the UEFI menu, read off the serial port (`uefi_grub_boot()`), and must get a framebuffer (never `[FB] VGA text mode`, a black screen under UEFI), reach its end point (Raster, the shell, the Safe Mode menu, the previous release's shell) and leave text on QEMU's screen (screendump). On the Safe Mode entry it also opens the restricted shell and lists the disk. 0.34.0's text mode and Safe Mode entries failed it. A framebuffer above 4 GB cannot be made in QEMU. |
| `prev_release` | picks GRUB's fifth entry (fourth before 0.28), the previous release saved in `tools/prev/`, checks that the entry and the serial banner carry the version in `tools/prev/VERSION` and that the old shell answers `uname`. Passes with a note when there is no snapshot. On Bochs it is a SKIP while the snapshot is older than 0.33.0, whose kernels crash on Bochs' spurious IRQ 7 (fixed in 0.33.0). |
| `framebuffer` | the framebuffer console (Phase 28-A, [graphics.md](graphics.md)): the `[FB]` boot line; every one of the 2000 cells is compared with the screen's pixels, drawn from the font file and the VGA palette (the cursor's bar is allowed on one cell); the area outside the 80x25 console is black. Then `crash fb` takes the screen, paints it white and divides by zero: with the VM stopped at the crash, the screen must again match the cells and show the white-on-red crash text. Last, GRUB's `BooleOS (text mode)` entry must boot in VGA text mode. |
| `boot_menu` | the GRUB menu by title: default, GUI debug only in a `-nightly` build, text mode, Safe Mode (and the previous release when the ISO has one). The default entry opens Raster before any prompt and End + Enter on the exit tile gives the prompt; GUI debug gives `[DEBUG]` lines and the prompt without Raster; text mode gives the VGA text shell. Safe Mode > Reboot > 3 reboots; the next default boot of the same disk is one GUI debug boot, and the boot after it opens Raster again. Cases pick GRUB entries by title (`grub_boot()`), never by position. |
| `raster` | the launcher (Phase 28-B): `raster` from the shell, the arrow keys and Enter on the USB keyboard run `inputmon` from its tile and come back after a key, the USB mouse selects and clicks the `forktest` tile, Esc leaves. Every step is checked on the screen's pixels (the title bar, the selected tile's color) and on the serial port. Afterwards no key typed in Raster reaches the shell. The DOOM tile, with only the shipped `freedoom1.wad`, starts it at once (`doom -iwad freedoom1.wad`); F10 and Y leave the game and a key gives Raster back. A second boot puts an `/apps.txt` with 21 entries on the disk: serial must say `entries 28, 3x3 per page, pages 4`, Down past the last row, PgDn, End, Up and a click on the `<` button must move across the pages (serial and pixels agree), a tile from the file runs `forktest`, and the entry for a program that is not there gives `raster: cannot run`. A third boot puts two `.wad` files on the disk: the DOOM tile shows them and the shipped one as tiles, Esc goes back, and picking a disk file runs `doom -iwad` with it (they are not real WADs, so DOOM stops and Raster comes back). |
| `super_key` | the Super (Windows) key (Phase 28): at the shell prompt with `echo ` typed, Super opens Raster on top, an arrow and letters typed in it never reach the shell, Super closes it and the shell finishes `echo kept`. With `inputmon` open, Super opens Raster on top, inputmon prints no event while Raster is open and gets the next key after. Raster started with `raster` closes on Super and nothing opens. With `inputmon` started from Raster's tile, Super opens a second Raster, Esc closes it, inputmon goes on, and the first Raster comes back. Checked on the screen's pixels and on serial. |

A boot without the disk fails the case that hits it (`booted_vm()` no longer
retries). `boot_flake` is the case that measures the rate.

### Hunting rare stalls: `make test CASE=selftest RUNS=200`

A run is slow when it takes more than 2x the median of the runs before it
(12 s until 5 runs exist), or does not finish within 60 s. When a run
crosses that line, the harness dumps the VM state right then, while it is
still stuck, into `build-test/test/selftest/slow_<n>/`:

- `state.txt`: HMP `info status`, `info registers` (EIP, EFLAGS, `HLT=`),
  `info pic`, then the kernel state read from guest memory with the symbol
  addresses of the ELF under test: `ticks`, the ATA wait globals
  (`g_ata_busy`, `g_irq_fired`, `g_irq_waiter`, `g_gate_waiter_count`) and
  every used slot of `process_table` (state, saved ESP, wake tick, runs).
  The table layout is decoded in `Vm._kernel_state()` from
  `kernel/process.h`; update it if `process_t` changes.
- `dumped_at.txt`, then, once the run ends or hits the limit, `serial.log`,
  `screen.txt`, `result.txt`, `ata_timeouts.txt` (the `[ATA] IRQ timeout`
  and channel reset lines, to tell a lost disk IRQ from anything else) and
  `timeline.txt`: every serial line from the Enter on, with the time it
  arrived and the gap since the previous line (50 ms resolution, the poll
  period of the waits). A run that never finishes gets a second dump in
  `at_limit/`.

The first normal run leaves `baseline_timeline.txt` next to them, so a slow
run's gaps can be compared line by line (`sort -k2 -g -r timeline.txt`
lists the biggest gaps). `summary.txt` in the case directory has the time
distribution (min, median, p90, p99, max, histogram). Slow runs alone do
not fail the case; a `[FAIL]`, a wrong count or a run that never finishes
does. Every run of the case deletes the case directory first: copy the
`slow_<n>/` directories somewhere else before running it again.

### Artifacts

Everything lives in `build-test/test/<case>/`: `serial.log`, `net.pcap`,
`cmdline.txt` (the exact QEMU command line) and `qemu.stderr`, plus, when the
case fails, `screen.txt` (the last decoded 80x25 screen) and `failure.txt`
(the Python traceback). A passing case drops its disk copy. The next
`make test` deletes the whole directory.

### Writing a case

A case is `tools/test/cases/<name>.py` with a `run(ctx)` function. It fails
by raising (`TestFailure`, `AssertionError`, anything). Module attributes:
`ORDER` (run order), `COST` (seconds on CI, for `SHARD`), `XFAIL`, `XFAIL_FAST`, `XFAIL_STRICT`. `ctx.runs` is the `RUNS=` value
(0 when not given), `ctx.note(text)` prints an informative line.

```python
from qemu_driver import booted_vm, TestFailure

ORDER = 5


def run(ctx):
    with booted_vm(ctx) as vm:          # boots to the prompt, disk mounted
        out = vm.command("ls")          # type, wait for the next prompt
        if "readme.txt" not in out:
            raise TestFailure("ls did not list readme.txt: %r" % out)
```

The driver (`tools/test/qemu_driver.py`, class `Vm`):

- `wait_serial(regex, timeout)`: waits for `regex` in the serial log after
  a cursor that each match moves forward, so "A, then B" never matches an
  old line. `wait_prompt()` waits for the next `> `.
- `screen_text()` / `wait_screen(regex, timeout)`: QMP `pmemsave` of 4000
  bytes at 0xB8000, character bytes only. `red_cells()` counts cells with a
  red background.
- `type_line(text)`: one QMP `send-key` per character (US layout, shift for
  capitals and symbols), waits for the shell to echo the text back, then
  Enter. `command(text)` also waits for the next prompt and returns the
  output in between. `press("ctrl", "c")` sends a chord.
- `quit()`: QMP `quit`, and a kill if QEMU is still there after 3 s.

Every wait has a hard deadline and re-checks its condition every 50 ms; none
of them sleeps a fixed time to "let something happen". Use `Vm(ctx.name)`
directly for a case that does not need the shell (see `boot_ok`), and
`Vm(ctx.name, subdir=...)` for one that boots several VMs (see `boot_flake`).
`booted_vm(ctx, netdev=...)` replaces the default `user,id=n0` backend; the
`net_ping_in` and `net_malformed` cases pass a `dgram` backend from
`netpkt.Wire` (`tools/test/netpkt.py`), a UDP socket on 127.0.0.1 that
carries one Ethernet frame per datagram both ways, plus the frame builders
and parsers they share. `booted_vm(ctx, ahci=True)` puts the disk behind an
AHCI controller, and `booted_vm(ctx, usb=True)` adds the xHCI controller,
the USB keyboard and mouse; `press()`, `type_line()` and `command_on()` take
`device=qemu_driver.USB` to type on the USB keyboard, and `mouse_move()` /
`mouse_button()` drive the USB mouse.

### Test drivers (Phase 33): `make test-bochs`

QEMU forgives things a PC does not, so the same cases also run on Bochs.
`run.py --driver bochs` (or `BOOLEOS_TEST_DRIVER=bochs`, or
`make test DRIVER=bochs`, or `make test-bochs`) gives every case a `BochsVm`
(`tools/test/bochs_driver.py`) where it would get a `QemuVm`; `Vm()` in
`qemu_driver.py` picks the class, so a case does not know which one it got.
Artifacts go to `build-test/test-bochs/<case>/` (`bochs.log`, `bochs.console`,
`bochsrc`, `serial.log`).

How the Bochs driver does each part:

- **Firmware:** SeaBIOS (`/usr/share/seabios/bios.bin`, the `seabios`
  package), since Bochs 2.7's own `BIOS-bochs-latest` triple-faults in its
  32-bit setup on Ubuntu 24.04. SeaBIOS runs a VGA BIOS only from a PCI
  card, so the VGA is Bochs' PCI one (`pci: ... slot1=pcivga`); with the
  ISA VGA nothing set text mode up and the screen stayed blank.
- **No VBE:** `vga: extension=none` (`BOCHS_VGA_EXT`). With VBE, GRUB gives
  the kernel its 1024x768x32 framebuffer, which Bochs' RFB display cannot
  draw (8 bpp at most): the panic is only a report, but Bochs goes on with a
  screen buffer of the wrong size and dies (`std::bad_alloc` or a segfault)
  as soon as keys and screen updates come in. So on Bochs every entry boots
  on the VGA text console, and the framebuffer is tested on QEMU. That
  no-VBE path is worth testing on its own: it found the black-screen bug
  below.
- **Serial:** COM1 to `serial.log`, as on QEMU.
- **Keys:** the driver is the VNC client of Bochs' RFB display and sends
  RFB KeyEvents, which Bochs turns into PS/2 scancodes. A QEMU qcode maps to
  an X11 keysym (`_KEYSYMS`).
- **Screen:** `xp` in Bochs' debugger cannot see the VGA's memory, so the
  80x25 cells are read back from the RFB display's pixels (8 bpp, BGR233):
  each 9x16 cell is matched against the 8x16 font of the VGA BIOS ROM, the
  font Bochs draws with, and its two colors give the attribute. GRUB's menu
  reads back exactly. With `BOCHS_VGA_EXT=vbe` the cells come from the
  kernel's `console_screen` array instead, read through the debugger.
- **Memory and symbols:** SIGINT stops the guest at the debugger prompt,
  `xp` reads physical memory, `c` goes on.
- **Death:** `reset_on_triple_fault=0` makes a triple fault a Bochs panic
  that ends Bochs (QEMU's `-no-reboot`); the driver checks the process on
  every wait. When Bochs dies before its first prompt, the failure message
  carries the last lines of `bochs.log` and of its console, since CI
  artifacts are not always at hand.
- **One start at a time:** every Bochs takes the first RFB port it can bind
  from 5900 to 5949, and two starting together can bind the same one; the one
  whose `listen()` fails can then bind no other and panics ("RFB could not
  bind any port"). The driver holds a file lock from the start of Bochs until
  its log says which port it listens on.
- **Clock:** `clock: sync=slowdown` (`BOCHS_CLOCK_SYNC`): guest time never
  runs ahead of the host's clock and falls behind when the host is slow.
  With `sync=realtime` a loaded CI runner kept the guest at wall speed while
  Bochs drew the screen far less often, and GRUB's 3 s countdown ran out
  before the harness saw the menu. With `slowdown` the countdown and the
  screen slow down together; a run on a loaded host takes longer but passes.

What Bochs does not have raises `Skip`, and `run.py` reports `SKIP` with the
reason, never `PASS`: AHCI (Bochs has no SATA controller, so `ahci_disk` and
the AHCI half of `safemode` skip; `fat32` and `installer` use AHCI where the
driver has it, IDE otherwise), the USB keyboard and mouse bound to a console,
QMP and the monitor, the gdb stub, frame injection and capture (`net_ping_in`,
`net_malformed`, and the wire half of `net_ping_out`, after its ping has
passed), screendump, and the framebuffer (`Vm(framebuffer=True)`:
`framebuffer`, `boot_menu`). On Bochs today 17 cases pass and 18 skip (16 and 19 while `tools/prev/` is older than 0.33.0, see `prev_release`),
in about 18 minutes. A case that only makes sense on one driver says
so with `DRIVERS = ("qemu",)` (the host-only cases, and `zip_uefi`, which
boots OVMF itself). On Bochs `stability` does 100 boots with no USB instead
of 300. `--driver virtualbox` is reported as SKIP for every case: VirtualBox
needs VT-x or AMD-V, which the test hosts (and GitHub's runners) do not
offer, so there is no VirtualBox driver yet (docs/TODO.md).

Two real bugs it found, both fixed in 0.33, each with a case that fails on
the code before the fix:

- **Spurious IRQ 7:** right after the PS/2 mouse came up, Bochs' PIC raised
  a spurious IRQ 7 (a real PC can too); the IDT had no gate for it and the
  kernel died with #GP (error code 0x13B, vector 0x27). Case `spurious_irq`.
- **Black screen without VBE:** GRUB's `vga` module answered the kernel's
  framebuffer request with 640x480 in 16 colors; the kernel draws only on a
  24 or 32 bpp framebuffer, so it wrote VGA text into a card in graphics
  mode. The menu now loads all of GRUB's video drivers but `vga`
  (`tools/grub.cfg.in`, and the installed `core.img`), so such a PC stays in
  text mode. Case `boot_ok` (the banner must be on the screen); on the old
  ISO it fails on Bochs, checked.

A Bochs boot to the prompt takes about 9 s (QEMU about 5 s).

### CI

`.github/workflows/test.yml` runs `make test` on every push to `nightly` and
`current`, and `make test-stable` on `stable` (see "Release gate" below): a commit is promoted `nightly` → `current` only after its
run on `nightly` is green, and `current` → `stable` the same way (CLAUDE.md,
"Branch strategy"). It runs
inside the cross-compiler image of `docs/setup.md`
(`randomdude/gcc-cross-i686-elf`, Debian 12). The steps live in
`tools/ci_test.sh` (apt install of nasm, GRUB, xorriso, mtools, dosfstools,
QEMU and Python, a `grub2-mkrescue` link to Debian's `grub-mkrescue`, then
`make test`), so the same run works by hand:

```
docker run --rm -v "$PWD":/booleos:z -w /booleos \
    randomdude/gcc-cross-i686-elf bash tools/ci_test.sh
```

That command was run locally (QEMU 7.2 from Debian, plain TCG): the same
results as on the host, about 8 minutes with the apt install and the build.
The workflow has run on GitHub since 0.24.0 (about 4.5 minutes a run). It is informative, not a
required check; a failed run uploads `build-test/test/` as an artifact.

A second job, `newest-gcc` (0.29), runs `source_rules` and `portable_build`
in Docker's official `gcc:latest` image on every branch. The cross compiler
above is older than what a developer may have installed, and each new GCC
adds warnings that `-Werror` turns into a failed build: 0.28.0 passed CI and
failed `portable_build` on a machine with GCC 16, over a `char[32]` holding
32 spaces and no 0. `source_rules` also checks that case itself, so it fails
with any compiler.

A third job, `bochs` (0.33), runs the same `tools/ci_test.sh` with
`DRIVER=bochs` on every branch: `make test` on Bochs, and `make test-stable
DRIVER=bochs` on `stable`, against the release zip. It installs `bochs`,
`bochsbios`, `vgabios` and `seabios` from Debian. A failed run uploads
`build-test/test-bochs/`.

### Release gate (`make test-stable`)

Each branch layer has a gate (CLAUDE.md, "Branch strategy"). `nightly` has
none. `current` needs the full `make test` plus a green CI run on `nightly`.
`stable` needs those plus `cd tools && make test-stable`, which tests the
release artifact and not only the build folder:

1. It builds `build-test/` like `make test`, then `tools/make_release.sh`
   packs `build-test/release/booleos-X.Y.Z.zip` (the ISO, a blank disk from
   `tools/make_disk.sh`, and `README.txt` from `tools/release_readme.txt`).
   It refuses a `-nightly` version. The zip is unpacked and the harness is
   pointed at its files with `BOOLEOS_TEST_ISO` and `TEST_DISK`, so every
   case boots the zip's ISO on the zip's disk. That zip is the file that goes
   to the GitHub Release.
2. Every case of `make test` runs on it (so `safemode` and `prev_release` too).
3. The cases marked `STAGE = "stable"` run as well. They are skipped by plain
   `make test` unless named (`make test CASE=zip_artifact` works when the
   environment of `make test-stable` is set).

| Case (stage `stable`) | What it checks |
|---|---|
| `zip_artifact` | the zip is named `booleos-X.Y.Z.zip` and holds exactly `README.txt`, `booleos.iso` and `disk.img`; `disk.img` is 32 MB and `mdir` lists only `readme.txt`, equal to `tools/readme.txt`; `xorriso` reports a BIOS and a UEFI El Torito entry; `README.txt` starts with `BooleOS X.Y.Z - <name>`, has one QEMU command, without `-display` or `-no-reboot`, and no template placeholder. |
| `zip_uefi` | the ISO boots under OVMF (`qemu-system-x86_64 -machine pc`, the `q35` machine hides the IDE disk) up to the version banner, `[FAT16] Initializing... OK` and the shell. |
| `stability` | 300 boots (`RUNS=` changes it), 4 VMs at a time, each to the shell prompt; every other boot also has `qemu-xhci` with a USB keyboard and mouse. A boot without the disk, with a timeout, or with no prompt after `Shell started!` fails the case. The ATA probe bug of 0.24.2 showed in about 1 boot in 100, the first-switch preemption race of 0.26.0 in about 1 in 200. |
| `release_checklist` | the mechanical part of the Definition of Done (B): `version.h` is a clean `X.Y.Z` and `BOOLEOS_PHASE` matches MINOR; CHANGELOG has nothing under `[Unreleased]` and its newest heading is this version; the README banner, `SECURITY.md` ("Today that is `vX.Y.Z`") and `PROGRESS.md` ("Current version") match; every `#define SYS_*` of `syscall.h` is in `docs/syscalls.md`, with *since* (not newer than this version) and *status* (`testing`, `stable` or `obsolete`, never `stable` before 1.0); from 0.29, `tools/compat/<X.Y>/ABICHECK.ELF` (`.BAPP` from 0.35) and `ABICHECK.out` exist and the `.out` names this ABI; `docs/TODO.md` has no `WIP:` stub; `tools/prev/VERSION` is older than this version; README links every `docs/*.md`; no Portuguese (accented letters) in code, docs and tools; every source file has an `SPDX-License-Identifier:` line, `LICENSE` and `COPYING` exist, `LICENSES/` has a text for every license the SPDX lines name and its GPL copy matches `COPYING`; no uncommitted changes. All problems are listed, not only the first. |

It takes about 15 minutes. `CASE=name` runs one case on the zip.
`make test-stable DRIVER=bochs` runs the same gate on Bochs (CI's `bochs`
job does on `stable`). The checklist
case was validated on a worktree of the `v0.24.2` tag: it passed every check
except one real leftover (Portuguese comments in `boot/linker.ld`, fixed on
`nightly`). After the release, `tools/verify_release.sh vX.Y.Z` checks what
was published (annotated tag on `stable`, Release not a draft, title and body
format, the zip asset and its content).

CI runs `make test-stable` on pushes to `stable` (the workflow picks it by
branch name) and installs `grub-efi-amd64-bin`, `ovmf`, `zip` and `unzip` for
it. It cannot replace the local run before tagging: the tag has to point at a
commit that already passed.

### Limits

- Bochs runs without VBE (see "Test drivers"), so the framebuffer, Raster's
  pixels and the GUI cases are covered on QEMU only.
- QEMU's TCG is not real hardware. Timing, the IDE model, the e1000 model
  (it holds received frames for ~1 s after an RCTL write) and the PIT all
  behave in their own way, and a pass here says nothing about a real PC.
- Repetition does not prove a race is gone. 30 clean boots make a 20%
  failure rate unlikely, not impossible, and a rate of 1 in 1000 will not
  show up at all.
- `-icount` changes the timing completely (see above).
- The harness reads the screen only as text; colors are checked only for
  the crash banner's red background.
- Not covered yet: `edit`, pipes and redirection typed in the shell, the
  crash handler and the reboot after it, and `reboot`/`shutdown`.

## Relevant files

```
user/selftest.c    the test suite itself (see docs/shell.md for the file list)
tools/test_elf_load.c  host-side test of kernel/elf.c (make test-elf)
tools/test_input_queue.c  host-side test of kernel/input.c (make test-input)
user/cat.c          minimal pipe sink, used for the manual pipeline test above
tools/test/qemu_driver.py  headless QEMU driver of make test (QMP, serial, VGA, pcap); Vm() picks the driver
tools/test/bochs_driver.py the Bochs driver (Phase 33: debugger console, RFB keys and screen)
tools/test/drivercheck/    the tiny kernel of the driver_check case
tools/test/run.py          make test's runner (PASS/FAIL/XFAIL/XPASS)
tools/test/cases/*.py      the make test cases
```
