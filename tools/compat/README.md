# Programs from earlier releases

The `compat` test case (`tools/test/cases/compat.py`, docs/testing.md) runs
every program here on the kernel being tested and compares what it prints with
the `.out` file next to it. A change that breaks a program built for an
earlier release fails the test (docs/compatibility.md, "Before and after 1.0").

Layout: one directory per release, `<major>.<minor>/`, holding `NAME.ELF` (`NAME.BAPP` from 0.35 on),
built by that release with that release's libnos, and `NAME.out`, one Python
regular expression per line that the program's output lines must match in
order. Blank output lines are ignored.

- `0.27/HELLO.ELF`: `sdk/hello.c` built from the `v0.27.0` tag. It has no
  ABI note (programs got one in 0.28), so it also checks that a pre-0.28
  program still loads before 1.0. It reads the time with the obsolete
  `SYS_UPTIME`.
- `0.28/HELLO.ELF`: the same, from the `v0.28.0` tree.
- From 0.29 on, each release adds `<X.Y>/ABICHECK.ELF` (`ABICHECK.BAPP` from
  0.35 on, when programs were renamed) and `ABICHECK.out`:
  `user/abicheck.c` as that release built it. `abicheck.out` in this
  directory is what the current build of `abicheck` must print; when a
  release is closed, copy `build-test/user/abicheck.bapp` to
  `<X.Y>/ABICHECK.BAPP` and `abicheck.out` to `<X.Y>/ABICHECK.out`, with the
  `\d+\.\d+` of its first line replaced by the release's ABI version
  (CLAUDE.md, release checklist; `release_checklist` fails without them).
  That is the program ABI of `kernel/abi_note.h`, not the release number:
  it moves only when a system call changes, so `0.30/ABICHECK.out` says ABI
  0.29, `0.31/ABICHECK.out` says 0.31 (`SYS_SEEK` was added), 
  `0.32/ABICHECK.out` says 0.32 (the disk calls 46 to 49),
  `0.33/ABICHECK.out` says 0.32 again (no call changed in Phase 33), and
  `0.34/ABICHECK.out` says 0.34 (`SYS_MEM_RESERVE` and `SYS_SLEEP`).

Before 1.0 the interface may still change on purpose. When it does, a stored
`.out` is updated in the same commit, with a line in CHANGELOG.md that says
which old programs see the change. After 1.0 a stored `.out` never changes,
and programs built before 1.0 are expected to be refused with "recompile it".
