# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Safe Mode from the GRUB menu, driven key by key: the Safe Mode GRUB entry
boots with `safemode` (picked by title), the menu says why it was entered, and every screen
answers its keys: disk info (option 3), the sector hexdump (option 4, LBA 0
and the ESC way back), the reboot submenu (option 2, then 0 back without
rebooting) and the restricted shell (option 5: help, pwd, ls, cat, an
unknown command, back). Each key is checked on screen before the next one
is sent, so a key lost by Safe Mode's read_key() fails the case instead of
being covered by the next one (the check-then-hlt change of 0.24.0,
docs/scheduler.md "Idle loop"). Safe Mode writes only to the screen, so
everything is read from VGA memory, not the serial port.

The restricted shell mounts FAT16 itself; a boot where the ATA probe finds
no disk (boot_flake measures that; fixed in 0.24.2) shows up there as "no
usable FAT16 disk" and fails the case."""

from qemu_driver import Skip, Vm, TestFailure, grub_boot

ORDER = 70
COST = 10   # seconds on CI, for run.py --shard

MENU = r"Select an option \(1-6\):"
KEY_WAIT = 10   # seconds for a screen to answer a key


class _NoDisk(TestFailure):
    pass




def _key(vm, ch, expect, timeout=KEY_WAIT):
    vm.type_text(ch)
    return vm.wait_screen(expect, timeout)


def _shell_cmd(vm, text, expect):
    """Type a restricted-shell command, check it echoed, press Enter, and
    wait for `expect` and the next safe> prompt at the bottom of the screen."""
    vm.type_text(text)
    vm.wait_screen(r"safe> " + text.replace(".", r"\.") + r"\s*$", KEY_WAIT)
    vm.press("ret")
    m = vm.wait_screen(expect, KEY_WAIT)
    vm.wait_screen(r"safe>\s*$", KEY_WAIT)
    return m


def _one_boot(vm):
    grub_boot(vm, r"\(Safe Mode\)")
    vm.wait_screen(r"\*\*\* BooleOS SAFE MODE \*\*\*", 30)
    vm.wait_screen(MENU, 30)
    if "Safe Mode was requested on the boot command line" not in vm.last_screen:
        raise TestFailure("Safe Mode menu does not give the command-line reason")

    # 3: disk info of the FAT16 boot sector, then any key back to the menu.
    _key(vm, "3", r"Disk info \(boot sector, LBA 0\)[\s\S]*Press any key to continue\.")
    s = vm.last_screen
    if "Bytes per sector    : 512" not in s or "valid (55 AA)" not in s:
        if "Could not read sector 0" in s:
            raise _NoDisk("disk info: could not read sector 0")
        raise TestFailure("disk info: unexpected screen")
    vm.press("spc")
    vm.wait_screen(MENU, KEY_WAIT)

    # 4: hexdump of LBA 0 (two pages of 256 bytes), each "any key" answered.
    _key(vm, "4", r"LBA \(decimal, Enter = read, ESC = back\):\s*$")
    _key(vm, "0", r"ESC = back\): 0\s*$")
    vm.press("ret")
    # Each page is drawn after a clear, and the screen can be read mid-draw:
    # wait for the page's header AND its closing prompt in one match.
    vm.wait_screen(r"bytes 0-255[\s\S]*Press any key to continue\.", KEY_WAIT)
    vm.press("spc")
    vm.wait_screen(r"bytes 256-511[\s\S]*Press any key to continue\.", KEY_WAIT)
    if "55 AA" not in vm.last_screen:
        raise TestFailure("hexdump of LBA 0: no 55 AA boot signature on the second page")
    vm.press("spc")
    vm.wait_screen(MENU, KEY_WAIT)

    # 4 then ESC: back to the menu without reading.
    _key(vm, "4", r"ESC = back\):\s*$")
    vm.press("esc")
    vm.wait_screen(MENU, KEY_WAIT)

    # 2: the reboot submenu, then 0 back. Nothing reboots (-no-reboot would
    # end QEMU, and the check below would fail on a dead VM).
    _key(vm, "2", r"0\. Back \(or ESC\)")
    _key(vm, "0", MENU)

    # 5: the restricted shell.
    _key(vm, "5", r"Restricted shell")
    vm.wait_screen(r"(safe>\s*$)|(no usable FAT16 disk)|(ERROR:)", 30)
    if "no usable FAT16 disk" in vm.last_screen:
        raise _NoDisk("restricted shell: no usable FAT16 disk")
    if "ERROR:" in vm.last_screen:
        raise TestFailure("restricted shell init failed: %s"
                          % [l for l in vm.last_screen.splitlines() if "ERROR" in l][0])
    _shell_cmd(vm, "help", r"back +return to the Safe Mode menu")
    _shell_cmd(vm, "pwd", r"safe> pwd\s*\n/\s*\n")
    _shell_cmd(vm, "ls", r"(?i)readme\.txt")
    _shell_cmd(vm, "cat readme.txt", r"BooleOS")
    _shell_cmd(vm, "nosuchcmd", r"unknown command: nosuchcmd")
    vm.type_text("back")
    vm.press("ret")
    vm.wait_screen(MENU, KEY_WAIT)


def run(ctx):
    with Vm(ctx.name, subdir="ide", hold_menu=True) as vm:
        _one_boot(vm)
    # The same walk on a machine whose only disk is an AHCI one (Phase 25):
    # Safe Mode runs before paging, so the driver has to work on the
    # controller's physical address there.
    try:
        with Vm(ctx.name, subdir="ahci", ahci=True) as vm:
            _one_boot(vm)
    except Skip as e:
        # Phase 33: on a driver with no AHCI (Bochs) the IDE walk above
        # still ran and passed; only this half is skipped, and said so.
        ctx.note("AHCI half skipped: %s" % e)
