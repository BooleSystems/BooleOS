# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Release gate (stable only): the mechanical part of the CLAUDE.md
"Definition of Done" (B) checklist, checked against the files of the tree that
is being released. It does not replace reading CLAUDE.md before closing a
version; it catches the items that were forgotten in 0.24.0 (an `[Unreleased]`
left in the CHANGELOG, a stale banner or SECURITY line, docs out of step with
the code). Every problem is listed, not only the first."""

import glob
import hashlib
import os
import re
import subprocess

from qemu_driver import ROOT, TestFailure

# Host only, no VM: the same on every driver, so it runs once, on QEMU.
DRIVERS = ("qemu",)
ORDER = 53
STAGE = "stable"


def read(*p):
    with open(os.path.join(ROOT, *p), encoding="utf-8") as f:
        return f.read()


def git(*args):
    """Output of a git command, or None when git or the checkout is missing
    (the CI container checks out through the API: no git, no .git)."""
    if not os.path.isdir(os.path.join(ROOT, ".git")) and not os.path.isfile(os.path.join(ROOT, ".git")):
        return None
    try:
        r = subprocess.run(["git", "-C", ROOT] + list(args), stdout=subprocess.PIPE, universal_newlines=True)
    except OSError:
        return None
    return r.stdout if r.returncode == 0 else None


def tracked_files():
    out = git("ls-files")
    if out is not None:
        return out.split()
    found = []
    for d, dirs, files in os.walk(ROOT):
        dirs[:] = [x for x in dirs if x not in (".git", "build", "build-test", ".claude")]
        found += [os.path.relpath(os.path.join(d, f), ROOT) for f in files]
    return found


def macro(text, name):
    m = re.search(r'#define %s\s+"([^"]*)"' % name, text)
    return m.group(1) if m else None


def run(ctx):
    bad = []
    vh = read("kernel", "version.h")
    ver, phase, desc = (macro(vh, n) for n in ("BOOLEOS_VERSION", "BOOLEOS_PHASE", "BOOLEOS_PHASE_DESC"))
    # a release is X.Y.Z, or a release candidate X.Y.Z-rc.N (CLAUDE.md, 35-E)
    if not ver or not re.fullmatch(r"\d+\.\d+\.\d+(-rc\.\d+)?", ver):
        bad.append("kernel/version.h: BOOLEOS_VERSION is %r, want a clean X.Y.Z or X.Y.Z-rc.N (no -nightly)" % ver)
        raise TestFailure("; ".join(bad))
    major, minor, patch = ver.split("-")[0].split(".")
    # phases number the 0.x minors; 1.0 closes Phase 35
    if phase and major == "0" and patch == "0" and phase != minor:
        bad.append("kernel/version.h: BOOLEOS_PHASE %s != MINOR %s" % (phase, minor))

    # CHANGELOG: nothing left under [Unreleased], newest heading is this version
    cl = read("CHANGELOG.md")
    m = re.search(r"^## \[Unreleased\]\s*\n(.*?)(?=^## \[)", cl, re.S | re.M)
    if m and m.group(1).strip():
        bad.append("CHANGELOG.md: [Unreleased] still has entries (rename it to [%s])" % ver)
    heads = re.findall(r"^## \[(\d+\.\d+\.\d+(?:-rc\.\d+)?)\] - (\S+) - (.+)$", cl, re.M)
    if not heads or heads[0][0] != ver:
        bad.append("CHANGELOG.md: newest '## [X.Y.Z] - date - name' heading is %s, want %s"
                   % (heads[0][0] if heads else "missing", ver))

    # banner and version mentions
    banner = "BooleOS v%s - Phase %s: %s" % (ver, phase, desc)
    if patch == "0" and banner not in read("README.md"):
        bad.append("README.md: banner block lacks %r" % banner)
    if "`v%s`" % ver not in read("SECURITY.md"):
        bad.append("SECURITY.md: 'Today that is `v%s`' not updated" % ver)
    if "**%s**" % ver not in read("PROGRESS.md").split("## Current status", 1)[-1][:600]:
        bad.append("PROGRESS.md: 'Current version: **%s**' not updated" % ver)

    # syscall numbers: every #define SYS_x N has a table row with that number
    sysh = read("kernel", "syscall.h")
    sdoc = read("docs", "syscalls.md")
    for name, num in re.findall(r"#define\s+(SYS_\w+)\s+(\d+)", sysh):
        if not re.search(r"\|\s*%s\s*\|.*%s|%s.*\|\s*%s\s*\|" % (num, name, name, num), sdoc) \
                and not re.search(r"\b%s\b" % name, sdoc):
            bad.append("docs/syscalls.md: %s (%s) is not documented" % (name, num))

    # every table row has *since* and *status* (docs/compatibility.md, R12):
    # since is a released minor not newer than this one, status is one of the
    # three states, and nothing is stable before the final 1.0: the release
    # candidates (1.0.0-rc.N) still carry the ABI 1.0 candidate, which may
    # change until v1.0.0 (docs/abi-review-1.0.md, "The freeze")
    vkey = tuple(int(x) for x in ver.split(".")[:2])
    final = vkey >= (1, 0) and "-" not in ver
    for name, num in re.findall(r"#define\s+(SYS_\w+)\s+(\d+)", sysh):
        m = re.search(r"^\|\s*%s\s*\|\s*`%s`\s*\|\s*(\d+\.\d+)\s*\|\s*(\w+)" % (num, name), sdoc, re.M)
        if not m:
            bad.append("docs/syscalls.md: the %s row lacks its since/status columns" % name)
            continue
        since, status = m.group(1), m.group(2)
        if tuple(int(x) for x in since.split(".")) > vkey:
            bad.append("docs/syscalls.md: %s says since %s, newer than %s" % (name, since, ver))
        if status not in ("testing", "stable", "obsolete"):
            bad.append("docs/syscalls.md: %s has status %r" % (name, status))
        elif status == "stable" and not final:
            bad.append("docs/syscalls.md: %s is stable before 1.0" % name)
        # from v1.0.0 every call is promised or obsolete; pageref alone stays
        # a test call outside the promise (docs/abi-review-1.0.md, C4)
        elif status == "testing" and final and name != "SYS_PAGEREF":
            bad.append("docs/syscalls.md: %s is still testing at %s" % (name, ver))

    # this release keeps its abicheck for the compat case (tools/compat/README.md)
    if vkey >= (0, 29):
        cdir = os.path.join(ROOT, "tools", "compat", "%d.%d" % vkey)
        # programs are .bapp from 0.35 on (pre-freeze decision 2)
        for f in ("ABICHECK.BAPP" if vkey >= (0, 35) else "ABICHECK.ELF", "ABICHECK.out"):
            if not os.path.exists(os.path.join(cdir, f)):
                bad.append("tools/compat/%d.%d/%s is missing (copy it from the closing build)" % (vkey + (f,)))
        outp = os.path.join(cdir, "ABICHECK.out")
        if os.path.exists(outp):
            # The program ABI, not the release: it moves only when a system
            # call changes (kernel/abi_note.h), so 0.30 still builds for 0.29.
            note = read("kernel", "abi_note.h")
            abi = tuple(int(re.search(r"#define BOOLEOS_ABI_%s (\d+)" % k, note).group(1))
                        for k in ("MAJOR", "MINOR"))
            first = open(outp, encoding="ascii").readline().rstrip("\n")
            if first != r"abicheck: built for ABI %d\.%d" % abi:
                bad.append("tools/compat/%d.%d/ABICHECK.out: first line is %r, the ABI is %d.%d"
                           % (vkey + (first,) + abi))

    # TODO.md keeps no WIP stub of a closed version
    todo = read("docs", "TODO.md")
    for l in todo.splitlines():
        if l.startswith("WIP: document") or l.startswith("TODO later doc"):
            bad.append("docs/TODO.md: pending doc stub: %s" % l[:70])

    # previous release snapshot is an earlier version
    pv = read("tools", "prev", "VERSION").strip()
    def key(v):
        # X.Y.Z-rc.N comes before X.Y.Z, and rc.1 before rc.2
        base, _, pre = v.partition("-")
        rc = int(pre[3:]) if pre.startswith("rc.") else float("inf")
        return tuple(int(x) for x in base.split(".")) + (rc,)
    if key(pv) >= key(ver):
        bad.append("tools/prev/VERSION is %s, want a version older than %s" % (pv, ver))

    # README links the docs index, and the index links every docs/*.md
    if "docs/README.md" not in read("README.md"):
        bad.append("README.md does not link docs/README.md")
    index = read("docs", "README.md")
    for f in sorted(glob.glob(os.path.join(ROOT, "docs", "*.md"))):
        n = os.path.basename(f)
        if n not in ("TODO.md", "README.md") and "(%s)" % n not in index:
            bad.append("docs/README.md does not link %s" % n)

    # translations/ follow the English files (CLAUDE.md, "Translations")
    for name in ("README.md", "ROADMAP.md"):
        with open(os.path.join(ROOT, name), "rb") as fh:
            stamp = "<!-- translation-source-sha256: %s -->" % hashlib.sha256(fh.read()).hexdigest()[:16]
        for lang in ("pt-BR", "es", "zh-CN", "hi", "fr"):
            rel = "translations/%s.%s.md" % (name[:-3], lang)
            if not os.path.exists(os.path.join(ROOT, rel)):
                bad.append("%s is missing" % rel)
            elif read("translations", os.path.basename(rel)).split("\n", 1)[0] != stamp:
                bad.append("%s is out of date: translate the change to %s, then update the stamp" % (rel, name))

    # the CHANGELOG is translated entry by entry: each entry of a translation
    # names the English text it was made from
    entries = re.split(r"(?m)^(?=## )", read("CHANGELOG.md"))
    for lang in ("pt-BR", "es", "zh-CN", "hi", "fr"):
        rel = "translations/CHANGELOG.%s.md" % lang
        if not os.path.exists(os.path.join(ROOT, rel)):
            bad.append("%s is missing" % rel)
            continue
        have = set(re.findall(r"(?m)^<!-- entry-sha256: ([0-9a-f]{16}) -->$", read(*rel.split("/"))))
        for entry in entries:
            head, _, body = entry.partition("\n")
            head = re.sub(r"[ \t]*\[release-[0-9.]+\]", "", head)
            key = hashlib.sha256((head + "\n" + body).strip().encode("utf-8")).hexdigest()[:16]
            if body.strip() and key not in have:
                bad.append("%s: no translation of \"%s\" with entry-sha256 %s" % (rel, head, key))

    # everything committed is English, translations/ apart
    acc = re.compile("[àáâãçéêíóôõúÀÁÂÃÇÉÊÍÓÔÕÚ]")
    for pat in ("CLAUDE.md", "README.md", "ROADMAP.md", "PROGRESS.md", "SECURITY.md",
                "boot/*", "kernel/**/*.[ch]", "user/*.[ch]", "tools/*.sh", "tools/*.py",
                "tools/*.txt", "docs/*.md"):
        for f in glob.glob(os.path.join(ROOT, pat), recursive=True):
            if os.path.isfile(f):
                try:
                    t = open(f, encoding="utf-8").read()
                except UnicodeDecodeError:
                    continue
                # the README's line of language links names each language
                hit = [l for l in t.splitlines() if acc.search(l) and "](translations/" not in l]
                if hit:
                    bad.append("%s: accented text (Portuguese?): %s" % (os.path.relpath(f, ROOT), hit[0][:60]))

    # every source file names its license
    out = tracked_files()
    for f in out:
        base = os.path.basename(f)
        if f.startswith("tools/prev/") or f.startswith("LICENSES/"):
            continue
        if f.rsplit(".", 1)[-1] in ("c", "h", "asm", "py", "sh", "ld", "in", "yml") or base == "Makefile":
            with open(os.path.join(ROOT, f), encoding="utf-8") as fh:
                if "SPDX-License-Identifier:" not in fh.read(400):
                    bad.append("%s: no SPDX-License-Identifier line" % f)
    for f in ("LICENSE", "COPYING"):
        if not os.path.exists(os.path.join(ROOT, f)):
            bad.append("%s is missing" % f)
    # REUSE layout: LICENSES/<SPDX id>.txt for every license a SPDX line names,
    # and the GPL copy there is the same text as COPYING
    for f in ("GPL-3.0-or-later", "MIT",
              "LicenseRef-BooleOS-syscall-exception"):
        if not os.path.exists(os.path.join(ROOT, "LICENSES", f + ".txt")):
            bad.append("LICENSES/%s.txt is missing" % f)
    for top, copy in (("COPYING", "GPL-3.0-or-later"),):
        a, b = os.path.join(ROOT, top), os.path.join(ROOT, "LICENSES", copy + ".txt")
        if os.path.exists(a) and os.path.exists(b):
            with open(a, "rb") as fa, open(b, "rb") as fb:
                if fa.read() != fb.read():
                    bad.append("LICENSES/%s.txt differs from %s" % (copy, top))

    # the tree is a clean checkout
    out = git("status", "--porcelain", "--untracked-files=no")
    if out is None:
        ctx.note("no git checkout here (CI container): the clean-tree check is skipped")
    elif out.strip() and not os.environ.get("BOOLEOS_TEST_DIRTY_OK"):
        bad.append("working tree has uncommitted changes")

    ctx.note("version %s, %d check group(s), %d problem(s)" % (ver, 11, len(bad)))
    if bad:
        raise TestFailure("release checklist: %d problem(s):\n  - %s" % (len(bad), "\n  - ".join(bad)))
