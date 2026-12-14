# Interactive shell

- Keyboard ringbuffer (256 chars) in IRQ1; echo removed from the handler
- `SYS_READ (fd=0)`: reads from the ringbuffer with polling + `scheduler_sleep_current(1)` to avoid starving; echoes input and handles backspace
- `user/shell`: loop `> ` → `sys_read` → `run_command`
- Commands: `help`, `uname`, `fetch`, `ps`, `mem`, `ls [dir]`, `lspci`, `ping <ip>`, `touch <name>`, `mkdir <dir>`, `rm <file>`, `rmdir <dir>`, `cp <a> <b>`, `mv <a> <b>`, `cd [dir]`, `echo <text>`, `kill <pid>`, `run <prog> [args]`, `edit <file>`, `cmd1 | cmd2`, `pwd`, `cat [file]`, `reboot`, `shutdown`, `cmd < file`, `cmd > file`, `clear`, `exit`. `touch`/`edit`/`ls`/`mkdir`/`cd` accept a path with a subfolder (e.g. `edit docs/notes.txt`) — see `docs/filesystem.md` → "Subdirectories"
- `cmd1 | cmd2` (Phase 16): pipes `cmd1`'s stdout into `cmd2`'s stdin via `SYS_PIPE`/`SYS_EXEC_PIPE` — both sides must be real programs (ramfs ELFs), not shell builtins, since builtins like `ps`/`echo` write straight to VGA and never touch fd 1. See `docs/pipes.md` for the full design and `docs/testing.md` for a working example (`forktest | cat`).
- `pwd` (`SYS_GETCWD`), `cat <file>` (launches `user/cat.c`, which prints the file; with no argument `cat` copies stdin), `reboot` / `shutdown` (`SYS_REBOOT`/`SYS_SHUTDOWN`, see `docs/kernel.md` → "Power")
- `cmd < file` / `cmd > file` (`run_redirected()`): the file is opened (`>` creates and truncates) and passed as an fd through the same `SYS_EXEC_PIPE` the pipe uses — the kernel copies whatever fd it is given, pipe end or file. External programs only, launched by name without arguments, and not combinable with `|`. Builtins can't be redirected (they print from the shell process or the kernel, and a process can't redirect its own fd 1 without a dup2-style syscall)
- The shell strips the trailing `\n`/`\r` from each line right after reading it, so a bare command name (`edit`, `cat`, `run`) matches its branch; `run` has one implementation (`cmd_run()`) shared by the foreground path and `run_command()`
- `crash <de|pf|gpf>` (Phase 20): a **debug tool** that makes the shell fault on purpose (`#DE` divide by zero, `#PF` read of `0xDEADBEEF`, `#GP` invalid segment selector) to test the crash handler and Safe Mode's crash screen; it takes the machine down (and restarts it into Safe Mode) — see `docs/safemode.md`.
- `run <prog>` (Phase 19): the program is found by `exec()` like any file — the ramfs first (`run shell`, `run selftest`), then FAT16 relative to the shell's current directory, so a program you put on the disk with `make inject` (see `docs/sdk.md`) runs with `run hello.bapp`, and `run dir/hello.bapp` works from a parent directory. Long names work since 0.35 (8.3 before), case-insensitive. A missing file gives `[EXEC] not found`, a file that is not a valid program `[EXEC] elf_load failed`. Since 0.35 the shell waits for the program, and Ctrl+C ends it unless the program reads the keyboard itself (then the Ctrl+C is its key to handle; `SYS_WAIT_STATUS` with `NOS_WAIT_CTRL_C`, docs/syscalls.md). `run <prog> [args] &` starts it in the background instead: the prompt returns at once with `running: <prog>`, and Ctrl+C at the prompt ends the last program started that way. Before 0.35 every `run` was in the background. Since 0.31, words after the program name are its argument string (`run hello.bapp a b` gives it `argv` = `hello.bapp`, `a`, `b`; docs/sdk.md "Starting a program"); before 0.31 `run` passed none.
- `fetch`: ASCII banner with OS, Arch, Uptime, free PMM, free Heap, running Procs
- No background debug tasks — VGA is exclusive to the shell

See [testing.md](testing.md) for `run selftest`, the automated regression suite runnable via `run <prog>`.

## File commands and error messages (Phase 31)

- `rm <file>` deletes a file and `rmdir <dir>` an empty directory (`SYS_UNLINK`/`SYS_RMDIR`, docs/filesystem.md). Either refuses something open or in use: a file a program has open, a directory that is some process's current directory.
- `cp <a> <b>` copies file `a` to file `b`, 512 bytes at a time, so any size the disk holds works. An existing `b` is replaced. `b` is a file path, not a directory to copy into. A `b` that is `a` itself under another spelling (`A.TXT` for `a.txt`, `dir/../a.txt`) or a file another program has open is refused: the shell sees the delete of `b` fail as busy, because it has `a` open.
- `mv <a> <b>` renames or moves `a` with `SYS_RENAME` (0.35): no data is copied, so a big file moves at once, and directories move too. An existing file `b` is replaced, as with `cp`; an existing directory is not. Before 0.35 `mv` was a copy followed by deleting `a`.
- Every error message starts with the command's name and a colon (`rm: could not delete ...`, `kill: no such process`); a usage line starts with `usage:`. Before 0.31 some started with `error:` and some with nothing.
- A line longer than the 127 bytes the shell reads at once is read in pieces, each run as a command; the shell never crashes on it (`shell_files` case).

## Several commands on one line (Phase 31)

`a ; b ; c` runs `a`, then `b`, then `c`, each exactly as if it had been typed
on its own line: a part can be a pipeline (`forktest | cat`), a redirection
or any built-in. Empty parts (`a ;; b`, a trailing `;`) are skipped. The shell
has no quoting, so a `;` inside `echo` text also splits the line. Each part
waits for its program (`run`, `cat`, `edit`, `raster`, the pipelines), so the
next part starts after it; only `run ... &` does not wait. The split happens in the main loop (`_start`), which calls
`sh_line()` for each part.

## Relevant files

```
user/
  shell.c             interactive shell: help/uname/fetch/ps/mem/ls/touch/mkdir/rm/rmdir/cp/mv/cd/pwd/echo/kill/run/edit/cat/cmd1|cmd2/redirects/reboot/shutdown/clear/exit
  edit.c              text editor: opens/creates/saves files on FAT16
  selftest.c          automated regression test suite (run via "run selftest")
  cat.c               prints a file (with an argument) or copies stdin to stdout (pipe sink) — see docs/pipes.md
```
