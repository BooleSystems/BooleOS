# Syscalls

- `jump_to_usermode` via `iret` with ring 3 segments (CS=0x1B, SS=0x23)
- Isolation via per-process CR3
- Syscall gate: `int 0x80`, convention `eax=num, ebx=arg1, ecx=arg2, edx=arg3`
- Programs never make the call themselves: every system call goes through
  libnos (`user/lib/booleos.c`), and the one instruction that enters the
  kernel is `nos_arch_syscall()` in `user/lib/arch/x86/nos_arch.h`. A test
  that needs a raw call with chosen arguments uses `nos_syscall(num, a, b, c)`.
  `source_rules` fails the build on assembly anywhere else in `user/` or
  `sdk/` (CLAUDE.md, "Portability rules").

For how every userland-supplied pointer/string argument below is validated
before the kernel touches it, see [security.md](security.md).

| num | name | signature |
|-----|------|------------|
| 1 | `SYS_WRITE` | `write(fd, buf, len) → bytes` |
| 2 | `SYS_EXIT` | `exit(code) → does not return` |
| 3 | `SYS_YIELD` | `yield() → 0` |
| 4 | `SYS_GETPID` | `getpid() → pid` |
| 5 | `SYS_READ` | `read(fd, buf, len) → bytes read` |
| 6 | `SYS_UPTIME` | `uptime() → ticks (100 Hz)` |
| 7 | `SYS_MEMINFO` | `meminfo(*pmm_pages, *heap_bytes, *nprocs) → 0` |
| 8 | `SYS_PS` | `ps() → 0` (prints the process table via VGA) |
| 9 | `SYS_KILL` | `kill(pid) → 0 or -1` |
| 10 | `SYS_EXEC` | `exec(name, arg) → pid or -1` (`name` is resolved like any file open: the ramfs first, then FAT16 relative to the caller's current directory, so `dir/prog.elf` works; a FAT16 program is read from disk and can be at most 16 MB. `arg` is optional, retrieved by the new process via `SYS_GETARG`; `run <prog>` passes none, `edit <file>` passes the filename. Returns -1 if the program is not found, is not a valid ELF, or its BooleOS ABI note says it needs a newer ABI (since 0.28, docs/compatibility.md R10) — see `docs/kernel.md`) |
| 11 | `SYS_OPEN` | `open(name) → fd (≥3) or -1` |
| 12 | `SYS_CLOSE` | `close(fd) → 0 or -1` |
| 13 | `SYS_READ_RAW` | `read_raw() → scancode\|(ctrl<<8)\|(shift<<9)` (blocking, no echo; the Shift bit exists because the kernel consumes the Shift make/break scancodes itself) |
| 14 | `SYS_GOTOXY` | `gotoxy(col, row) → 0` |
| 15 | `SYS_CLEAR` | `clear() → 0` |
| 16 | `SYS_GETARG` | `getarg(buf, len) → bytes or -1` (argument passed by `SYS_EXEC`) |
| 17 | `SYS_KBD_FLUSH` | `kbd_flush() → 0` (flushes keyboard buffers) |
| 18 | `SYS_SETCOLOR` | `set_color(fg, bg) → 0` |
| 19 | `SYS_SET_RAW_MODE` | `set_raw_mode(1/0) → 0` (turns off `SYS_READ` echo) |
| 20 | `SYS_WAIT` | `wait(pid) → 0` (blocks until the process terminates) |
| 21 | `SYS_READDIR` | `readdir(path) → 0 or -1` (lists ramfs + FAT16 via VGA; `path` may be NULL/empty for the caller's cwd — see `SYS_CHDIR`) |
| 22 | `SYS_WRITE_FILE` | `write_file(fd, buf, len) → 0 or -1` (whole-file "save": the file's content becomes exactly `buf`, `len == 0` truncates; FAT16 only — see `vfs_write_all()`. For a stream of writes use `SYS_WRITE` on the fd instead) |
| 23 | `SYS_CREATE` | `create(name) → fd (≥3) or -1` (opens if it exists, otherwise creates it empty on FAT16) |
| 24 | `SYS_PCI_LIST` | `pci_list() → device count` (reprints the PCI device table found at boot via VGA, without rescanning; also returns `pci_device_count()` so a caller can check "found anything?" without parsing VGA text — added for `user/selftest.c`) |
| 25 | `SYS_FORK` | `fork() → child's pid (parent) / 0 (child) / -1` (duplicates the caller: address space and open fds; since Phase 21 the user pages are shared copy-on-write and copied on the first write, see `docs/memory.md`) |
| 26 | `SYS_CHDIR` | `chdir(path) → 0 or -1` (changes the caller's FAT16 cwd; only mutates it on confirmed success — a missing path, a path naming a file, or an I/O error all leave the cwd untouched) |
| 27 | `SYS_MKDIR` | `mkdir(path) → 0 or -1` (creates a directory on FAT16; idempotent if a directory of that name already exists, fails if a file does) |
| 28 | `SYS_PIPE` | `pipe(fds[2]) → 0 or -1` (creates a pipe; `fds[0]`=read end, `fds[1]`=write end — both plain fds, usable with `SYS_READ`/`SYS_WRITE` like any other. See `docs/pipes.md`.) |
| 29 | `SYS_EXEC_PIPE` | `exec_pipe(name, stdin_fd, stdout_fd) → pid or -1` (like `SYS_EXEC` — same name resolution, ramfs then FAT16 — but the new process's fd 0/1 are redirected to the caller's already-open `stdin_fd`/`stdout_fd`; either may be `(uint32_t)-1` for "don't redirect that one". Used by the shell's `cmd1 \| cmd2` and `cmd < file` / `cmd > file` — the kernel copies whatever fd it is given, pipe end or file, see `docs/pipes.md`. No `arg` parameter: all 3 registers are spent on `name`+`stdin_fd`+`stdout_fd`, so a piped command can't also take a `SYS_EXEC`-style argument in this first cut.) |
| 30 | `SYS_GETCWD` | `getcwd(buf, len) → path length or -1` (writes the caller's cwd as an absolute path — `"/"`, `"/FOO/BAR"`, on-disk 8.3 uppercase names — NUL-terminated into `buf`; -1 if `buf` is too small or the path can't be rebuilt. A process only stores its cwd's *cluster*, so the kernel reconstructs the path by walking up through each directory's `..` entry — see `fat16_get_path()`, `docs/filesystem.md`.) |
| 31 | `SYS_REBOOT` | `reboot() → does not return; -1 if the reset had no effect` (keyboard-controller reset, port 0x64 ← 0xFE — `kernel/power.c`) |
| 32 | `SYS_SHUTDOWN` | `shutdown() → does not return; -1 if unsupported/failed` (ACPI power-off through the PIIX4 power-management registers; prints "shutdown not supported on this hardware" if that device isn't in the PCI table — `kernel/power.c`) |
| 33 | `SYS_PCI_FIND` | `pci_find(vendor, device) → 1 or 0` (1 if a device with that vendor/device ID is in the PCI table built at boot, 0 if not; no output parameters — bus/dev/fn are not returned to userland. Added for `selftest`'s specific-device check.) |
| 34 | `SYS_PAGEREF` | `pageref(addr) → count or -1` (reference count of the physical page behind the caller's user address `addr`: 1 for a private page, N for a page shared copy-on-write by N processes after `fork()`, until one of them writes to it. -1 if `addr` is not a mapped user address. Read-only and returns no physical address. Added for `selftest`'s copy-on-write tests; libnos wrapper `nos_pageref()`.) |
| 35 | `SYS_UNLINK` | `unlink(path) → 0 or -1` (deletes a FAT16 file: its dirent is marked `0xE5` and its cluster chain freed in every FAT copy. -1 if the path doesn't exist, is a directory, or the file is open in any live process. libnos wrapper `nos_unlink()`; see `docs/filesystem.md`) |
| 36 | `SYS_RMDIR` | `rmdir(path) → 0 or -1` (deletes an empty FAT16 directory, same way as `SYS_UNLINK`. -1 if the path doesn't exist, is a file, is the root, `.` or `..`, holds any entry besides `.`/`..`, or is the cwd of any live process, the caller included. libnos wrapper `nos_rmdir()`) |
| 37 | `SYS_PING` | `ping(ip, seq, timeout_ticks) → RTT in ticks, or -1 no network card, -2 no ARP answer from the next hop, -3 timeout, -4 another ping in progress, -5 send failed` (sends one ICMP echo request to `ip`, an IPv4 address in host order, with id `0x424F`, sequence `seq` and 32 data bytes, and waits for the matching reply. The caller sleeps a tick at a time, never spins. `timeout_ticks` 0 means 100 (1 s), and values above 1000 are capped. ARP resolution comes first and can add up to 1.5 s. One ping at a time across the system. The network stack itself runs in the idle loop, see docs/network.md. libnos wrapper `nos_ping()`) |
| 38 | `SYS_USB_LIST` | `usb_list() → count or -1` (prints the USB devices enumerated at boot, one line each: slot, port, speed, vendor and product id, keyboard/mouse/no driver; -1 when there is no running xHCI controller. Shell `lsusb`, see docs/usb.md. libnos wrapper `nos_usb_list()`) |
| 39 | `SYS_INPUT_EVENT` | `input_event(ev, flags) → 1, 0 or -1` (copies the next event of the kernel input queue, an `input_event_t` from `kernel/input_event.h`, to `ev`. `flags`: `INPUT_EV_BLOCK` (1) waits, sleeping a tick at a time; `INPUT_EV_FLUSH` (2) first drops the events queued before the call; any other bit makes the call return -1 (since 0.28, [compatibility.md](compatibility.md) R5). Returns 0 when there is none and the call does not block, -1 when `ev` is not a valid user pointer. A successful read also empties the character and raw queues, so the keys do not reach the shell later. See docs/input.md. libnos wrapper `nos_input_event()`) |
| 40 | `SYS_FB_INFO` | `fb_info(info) → 0 or -1` (fills an `fb_info_t` from `kernel/fb_info.h`: width, height, bits per pixel and the pid that has the screen, 0 for the console. -1 in VGA text mode or when `info` is not a valid user pointer. See docs/graphics.md. libnos wrapper `nos_fb_info()`) |
| 41 | `SYS_FB_TAKE` | `fb_take(take) → 0 or -1` (`take` 1 gives the framebuffer to the caller: the console keeps its cells but stops drawing. 0 gives it back and the console redraws. -1 for any `take` other than 0 or 1, in text mode, when another process has the screen, or when the caller gives back a screen it does not have. A process that exits with the screen gives it back. libnos wrapper `nos_fb_take()`) |
| 42 | `SYS_FB_BLIT` | `fb_blit(rect, pixels) → 0 or -1` (copies `rect.w` x `rect.h` pixels in `0x00RRGGBB` from `pixels` to (`rect.x`, `rect.y`), clipped to the screen; `rect.pitch` is the source row length in pixels, 0 repeats the first row (a fill). `rect.reserved` must be 0. Only while the caller has the screen; -1 otherwise, on a nonzero `reserved` or on a bad pointer. libnos wrapper `nos_fb_blit()`) |

> `SYS_READ` is polymorphic: fd=0 reads from the keyboard (blocking, with echo and backspace) unless redirected (`stdin_redirect`, see `docs/pipes.md`); fd≥3 reads from a file or pipe opened via `SYS_OPEN`/`SYS_CREATE`/`SYS_PIPE`, advances the position (files only — a pipe has no seekable position), and returns 0 on EOF.

> `SYS_WRITE` (fd=1/2) writes to VGA unless redirected (`stdout_redirect`, see `docs/pipes.md`); fd≥3 writes through the fd table: a pipe's write end, or a FAT16 file — a stream write at the fd's position (`vfs_write` → `fat16_write_at`), so consecutive writes ACCUMULATE and the file grows. `SYS_WRITE_FILE` is the separate whole-file replace (`vfs_write_all` → `fat16_write_file`). ramfs is read-only either way.

> **Unknown numbers:** a number not in the table returns -1 and is logged as `[SYSCALL] unknown number N (pid P)` on the serial port only (since 0.28; before, the line also went to the screen, so any program could print through it).

> **Syscall return value:** `isr128` writes the `syscall_handler`'s return value into the EAX slot of the `pusha` frame before the `popa`, delivering the correct value in `eax` to userland after the `iret`. Userland inline asm must use the `"=a"`/`"0"` constraints so the compiler doesn't assume eax is unchanged after `int $0x80`.

## Relevant files

```
arch/x86/
  isr.asm             Exception stubs and the syscall gate (isr128)
kernel/
  syscall.c/h         Syscall dispatcher
```

> Whenever this table is updated, `kernel/syscall.h` (the `#define SYS_*` values) is the single source of truth — confirm every number here against it (see CLAUDE.md, "End-of-phase conventions (syscall numbers)").
