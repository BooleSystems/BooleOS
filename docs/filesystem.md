# ATA, FAT16, FAT32, and VFS

## Files: open/read/close (ramfs + FAT16)
- `SYS_OPEN (11)`: copies the name from user space via `user_kptr`, allocates the first free slot in `fd_table[proc_slot][0..7]`, and calls `vfs_open` — which tries ramfs via `ramfs_find` and, if not found, FAT16 via `fat16_find`; returns `fd = 3 + idx`, or -1 if not found in either backend or no free slots
- `SYS_READ (5)` with fd≥3: dispatches by `fd->backend` via `vfs_read` — ramfs reads directly from `ramfs_base + offset + pos`, FAT16 uses `fat16_read_at` following the cluster chain; both advance `pos` and return 0 on EOF — non-blocking
- `SYS_CLOSE (12)`: marks the slot as free
- `fd_table[PROCESS_MAX][8]` — global table indexed by process slot; `sys_exit` and `sys_kill` close all of the process's fds (`close_all_fds()`), so a killed process leaves no slot, pipe end or open file behind (before Phase 22 only `sys_exit` did, and `unlink` would have refused a killed process's file forever)
- fds 0/1/2 are reserved (stdin/stdout/stderr); files start at fd=3

## Persistent disk: ATA PIO + FAT16

- `kernel/drivers/ata.c`: ATA PIO driver — probes all 4 possible slots (primary/secondary × master/slave) by sending `IDENTIFY` (0xEC) and discarding ATAPI devices (signature `LBA_MID=0x14`/`LBA_HI=0xEB`); `ata_read_sector`/`ata_write_sector` do LBA28 with `READ SECTORS` (0x20) / `WRITE SECTORS` (0x30) + `CACHE FLUSH` (0xE7); waits for command completion via IRQ14/15 instead of polling when running inside a scheduled process — see "ATA IRQ-driven I/O" below
- `kernel/fs/fat16.c`: reads the BPB from sector 0, caches the whole FAT in the heap (`kmalloc`); `fat16_read_at` follows the cluster chain from an arbitrary offset; `fat16_write_file` replaces a file's content (see "Whole-file replace on a full disk" below); `fat16_create`/`fat16_mkdir` look for a free/deleted entry and write an empty dirent (idempotent — doesn't fail if an entry of the matching type already exists). See "Subdirectories" below for `fat16_find`/`fat16_readdir`/`fat16_mkdir`/`fat16_resolve_dir` and the shared lookup machinery they're built on.
- `kernel/fs/vfs.c`: the single dispatcher used by the syscalls — `vfs_open` tries ramfs (read-only, always flat) and then FAT16, resolving a relative path against the caller's `cwd_cluster` (`process_t`, see `docs/scheduler.md`); `vfs_create` calls `vfs_open` first and only creates on FAT16 if not found; `vfs_write` refuses to write to ramfs files. `vfs_fd_t` caches `parent_cluster` + the file's own final path component at open/create time (see "Subdirectories" below) so a later write doesn't depend on the caller's cwd at write time.
- `SYS_CREATE (23)`: open-or-create — copies the name from userland, tries to open it, and if it doesn't exist, creates the entry on FAT16 and returns the fd ready for writing
- Boot: `kmain` calls `ata_init()` right after interrupts are enabled (before the PMM, so the boot failure counter and Safe Mode can use the disk — `docs/safemode.md`) and `fat16_init()` after the scheduler; if there's no disk (or it's not valid FAT16), boot continues normally and on-disk file operations return -1 without crashing
- `tools/make_disk.sh` + the `make disk` target: generates `build/disk.img` (32 MB, FAT16 via `mkfs.vfat`) only if it doesn't already exist, preserving data across builds; `make run` (the `tools/Makefile` target) attaches the disk as `-drive file=build/disk.img,format=raw,if=ide`
- Shell: `touch <name>` creates an empty file (`SYS_CREATE` + `SYS_CLOSE`); `ls [dir]` lists ramfs and FAT16 separately, defaulting to the shell's cwd; `mkdir <dir>` creates a directory (`SYS_MKDIR`); `cd [dir]` changes the shell's cwd (`SYS_CHDIR`; no argument goes to the root). `touch`/`edit`/`ls`/`mkdir`/`cd` all accept a path with a subfolder (e.g. `touch docs/notes.txt`) — `touch`/`edit` need no code of their own for this, since they just forward whatever string was typed straight to `SYS_CREATE`/`SYS_OPEN`, and path resolution happens entirely on the kernel side (see "Subdirectories" below)
- Editor: `load_file` now creates the file (`SYS_CREATE`) when it doesn't exist, keeping the fd open; Ctrl+S writes the whole buffer via `SYS_WRITE_FILE` and shows "saved" or "saved (no disk)" in the footer; Ctrl+Q closes the fd before exiting

## Subdirectories (Phase 15)

FAT16 has two structurally different kinds of directory, and the design here treats that difference as the central fact to get right (see the out-of-bounds history below for why glossing over structural differences in this file has bitten the project before):

- **The root directory** is a fixed-size region at a fixed LBA (`g_root_start_lba`/`g_root_sector_count`, derived from the BPB's `root_entry_count`) with no cluster chain and no `.`/`..` entries. It can't grow past its fixed size.
- **A normal subdirectory** is an ordinary dirent with `ATTR_DIRECTORY` set, whose `first_cluster` starts a regular FAT chain — exactly like a file's data, including growing by allocating another cluster when full. Every subdirectory's first sector holds two special entries: `.` (points to the subdirectory's own first cluster) and `..` (points to the parent's first cluster, or `0` if the parent is the root — standard FAT16 convention, since the root has no cluster of its own to point to). The root itself has no `.`/`..` entries, so `cd ..` from the root fails (nothing above the root) and `cd .` at the root fails too (no literal `.` entry exists there) — both are accepted, standard FAT16 limitations, not bugs.

**Shared lookup machinery** (`kernel/fs/fat16.c`) — added specifically to avoid repeating the Phase 10 duplicated-lookup bug (see below) now that there are many more places that could walk a directory:

- `dir_iter_t` / `dir_iter_next_sector()`: the one place that knows how to step through a directory's sectors, whether that means the fixed root region or a FAT chain. Every scan in the file goes through this.
- `dir_lookup()`: the one place that builds the combined 11-byte name (`name[8]` + `ext[3]`) and compares it — used to find an entry by name in any directory, root or not, file or subdirectory.
- `dir_insert()`: the one place that finds a free/deleted slot and writes a new dirent, extending (allocating + zeroing) a subdirectory's chain if it's full (the root still just fails when full, as before) — shared by `fat16_create` and `fat16_mkdir`.
- `resolve_path()`: walks a `"/"`-separated path component by component via `dir_lookup()`, stopping right before the final component, and returns the cluster of the directory that contains it (0 = root) plus that final component's 8.3 name. An absolute path (starting with `/`) always resolves from the root; a relative path resolves against a caller-supplied `dir_cluster` (the process's `cwd_cluster`, see `docs/scheduler.md`). `fat16_find`, `fat16_create`, `fat16_mkdir`, and `fat16_resolve_dir` are all thin wrappers around this plus one final `dir_lookup()`/`dir_insert()` call, each interpreting the result differently (a file, an insert target, a directory-only match).
- A freshly allocated cluster is explicitly zeroed sector-by-sector **before** `.`/`..` are written into it (`fat16_mkdir`) — a cluster reused from a previous file/directory carries whatever was there before, and without this, `dir_lookup`/`fat16_readdir` could misread that leftover data as real dirents the first time the new directory is scanned.
- Name-collision policy: `fat16_create` fails if a *directory* already exists under that name (this couldn't happen before this phase, since directories didn't exist); symmetrically, `fat16_mkdir` fails if a *file* already exists under that name. Both remain idempotent when an entry of the *matching* type already exists — the same discipline `fat16_create` always had, now extended to types.
- `fat16_write_file(parent_cluster, name, buf, len)` takes an already-resolved parent directory cluster and a single final path component (no `/`) rather than a full path — the caller (`vfs_write`, via the fd's cached `parent_cluster`/`name`) already knows exactly where the entry lives from when the file was opened/created, so a write never needs to re-walk a path or depend on the calling process's cwd at write time (which could have changed via `cd` since the file was opened).
- `SYS_CHDIR`/`SYS_MKDIR` and `SYS_READDIR`'s new optional path argument are documented in `docs/syscalls.md`; `cwd_cluster` (`process_t`) and its inheritance across both `fork()` and `exec()` (`run`/`edit`) are documented in `docs/scheduler.md`.
- **A program launched via `run`/`edit` resolves relative paths against the launching process's cwd, not always the root.** This was found missing during Phase 15's own manual test: `edit`/`run` go through `exec()`, which spawns a brand-new process (`process_spawn_user()`) rather than forking the caller, so the `cwd_cluster` inheritance wired into `process_fork()` didn't cover it. `exec()` now takes an explicit `cwd_cluster` parameter, and `SYS_EXEC` passes the calling process's own `cwd_cluster` — see `docs/scheduler.md` for the full chain.
- **`to_8_3()` must find the real `.` in the original string before deciding a name has no extension — it can't just stop wherever the 8-char base cap happens to land.** The base-name loop still stops at 8 characters or a `.`, whichever comes first, but if it stopped at 8 (not a `.`), it now keeps scanning ahead (without writing) until it either finds the real `.` or reaches the end of the string. Skipping this second scan was a real, found-during-testing bug: for a base longer than 8 characters whose `.` comes after that point (e.g. `"selftest_tmp.txt"`, base `"selftest_tmp"` is 12 chars), the loop's stopping point (`'_'`, at index 8) was never `.`, so the extension was silently dropped entirely — producing `"SELFTEST"` instead of `"SELFTEST.TXT"`. **This also means two names that are visually different in their long form can still collide on the exact same on-disk 8.3 entry** if they share both their first 8 characters and their extension — a real, inherent FAT 8.3 limitation (case-insensitive, 8+3 truncated), not something code can "fix" away. `"selftest_tmp.txt"`/`"selftest_sub.txt"`/`"selftest_fork_marker.txt"` all shared `"selftest"` + `"txt"` and packed to the identical `SELFTESTTXT`, which is exactly what caused `user/selftest.c`'s own subdirectory-isolation test to see a false leak — see `docs/testing.md` for how those test filenames were fixed (renamed to genuinely 8.3-distinct names), not by changing `to_8_3()` further.

## Later FAT16 changes (Phase 17)

- `fat16_init()` rejects a BPB with `sectors_per_cluster == 0` (printing the reason) before it is used as a divisor.
- `fat16_write_file()` refuses a directory entry (`ATTR_DIRECTORY`) and no longer re-reads the dirent sector `dir_lookup()` just left in `dir_buf`.
- **`vfs_write()` is a stream write, `vfs_write_all()` the whole-file replace.** `SYS_WRITE` on a FAT16 fd goes through `vfs_write()` → `fat16_write_at()` at `fd->pos` (advancing it), so consecutive writes accumulate; before, every 128-byte chunk replaced the whole file and only the last survived. `SYS_WRITE_FILE` ("save this buffer as the file", used by the editor) goes through `vfs_write_all()` → `fat16_write_file()`.
- **Whole-file replace on a full disk (Phase 27).** `fat16_write_file()` first counts the clusters the new content needs. If that many are free, it writes the new content to fresh clusters, points the dirent at them, and only then frees the old chain, so the old file stays whole if anything fails on the way. If not, but the free clusters plus the old chain are enough, it frees the old chain first and reuses it (the only way the write can fit). If even that is not enough, it returns -1 and changes nothing. A failure halfway frees the new partial chain. Before, it always freed the old chain first and wrote over it, so a rewrite that did not fit left a corrupted file and leaked clusters; the selftest's disk-full test found it.
- **Damaged chains.** A write (`fat16_write_at()` or `fat16_write_file()`) to a file whose chain loops returns `-EIO` before anything is allocated or written. A read that hits a disk error, or a chain that ends before the file's size, returns what it read, then `-EIO`; it never looks like the end of the file. No file is created in a directory whose chain stops on an invalid cluster.
- **Two descriptors of one file.** `fat16_generation()` moves on every FAT change and every size written to a directory entry, so `vfs_refresh()` also sees a write that stayed inside the file's last cluster.
- `fat16_write_at(parent_cluster, name, pos, ...)`: positional write that grows the cluster chain as needed. The dirent is looked up fresh on every call (a stale cached `fd->first`/`fd->size`, e.g. after a truncate, is harmless), `pos` must be ≤ the current size (no sparse files), the FAT is flushed only when the chain grew, and data goes to disk first, then the FAT, then the dirent, so an I/O failure never leaves a dirent claiming more than was written.
- `fat16_get_path(cluster, out, size)` (for `pwd`/`SYS_GETCWD`): rebuilds a directory's absolute path by walking up through each `..` entry and finding the child's name in its parent (`dir_find_child_name()`); names are 8.3 uppercase via the shared `dirent_display_name()` (also used by `fat16_readdir()`); depth capped at `FAT16_PATH_MAX_DEPTH` (16) to survive a corrupted `..` chain; the root needs no disk access.
- `dir_buf` and `sector_buf` are single global buffers shared by every FAT16 caller and held across blocking disk calls. Before 0.30 a concurrent FAT16 call from another process could clobber them; the whole-operation lock of 0.30 ("One operation at a time" below) fixed that.

## `exec()` loads programs from FAT16 (Phase 19)

`exec()` (`kernel/exec.c`) is a consumer of `vfs_open()` like any file open: it does **not** have its own lookup. `vfs_open()` tries the ramfs first (system programs; a disk file can never shadow one) and then FAT16 through `fat16_find()`, resolving a relative path against the caller's `cwd_cluster` — the same parameter `exec()` already received to give the new process its own cwd. A ramfs program is loaded straight from the image in memory. A FAT16 program is **read** from disk: its size comes from the directory entry (0 or more than `EXEC_MAX_FILE_SIZE`, 16 MB, is refused), it is read whole with `vfs_read()` into a temporary `kmalloc` buffer, `elf_load()` copies its segments into the new address space, and the buffer is freed. The `vfs_fd_t` is a local variable of `exec()`; it never enters a process's fd table. The heap grows to hold it (up to 64 MB, see `docs/memory.md`); when RAM runs out the exec fails with "out of memory to load the program file".

`exec()` reads a program with a series of `vfs_read()` calls. Before 0.30 a concurrent FAT16 operation from another process could corrupt one of those reads through the shared `sector_buf`; since 0.30 each `fat16_read_at()` runs whole under the file system lock ("One operation at a time" below).

## Deleting files and directories (Phase 22)

`SYS_UNLINK` (35) deletes a file and `SYS_RMDIR` (36) an empty directory; libnos wraps them as `nos_unlink()`/`nos_rmdir()`. The path is resolved like every other FAT16 path (absolute, or relative to the caller's `cwd_cluster`). There is no shell command for either yet. The kernel side is `fat16_unlink()`/`fat16_rmdir()` in `kernel/fs/fat16.c`, and both end in the same `delete_entry()`:

1. Find the entry: `find_entry()` runs `resolve_path()` + `dir_lookup()` and keeps the sector LBA and slot index of the dirent. `unlink` refuses an entry with `ATTR_DIRECTORY`, `rmdir` one without it. The root, `.` and `..` never resolve to a deletable entry.
2. `rmdir` only: `dir_is_empty()` walks the directory with the shared `dir_iter_t` stepper. Only `.`/`..` and free or `0xE5` slots may be there; any other entry, a long-name entry included, means "not empty".
3. Ask whether the entry is in use. `fat16.c` doesn't know about processes, so the syscall passes a callback (`fat16_busy_fn`, `fat16_entry_busy()` in `kernel/syscall.c`), called with interrupts off. A file is in use if any live process has a FAT16 fd whose cached `parent_cluster` and final name (compared in 8.3 form through `fat16_name83()`, so `a.txt` and `A.TXT` match) point at it. A directory is in use if it is any live process's `cwd_cluster`. That includes the caller, so `rmdir` of your own cwd fails too. A cwd left pointing at a freed cluster would be worse than an error: once another file reused the cluster, `ls` and relative paths in that process would read the new file's data as a directory.
4. Re-read the dirent's sector (`dir_buf` may have been reused since the lookup), check the slot still holds the same name, set `name[0] = 0xE5` and write the sector back.
5. Free the cluster chain in the in-memory FAT (`fat16_free_chain()`, interrupts off) and write the FAT to disk with `fat16_flush_fat()`, which writes every FAT copy from the same cache, so the copies stay identical. An empty file (`first_cluster` < 2) has no chain and stops at step 4.

The dirent goes to disk before the FAT on purpose. A crash between steps 4 and 5 leaves clusters marked used that nothing points to: lost space, which an fsck-like check could recover later. The opposite order could leave a live entry pointing at clusters marked free, which the next allocation would hand to another file.

A deleted slot (`0xE5`) is skipped by `dir_lookup()` and reused by `dir_insert()`, so creating the same name again gets a fresh, empty entry.

**Interrupts and locking.** Only the in-memory steps run with interrupts off: the busy check, freeing the chain, and `fat16_alloc_cluster()` (which also runs under `irq_save()`/`irq_restore()` now, so two processes can't claim the same free cluster or claim one that is being freed). Disk I/O can't run that way: `ata_wait_irq()` blocks the caller until IRQ14 arrives and re-enables interrupts itself.

**Race fixed in 0.30.** Before the file system lock, nothing stopped two processes from working on the same directory sector at once. Process A reads the sector, blocks on the disk, and process B writes a new entry into the same sector; when A writes its copy back with the `0xE5` mark, B's entry is lost. The busy check has the same gap: a process can open the file after the check passes and before the dirent is written. Both are the same missing whole-operation FAT16 lock already described under "Later FAT16 changes (Phase 17)" (`dir_buf`/`sector_buf` shared across blocking I/O). Since 0.30 every FAT16 call runs whole under one lock ("One operation at a time" below). The busy check and the delete are now one locked call, so the dirent race is gone; a file opened by another process between two separate calls is still possible, and is what the busy check is for.

*Reproduced failure, cause not isolated (found while validating Phase 22).* A single `run selftest` gave 31/31 on two clean boots. Two selftests at once (a second `run selftest` typed before the first one ended; `run` doesn't wait) gave `[FAIL] cleanup: every test file and directory deleted: a test directory still exists` and 30/31. This case can't tell the sector race from designed behavior. Both instances use the same fixed names (`selftest_dir`, `st_d1/...`, `st_cwd`, ...), so when one reaches its cleanup, the other can still be `cd`'d into one of those directories, or its test-30 child can still be alive in `st_cwd`. `rmdir` refuses a directory that is some process's cwd, and the cleanup reports exactly this message. The race above can produce the same message too (a lost dirent write, or a directory the other instance re-created after the `rmdir`). Running two selftests at once is therefore not a clean test of the FAT16 lock. Checking the Phase 30 fix will need a test whose processes use different names on purpose.

## ATA IRQ-driven I/O

- Replaces phase 10's busy-wait: whenever `ata_read_sector`/`ata_write_sector` run inside a scheduled process, they block the calling process instead of polling `BSY`/`DRQ` while a disk command is in flight; the original polling path is kept as a fallback for calls with no current process (early boot, e.g. `fat16_init()` reading the BPB before the scheduler ever runs a process)
- IRQ14 (primary channel, vector 46) and IRQ15 (secondary, vector 47) stubs were added to `isr.asm`/`idt.c` following the existing IRQ0/IRQ1 pattern; `ata_init()` registers the handler and unmasks the correct line — plus the master PIC's IRQ2 cascade, required for any slave-PIC IRQ to reach the CPU — for whichever channel was actually detected
- `ata_irq_handler()` is intentionally minimal: it acknowledges the drive's IRQ (reading Status clears the line) and flips the waiting process back to `PROCESS_READY`; it never touches the scheduler or performs a context switch itself
- `ata_wait_irq()`: `irq_save()` → check an "IRQ already fired?" flag → if not yet fired, put the process to sleep with a 500-tick (5 s) timeout as its wake tick (`PROCESS_SLEEPING`) and call `scheduler_block_current()`. The check and the sleep happen inside the same `irq_save()`/`irq_restore()` section, so an IRQ that fires before the process finishes blocking is never lost: it's just observed as "already fired" instead. The IRQ handler wakes the waiter and clears `g_irq_waiter`; the timer wakes it at the timeout. Back on the CPU, with interrupts off, `g_irq_waiter` still pointing at the process means the IRQ never came
- **Timeout (safety net).** On a timeout `ata_wait_irq()` logs `[ATA] IRQ timeout: <read|write|flush> after N ticks` on the serial port, software-resets the channel (SRST, then `nIEN=0`, wait for BSY to clear, select the drive again) and returns -1. The reset is needed: a drive left in BSY or in DRQ with an unread sector ignores every new command (QEMU's model does), so without it one lost IRQ would leave the disk dead until reboot. `ata_read_sector()`/`ata_write_sector()` return the error; a flush timeout is only logged (the data was already written). Tested by the `ata_timeout` case of `make test`, which masks IRQ14 through QEMU's monitor (docs/testing.md)
- Exclusion gate (`ata_gate_acquire`/`ata_gate_release`): since the calling process no longer holds the CPU for the whole operation, a second process could otherwise issue a competing ATA command on the same registers while the first is still waiting on its IRQ. The gate serializes access; a second process waiting for the gate also blocks for real via `scheduler_block_current()` (no busy-wait), rechecking the gate after being woken since more than one waiter can be released at once
- New process state `PROCESS_BLOCKED` (`process.h`), kept distinct from `PROCESS_SLEEPING` so the timer's tick-based wake-up (`process_wake_sleepers`) never touches it (the gate waiters, pipes and `waitpid` use it; the IRQ wait itself sleeps with a timeout since the safety net above), and `scheduler_block_current()` (`scheduler.c`), a sibling of `scheduler_yield()` that switches away from the CPU without forcing the state back to `READY`; whoever owns the wait (the IRQ handler, or the process releasing the gate) is responsible for that transition
- Both the IRQ handler and the gate re-check that a waiter is still in its wait state (`PROCESS_SLEEPING` for the IRQ wait, `PROCESS_BLOCKED` for the gate) before waking it, so a process killed (`kill <pid>`) while waiting can't have its (possibly already reused) process-table slot resurrected by a late wake-up
- `probe()`, disk detection, `fat16.c`, and `vfs.c` were unchanged by Phase 12. `probe()` changed in 0.24.2, see "Disk detection" below
- **`g_irq_fired` is reset for every new command, right BEFORE its `outb(REG_CMD, ...)`, not just when a wait for one finishes** — found and fixed during Phase 15's own testing, as an intermittent (timing-dependent) bug, not a Phase 12 regression that had ever been exercised this way before. The drive raises a real completion IRQ for *every* command, including the ones serviced by the early-boot polling fallback above (`fat16_init()`'s ~65 BPB/FAT reads, run before any process exists) — but that polling path never calls `ata_wait_irq()`, the only place that used to consume `g_irq_fired`. Left dirty like that, a *later*, genuinely IRQ-driven wait could see that stale "already fired" and skip waiting for its own command's real completion, checking `DRQ` before the drive was actually ready — intermittently, depending on whether the drive happened to already be ready by coincidence. Resetting the flag at command-issue time (in both `ata_read_sector` and `ata_write_sector`, for `CMD_READ`/`CMD_WRITE`/`CMD_FLUSH` alike) means no leftover signal from any prior command, polled or IRQ-driven, can be mistaken for the one just issued. Until 0.24.0 the reset came right AFTER the `outb` for read and flush, which could erase the new command's own IRQ if it arrived in between; it now comes before. (Measured with a trace in 0.24.0: that window was never hit in ~140 000 waits over 10 selftest runs, but nothing prevented it.)

## One operation at a time (Phase 30)

Every public FAT16 call (`fat16_find`, `fat16_read_at`, `fat16_create`,
`fat16_mkdir`, `fat16_write_file`, `fat16_write_at`, `fat16_readdir`,
`fat16_resolve_dir`, `fat16_get_path`, `fat16_unlink`, `fat16_rmdir`) runs
whole under one lock in `kernel/fs/fat16.c`. Before 0.30 only each sector
command was protected (the ATA gate), so two processes could interleave
inside a call: both pick the same free directory slot, write back a stale copy
of a directory sector, or read through the shared `sector_buf` while the other
filled it.

- A process that finds the lock taken sleeps one tick and tries again. It is
  recursive for its owner, so a call that ends in another public call (a write
  that resolves a path) does not deadlock.
- Disk waits happen with the lock held. Calls that touch the disk are short
  (one file, one directory), and a long reader like `exec()` takes and gives
  back the lock on every `vfs_read()`.
- A descriptor keeps the file's first cluster. `vfs_read()` and `vfs_write()`
  hold the lock (`fat16_hold()`) from looking it up again to the end of the
  I/O, so a rewrite cannot free the chain in between.
- A process killed while it holds the lock (Ctrl+C during a write) gives it
  back from `process_exit()` (`fat16_process_exited()`), next to the ATA
  gate's own cleanup. What it had half written stays as half written; the
  lock does not make a write atomic on disk.
- A directory is read up to 65536 entries (FAT's own limit). A chain that
  loops, on a corrupt disk, or goes on past that limit, is found before the
  walk (Brent's method): each entry is listed once and a name not found by then is an I/O error, so nothing is written into it.
  A listing asked for one index after another carries on from where the last
  call stopped.
- Code with no current process (boot, the idle loop) takes no lock. Nothing
  else runs then.
- Selftest 45 has two processes write six multi-cluster files each at the
  same time and reads every file back.

## FAT32 (Phase 32-A)

One driver, `kernel/fs/fat16.c`, mounts both FAT16 and FAT32. The file and
its `fat16_*` API keep their old names; the ROADMAP first said "a FAT32
implementation beside fat16.c", and one file was chosen instead so that a fix
(the races of Phase 30, the rewrite bug of Phase 27) cannot land in one type
and be forgotten in the other.

- **Type.** Picked at mount from the number of data clusters, as the FAT
  specification says: under 4085 is FAT12 (refused, too small to matter),
  under 65525 FAT16, else FAT32. Not from the label or from which FAT size
  field is set. `fat16_type()` returns 16 or 32; the boot line's tag is
  `[FAT16]` or `[FAT32]`.
- **FAT entries.** Every read and write of the FAT goes through `fat_get()`,
  `fat_set()` and `fat_is_end()`. A FAT32 entry is 28 bits: the top 4 are
  kept as they are on a write. A chain ends at the end-of-chain mark or the
  bad-cluster mark (0xFFF7 / 0x0FFFFFF7 and up).
- **First cluster.** A FAT32 directory entry keeps the high 16 bits of its
  first cluster at offset 20 (`first_cluster_hi`, zero on FAT16). Only
  `de_first()` and `de_set_first()` read and write the two halves.
- **Root directory.** The rest of the file says "cluster 0" for the root on
  both types. On FAT16 that is the fixed root region; on FAT32 the iterator
  starts at `BPB_RootClus`, and the root grows like any directory when it is
  full (a FAT16 root still answers `-NOS_ENOSPC`). A FAT32 entry that names
  the root's own cluster reads as 0, and a `..` of a child of the root holds
  0 on disk, as the specification says.
- **The FAT in memory.** Still cached whole in the kernel heap, now up to
  16 MB of FAT (`FAT_CACHE_MAX_BYTES`; a FAT32 volume with 4 KB clusters
  reaches it at about 16 GB). A bigger volume is refused at mount with a
  reason on the boot line, rather than taking the heap. A FAT32 volume whose
  FATs are not mirrored (`BPB_ExtFlags` bit 7) is refused too: every write
  here keeps all copies the same.
- **Flushing.** One dirty bit per FAT sector; a flush writes only the
  sectors that changed, to every FAT copy. Before Phase 32 every flush wrote
  the whole FAT (128 sectors per copy on the 32 MB test disk), which would
  have been thousands of sectors per write on FAT32. A sector's bit is
  cleared, with interrupts off, before it is written, so a change made while
  the write blocks marks it again.
- **Free count.** Counted once at mount (an FSInfo hint written by another
  system may be stale) and kept current by allocation and freeing, so the
  room check of a write no longer scans the FAT. Allocation starts at a
  next-free hint and wraps. On FAT32 the FSInfo sector's free count and hint
  are rewritten after each flush when they changed, and only if its three
  signatures are right.
- **Block addresses.** The HAL still takes 32-bit LBAs, 2 TB with 512-byte
  sectors. The FAT cache limit keeps volumes far below that, so 64-bit LBAs
  wait for the day the FAT stops being cached whole.
- **The boot config sector.** FSInfo is sector 1 on FAT32, where FAT16 disks
  keep the boot config. On FAT32 the config moves to sector 2, only if that
  sector is reserved, is neither FSInfo nor the backup boot sector (or the
  one after it), and is all zero or already a config. A disk formatted with
  boot code there gets no config store (no boot failure counter) rather than
  losing the code. `bootcfg_lba()` says which sector is in use; Safe Mode's
  disk screen shows it (docs/safemode.md).
- **Disks.** `tools/make_disk.sh <img> fat32` makes a 64 MB FAT32 disk with
  512-byte clusters, `fat32-big` a 3 GB sparse one with 4 KB clusters; the
  harness has `Vm(disk="fat32")`. The `fat32` case runs the selftest on
  FAT32 (disk-full test included), grows the root, checks the image with
  `fsck.vfat -n` and mtools, and mounts the 3 GB volume.

## Formatting (Phase 32-B)

`kernel/fs/fat_format.c` writes an empty FAT32 volume (`SYS_DISK_FORMAT`, used
by the installer), with the values `mkfs.vfat` picks, so other systems and
`fsck.vfat` read it as theirs:

- 32 reserved sectors, written as zeros first: the boot sector at 0, FSInfo
  at 1, the backup boot sector at 6 and its FSInfo at 7. Sector 2 stays zero
  for the boot config.
- Cluster size from the volume size, as Microsoft's table: 1 sector up to
  260 MB, 8 sectors (4 KB) up to 8 GB, 16 up to 16 GB, 32 above. The FAT
  size comes from Microsoft's formula, two FAT copies.
- Fewer than 65525 clusters is refused (that would be FAT16 by the spec's
  count), and so is more than 32 GB.
- The boot sector carries the volume's start as its hidden sectors, a volume
  id from the timer, the label (default `BOOLEOS`) and, in place of boot
  code, a loop that halts: the MBR's code boots GRUB, never the volume's.
- FAT entries 0 and 1 are the reserved values and entry 2 ends the root's
  chain; the root directory is cluster 2, holding only the volume label
  entry (fsck.vfat reports a label in the boot sector with no root entry).
- FSInfo: free count = clusters - 1, next free = 3.

The format runs only while no volume is mounted, and mounts the new one
after (`fat16_remount()`).

## Partitioned disks (Phase 32-B)

A disk made by `mkfs.vfat` on the whole device has the FAT boot sector at
sector 0 (a "superfloppy"); the disk an installer makes, like every disk a
PC ships with, has an MBR there and the volume in a partition.
`kernel/fs/volume.c` tells them apart once per boot, on the first read:

- If sector 0 is a FAT boot sector (jump instruction, 512 bytes per sector,
  a power-of-two cluster size, reserved sectors, one or two FATs), the
  volume starts at 0.
- Otherwise, if sector 0 ends in 0x55AA, the four MBR entries are read in
  order and the first one with a FAT type (0x04, 0x06, 0x0E FAT16; 0x0B,
  0x0C FAT32) whose first sector is a FAT boot sector is the volume.
- Otherwise the volume starts at 0 and the FAT driver refuses it as before.

`volume_base()` returns that start; the FAT driver, the boot config sector
(sector 1 or 2 of the volume, not of the disk) and Safe Mode's disk screen add
it to every sector they address. The MBR, and the gap before the first
partition where GRUB's core image goes on an installed disk, are never
written by the file system. Extended partitions and GPT are not read; the
installer makes neither ([install.md](install.md)). `tools/make_disk.sh <img> fat32-mbr` makes a 64 MB
disk with one FAT32 partition at sector 2048, and the harness reaches it with
`mtools_target()`.

## Long names (0.35)

The FAT driver reads and writes VFAT long names (LFN), the same entries Windows, Linux and mtools use, on FAT16 and FAT32 alike. Before 0.35 it knew only 8.3 names, and a longer name was silently cut to 8.3 (`selftest_tmp.txt` became `SELFTEST.TXT`), so two different long names could land on the same file. The older notes in this file about `to_8_3()` and colliding names describe that old behaviour.

**What a name may be.** 1 to 255 characters of printable ASCII, none of `\ / : * ? " < > |`, not ending in a dot or a space. A path is at most 255 bytes (`FAT16_PATH_MAX`; a longer one gives `-ENAMETOOLONG`). Names compare without regard to case, and keep the case they were made with.

**On disk.** A name that fits 8.3 and is all upper or all lower case (in base and extension separately) gets one plain entry; the lower case is kept in the NTRes byte (`0x08` base, `0x10` extension), as Windows does, so `lower.txt` lists as `lower.txt`. Any other name gets an 8.3 alias (`BASE~N.EXT`, the first `N` from 1 up that is free in that directory) and, in front of it, its long-name entries: 13 UCS-2 characters each, the last piece first with bit `0x40` in its order byte, each carrying the checksum of the alias. `dir_insert()` finds a run of free slots long enough for all of them, growing a subdirectory (or a FAT32 root) by a cluster if needed; a full FAT16 root gives `-ENOSPC`.

**Reading.** `slot_next()` walks a directory slot by slot and collects long-name entries in front of each short one; `lfn_take()` keeps the name only when the run is whole and its checksum matches the short entry, so a run left by a tool that deleted only the short entry is ignored, as on Windows. `dir_find()` matches a name against the long name, or the exact 8.3 name (the alias opens the file too). A prefix of a long name never matches any more. `ls`, `SYS_DIR_READ` and `pwd` show the long name when there is one.

**Renaming.** `fat16_rename()` (`SYS_RENAME` 57, shell `mv`) moves a file or directory to a new name or another directory without touching its data: it builds the new entries (a fresh 8.3 alias, then the long-name entries) with the old entry's cluster, size, attributes and times, writes them with `dir_insert()`, and only then marks the old entries deleted, so a crash halfway leaves both names and never neither (`fsck.vfat` reports the duplicate). A taken new name is `-EEXIST`; nothing is ever replaced, except the same entry under another case. A directory moved to another parent gets its `..` entry pointed at the new parent, and moving a directory into itself or one of its children is `-EINVAL` (found by walking `..` up from the new parent). An open file is `-EBUSY`, because its descriptor keeps the 8.3 alias. A directory that is someone's cwd may move, since a cwd is a cluster.

**Deleting.** `delete_entry()` marks the short entry and every long-name entry in front of it `0xE5`, so no orphan is left for fsck to report.

**Open files.** A `vfs_fd_t` keeps the 11 name bytes of its entry (a "key", `FAT16_KEY_MARK` and hex), not a name read as text: writes find the entry by them, and the "in use" check of `unlink`/`rmdir` compares it exactly. The `tools/test/cases/lfn.py` case checks all of this on FAT16 and FAT32, and checks the disk afterwards with `fsck.vfat` and mtools.

## Reading a big file out of order (1.0.0-rc.1)

`fat16_read_at_l()` finds the cluster that holds a position by following
the chain. Until rc.1 it followed it from the file's first cluster on every
read, so reading a big file in small pieces cost the square of its size (a
28 MB WAD: 85 s to start DOOM under QEMU). It now keeps, for the last four
chains read (`g_read_pos[]`, least recently used replaced), where the last
read stopped and every 128th cluster of the chain as it is walked; a read
starts from the nearest of those at or before its position, so a seek back
walks at most 127 links. Everything is tied to `g_fat_gen`, bumped by every
`fat_set()` and every mount, so a chain that grew, shrank or was freed and
reused is walked again from its start. Selftest 53 reads a 320 KB file
backwards, at scattered offsets and after it grew.

## Relevant files

```
kernel/
  fs/volume.c/h       where the FAT volume starts: sector 0 or an MBR partition (Phase 32-B)
  fs/fat_format.c/h   writes an empty FAT32 volume (Phase 32-B, the installer)
  drivers/ata.c/h     ATA PIO driver (LBA28, IRQ14/15-driven waits + exclusion gate)
  fs/fat16.c/h        FAT16 and FAT32 read/write over the HAL's block device
  fs/vfs.c/h          ramfs + FAT16 dispatcher
tools/
  make_disk.sh        generates build/disk.img (FAT16, 32 MB) if it doesn't already exist; fat32 and fat32-big images on request
```

## Disk detection (`probe()`, 0.24.2)

`ata_init()` scans the four slots (primary master, primary slave, secondary master, secondary slave) with `probe()`. For each one, `probe()`:

1. Soft-resets the channel: SRST set for a real delay (`timer_poll_delay_ms(1)`, which rounds up to one 10 ms tick), cleared, then another delay before the status is read. The old code toggled SRST back to back and read the status four times.
2. Waits for BSY to clear (`wait_bsy_clear_after_reset()`, bounded in ticks), selects the drive, and reads the status. `0xFF` is a floating bus: no drive.
3. Polls the status for DRDY=1 and BSY=0, for up to `ATA_READY_TIMEOUT_TICKS` (30 ticks, 300 ms). A drive that is there reaches it a few milliseconds after the reset; an empty slot never does and costs the 300 ms.
4. Only then sends IDENTIFY, discards ATAPI (`LBA_MID=0x14`, `LBA_HI=0xEB`) and drains the 256 words.

The bug this replaced: BSY clear was taken as "the reset has finished", but right after the reset the master could read status `0x00` (not busy, not ready). IDENTIFY sent then is ignored, every slot came back empty and the boot reported "no disk", on about 1 boot in 100 in QEMU (1 in 120 headless boots measured, and a trace of the failing boot showed `status after select 0x00` where good boots read `0x50`). Afterwards 0 of 300 boots lost the disk (`boot_flake`, `docs/testing.md`).

`ata_init()` also repeats the whole scan, up to 3 passes 50 ms apart, if nothing answered, logging `[ATA] no disk found, scanning again`. A machine with no disk pays that once at boot.

## A process that dies inside disk I/O (0.24.2)

A process killed (Ctrl+C, `kill`) while it is in an ATA command never runs again, so nothing it was holding gets released by itself. `process_exit()` calls `ata_process_exited(p)`, which:

- clears `g_irq_waiter` if it points at the process, and removes the process from `g_gate_waiters[]`, so a reused slot is never woken by an IRQ that was not for it (before, a spawn that reserved that slot as `PROCESS_BLOCKED` could be woken early);
- if the process owned the gate (`g_gate_owner`, set by `ata_gate_acquire()`), resets the channel the way the timeout path does (the command may be half done, a sector may be waiting in DRQ), logs `[ATA] process killed holding the gate: channel reset` and releases the gate. Before, the gate stayed held and every later disk access blocked for good.

Heap buffers a blocking syscall holds are freed the same way: `sys_write_file()` (the copy of the user data) and `exec()` (the copy of a FAT16 program) register theirs with `process_track_kbuf()` while they block, and `process_exit()` frees what is still registered. A kill during "file create" of the selftest used to leave `sys_write_file()`'s 44-byte buffer behind. The `ata_kill` and `pmm_leak` cases check all of this (`docs/testing.md`).
