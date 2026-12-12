# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Rules on the source tree itself, checked on the host (no QEMU).

- Every string literal in kernel/, user/ and sdk/ C code is plain ASCII.
  VGA text mode draws code page 437, so a UTF-8 character such as an em dash
  comes out as three wrong glyphs ("BooleOS shell ΓÇö type 'help'" in
  0.26.0). Comments may hold any character; only what the code can print is
  checked."""

import os

from qemu_driver import ROOT, TestFailure

ORDER = 0
DIRS = ("kernel", "user", "sdk")


def string_literals(text):
    """(line, literal) for every "..." or '...' in C source, skipping
    comments. Enough of C's lexing for this check: no trigraphs, and a
    backslash escapes the next character."""
    i, n, line = 0, len(text), 1
    while i < n:
        c = text[i]
        if c == "\n":
            line += 1
            i += 1
        elif text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            line += text.count("\n", i, j)
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            yield line, text[i:j + 1]
            i = j + 1
        else:
            i += 1


def run(ctx):
    bad, files = [], 0
    for d in DIRS:
        for dirpath, _, names in os.walk(os.path.join(ROOT, d)):
            for name in sorted(names):
                if not name.endswith((".c", ".h")):
                    continue
                path = os.path.join(dirpath, name)
                files += 1
                with open(path, encoding="utf-8") as f:
                    text = f.read()
                for line, lit in string_literals(text):
                    if any(ord(ch) > 127 for ch in lit):
                        bad.append("%s:%d: %s" % (os.path.relpath(path, ROOT), line, lit[:60]))
    if bad:
        raise TestFailure("non-ASCII text in string literals (VGA shows it as garbage):\n  "
                          + "\n  ".join(bad))
    ctx.note("%d C files, every string literal is ASCII" % files)
