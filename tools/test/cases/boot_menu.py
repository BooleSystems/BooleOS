# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Phase 28: the GRUB menu and what each entry boots into (docs/safemode.md
"Boot menu").

1. The menu lists, top to bottom: the default entry (BooleOS vX.Y.Z), GUI
   debug (only when the version is a -nightly), text mode, Safe Mode, and
   the previous release when tools/prev/ holds a snapshot.
2. Default entry: the shell opens Raster before its first prompt (no "> "
   on serial before Raster's first line). While Raster is still up, the
   boot failure counter in the config sector (LBA 1) is back to 0: a boot
   that stays in Raster counts as a good boot, or three such boots in a row
   would send the next one to Safe Mode. End + Enter on the exit tile
   leaves Raster and the shell prompt comes up.
3. GUI debug (nightly only): [DEBUG] boot lines on serial, the shell
   prompt, no Raster.
4. Text mode: VGA text mode, the shell prompt, no Raster (Raster needs the
   framebuffer).
5. Safe Mode > Reboot > 3 ("GUI debug"): the machine reboots (QEMU stops,
   -no-reboot); booting the same disk again with the DEFAULT entry runs one
   GUI debug boot ("[BOOT] GUI debug (asked for in Safe Mode)", [DEBUG]
   lines, no Raster); the boot after that is a normal default boot again
   (Raster), because the request is removed once read."""

import os
import re
import shutil
import time

from qemu_driver import (Vm, TestFailure, grub_titles, grub_boot, boot_to_shell,
                         PROMPT_RE, RASTER_AT_BOOT_RE, POLL, TEST_DIR, ROOT)

ORDER = 72
COST = 45   # seconds on CI, for run.py --shard

DEFAULT_RE = r"^BooleOS v\S+$"
SAFE_MENU = r"Select an option \(1-6\):"
GUIDEBUG_ONCE = "[BOOT] GUI debug (asked for in Safe Mode)"


def _after_shell_started(vm):
    log = vm.serial()
    i = log.rfind("Shell started!")
    return log[i:] if i >= 0 else ""


def _fail_count(path):
    """boot_fail_count from the config sector (LBA 1) of a disk image."""
    with open(path, "rb") as f:
        f.seek(512)
        sec = f.read(512)
    m = re.search(rb"boot_fail_count=(\d+)", sec)
    return int(m.group(1)) if m else None


def _expect_raster_then_exit(vm, ctx, what):
    vm.wait_serial(r"Shell started!", 60)
    vm.wait_serial(RASTER_AT_BOOT_RE, 20)
    before = _after_shell_started(vm)
    before = before[:before.find("raster: entries")]
    if re.search(PROMPT_RE, before):
        raise TestFailure("%s: the shell printed a prompt before Raster came up" % what)
    deadline = time.monotonic() + 10
    while _fail_count(vm.disk_path) != 0:
        if time.monotonic() > deadline:
            raise TestFailure("%s: boot_fail_count is %r with Raster up, want 0"
                              % (what, _fail_count(vm.disk_path)))
        time.sleep(POLL)
    vm.press("end")
    vm.press("ret")
    vm.wait_serial(r"raster: done", 10)
    vm.wait_prompt(10)
    ctx.note("%s: Raster first, End + Enter on the exit tile gives the shell prompt" % what)


def _expect_shell_no_raster(vm, what):
    vm.wait_serial(r"Shell started!", 60)
    vm.wait_prompt(15)
    time.sleep(1)
    if re.search(RASTER_AT_BOOT_RE, vm.serial()):
        raise TestFailure("%s: Raster came up, it should not" % what)


def _wait_stopped(vm, timeout=15):
    """Safe Mode's reboot: with -no-reboot QEMU turns the reset into a
    shutdown, and -no-shutdown keeps the process paused instead of exiting."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if vm.proc.poll() is not None:
            return
        st = vm._qmp_cmd("query-status")
        if st and st.get("status") != "running":
            return
        time.sleep(POLL)
    raise TestFailure("Safe Mode's reboot did not stop the machine within %ss" % timeout)


def run(ctx):
    # 1 + 2: the menu and the default entry.
    with Vm(ctx.name, subdir="default", framebuffer=True) as vm:
        titles = grub_titles(vm)
        nightly = bool(titles) and titles[0].endswith("-nightly")
        want = [DEFAULT_RE]
        if nightly:
            want.append(r"^BooleOS \(GUI debug\)$")
        want += [r"^BooleOS \(text mode\)$", r"^BooleOS \(Safe Mode\)$"]
        if os.path.isfile(os.path.join(ROOT, "tools", "prev", "VERSION")):
            want.append(r"^BooleOS v\S+ \(previous release\)$")
        if len(titles) != len(want) or not all(re.search(w, t) for w, t in zip(want, titles)):
            raise TestFailure("GRUB menu is %r" % titles)
        ctx.note("menu: %s" % " | ".join(titles))
        if not nightly and any("GUI debug" in t for t in titles):
            raise TestFailure("GUI debug entry in a non-nightly build")
        grub_boot(vm, DEFAULT_RE)
        _expect_raster_then_exit(vm, ctx, "default entry")

    # 3: GUI debug.
    if nightly:
        with Vm(ctx.name, subdir="guidebug", keep_dir=True, framebuffer=True) as vm:
            grub_boot(vm, r"\(GUI debug\)")
            _expect_shell_no_raster(vm, "GUI debug entry")
            if "[DEBUG]" not in vm.serial():
                raise TestFailure("GUI debug entry: no [DEBUG] lines on serial")
            ctx.note("GUI debug entry: [DEBUG] lines, shell prompt, no Raster")
    else:
        ctx.note("not a nightly: no GUI debug entry, as intended")

    # 4: text mode.
    with Vm(ctx.name, subdir="text", keep_dir=True, framebuffer=True) as vm:
        grub_boot(vm, r"\(text mode\)")
        _expect_shell_no_raster(vm, "text-mode entry")
        if "[FB]   VGA text mode, 80x25" not in vm.serial():
            raise TestFailure("text-mode entry: no '[FB] VGA text mode' line on serial")
        ctx.note("text-mode entry: VGA text shell, no Raster")

    # 5: Safe Mode > Reboot > 3, then two boots of the same disk.
    keep = os.path.join(TEST_DIR, ctx.name, "guidebug-disk.img")
    with Vm(ctx.name, subdir="safe", keep_dir=True, framebuffer=True) as vm:
        grub_boot(vm, r"\(Safe Mode\)")
        vm.wait_screen(SAFE_MENU, 30)
        vm.type_text("2")
        vm.wait_screen(r"3\. GUI debug \(reset boot failure counter\)", 10)
        vm.type_text("3")
        # The reset follows the message at once, and a stopped machine fails
        # a screen wait: read "Rebooting..." from serial after it stopped.
        _wait_stopped(vm)
        if "Rebooting..." not in vm.serial():
            raise TestFailure("Safe Mode's machine stopped without \"Rebooting...\"")
        vm.quit()
        shutil.copyfile(vm.disk_path, keep)
    ctx.note("Safe Mode > Reboot > 3 rebooted the machine")

    old = os.environ.get("TEST_DISK")
    os.environ["TEST_DISK"] = keep
    try:
        with Vm(ctx.name, subdir="once", keep_dir=True, framebuffer=True) as vm:
            grub_boot(vm, DEFAULT_RE)
            _expect_shell_no_raster(vm, "boot after Safe Mode's GUI debug")
            log = vm.serial()
            if GUIDEBUG_ONCE not in log:
                raise TestFailure("no %r line on serial" % GUIDEBUG_ONCE)
            if "[DEBUG]" not in log:
                raise TestFailure("GUI debug boot from Safe Mode: no [DEBUG] lines")
            vm.quit()
            shutil.copyfile(vm.disk_path, keep)
        ctx.note("next default boot: one GUI debug boot ([DEBUG] lines, no Raster)")

        with Vm(ctx.name, subdir="after", keep_dir=True, framebuffer=True) as vm:
            grub_boot(vm, DEFAULT_RE)
            _expect_raster_then_exit(vm, ctx, "the boot after that")
            if GUIDEBUG_ONCE in vm.serial():
                raise TestFailure("the GUI debug request was not removed after one boot")
    finally:
        if old is None:
            os.environ.pop("TEST_DISK", None)
        else:
            os.environ["TEST_DISK"] = old
        if os.path.exists(keep):
            os.remove(keep)
