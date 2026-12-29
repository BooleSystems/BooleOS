# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""The shell's file commands and long lines (Phase 31, docs/shell.md).

On a disk that holds SRC.TXT (1890 bytes, more than one sector):
  cp src.txt cpy.txt     cat cpy.txt prints every line of SRC.TXT
  cp src.txt SRC.TXT     refused: the destination is the source itself
  mv cpy.txt moved.txt   cat moved.txt prints every line; CPY.TXT is gone
  rm moved.txt           gone; rm of a missing file says "rm: could not delete"
  mkdir dd, rmdir dd     the directory comes and goes; rmdir of a missing one fails
  cp src.txt             prints the usage line
Then the long-line stress from the Phase 31 list: a command with 100 spaces
between its words, and a 300-character line (longer than the shell's
128-byte buffer). The shell must come back to its prompt after each and
still answer an echo, with no crash banner.
Last, `run` (0.35): `run spintest` waits, so no prompt comes until Ctrl+C
ends it (spintest never reads the keyboard); `run spintest &` gives the
prompt back at once with "running: spintest", and Ctrl+C at the prompt ends
it as before.
`edit` on a file larger than its buffer says it will not save, and Ctrl+S
leaves the file whole."""

import os
import re
import subprocess
import tempfile

from qemu_driver import booted_vm, TestFailure

ORDER = 4
COST = 20   # seconds on CI, for run.py --shard

LINES = ["line %03d of the shell_files source file" % i for i in range(45)]


def _cat_ok(out):
    return all(l in out for l in LINES)


def run(ctx):
    tmp = tempfile.mkdtemp(prefix="shell_files.")
    src = os.path.join(tmp, "SRC.TXT")
    with open(src, "w", newline="\n") as f:
        f.write("\n".join(LINES) + "\n")

    big = os.path.join(tmp, "BIG.TXT")
    with open(big, "w", newline="\n") as f:
        f.write("a line of a file too big for the editor\n" * 150)   # 6000 bytes

    with booted_vm(ctx, disk_files=[(src, "SRC.TXT"), (big, "BIG.TXT")]) as vm:
        vm.type_line("edit big.txt")
        vm.wait_screen(r"will not save", 15)
        vm.press("ctrl", "s")
        vm.wait_screen(r"will not save", 10)
        vm.press("ctrl", "q")
        vm.command("echo left the editor")
        kept = subprocess.run(["mcopy", "-i", vm.disk_path, "::/BIG.TXT", "-"],
                              check=True, stdout=subprocess.PIPE).stdout
        with open(big, "rb") as f:
            if kept != f.read():
                raise TestFailure("edit changed a file it had not loaded whole "
                                  "(%d bytes now)" % len(kept))

        out = vm.command("cp src.txt cpy.txt")
        if out.strip():
            raise TestFailure("cp printed:\n%s" % out)
        out = vm.command("cat cpy.txt")
        if not _cat_ok(out):
            raise TestFailure("cat cpy.txt after cp is missing lines:\n%s" % out[-1500:])

        out = vm.command("cp src.txt SRC.TXT")
        if "cp: the destination is the source itself" not in out:
            raise TestFailure("cp onto the source itself printed:\n%s" % out)
        out = vm.command("cat src.txt")
        if not _cat_ok(out):
            raise TestFailure("SRC.TXT changed after cp onto itself:\n%s" % out[-1500:])

        out = vm.command("mv cpy.txt moved.txt")
        if out.strip():
            raise TestFailure("mv printed:\n%s" % out)
        out = vm.command("cat moved.txt")
        if not _cat_ok(out):
            raise TestFailure("cat moved.txt after mv is missing lines:\n%s" % out[-1500:])
        out = vm.command("ls")
        if "CPY.TXT" in out.upper() or "MOVED.TXT" not in out.upper():
            raise TestFailure("ls after mv:\n%s" % out)

        out = vm.command("rm moved.txt")
        if out.strip():
            raise TestFailure("rm printed:\n%s" % out)
        out = vm.command("ls")
        if "MOVED.TXT" in out.upper():
            raise TestFailure("MOVED.TXT still listed after rm:\n%s" % out)
        out = vm.command("rm moved.txt")
        if "rm: could not delete" not in out:
            raise TestFailure("rm of a missing file printed:\n%s" % out)

        vm.command("mkdir dd")
        out = vm.command("ls")
        if "DD" not in out.upper().split():
            raise TestFailure("mkdir dd: not listed:\n%s" % out)
        out = vm.command("rmdir dd")
        if out.strip():
            raise TestFailure("rmdir printed:\n%s" % out)
        out = vm.command("rmdir dd")
        if "rmdir: could not delete" not in out:
            raise TestFailure("rmdir of a missing directory printed:\n%s" % out)

        out = vm.command("cp src.txt")
        if "usage: cp" not in out:
            raise TestFailure("cp with one word printed:\n%s" % out)

        # Several commands on one line (Phase 31).
        out = vm.command("echo one ; echo two;echo three ;; touch semi.txt")
        if not ("one" in out and "two" in out and "three" in out):
            raise TestFailure("'a ; b ; c' did not run every part:\n%s" % out)
        if out.find("one") > out.find("two") or out.find("two") > out.find("three"):
            raise TestFailure("'a ; b ; c' ran out of order:\n%s" % out)
        out = vm.command("ls")
        if "SEMI.TXT" not in out.upper():
            raise TestFailure("the last part of a ';' line did not run (no SEMI.TXT):\n%s" % out)

        # Long lines. The 100 spaces are typed and echoed like any text.
        out = vm.command("echo a" + " " * 100 + "b")
        if "a" not in out or "b" not in out:
            raise TestFailure("echo with 100 spaces printed:\n%s" % out[-500:])
        long_line = "x" * 300
        start = vm.cursor
        vm.type_text(long_line)
        vm.press("ret")
        vm.wait_prompt(30)
        out = vm.command("echo still here")
        if "still here" not in out:
            raise TestFailure("the shell did not answer after a 300-character line:\n%s"
                              % vm.serial()[start:][-1500:])
        start = vm.cursor
        vm.type_line("run spintest")
        vm.wait_serial(r"spintest: still spinning", 30)
        if re.search(r"\n> ", vm.serial()[start:]):
            raise TestFailure("`run spintest` gave the prompt back while spintest runs")
        vm.press("ctrl", "c")
        vm.wait_prompt(15)
        if "^C" not in vm.serial()[start:]:
            raise TestFailure("no ^C after Ctrl+C in a waiting run")
        out = vm.command("run spintest &")
        if "running: spintest" not in out:
            raise TestFailure("`run spintest &` did not come back with 'running: spintest': %r" % out)
        vm.wait_serial(r"spintest: still spinning", 30)
        vm.press("ctrl", "c")
        vm.wait_prompt(15)
        out = vm.command("ps")
        if "spintest" in out:
            raise TestFailure("spintest still listed after Ctrl+C at the prompt: %r" % out)

        whole = vm.serial()
        if "KERNEL EXCEPTION" in whole.upper() or "Restarting into Safe Mode" in whole:
            raise TestFailure("the kernel crashed during the shell commands")
    ctx.note("cp, mv, rm, rmdir and their refusals work; ';' runs each part in order; 100 spaces and a 300-character line are survived; run waits, Ctrl+C ends it, run & does not wait")
