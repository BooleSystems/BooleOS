# Syscalls

The list below is the same on every architecture BooleOS runs on: numbers,
arguments, results and errors. How a call reaches the kernel on one CPU is
its *binding*; the only one today is [x86 32-bit](#x86-32-bit-binding).

- Programs never make the call themselves: every system call goes through
  libnos (`user/lib/booleos.c`), and the one instruction that enters the
  kernel is `nos_arch_syscall()` in `user/lib/arch/x86/nos_arch.h`. A test
  that needs a raw call with chosen arguments uses `nos_syscall(num, a, b, c)`.
  `source_rules` fails the build on assembly anywhere else in `user/` or
  `sdk/` (CLAUDE.md, "Portability rules").

For how every userland-supplied pointer/string argument below is validated
before the kernel touches it, see [security.md](security.md).

*since* is the first release that has the call. *status* uses the three
states of Linux's `Documentation/ABI` ([compatibility.md](compatibility.md)
R12): `testing` may still change before `v1.0.0`, which freezes it as `stable`;
`obsolete` keeps working, unchanged, and names the call a new program uses
instead. No call is `stable` before `v1.0.0`. 35-C removed the two
calls Phase 29 had marked to leave at 1.0, `SYS_UPTIME` (6) and `SYS_PING`
(37): their rows say `removed in 1.0`, and their numbers are never given to
another call, and set the ABI to the 1.0 candidate. During the release
candidates (`v1.0.0-rc.N`) the candidate may still change if testing finds a
problem; from `v1.0.0` a change follows Phase 29: a new number, the old call
kept and marked `obsolete`. `SYS_MEMINFO` (7) was obsolete when the candidates began and was removed in `rc.2`, while the ABI could still change. The
`v1.0.0` release turns every `testing` row into `stable`,
except `SYS_PAGEREF`, a test call kept outside the promise (`release_checklist`
checks this).

Where a row below says a call returns -1, it returns a negative error code
since 0.29: see [Errors](#errors).

| num | name | since | status | signature |
|-----|------|-------|--------|------------|
| 1 | `SYS_WRITE` | 0.4 | testing | `write(fd, buf, len) → bytes, or -EBADF, -EFAULT, -ENOSPC, -EIO, -EPIPE, -ENOENT (the file was deleted), -EISDIR, -ESRCH` (fewer bytes than `len`: the disk filled up part way, and the next write says why) |
| 2 | `SYS_EXIT` | 0.4 | testing | `exit(code) → does not return` |
| 3 | `SYS_YIELD` | 0.4 | testing | `yield() → 0` |
| 4 | `SYS_GETPID` | 0.4 | testing | `getpid() → pid` |
| 5 | `SYS_READ` | 0.7 | testing | `read(fd, buf, len) → bytes read (0 at the end), or -EBADF, -EFAULT, -EIO, -ENODEV, -ESRCH` (from the keyboard, fd 0 not redirected: Ctrl+C ends the read at once with one byte, `0x03`, and what was typed on the line so far is dropped; the console shows `^C`) |
| 6 | `SYS_UPTIME` | 0.7 | removed in 1.0: use `SYS_CLOCK` | `uptime() → ticks (100 Hz)`. Removed at the freeze (35-C); the number stays unused |
| 7 | `SYS_MEMINFO` | 0.7 | removed in 1.0.0-rc.2: use `SYS_SYSINFO` | Removed during the release candidates, before the freeze is final: it was already obsolete and `SYS_SYSINFO` says more. The number stays unused (an old program that calls it gets `-ENOSYS`). Was `meminfo(*pmm_pages, *heap_bytes, *nprocs) → 0, or -EFAULT` |
| 8 | `SYS_PS` | 0.7 | testing | `ps() → 0` (prints the process table via VGA) |
| 9 | `SYS_KILL` | 0.7 | testing | `kill(pid) → 0, or -ESRCH, -EPERM` (any process can end any other: BooleOS has no users or permissions, except that the system shell, which the machine cannot do without, can only end itself: `-EPERM` for anyone else (rc.5). A process that is still being made by `fork`, `exec` or `spawn` does not exist yet for anyone but its creator: `-ESRCH`. A process in `fork`, `exec`, `spawn`, `write_file`, `rename`, `readdir` or `dir_read` ends when that call is over, and `kill` returns then (rc.6). A later check can refuse more, so a program must expect `-EPERM`) |
| 10 | `SYS_EXEC` | 0.8 | testing | `exec(name, arg) → pid, or -ENOENT, -ENOEXEC, -ENAMETOOLONG, -E2BIG, -EFAULT, -ENOMEM, -EAGAIN, -EMFILE` (`name` is resolved like any file open: the ramfs first, then FAT16 relative to the caller's current directory, so `dir/prog.bapp` works; the name's ending does not matter to the kernel, `.bapp` is the convention since 0.35; a FAT16 program is read from disk and can be at most 16 MB. `arg` is optional, retrieved by the new process via `SYS_GETARG`; `run <prog>` passes none, `edit <file>` passes the filename. Fails with `-ENOENT` if the program is not found, `-ENOEXEC` if it is not a valid ELF or its BooleOS ABI note says it needs a newer ABI (since 0.28) or something the machine lacks (since 0.35, docs/compatibility.md R10) — see `docs/kernel.md`) |
| 11 | `SYS_OPEN` | 0.9 | testing | `open(name) → fd (≥3), or -ENOENT, -ENAMETOOLONG, -EFAULT, -EMFILE, -EIO` |
| 12 | `SYS_CLOSE` | 0.9 | testing | `close(fd) → 0, or -EBADF` |
| 13 | `SYS_READ_RAW` | 0.10 | testing | `read_raw() → key\|(ctrl<<8)\|(shift<<9)` (blocking, no echo; the Shift bit exists because Shift and Ctrl are never returned as keys themselves. `key` is the PS/2 set-1 make code of the key without the `0xE0` prefix, from a fixed table in `kernel/input.c` that every keyboard goes through, USB included, so it does not depend on the machine: letters, digits, punctuation, Enter `0x1C`, Esc `0x01`, Backspace `0x0E`, Tab `0x0F`, Space `0x39`, F1 to F10 `0x3B`-`0x44`, F11 `0x57`, F12 `0x58`, Insert `0x52`, Delete `0x53`, Home `0x47`, End `0x4F`, Page Up `0x49`, Page Down `0x51`, the arrows up `0x48`, down `0x50`, left `0x4B`, right `0x4D`, either Alt `0x38`, the Windows keys `0x5B` and `0x5C`. A key that is not in the table is not returned. The table is frozen at 1.0; a program that needs more keys, key releases or the mouse uses `input_event`) |
| 14 | `SYS_GOTOXY` | 0.10 | testing | `gotoxy(col, row) → 0, or -EINVAL (off the 80 by 25 screen)` |
| 15 | `SYS_CLEAR` | 0.10 | testing | `clear() → 0` |
| 16 | `SYS_GETARG` | 0.10 | testing | `getarg(buf, len) → length, or -ERANGE (buffer too small for the argument and its 0; never cut since 0.35), -EFAULT` (argument passed by `SYS_EXEC`; since 0.31 each process keeps its own copy, and the same string is also split into `argv`, docs/sdk.md "Starting a program") |
| 17 | `SYS_KBD_FLUSH` | 0.10 | testing | `kbd_flush() → 0` (flushes keyboard buffers) |
| 18 | `SYS_SETCOLOR` | 0.10 | testing | `set_color(fg, bg) → 0, or -EINVAL (a color above 15)` |
| 19 | `SYS_SET_RAW_MODE` | 0.10 | testing | `set_raw_mode(1/0) → 0, or -EINVAL` (turns off `SYS_READ` echo for the caller. Raw mode belongs to one process at a time: a second process that turns it on takes it over, and the first one's reads echo again. `0` from a process that does not have it changes nothing. Ending a process does not need to turn it off) |
| 20 | `SYS_WAIT` | 0.10 | testing | `wait(pid) → 0, or -ESRCH (no current process), -EINVAL (pid is the caller's own: it would wait for ever)` (blocks until the process terminates). A pid that does not exist also returns 0, so this call cannot tell a child that ended from a typo; `SYS_WAIT_STATUS` (52) can, and also returns the exit code. `SYS_WAIT` stays as it is for older programs) |
| 21 | `SYS_READDIR` | 0.10 | testing | `readdir(path) → 0, or -ENOENT, -ENOTDIR, -ENODEV, -ENAMETOOLONG, -EFAULT, -EIO` (lists ramfs + FAT16 via VGA; `path` may be NULL/empty for the caller's cwd — see `SYS_CHDIR`) |
| 22 | `SYS_WRITE_FILE` | 0.10 | testing | `write_file(fd, buf, len) → 0, or -EBADF, -EFAULT, -EINVAL (over 64 KB), -ENOMEM, -ENOSPC, -ENOENT, -EISDIR, -EIO` (whole-file "save": the file's content becomes exactly `buf`, `len == 0` truncates; FAT16 only — see `vfs_write_all()`. For a stream of writes use `SYS_WRITE` on the fd instead) |
| 23 | `SYS_CREATE` | 0.10 | testing | `create(name) → fd (≥3), or -ENODEV, -ENOENT (a directory on the path is missing), -EISDIR, -ENOSPC, -EINVAL, -ENAMETOOLONG, -EFAULT, -EMFILE, -EIO` (opens if it exists, otherwise creates it empty on FAT16; `-EINVAL` since 0.35 for a name FAT cannot hold, e.g. one with `:` or ending in a dot, docs/filesystem.md "Long names") |
| 24 | `SYS_PCI_LIST` | 0.11 | testing | `pci_list() → device count` (reprints the PCI device table found at boot via VGA, without rescanning; also returns `pci_device_count()` so a caller can check "found anything?" without parsing VGA text — added for `user/selftest.c`) |
| 25 | `SYS_FORK` | 0.13 | testing | `fork() → child's pid (parent) / 0 (child), or -EAGAIN (no free slot or no memory)` (duplicates the caller: address space and open fds; since Phase 21 the user pages are shared copy-on-write and copied on the first write, see `docs/memory.md`) |
| 26 | `SYS_CHDIR` | 0.15 | testing | `chdir(path) → 0, or -ENOENT, -ENOTDIR, -ENODEV, -ENAMETOOLONG, -EFAULT, -EIO` (changes the caller's FAT16 cwd; only mutates it on confirmed success — a missing path, a path naming a file, or an I/O error all leave the cwd untouched) |
| 27 | `SYS_MKDIR` | 0.15 | testing | `mkdir(path) → 0, or -EEXIST, -ENOENT, -ENOSPC, -ENODEV, -EINVAL, -ENAMETOOLONG, -EFAULT, -EIO` (creates a directory on FAT16; idempotent if a directory of that name already exists, fails if a file does) |
| 28 | `SYS_PIPE` | 0.16 | testing | `pipe(fds[2]) → 0, or -EFAULT, -EMFILE, -EAGAIN` (every pipe in use) (creates a pipe; `fds[0]`=read end, `fds[1]`=write end — both plain fds, usable with `SYS_READ`/`SYS_WRITE` like any other. See `docs/pipes.md`.) |
| 29 | `SYS_EXEC_PIPE` | 0.16 | testing | `exec_pipe(name, stdin_fd, stdout_fd) → pid, or the errors of exec and -EBADF (a redirect fd that is not open)` (like `SYS_EXEC` — same name resolution, ramfs then FAT16 — but the new process's fd 0/1 are redirected to the caller's already-open `stdin_fd`/`stdout_fd`; either may be `(uint32_t)-1` for "don't redirect that one". Used by the shell's `cmd1 \| cmd2` and `cmd < file` / `cmd > file` — the kernel copies whatever fd it is given, pipe end or file, see `docs/pipes.md`. No `arg` parameter: all 3 registers are spent on `name`+`stdin_fd`+`stdout_fd`, so a piped command can't also take a `SYS_EXEC`-style argument in this first cut.) |
| 30 | `SYS_GETCWD` | 0.17 | testing | `getcwd(buf, len) → path length, or -ERANGE, -EFAULT, -EINVAL, -EIO` (writes the caller's cwd as an absolute path — `"/"`, `"/FOO/BAR"`, the names as they are listed, long names included — NUL-terminated into `buf`; `-ERANGE` if `buf` is too small, `-EIO` if the path can't be rebuilt. A process only stores its cwd's *cluster*, so the kernel reconstructs the path by walking up through each directory's `..` entry — see `fat16_get_path()`, `docs/filesystem.md`.) |
| 31 | `SYS_REBOOT` | 0.17 | testing | `reboot() → does not return; -EIO if the reset had no effect` (keyboard-controller reset, port 0x64 ← 0xFE — `kernel/power.c`) |
| 32 | `SYS_SHUTDOWN` | 0.17 | testing | `shutdown() → does not return; -ENODEV if unsupported/failed` (ACPI power-off through the PIIX4 power-management registers; prints "shutdown not supported on this hardware" if that device isn't in the PCI table — `kernel/power.c`) |
| 33 | `SYS_PCI_FIND` | 0.17 | testing | `pci_find(vendor, device) → 1 or 0, or -EINVAL (an id above 0xFFFF)` (1 if a device with that vendor/device ID is in the PCI table built at boot, 0 if not; no output parameters — bus/dev/fn are not returned to userland. Added for `selftest`'s specific-device check.) |
| 34 | `SYS_PAGEREF` | 0.21 | testing | `pageref(addr) → count, or -EFAULT` (reference count of the physical page behind the caller's user address `addr`: 1 for a private page, N for a page shared copy-on-write by N processes after `fork()`, until one of them writes to it. `-EFAULT` if `addr` is not a mapped user address. Read-only and returns no physical address. Added for `selftest`'s copy-on-write tests; libnos wrapper `nos_pageref()`. A test call: it stays `testing` after 1.0 and is not part of the frozen ABI, so a program must not depend on it.) |
| 35 | `SYS_UNLINK` | 0.22 | testing | `unlink(path) → 0, or -ENOENT, -EROFS (a boot image file, which is read only), -EISDIR, -EBUSY (open), -ENODEV, -ENAMETOOLONG, -EFAULT, -EIO` (deletes a FAT16 file: its dirent is marked `0xE5` and its cluster chain freed in every FAT copy. Fails if the path doesn't exist, is a directory, or the file is open in any live process. libnos wrapper `nos_unlink()`; see `docs/filesystem.md`) |
| 36 | `SYS_RMDIR` | 0.22 | testing | `rmdir(path) → 0, or -ENOENT, -ENOTDIR, -ENOTEMPTY, -EBUSY (someone's cwd), -EINVAL (root, `.` or `..`), -ENODEV, -ENAMETOOLONG, -EFAULT, -EIO` (deletes an empty FAT16 directory, same way as `SYS_UNLINK`. Fails if the path doesn't exist, is a file, is the root, `.` or `..`, holds any entry besides `.`/`..`, or is the cwd of any live process, the caller included. libnos wrapper `nos_rmdir()`) |
| 37 | `SYS_PING` | 0.24 | removed in 1.0: use `SYS_ICMP_ECHO` | Removed at the freeze (35-C); the number stays unused. Was `ping(ip, seq, timeout_ticks) → RTT in ticks, or -1 no network card, -2 no ARP answer from the next hop, -3 timeout, -4 another ping in progress, -5 send failed` (sends one ICMP echo request to `ip`, an IPv4 address in host order, with id `0x424F`, sequence `seq` and 32 data bytes, and waits for the matching reply. The caller sleeps a tick at a time, never spins. `timeout_ticks` 0 means 100 (1 s), and values above 1000 are capped. ARP resolution comes first and can add up to 1.5 s. One ping at a time across the system. The network stack itself runs in the idle loop, see docs/network.md. libnos wrapper `nos_ping()`) |
| 38 | `SYS_USB_LIST` | 0.26 | testing | `usb_list() → count, or -ENODEV` (prints the USB devices enumerated at boot, one line each: slot, port, speed, vendor and product id, keyboard/mouse/no driver; `-ENODEV` when there is no running xHCI controller. Shell `lsusb`, see docs/usb.md. libnos wrapper `nos_usb_list()`) |
| 39 | `SYS_INPUT_EVENT` | 0.26 | testing | `input_event(ev, flags) → 1, 0, or -EFAULT, -EINVAL` (copies the next event of the kernel input queue, an `input_event_t` from `kernel/input_event.h`, to `ev`. `flags`: `INPUT_EV_BLOCK` (1) waits, sleeping a tick at a time; `INPUT_EV_FLUSH` (2) first drops the events queued before the call; any other bit makes the call return `-EINVAL` (since 0.28, [compatibility.md](compatibility.md) R5). Returns 0 when there is none and the call does not block, `-EFAULT` when `ev` is not a valid user pointer. A successful read also empties the character and raw queues, so the keys do not reach the shell later. See docs/input.md. libnos wrapper `nos_input_event()`) |
| 40 | `SYS_FB_INFO` | 0.28 | testing | `fb_info(info) → 0, or -ENODEV, -EFAULT` (fills an `fb_info_t` from `kernel/fb_info.h`: width, height, bits per pixel and the pid that has the screen, 0 for the console. `-ENODEV` in VGA text mode, `-EFAULT` when `info` is not a valid user pointer. See docs/graphics.md. libnos wrapper `nos_fb_info()`) |
| 41 | `SYS_FB_TAKE` | 0.28 | testing | `fb_take(take) → 0, or -EINVAL, -ENODEV, -EBUSY, -EPERM` (`take` 1 gives the framebuffer to the caller: the console keeps its cells but stops drawing. 0 gives it back and the console redraws. It fails for any `take` other than 0 or 1 (`-EINVAL`), in text mode (`-ENODEV`), when another process has the screen (`-EBUSY`), or when the caller gives back a screen it does not have (`-EPERM`). A process that exits with the screen gives it back. libnos wrapper `nos_fb_take()`) |
| 42 | `SYS_FB_BLIT` | 0.28 | testing | `fb_blit(rect, pixels) → 0, or -EPERM, -EINVAL, -EFAULT` (copies `rect.w` x `rect.h` pixels in `0x00RRGGBB` from `pixels` to (`rect.x`, `rect.y`), clipped to the screen; `rect.pitch` is the source row length in pixels, 0 repeats the first row (a fill). `rect.reserved` must be 0. Only while the caller has the screen (`-EPERM` otherwise); `-EINVAL` on a nonzero `reserved` or a bad size, `-EFAULT` on a bad pointer. libnos wrapper `nos_fb_blit()`) |
| 43 | `SYS_CLOCK` | 0.29 | testing | `clock(which, ns) → 0 or error` (writes a time in nanoseconds into the `uint64_t` at `ns`. `NOS_CLOCK_MONOTONIC` advances in steps of one timer tick, 10 ms. `which` is `NOS_CLOCK_MONOTONIC` (0), the time since boot, which never goes back, or `NOS_CLOCK_REALTIME` (1), the wall clock, which returns `-ENODEV` until there is an RTC driver. Any other `which` is `-EINVAL`, a bad `ns` is `-EFAULT`. The monotonic clock moves in whole timer ticks, 10 ms today; a program reads nanoseconds and never needs to know the tick length ([compatibility.md](compatibility.md) R4). `kernel/clock_ping.h`; libnos wrapper `nos_clock()`) |
| 44 | `SYS_ICMP_ECHO` | 0.29 | testing | `icmp_echo(req) → 0 or error` (`SYS_PING` with milliseconds in, nanoseconds out and a size field. `req` is a `nos_echo_t` from `kernel/clock_ping.h`: the caller sets `size` to `sizeof(nos_echo_t)` (24), `ip` (host order), `seq` (0 to 65535) and `timeout_ms` (0 means 1000, capped at 10000); on success the kernel writes the round trip into `rtt_ns`, in whole timer ticks. Errors: `-EINVAL` for another `size` or a `seq` above 65535, `-EFAULT`, `-ENODEV` no network card, `-EHOSTUNREACH` the next hop did not answer ARP, `-ETIMEDOUT`, `-EBUSY` another ping is in flight, `-EIO` the card did not take the frame. libnos wrapper `nos_icmp_echo()`) |
| 45 | `SYS_SEEK` | 0.31 | testing | `seek(fd, offset, whence) → 0 or error` (moves the position of an open file. `offset` points at an `int64_t`: the kernel reads the request from it and writes the new position back. `whence` is `NOS_SEEK_SET`, `NOS_SEEK_CUR` or `NOS_SEEK_END` from `kernel/file_seek.h`. The new position must be between 0 and the file's size: seeking past the end is refused (`-EINVAL`) rather than leaving a hole FAT16 does not support here. A `fork()` child has its own copy of each fd, so their positions move separately. Errors: `-EBADF`, `-EFAULT`, `-EINVAL` (bad `whence` or position), `-ESPIPE` (a pipe, or fd 0/1/2 when not redirected to a file). libnos wrapper `nos_seek()`; the DOOM port reads its WAD with it) |
| 46 | `SYS_DISK_INFO` | 0.32 | testing | `disk_info(info) → 0 or error` (fills a `nos_disk_info_t` from `kernel/disk_api.h`, 40 bytes; the caller sets `size` and leaves `reserved` zero: `flags` (`NOS_DISK_PRESENT`, `NOS_DISK_MOUNTED`), `sectors` (the disk's size in 512-byte sectors, `uint64_t`), `volume_start` (the sector the mounted FAT volume starts at, 0 for a whole-disk volume), `fat_type` (16, 32, or 0 with nothing mounted) and `backend` (`"ATA"`, `"AHCI"` or `"none"`). Errors: `-EFAULT`, `-EINVAL` (bad `size` or `reserved`). libnos wrapper `nos_disk_info()`; the installer reads it first) |
| 47 | `SYS_DISK_IO` | 0.32 | testing | `disk_io(req) → 0 or error` (reads or writes whole sectors of the disk, by LBA, with no file system: `req` is a `nos_disk_io_t` (32 bytes) with `op` `NOS_DISK_READ` or `NOS_DISK_WRITE`, a `uint64_t` `lba`, the buffer address in a `uint64_t` and `count`, 1 to `NOS_DISK_IO_MAX` (64) sectors. Allowed only while no volume is mounted, reads included, because the AHCI driver has no lock of its own and the FAT driver's lock covers only its own calls. Errors: `-EFAULT`, `-EINVAL` (size, op, count, or sectors past the end of the disk), `-ENODEV` (no disk), `-EBUSY` (a volume is mounted, or another disk call is running), `-EIO`. libnos wrapper `nos_disk_io()`; the installer writes the MBR and GRUB's core image with it) |
| 48 | `SYS_DISK_FORMAT` | 0.32 | testing | `disk_format(req) → 0 or error` (writes an empty FAT32 volume and mounts it: `req` is a `nos_disk_format_t` (40 bytes) with the first sector `start` and the size `sectors` (`uint64_t` both), a label of up to 11 characters (empty: `BOOLEOS`) and `flags` 0. The layout is the one in docs/filesystem.md, "Formatting". Errors: `-EFAULT`, `-EINVAL` (bad size, flags or reserved, past the end of the disk, under 65525 clusters or over 32 GB), `-ENODEV`, `-EBUSY` (a volume is mounted), `-EIO` (a write failed, or the new volume did not mount). libnos wrapper `nos_disk_format()`) |
| 49 | `SYS_BOOT_IMAGE` | 0.32 | testing | `boot_image(offset, buf, len) → bytes copied, or error` (copies up to `len` bytes, at most 64 KB a call, of the ramfs image the system booted with, from byte `offset`; 0 at the end. The ramfs cannot hold a copy of itself, so the installer gets `/boot/ramfs.img` this way. `len == 0` returns 0, like `read` and `write`. Errors: `-EFAULT`, `-ENOENT` (booted with no ramfs). libnos wrapper `nos_boot_image()`) |
| 50 | `SYS_MEM_RESERVE` | 0.34 | testing | `mem_reserve(bytes) → address, or error` (gives the program one block of zeroed memory, contiguous in its address space, at most 64 MB (`kernel/mem_reserve.h`). All of it is taken from physical memory at the call. One per program; `fork()` shares it copy-on-write, `exec()` starts a program without it. Errors: `-EINVAL` (0 or over the maximum), `-EEXIST` (already reserved), `-ENOMEM` (the machine does not have it, keeping 4 MB free for the system). libnos wrapper `nos_mem_reserve()`) |
| 51 | `SYS_SLEEP` | 0.34 | testing | `sleep(ms) → 0 or error` (stops the caller for at least `ms` milliseconds; the timer counts 10 ms ticks, so the wait can be up to 20 ms longer. 0 only gives up the CPU. `-ENODEV` without a timer. libnos wrapper `nos_sleep()`) |
| 52 | `SYS_WAIT_STATUS` | 0.35 | testing | `wait_status(pid, st, flags) → 1, 0, or -ESRCH, -EINVAL, -EFAULT` (waits until `pid` ends and fills `st`, a `nos_wait_status_t` from `kernel/wait_status.h` whose `size` the program sets: the pid, how it ended (`NOS_END_EXIT`, `NOS_END_KILLED`, `NOS_END_FAULT`) and the value it gave `exit()`. Returns 1 once it has ended. With `NOS_WAIT_NOHANG` (1) it returns 0 at once while the process still runs. With `NOS_WAIT_CTRL_C` (2, since 0.35) a Ctrl+C typed on the keyboard while it waits ends the process (`NOS_END_KILLED`, the console shows `^C`) and drops what was typed before it, unless that process reads the keyboard itself: one that read the keyboard, `read_raw` or `input_event` in the last 100 ms, or holds raw mode, gets the Ctrl+C as a key as before. The shell waits this way. `-ESRCH` for a pid that never ran or ended more than 64 exits ago (the kernel keeps no other record), `-EINVAL` for pid 0, the caller's own pid, a `size` smaller than the structure or an unknown flag, `-EFAULT` for a bad `st`. Any process can wait for any pid. libnos wrapper `nos_wait_status()`) |
| 53 | `SYS_STAT` | 0.35 | testing | `stat(path, st) → 0, or -ENOENT, -EIO, -EINVAL, -EFAULT, -ENAMETOOLONG` (fills `st`, a `nos_stat_t` from `kernel/file_info.h` whose `size` the program sets: `NOS_FILE_REGULAR` or `NOS_FILE_DIR`, the size in bytes as 64 bits (0 for a directory), and the flag `NOS_FILE_BOOT` for a file of the boot image, which is read only. It looks where `open()` does, the boot image first, then the disk, and also finds directories. `-EINVAL` for a `size` smaller than the structure. libnos wrapper `nos_stat()`) |
| 54 | `SYS_DIR_READ` | 0.35 | testing | `dir_read(path, index, ent) → 1, 0, or -ENOENT, -ENOTDIR, -EIO, -EINVAL, -EFAULT` (fills `ent`, a `nos_dirent_t` from `kernel/file_info.h`, with entry number `index` of the directory `path`, null or `""` for the current one: the same fields as `nos_stat_t`, then the name, NUL-terminated, in a 256-byte field padded with zeros. Since 0.35 the name is the long name when the entry has one, in the case it was made with (docs/filesystem.md, "Long names"). Returns 0 past the last entry. `"/"` lists the boot image's files first, with `NOS_FILE_BOOT`, then the disk's, as `ls` does. A program counts up from 0 until it gets 0; an entry created or deleted meanwhile can be missed or seen twice. libnos wrapper `nos_dir_read()`) |
| 55 | `SYS_SPAWN` | 0.35 | testing | `spawn(req) → pid, or the errors of exec and exec_pipe, -EINVAL, -EFAULT` (starts a program from a `nos_spawn_t` in `kernel/spawn.h`: its name, its argument (0 for none, at most 255 bytes, `-E2BIG` past that; 63 before 0.35), and which of the caller's fds it reads as fd 0 and writes as fd 1 and 2, -1 for the keyboard and the screen. `stderr_fd` must be -1 or the same as `stdout_fd`, because fd 2 always goes where fd 1 goes today. Addresses are 64-bit fields so the structure stays the same on a 64-bit port; on i686 a high half that is not 0 is `-EFAULT`. `-EINVAL` for a `size` smaller than the structure, `flags` or `reserved` not 0. libnos wrappers `nos_spawn()` and `nos_spawn_simple()`) |
| 56 | `SYS_SYSINFO` | 0.35 | testing | `sysinfo(info) → 0, or -EINVAL, -EFAULT` (fills a `nos_sysinfo_t` from `kernel/sysinfo.h`: processes running and the most that can run, the page size, and physical memory in total, free and free in the kernel heap, in bytes as 64 bits. Replaces `SYS_MEMINFO`. `-EINVAL` for a `size` smaller than the structure. libnos wrapper `nos_sysinfo()`) |
| 57 | `SYS_RENAME` | 0.35 | testing | `rename(old, new) → 0, or -ENOENT, -EROFS (old is a boot image file), -EEXIST, -EINVAL, -EBUSY, -ENOSPC, -ENODEV, -ENAMETOOLONG, -EFAULT, -ENOMEM, -EIO` (renames or moves a file or directory on the disk without copying its data; both paths relative to the cwd. A taken new name is `-EEXIST` and nothing is replaced, except the same entry under another case. `-EINVAL` for a name the disk cannot hold or a directory moved into itself; `-EBUSY` for an open file. A moved directory's `..` follows it, and a directory that is someone's cwd may move. The new entries are written before the old ones are freed, so a crash halfway leaves both names, never neither. libnos wrapper `nos_rename()`) |

> `SYS_READ` is polymorphic: fd=0 reads from the keyboard (blocking, with echo and backspace) unless redirected (`stdin_redirect`, see `docs/pipes.md`); fd≥3 reads from a file or pipe opened via `SYS_OPEN`/`SYS_CREATE`/`SYS_PIPE`, advances the position (files only — a pipe has no seekable position), and returns 0 on EOF.

> `SYS_WRITE` (fd=1/2) writes to VGA unless redirected (`stdout_redirect`, see `docs/pipes.md`); fd≥3 writes through the fd table: a pipe's write end, or a FAT16 file — a stream write at the fd's position (`vfs_write` → `fat16_write_at`), so consecutive writes ACCUMULATE and the file grows. `SYS_WRITE_FILE` is the separate whole-file replace (`vfs_write_all` → `fat16_write_file`). ramfs is read-only either way.

> **Unknown numbers:** a number not in the table returns `-ENOSYS` (-1 before 0.29) and is logged as `[SYSCALL] unknown number N (pid P)` on the serial port only (since 0.28; before, the line also went to the screen, so any program could print through it).


> **Output meant for people:** `SYS_PS`, `SYS_READDIR`, `SYS_PCI_LIST` and `SYS_USB_LIST` print text for a person to read. That text is not an interface: its layout and wording can change in any release, and a program must not parse it ([compatibility.md](compatibility.md) R11). Only the return values in the table are promised. A program that needs the data gets a call that fills a fixed structure, added when the first program needs one.

## x86 32-bit binding

- Gate: `int 0x80`, number in `eax`, arguments in `ebx`, `ecx`, `edx`, result in `eax`. libnos makes the call in `user/lib/arch/x86/nos_arch.h`; nothing else in `user/` or `sdk/` may.
- A program runs in ring 3 (CS=0x1B, SS=0x23), entered through `jump_to_usermode` with `iret`, in its own address space (one CR3 per process).
- A result from -4095 to -1 is an error code (below); any other value is the call's result.
> **Syscall return value:** `isr128` writes the `syscall_handler`'s return value into the EAX slot of the `pusha` frame before the `popa`, delivering the correct value in `eax` to userland after the `iret`. Userland inline asm must use the `"=a"`/`"0"` constraints so the compiler doesn't assume eax is unchanged after `int $0x80`.

## Errors

Since 0.29 a call that fails returns a negative error code, `-NOS_ENOENT`,
`-NOS_EBADF` and so on, from `kernel/nos_errno.h` (included by `booleos.h`).
Before, almost every failure was a bare -1. The codes use Linux's numbers,
so a port of a Linux program, and Balun, map them one to one. A program
tests for failure with `< 0`: the old -1 still reads as a failure that way
(it is `-NOS_EPERM`), so a program written against 0.28 keeps working, and
one that compares with `== -1` no longer sees most errors.

| code | number | meaning here |
|------|--------|--------------|
| `NOS_EPERM` | 1 | not allowed for this process (the screen is another process's) |
| `NOS_ENOENT` | 2 | no such file, directory or program |
| `NOS_ESRCH` | 3 | no such process |
| `NOS_EIO` | 5 | the disk or the card failed |
| `NOS_E2BIG` | 7 | the argument of `exec` is longer than 255 bytes |
| `NOS_ENOEXEC` | 8 | not a program BooleOS can run: bad ELF, too big, or built for a newer ABI |
| `NOS_EBADF` | 9 | not an open file descriptor |
| `NOS_EAGAIN` | 11 | the process table is full; try again later |
| `NOS_ENOMEM` | 12 | out of memory |
| `NOS_EFAULT` | 14 | a pointer argument is not a valid user address |
| `NOS_EBUSY` | 16 | in use: an open file, a cwd, a ping in flight, the screen |
| `NOS_EEXIST` | 17 | a file is already there |
| `NOS_ENODEV` | 19 | the hardware is not there: no disk, no network card, no framebuffer, no xHCI, no RTC |
| `NOS_ENOTDIR` | 20 | a path component is a file |
| `NOS_EISDIR` | 21 | a directory where a file was expected |
| `NOS_EINVAL` | 22 | a bad argument: unknown flag bits, a reserved field that is not 0, a bad size |
| `NOS_EMFILE` | 24 | the process has no free file descriptor |
| `NOS_ENOSPC` | 28 | the disk or the root directory is full |
| `NOS_ESPIPE` | 29 | the fd has no position: a pipe, the keyboard or the screen (`SYS_SEEK`) |
| `NOS_EROFS` | 30 | a file of the boot image: it can be read, never written, renamed or deleted (`SYS_WRITE`, `SYS_UNLINK`, `SYS_RENAME`) |
| `NOS_EPIPE` | 32 | a write to a pipe whose read ends are all closed (since 0.35) |
| `NOS_ERANGE` | 34 | the buffer is too small (`SYS_GETCWD`, `SYS_GETARG`) |
| `NOS_ENAMETOOLONG` | 36 | a path or program name is longer than 255 bytes |
| `NOS_ENOSYS` | 38 | no such system call |
| `NOS_ENOTEMPTY` | 39 | the directory is not empty |
| `NOS_ETIMEDOUT` | 110 | no answer in time |
| `NOS_EHOSTUNREACH` | 113 | the next hop did not answer ARP |

Since 0.35, every call that takes a path or a program name refuses one
longer than 255 bytes with `-ENAMETOOLONG` instead of cutting it (63 earlier
in the 0.35 cycle, before long names), and `exec` refuses an argument longer
than that with `-E2BIG` (and a bad argument
pointer with `-EFAULT`) without starting the program. `gotoxy` outside the
80 by 25 screen and `pci_find` with an id above `0xFFFF` are `-EINVAL`. A
`read` or `write` of 0 bytes returns 0. `reboot` returns `-EIO` and
`shutdown` `-ENODEV` when they cannot do it.

Since 0.35 the errors from below the system calls keep their names too
(ABI review pass 2). A full disk is `-ENOSPC` in `write` and `write_file`,
not `-EIO`. A stream `write` that fills the disk part way returns the bytes
that fit, and the next `write` returns `-ENOSPC`. A write to a file deleted
since it was opened is `-ENOENT`. A write to a pipe with no reader left is
`-EPIPE`; writing to a pipe's read end and reading from its write end are
`-EBADF`; writing to a ramfs file (`write` or `write_file`) is `-EROFS`;
`open` of a directory is `-EISDIR`; a `read` from a pipe returns what is
there, without waiting for the rest of the length asked for. `getarg` copies the whole argument
and its final 0 or nothing: a buffer too small is `-ERANGE` and a null or
unwritable one `-EFAULT`. `write_file` of 0 bytes maps its errors like any
other length.

Two calls kept their old results until they were removed at the freeze,
because they were obsolete and nothing new used them: `SYS_PING` returned -1
to -5 and `SYS_UPTIME` ticks. A call that returns a count or a pid returns it
as before; only the failure value changed.

The selftest checks a sample of the codes ("error codes and the nanosecond
clock"). [compatibility.md](compatibility.md), R5 and R9, says why a call
refuses what it does not understand instead of ignoring it.

## Relevant files

```
arch/x86/
  isr.asm             Exception stubs and the syscall gate (isr128)
kernel/
  syscall.c/h         Syscall dispatcher
  nos_errno.h         Error codes (Phase 29)
  clock_ping.h        nos_echo_t and the clock ids (Phase 29)
  file_seek.h         NOS_SEEK_SET/CUR/END (Phase 31)
```

> Whenever this table is updated, `kernel/syscall.h` (the `#define SYS_*` values) is the single source of truth — confirm every number here against it (see CLAUDE.md, "End-of-phase conventions (syscall numbers)").
