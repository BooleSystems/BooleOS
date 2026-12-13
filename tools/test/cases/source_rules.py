# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Rules on the source tree itself, checked on the host (no QEMU).

- Every string literal in kernel/, arch/, include/, user/ and sdk/ C code is
  plain ASCII. VGA text mode draws code page 437, so a UTF-8 character such
  as an em dash comes out as three wrong glyphs ("BooleOS shell ΓÇö type
  'help'" in 0.26.0). Comments may hold any character; only what the code can
  print is checked.
- The architecture split of Phase 27-B (docs/arch.md): outside arch/, the
  kernel's C code (kernel/, include/) has no inline assembly and includes no
  header that lives under arch/, and there is no .asm file. The one exception
  is include/arch/*.h, which each pull in their arch_*.h bridge (found
  through -I arch/<name>/include).
- Programs reach the kernel only through libnos (Phase 28,
  docs/compatibility.md): in user/ and sdk/ there is no inline assembly
  (and so no hand-made `int $0x80`) and no .asm file, except in
  user/lib/arch/<arch>/, which holds all of libnos's machine code.
- No char array is initialized with a string that fills it exactly, leaving
  no room for the terminating 0 (`char sp[4] = "abcd";`). C allows it, but
  GCC 15 and later warn about it under -Wextra (-Wunterminated-string-
  initialization), and with -Werror the build fails there while the older
  GCC on CI passes. Checked here so it fails with any compiler. Make the
  array one longer, or initialize it with a brace list if it is not a string.
- kernel/drivers/font_data.c is what tools/gen_font.py makes from
  tools/font/booleos-5x8.txt today (Phase 28-A): the generated file is
  committed, so an edit to the art without `make -C tools font` would ship
  the old glyphs."""

import os
import re
import subprocess
import sys
import tempfile

from qemu_driver import ROOT, TestFailure

# Host only, no VM: the same on every driver, so it runs once, on QEMU.
DRIVERS = ("qemu",)
ORDER = 0
COST = 1   # seconds on CI, for run.py --shard
DIRS = ("kernel", "arch", "include", "user", "sdk")
SPLIT_DIRS = ("kernel", "include")   # must not depend on an architecture
ASM_RE = re.compile(r"\b(__asm__|__asm|asm)\b")
INCLUDE_RE = re.compile(r'^\s*#\s*include\s*[<"]([^">]+)[">]', re.M)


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


def code_only(text):
    """text with comments and string/char literals blanked (newlines kept),
    so a word in a comment or a message is not taken for code."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append("\n" * text.count("\n", i, j))
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            out.append(" ")
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def arch_split_problems():
    """Problems with the arch/ split, as "path:line: what" strings."""
    arch_root = os.path.join(ROOT, "arch")
    arch_headers = set()
    for dirpath, _, names in os.walk(arch_root):
        arch_headers.update(n for n in names if n.endswith(".h"))
    bad = []
    for top in ("kernel", "include", "boot"):
        for dirpath, _, names in os.walk(os.path.join(ROOT, top)):
            for name in sorted(names):
                path = os.path.join(dirpath, name)
                rel = os.path.relpath(path, ROOT)
                if name.endswith((".asm", ".s", ".S")):
                    bad.append("%s: assembly file outside arch/" % rel)
                if top not in SPLIT_DIRS or not name.endswith((".c", ".h")):
                    continue
                with open(path, encoding="utf-8") as f:
                    text = f.read()
                for m in INCLUDE_RE.finditer(text):
                    inc = os.path.basename(m.group(1))
                    line = text.count("\n", 0, m.start()) + 1
                    bridge = (rel.startswith("include" + os.sep + "arch" + os.sep)
                              and inc.startswith("arch_"))
                    if inc in arch_headers and not bridge:
                        bad.append("%s:%d: includes %s, which belongs to arch/"
                                   % (rel, line, m.group(1)))
                code = code_only(text)
                for m in ASM_RE.finditer(code):
                    line = code.count("\n", 0, m.start()) + 1
                    bad.append("%s:%d: inline assembly outside arch/" % (rel, line))
    return bad


def userland_asm_problems():
    """Inline assembly or .asm files in user/ and sdk/ outside user/lib/arch/."""
    allowed = os.path.join(ROOT, "user", "lib", "arch") + os.sep
    bad = []
    for top in ("user", "sdk"):
        for dirpath, _, names in os.walk(os.path.join(ROOT, top)):
            if (dirpath + os.sep).startswith(allowed):
                continue
            for name in sorted(names):
                path = os.path.join(dirpath, name)
                rel = os.path.relpath(path, ROOT)
                if name.endswith((".asm", ".s", ".S")):
                    bad.append("%s: assembly file outside user/lib/arch/" % rel)
                if not name.endswith((".c", ".h")):
                    continue
                with open(path, encoding="utf-8") as f:
                    code = code_only(f.read())
                for m in ASM_RE.finditer(code):
                    line = code.count("\n", 0, m.start()) + 1
                    bad.append("%s:%d: inline assembly outside user/lib/arch/ "
                               "(use a libnos function)" % (rel, line))
    return bad


ARRAY_INIT_RE = re.compile(r'\bchar\s+\w+\s*\[\s*(\d+)\s*\]\s*=\s*"((?:[^"\\\n]|\\.)*)"')


def c_string_length(body):
    """Bytes in a C string literal body, escapes counted as one byte each."""
    i, n, count = 0, len(body), 0
    while i < n:
        if body[i] == "\\" and i + 1 < n:
            nxt = body[i + 1]
            if nxt == "x":
                i += 2
                while i < n and body[i] in "0123456789abcdefABCDEF":
                    i += 1
            elif nxt in "01234567":
                i += 1
                k = 0
                while i < n and k < 3 and body[i] in "01234567":
                    i += 1
                    k += 1
            else:
                i += 2
        else:
            i += 1
        count += 1
    return count


def unterminated_arrays():
    bad = []
    for d in DIRS + ("tools",):
        for dirpath, _, names in os.walk(os.path.join(ROOT, d)):
            for name in sorted(names):
                if not name.endswith((".c", ".h")):
                    continue
                path = os.path.join(dirpath, name)
                with open(path, encoding="utf-8") as f:
                    text = f.read()
                for m in ARRAY_INIT_RE.finditer(text):
                    size, length = int(m.group(1)), c_string_length(m.group(2))
                    if length >= size:
                        line = text.count("\n", 0, m.start()) + 1
                        bad.append("%s:%d: char[%d] holds a %d-byte string and no 0"
                                   % (os.path.relpath(path, ROOT), line, size, length))
    return bad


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

    unterm = unterminated_arrays()
    if unterm:
        raise TestFailure("a char array has no room for the string's 0 "
                          "(fails with GCC 15 and later, -Wunterminated-string-initialization):\n  "
                          + "\n  ".join(unterm))
    ctx.note("every char array initialized with a string has room for its 0")

    split = arch_split_problems()
    if split:
        raise TestFailure("code outside arch/ depends on the architecture (docs/arch.md):\n  "
                          + "\n  ".join(split))
    ctx.note("no inline assembly, arch header or .asm file outside arch/")

    user_asm = userland_asm_problems()
    if user_asm:
        raise TestFailure("programs must reach the kernel only through libnos "
                          "(docs/compatibility.md):\n  " + "\n  ".join(user_asm))
    ctx.note("no machine code in user/ or sdk/ outside user/lib/arch/")

    with tempfile.TemporaryDirectory() as tmp:
        out = os.path.join(tmp, "font_data.c")
        subprocess.run([sys.executable, os.path.join(ROOT, "tools", "gen_font.py"),
                        os.path.join(ROOT, "tools", "font", "booleos-5x8.txt"), out], check=True)
        with open(out, encoding="ascii") as f:
            fresh = f.read()
    with open(os.path.join(ROOT, "kernel", "drivers", "font_data.c"), encoding="ascii") as f:
        committed = f.read()
    if fresh != committed:
        raise TestFailure("kernel/drivers/font_data.c is not what tools/gen_font.py makes from "
                          "tools/font/booleos-5x8.txt (run make -C tools font)")
    ctx.note("font_data.c matches tools/font/booleos-5x8.txt")
