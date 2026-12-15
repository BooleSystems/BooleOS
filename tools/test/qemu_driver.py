# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Headless QEMU driver for the BooleOS test harness (host tool, stdlib only).

One VM per `with Vm(case) as vm:` block. Every wait has a hard timeout; on a
failure or timeout inside the block, the artifacts of the case are kept in
build-test/test/<case>/ (serial.log, screen.txt, net.pcap, cmdline.txt).

Serial reads are ordered: wait_serial() searches from a cursor that each match
advances, so a test expresses "this, then that" without matching stale output.
"""

import json
import struct
import os
import re
import shlex
import shutil
import socket
import subprocess
import tempfile
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
# The harness never reads or writes the developer's build/: `make test`
# builds into its own directory (build-test/ by default) and passes it here.
BUILD = os.path.abspath(os.environ.get("BOOLEOS_TEST_BUILD", os.path.join(ROOT, "build-test")))
# BOOLEOS_TEST_ISO points the whole harness at another ISO: `make test-stable`
# uses the one inside the release zip, so the artifact itself is what is tested.
ISO = os.path.abspath(os.environ.get("BOOLEOS_TEST_ISO") or os.path.join(BUILD, "booleos.iso"))

QEMU = os.environ.get("QEMU", "qemu-system-i386")
# Which hypervisor Vm() starts (Phase 33): "qemu" (QemuVm, here) or "bochs"
# (bochs_driver.BochsVm). Cases never name one; see Vm() below.
DRIVER = os.environ.get("BOOLEOS_TEST_DRIVER", "qemu")
# Artifacts: build-test/test/<case>/ on QEMU, build-test/test-<driver>/<case>/
# on another driver, so a Bochs run never overwrites the QEMU run's logs.
TEST_DIR = os.path.join(BUILD, "test" if DRIVER == "qemu" else "test-" + DRIVER)
DISK_TEMPLATE = os.path.join(TEST_DIR, "disk-template.img")

# Poll period of the wait loops. This is how often a condition is re-checked,
# never a synchronization delay: every wait returns as soon as its condition
# holds, and fails when its deadline passes.
CONSOLE_SCREEN_MAGIC = 0x4C4C4543   # "CELL", kernel/drivers/vga.c


def read_ppm(path):
    """(width, height, rgb bytes) of a binary PPM (P6, maxval 255)."""
    with open(path, "rb") as f:
        data = f.read()
    fields, pos = [], 0
    while len(fields) < 4:
        while data[pos:pos + 1].isspace():
            pos += 1
        if data[pos:pos + 1] == b"#":
            pos = data.index(b"\n", pos) + 1
            continue
        end = pos
        while not data[end:end + 1].isspace():
            end += 1
        fields.append(data[pos:end])
        pos = end
    pos += 1
    if fields[0] != b"P6" or int(fields[3]) != 255:
        raise TestFailure("screendump %s is not a P6 PPM with maxval 255" % path)
    w, h = int(fields[1]), int(fields[2])
    return w, h, data[pos:pos + w * h * 3]

POLL = 0.05

PROMPT_RE = r"\n> "


class TestFailure(Exception):
    pass


class Timeout(TestFailure):
    pass


class Skip(Exception):
    """The driver cannot do what the case needs (an AHCI disk on Bochs, QMP
    on anything but QEMU). run.py reports SKIP: never a pass, never a fail."""


# The selftest's disk-full test (user/selftest.c, test 41) runs only on a disk
# that has FULLTEST.OK starting with this line. The rest of the file is
# padding, so the guest has only the last few MB of the 32 MB disk to fill
# (filling all of it through ATA PIO under TCG would take minutes).
FULL_MARKER_LINE = b"BooleOS selftest may fill this disk\n"
FULL_MARKER_MB = 30


def full_marker_file():
    """Path of the FULLTEST.OK marker, made once per run in TEST_DIR. Pass it
    as disk_files=[(full_marker_file(), "FULLTEST.OK")] to a VM that runs the
    selftest; never put it on a disk with data that matters."""
    path = os.path.join(TEST_DIR, "fulltest.ok")
    size = FULL_MARKER_MB * 1024 * 1024
    if not os.path.exists(path) or os.path.getsize(path) != size:
        os.makedirs(TEST_DIR, exist_ok=True)
        with open(path, "wb") as f:
            f.write(FULL_MARKER_LINE)
            f.write(b"\0" * (size - len(FULL_MARKER_LINE)))
    return path


# US layout, char -> (shift, qcode)
_KEYS = {" ": (False, "spc"), "\n": (False, "ret"), "\t": (False, "tab")}
for _c in "abcdefghijklmnopqrstuvwxyz":
    _KEYS[_c] = (False, _c)
    _KEYS[_c.upper()] = (True, _c)
for _c in "0123456789":
    _KEYS[_c] = (False, _c)
for _c, _q in {".": "dot", "/": "slash", "-": "minus", "=": "equal",
               ",": "comma", ";": "semicolon", "'": "apostrophe",
               "\\": "backslash", "[": "bracket_left", "]": "bracket_right",
               "`": "grave_accent"}.items():
    _KEYS[_c] = (False, _q)
for _c, _q in {"_": "minus", "+": "equal", "<": "comma", ">": "dot",
               "?": "slash", ":": "semicolon", '"': "apostrophe",
               "|": "backslash", "{": "bracket_left", "}": "bracket_right",
               "~": "grave_accent", "!": "1", "@": "2", "#": "3", "$": "4",
               "%": "5", "^": "6", "&": "7", "*": "8", "(": "9", ")": "0"}.items():
    _KEYS[_c] = (True, _q)


_SYMS = None


def elf_symbols():
    """Symbol name -> address of the kernel under test (nm on its ELF)."""
    global _SYMS
    if _SYMS is None:
        out = subprocess.run(["nm", os.path.join(BUILD, "booleos.elf")],
                             capture_output=True, text=True, check=True).stdout
        _SYMS = {}
        for line in out.splitlines():
            p = line.split()
            if len(p) == 3:
                _SYMS[p[2]] = int(p[0], 16)
    return _SYMS


def process_h_sizes():
    """PROCESS_MAX and PROCESS_NAME_MAX from kernel/process.h."""
    with open(os.path.join(ROOT, "kernel", "process.h")) as f:
        text = f.read()
    return (int(re.search(r"#define PROCESS_MAX (\d+)", text).group(1)),
            int(re.search(r"#define PROCESS_NAME_MAX (\d+)", text).group(1)))


DISK_KINDS = ("fat16", "fat32", "fat32-big", "fat32-mbr", "blank")

# Where the FAT volume starts inside each kind of disk, in bytes: 0 for a
# superfloppy, 1 MiB (LBA 2048) for "fat32-mbr", the partitioned disk the
# installer makes (Phase 32-B).
DISK_OFFSETS = {"fat32-mbr": 2048 * 512}


def mtools_target(img, kind="fat16"):
    """The -i argument mtools needs to reach the FAT volume of a disk of this
    kind: the image itself, or img@@offset on a partitioned disk."""
    off = DISK_OFFSETS.get(kind, 0)
    return "%s@@%d" % (img, off) if off else img


def make_disk_template(kind="fat16"):
    """A pristine disk (tools/make_disk.sh), built once per run: 32 MB FAT16
    by default; "fat32" (64 MB) and "fat32-big" (3 GB sparse) since Phase 32; "fat32-mbr" (64 MB, one
    FAT32 partition at LBA 2048) and "blank" (64 MB of zeros, the
    installer's target) since Phase 32-B.
    Tests never touch the developer's build/ (nor its disk.img). TEST_DISK=<img> uses
    that image as the FAT16 template instead (it is copied, never written)."""
    if kind not in DISK_KINDS:
        raise ValueError("unknown disk kind %r" % kind)
    if kind == "fat16" and os.environ.get("TEST_DISK"):
        return os.path.abspath(os.environ["TEST_DISK"])
    os.makedirs(TEST_DIR, exist_ok=True)
    path = DISK_TEMPLATE if kind == "fat16" else os.path.join(TEST_DIR, "disk-template-%s.img" % kind)
    if not os.path.exists(path):
        subprocess.run(["bash", os.path.join(ROOT, "tools", "make_disk.sh"), path, kind],
                       check=True, stdout=subprocess.DEVNULL)
    return path


def copy_disk(src, dst):
    """Copies a disk image keeping it sparse (the 3 GB FAT32 template is a few
    MB on the host; shutil.copyfile would write all of it)."""
    subprocess.run(["cp", "--sparse=always", src, dst], check=True)


# The console device the USB keyboard and mouse of Vm(usb=True) are bound to:
# pass it as press(..., device=USB) to type on the USB keyboard.
USB = "vga0"


class QemuVm:
    driver = "qemu"

    def __init__(self, case, subdir=None, keep_dir=False, netdev=None, ahci=False, usb=False,
                 disk_files=(), mem="256M", gdb=False, disk="fat16", cdrom=True,
                 disk_image=None, iso=None, framebuffer=False, hold_menu=False,
                 uefi=False, machine=None):
        """case: name of the case (artifact dir build/test/<case>/).
        subdir: optional sub-directory, for cases that boot several VMs.
        keep_dir: do not wipe the artifact dir first.
        netdev: the -netdev backend of the e1000 (its id must be n0); the
        default is QEMU's user-mode network, "user,id=n0". The network cases
        that inject frames pass a dgram backend (tools/test/netpkt.py).
        ahci: put the disk on an ICH9 AHCI controller (SATA) instead of the
        IDE controller; the kernel then has no IDE disk (Phase 25).
        "prefer" (Phase 33): AHCI where the driver has it (QEMU), IDE where
        it does not (Bochs), for a case that tests something else on the
        disk and only uses SATA because real machines do; True means the
        case needs AHCI and is a Skip on a driver without it.
        framebuffer: the case needs GRUB's 1024x768x32 framebuffer (the
        GUI, Raster at boot, pixel checks). QEMU's VGA always has it; on a
        driver whose VGA has no VBE (Bochs, see bochs_driver.BOCHS_VGA_EXT)
        the case is a Skip.
        mem: guest RAM, QEMU's -m (256M like `make run` unless a case
        tests another size).
        usb: add an xHCI controller with a USB keyboard and a USB mouse on it
        (Phase 26). press(..., device=USB) then types on the USB keyboard
        only, press() without device still on the PS/2 keyboard, and
        mouse_*() moves the USB mouse. usb="two": the same, behind a second
        xHCI, with an empty one first in bus order (a laptop's Thunderbolt
        xHCI before the chipset's, 0.35).
        disk_files: (host path, 8.3 name) pairs copied with mcopy into the
        root of this VM's disk copy before boot (Phase 27: a program too big
        for the ramfs). A name may hold directories ("HELLO.APP/I686.BAPP"),
        made with mmd first. The template itself is never written.
        gdb: start the CPU stopped, with QEMU's gdb stub on a socket of its
        own; gdb_stub() then gives a GdbStub to stop the kernel at a symbol
        (a case that needs the kernel frozen at an exact point of the boot).
        Nothing runs until GdbStub.cont().
        disk: which template the disk is a copy of (DISK_KINDS, Phase 32),
        or None for a machine with no hard disk at all (selftest_nodisk: a
        laptop whose only disk the kernel cannot reach).
        disk_image: a file to copy as the disk instead of a template (Phase
        32-B: the disk an earlier VM of the same case installed to).
        cdrom: False boots from the disk alone, with no install media
        (QEMU's -boot c and no -cdrom), as an installed machine does.
        iso: another ISO than the one under test (Phase 33: driver_check
        boots its own tiny kernel to check the driver itself).
        uefi: boot under UEFI firmware (OVMF through qemu-system-x86_64
        -machine pc, so the IDE disk is still there) instead of the BIOS.
        GRUB then has no VGA text screen: its menu is read from the serial
        port, where OVMF copies the firmware console (uefi_menu_*).
        machine: QEMU's -machine for a BIOS boot (e.g. "q35"; default: QEMU's
        own, pc)."""
        # hold_menu is for Bochs (bochs_driver._held_iso); QEMU's GRUB menu
        # countdown is reliable and the ISO is booted as it is.
        self.iso = iso or ISO
        self.case = case
        self.usb = usb
        self.ahci = ahci
        self.mem = mem
        self.disk_files = list(disk_files)
        self.disk_kind = disk
        self.disk_image = disk_image
        self.cdrom = cdrom
        self.uefi = uefi
        self.machine = machine
        self.netdev = netdev or "user,id=n0"
        self.dir = os.path.join(TEST_DIR, case, subdir) if subdir else os.path.join(TEST_DIR, case)
        if os.path.isdir(self.dir) and not keep_dir:
            shutil.rmtree(self.dir)
        os.makedirs(self.dir, exist_ok=True)
        self.serial_path = os.path.join(self.dir, "serial.log")
        self.pcap_path = os.path.join(self.dir, "net.pcap")
        self.disk_path = os.path.join(self.dir, "disk.img")
        self._sockdir = tempfile.mkdtemp(prefix="booleos-qmp-")
        self.qmp_path = os.path.join(self._sockdir, "qmp.sock")
        self.gdb = gdb
        self.gdb_path = os.path.join(self._sockdir, "gdb.sock")
        self.proc = None
        self.qmp = None
        self._qbuf = b""
        self.cursor = 0          # serial read cursor (byte offset)
        self.last_screen = None
        self.cmdline = None
        self.t_start = None
        self.timeline = []       # (seconds since start, serial line), see track()
        self._tl_off = 0

    # ── lifecycle ────────────────────────────────────────────────

    def __enter__(self):
        self.start()
        return self

    def __exit__(self, exc_type, exc, tb):
        if exc_type is not None:
            self.screen_text_safe()
            self.save_artifacts()
        self.quit()
        if exc_type is None and not os.environ.get("KEEP_ARTIFACTS"):
            # Passing case: drop the disk copy (32 MB each), keep the logs.
            try:
                os.remove(self.disk_path)
            except OSError:
                pass
        return False

    def start(self, timeout=10):
        if self.disk_kind is not None or self.disk_image:
            copy_disk(self.disk_image or make_disk_template(self.disk_kind), self.disk_path)
            self._copy_disk_files()
        for p in (self.serial_path, self.pcap_path):
            if os.path.exists(p):
                os.remove(p)
        # QEMU_FLAGS of tools/Makefile, with -display none instead of sdl and
        # the serial port in a file instead of stdio.
        media = ["-boot", "d", "-cdrom", self.iso] if self.cdrom else ["-boot", "c"]
        firmware = []
        qemu = QEMU
        if self.uefi:
            code, vars_ = find_ovmf()
            shutil.copyfile(vars_, os.path.join(self.dir, "vars.fd"))
            qemu = "qemu-system-x86_64"
            firmware = ["-machine", "pc",
                        "-drive", "if=pflash,format=raw,readonly=on,file=" + code,
                        "-drive", "if=pflash,format=raw,file=" + os.path.join(self.dir, "vars.fd")]
        if self.machine and not self.uefi:
            firmware = ["-machine", self.machine]
        args = [qemu, *firmware,
                *media,
                *self.disk_args(),
                "-m", self.mem,
                "-serial", "file:%s" % self.serial_path,
                "-no-shutdown",
                "-display", "none",
                "-qmp", "unix:%s,server,nowait" % self.qmp_path,
                "-no-reboot",
                "-netdev", self.netdev,
                "-device", "e1000,netdev=n0",
                "-object", "filter-dump,id=f0,netdev=n0,file=%s" % self.pcap_path]
        if self.usb:
            # The USB keyboard and mouse are bound to the VGA's console:
            # QMP input-send-event with device="vga0" reaches only them,
            # while send-key (no console) still reaches only the PS/2
            # keyboard. input-send-event looks consoles up by device and
            # QEMU 8.2 aborts on a text console, so the default vc monitor
            # and parallel port (the only text consoles) are turned off.
            args += ["-vga", "none", "-device", "VGA,id=vga0",
                     "-monitor", "none", "-parallel", "none",
                     *(["-device", "qemu-xhci,id=xhci_empty"] if self.usb == "two" else []),
                     "-device", "qemu-xhci,id=xhci",
                     "-device", "usb-kbd,id=ukbd,bus=xhci.0,display=vga0",
                     "-device", "usb-mouse,id=umouse,bus=xhci.0"]
        if self.gdb:
            args += ["-gdb", "unix:%s,server=on,wait=off" % self.gdb_path, "-S"]
        args += shlex.split(os.environ.get("QEMU_EXTRA", ""))
        self.cmdline = " ".join(shlex.quote(a) for a in args)
        self.t_start = time.monotonic()
        with open(os.path.join(self.dir, "cmdline.txt"), "w") as f:
            f.write(self.cmdline + "\n")
        self._stderr = open(os.path.join(self.dir, "qemu.stderr"), "wb")
        self.proc = subprocess.Popen(args, stdin=subprocess.DEVNULL,
                                     stdout=self._stderr, stderr=self._stderr)
        deadline = time.monotonic() + timeout
        while True:
            if self.proc.poll() is not None:
                raise TestFailure("QEMU exited at startup (code %d), see %s"
                                  % (self.proc.returncode, self._stderr.name))
            try:
                s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                s.settimeout(5)
                s.connect(self.qmp_path)
                self.qmp = s
                break
            except OSError:
                s.close()
                if time.monotonic() > deadline:
                    raise Timeout("QMP socket did not come up in %ss" % timeout)
                time.sleep(POLL)
        self._qmp_read()                      # greeting
        self._qmp_cmd("qmp_capabilities")

    def _copy_disk_files(self):
        """disk_files into this VM's disk copy (mtools; the template itself is
        never written)."""
        made = set()
        for host_path, name in self.disk_files:
            parts = name.split("/")
            for k in range(1, len(parts)):     # "APP.APP/I686.BAPP": make APP.APP first
                d = "/".join(parts[:k])
                if d not in made:
                    subprocess.run(["mmd", "-i", mtools_target(self.disk_path, self.disk_kind), "::/" + d],
                                   check=True, stdout=subprocess.DEVNULL)
                    made.add(d)
            subprocess.run(["mcopy", "-o", "-i", mtools_target(self.disk_path, self.disk_kind), host_path, "::/" + name],
                           check=True, stdout=subprocess.DEVNULL)

    def disk_args(self):
        if self.disk_kind is None and not self.disk_image:
            return []
        if self.ahci == "both":
            # IDE disk first (the one the kernel must pick) and a second,
            # blank disk behind an AHCI controller.
            second = os.path.join(self.dir, "disk2.img")
            shutil.copyfile(make_disk_template(), second)
            return ["-drive", "file=%s,format=raw,if=ide" % self.disk_path,
                    "-drive", "file=%s,format=raw,if=none,id=d1" % second,
                    "-device", "ich9-ahci,id=ahci",
                    "-device", "ide-hd,drive=d1,bus=ahci.0"]
        if self.ahci:
            return ["-drive", "file=%s,format=raw,if=none,id=d0" % self.disk_path,
                    "-device", "ich9-ahci,id=ahci",
                    "-device", "ide-hd,drive=d0,bus=ahci.0"]
        return ["-drive", "file=%s,format=raw,if=ide" % self.disk_path]

    def quit(self, timeout=3):
        if self.proc is None:
            return
        if self.proc.poll() is None:
            try:
                self._qmp_cmd("quit")
            except Exception:
                pass
            try:
                self.proc.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(timeout=5)
        if self.qmp:
            self.qmp.close()
            self.qmp = None
        self._stderr.close()
        shutil.rmtree(self._sockdir, ignore_errors=True)
        self.proc = None

    def save_artifacts(self):
        """serial.log, net.pcap and cmdline.txt already live in self.dir;
        this adds screen.txt (the last decoded screen)."""
        if self.last_screen is not None:
            with open(os.path.join(self.dir, "screen.txt"), "w") as f:
                f.write(self.last_screen + "\n")

    # ── QMP ─────────────────────────────────────────────────────

    def _qmp_read(self):
        while b"\n" not in self._qbuf:
            chunk = self.qmp.recv(65536)
            if not chunk:
                raise TestFailure("QMP connection closed")
            self._qbuf += chunk
        line, self._qbuf = self._qbuf.split(b"\n", 1)
        return json.loads(line)

    def _qmp_cmd(self, cmd, **arguments):
        msg = {"execute": cmd}
        if arguments:
            msg["arguments"] = arguments
        self.qmp.sendall(json.dumps(msg).encode() + b"\n")
        while True:
            r = self._qmp_read()
            if "event" in r:
                continue
            if "error" in r:
                raise TestFailure("QMP %s: %s" % (cmd, r["error"]))
            return r.get("return")

    # ── serial ──────────────────────────────────────────────────

    def serial(self):
        try:
            with open(self.serial_path, "rb") as f:
                return f.read().decode("latin-1")
        except FileNotFoundError:
            return ""

    def track(self):
        """Records the arrival time of every complete serial line not seen
        yet (resolution: the 50 ms poll of the waits, which call this).
        Saved by write_timeline(), to see where the time of a slow run went."""
        data = self.serial()
        end = data.rfind("\n", self._tl_off)
        if end < 0 or self.t_start is None:
            return
        now = time.monotonic() - self.t_start
        for line in data[self._tl_off:end].split("\n"):
            self.timeline.append((now, line.rstrip("\r")))
        self._tl_off = end + 1

    def write_timeline(self, path, since=0.0):
        self.track()
        with open(path, "w", encoding="latin-1") as f:
            prev = None
            for t, line in self.timeline:
                if t < since:
                    continue
                f.write("%8.2f %+6.2f  %s\n" % (t, 0.0 if prev is None else t - prev, line))
                prev = t

    # QEMU's run states that mean the guest will not run again by itself:
    # with -no-reboot a reset (a triple fault, or a reboot the guest asked
    # for) becomes a shutdown, and -no-shutdown keeps QEMU paused in it
    # instead of exiting. Before Phase 33 a wait on such a VM ran into its
    # timeout and failed as a Timeout; driver_check found it.
    DEAD_STATES = ("shutdown", "guest-panicked", "internal-error", "io-error")

    def _alive_check(self):
        self.track()
        if self.proc is not None and self.proc.poll() is not None:
            raise TestFailure("QEMU exited unexpectedly (code %d)" % self.proc.returncode)
        if self.qmp is not None:
            st = (self._qmp_cmd("query-status") or {}).get("status")
            if st in self.DEAD_STATES:
                raise TestFailure("QEMU stopped the guest (run state %r: with -no-reboot a "
                                  "triple fault or a reboot ends the VM)" % st)

    def wait_serial(self, regex, timeout, advance=True):
        """Wait until `regex` matches serial output after the cursor. Returns
        the match (against the whole log; m.start() is an absolute offset)."""
        pat = re.compile(regex)
        deadline = time.monotonic() + timeout
        while True:
            m = pat.search(self.serial(), self.cursor)
            if m:
                if advance:
                    self.cursor = m.end()
                return m
            self._alive_check()
            if time.monotonic() > deadline:
                raise Timeout("serial: no match for %r within %ss" % (regex, timeout))
            time.sleep(POLL)

    def wait_prompt(self, timeout=30):
        return self.wait_serial(PROMPT_RE, timeout)

    # ── screen ──────────────────────────────────────────────────

    def _pmem(self, addr, size):
        path = os.path.join(self.dir, ".pmem.bin")
        self._qmp_cmd("pmemsave", val=addr, size=size, filename=path)
        with open(path, "rb") as f:
            data = f.read()
        os.remove(path)
        return data

    def screen_raw(self):
        """The console's 80x25 cells (char, attribute pairs, 4000 bytes).

        On the framebuffer (Phase 28) the kernel draws pixels, so the cells
        come from its console_screen structure: magic "CELL", then
        on_framebuffer, then the cells (kernel/drivers/vga.c). Anywhere else
        (the GRUB menu, VGA text mode, an older kernel whose symbols are not
        the ones of the ELF under test) they are the VGA text memory at
        0xB8000. The magic tells the two apart: it is in the kernel's .data,
        so it is only there once GRUB has loaded this kernel."""
        addr = elf_symbols().get("console_screen")
        if addr:
            head = self._pmem(addr, 8)
            magic, on_fb = struct.unpack("<II", head)
            if magic == CONSOLE_SCREEN_MAGIC and on_fb == 1:
                self.screen_source = "framebuffer"
                return self._pmem(addr + 8, 4000)
        self.screen_source = "text"
        return self._pmem(0xB8000, 4000)

    def screendump(self, path):
        """The screen as QEMU shows it, as a PPM file at path (QMP screendump).
        Returns (width, height, rgb bytes)."""
        self._qmp_cmd("screendump", filename=path)
        return read_ppm(path)

    def screen_text_safe(self):
        try:
            return self.screen_text()
        except Exception:
            return None

    def screen_text(self):
        raw = self.screen_raw()
        rows = []
        for r in range(25):
            row = raw[r * 160:(r + 1) * 160:2]
            rows.append("".join(chr(b) if 32 <= b < 127 else " " for b in row).rstrip())
        self.last_screen = "\n".join(rows)
        return self.last_screen

    # ── state dump (for slow or hung runs) ───────────────────────

    def hmp(self, command):
        return self._qmp_cmd("human-monitor-command", **{"command-line": command})

    def read_u32(self, addr, signed=False):
        path = os.path.join(self.dir, ".mem.bin")
        self._qmp_cmd("pmemsave", val=addr, size=4, filename=path)
        with open(path, "rb") as f:
            data = f.read()
        os.remove(path)
        return struct.unpack("<i" if signed else "<I", data)[0]

    def dump_state(self, out_dir):
        """Writes state.txt to out_dir with the VM as it is now: HMP `info
        status`, `info registers`, `info pic`, the timer tick count, the ATA
        wait globals and the process table (read from guest memory with the
        symbol addresses of the ELF under test). Best effort: a part that
        cannot be read is reported as such, never raises."""
        os.makedirs(out_dir, exist_ok=True)
        parts = []
        for cmd in ("info status", "info registers", "info pic"):
            try:
                parts.append("== %s\n%s" % (cmd, self.hmp(cmd).rstrip()))
            except Exception as e:  # noqa: BLE001
                parts.append("== %s\n(failed: %s)" % (cmd, e))
        try:
            parts.append("== kernel state\n" + "\n".join(self._kernel_state()))
        except Exception as e:  # noqa: BLE001
            parts.append("== kernel state\n(failed: %s)" % e)
        with open(os.path.join(out_dir, "state.txt"), "w") as f:
            f.write("\n\n".join(parts) + "\n")

    def _kernel_state(self):
        syms = elf_symbols()
        lines = []
        for name, signed in (("ticks", False), ("g_ata_busy", True), ("g_irq_fired", True),
                             ("g_irq_waiter", False), ("g_gate_waiter_count", False)):
            if name in syms:
                v = self.read_u32(syms[name], signed)
                lines.append("%s = %s" % (name, ("0x%08x" % v) if name == "g_irq_waiter" else v))
        if "process_table" not in syms:
            lines.append("process_table: symbol not found")
            return lines
        pmax, name_max = process_h_sizes()
        # process_t (kernel/process.h): pid, name[NAME_MAX], then 19 32-bit
        # fields: state entry arg esp stack stack_size cr3 user_stack
        # user_esp wake_tick ticks_run runs cwd_cluster stdin_redirect
        # stdout_redirect kbuf[0] kbuf[1] reserved_by waiting_for_pid.
        # Update here if the struct changes (0.27.0 found this still at the
        # 16 fields of before kbuf/reserved_by, which misread every slot > 0).
        size = 4 + name_max + 19 * 4
        path = os.path.join(self.dir, ".ptab.bin")
        self._qmp_cmd("pmemsave", val=syms["process_table"], size=size * pmax, filename=path)
        with open(path, "rb") as f:
            tab = f.read()
        os.remove(path)
        states = ["UNUSED", "READY", "RUNNING", "SLEEPING", "BLOCKED", "ZOMBIE"]
        base = syms["process_table"]
        for i in range(pmax):
            e = tab[i * size:(i + 1) * size]
            pid = struct.unpack("<I", e[:4])[0]
            name = e[4:4 + name_max].split(b"\0")[0].decode("latin-1")
            f = struct.unpack("<19I", e[4 + name_max:])
            if f[0] == 0:
                continue
            st = states[f[0]] if f[0] < len(states) else str(f[0])
            lines.append("slot %2d @0x%08x pid %-3d %-10s %-8s esp=0x%08x wake_tick=%d "
                         "ticks_run=%d runs=%d waiting_for=%d"
                         % (i, base + i * size, pid, name, st, f[3], f[9], f[10], f[11], f[18]))
        return lines

    def red_cells(self):
        """Cells with a red background (the crash handler paints its banner
        white-on-red, arch/x86/idt.c)."""
        raw = self.screen_raw()
        return sum(1 for i in range(1, 4000, 2) if (raw[i] >> 4) & 0x7 == 4)

    def wait_screen(self, regex, timeout):
        pat = re.compile(regex)
        deadline = time.monotonic() + timeout
        while True:
            m = pat.search(self.screen_text())
            if m:
                return m
            self._alive_check()
            if time.monotonic() > deadline:
                raise Timeout("screen: no match for %r within %ss" % (regex, timeout))
            time.sleep(POLL)

    # ── keyboard ────────────────────────────────────────────────

    def press(self, *keys, hold_ms=20, device=None):
        """One chord of QMP qcodes, e.g. press("ctrl", "c"). With device (a
        QOM id such as "ukbd"), the keys go to that input device only, as
        separate down and up events with hold_ms between them."""
        if device is None:
            self._qmp_cmd("send-key", keys=[{"type": "qcode", "data": k} for k in keys],
                          **{"hold-time": hold_ms})
            return
        self.key_events(device, keys, True)
        time.sleep(hold_ms / 1000.0)
        self.key_events(device, list(reversed(keys)), False)
        # the USB keyboard reports at its polling interval: give it time to
        # see the release before the next chord
        time.sleep(0.03)

    def key_events(self, device, keys, down):
        self._qmp_cmd("input-send-event", device=device, events=[
            {"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": k}}}
            for k in keys])

    def mouse_move(self, dx, dy):
        # usb-mouse has no display property in QEMU 8.2, so mouse events are
        # sent unbound; QEMU gives them to the most recently activated
        # pointer, which is the USB mouse once the guest has set it up.
        self._qmp_cmd("input-send-event", events=[
            {"type": "rel", "data": {"axis": "x", "value": dx}},
            {"type": "rel", "data": {"axis": "y", "value": dy}}])

    def mouse_button(self, button, down):
        self._qmp_cmd("input-send-event", events=[
            {"type": "btn", "data": {"down": down, "button": button}}])

    def type_text(self, text, device=None):
        for ch in text:
            if ch not in _KEYS:
                raise ValueError("type_text: no qcode for %r" % ch)
            shift, q = _KEYS[ch]
            self.press(*(["shift", q] if shift else [q]), device=device)

    def type_line(self, text, echo_timeout=10, device=None):
        """Type `text`, wait for the shell to echo it back (backpressure: the
        keyboard buffer is never flooded), then press Enter."""
        self.type_text(text, device=device)
        if text:
            self.wait_serial(re.escape(text), echo_timeout)
        self.press("ret", device=device)

    def command(self, text, timeout=30):
        """Type a shell command and wait for the next prompt. Returns the
        serial output between the echoed command and that prompt."""
        self.type_line(text)
        start = self.cursor
        m = self.wait_prompt(timeout)
        return self.serial()[start:m.start()]

    def command_on(self, device, text, timeout=30):
        """command(), typed on the keyboard bound to `device` (USB)."""
        self.type_line(text, device=device)
        start = self.cursor
        m = self.wait_prompt(timeout)
        return self.serial()[start:m.start()]


    def gdb_stub(self, timeout=10):
        """A GdbStub on this VM's gdb socket (Vm(gdb=True) only)."""
        if not self.gdb:
            raise TestFailure("gdb_stub() needs Vm(gdb=True)")
        return GdbStub(self.gdb_path, timeout)


class GdbStub:
    """The few packets of the gdb remote protocol a case needs, so the tests
    need no gdb: a hardware breakpoint, continue, wait for the stop, detach.
    Packets are $<data>#<two hex digits of the byte sum>, each one acked
    with '+' (docs/testing.md, "Stopping the kernel at a symbol")."""

    def __init__(self, path, timeout=10):
        deadline = time.monotonic() + timeout
        while True:
            s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            try:
                s.connect(path)
                break
            except OSError:
                s.close()
                if time.monotonic() > deadline:
                    raise Timeout("gdb socket did not come up in %ss" % timeout)
                time.sleep(POLL)
        self.sock = s
        self.buf = b""

    def _send(self, data):
        pkt = "$%s#%02x" % (data, sum(data.encode()) & 0xFF)
        self.sock.sendall(pkt.encode())

    def _packet(self, timeout):
        """The next packet's data (acks skipped), acked."""
        self.sock.settimeout(timeout)
        while True:
            start = self.buf.find(b"$")
            if start >= 0:
                end = self.buf.find(b"#", start)
                if end >= 0 and len(self.buf) >= end + 3:
                    data = self.buf[start + 1:end].decode("latin-1")
                    self.buf = self.buf[end + 3:]
                    self.sock.sendall(b"+")
                    return data
            try:
                chunk = self.sock.recv(4096)
            except socket.timeout:
                raise Timeout("gdb stub: no reply within %ss" % timeout)
            if not chunk:
                raise TestFailure("gdb stub closed the connection")
            self.buf += chunk

    def cmd(self, data, timeout=5):
        self._send(data)
        return self._packet(timeout)

    def hbreak(self, addr):
        r = self.cmd("Z1,%x,1" % addr)
        if r != "OK":
            raise TestFailure("gdb stub refused a hardware breakpoint at %#x: %r" % (addr, r))

    def pc(self):
        """EIP of the stopped CPU (register 8 of the i386 target). QEMU 7.2
        (the one on CI) answers the single-register read "p" with an empty
        packet, meaning unsupported: EIP is then read from the "g" dump of
        all registers, where it is the ninth 32-bit word."""
        r = self.cmd("p8")
        if r == "":
            r = self.regs()[64:72]
        try:
            return int.from_bytes(bytes.fromhex(r), "little")
        except ValueError:
            raise TestFailure("gdb stub: no EIP in %r" % r)

    def regs(self):
        """All registers, as the stub's hex string ('g'), for set_regs()."""
        return self.cmd("g")

    def set_regs(self, hexregs):
        r = self.cmd("G" + hexregs)
        if r != "OK":
            raise TestFailure("gdb stub refused the registers: %r" % r)

    def read_mem(self, addr, size):
        r = self.cmd("m%x,%x" % (addr, size))
        try:
            return bytes.fromhex(r)
        except ValueError:
            raise TestFailure("gdb stub: cannot read %d bytes at %#x: %r" % (size, addr, r))

    def write_mem(self, addr, data):
        r = self.cmd("M%x,%x:%s" % (addr, len(data), data.hex()))
        if r != "OK":
            raise TestFailure("gdb stub: cannot write %d bytes at %#x: %r" % (len(data), addr, r))

    def delete_hbreak(self, addr):
        self.cmd("z1,%x,1" % addr)

    def cont(self):
        """Let the CPU run; wait_stop() reads the stop reply."""
        self._send("c")

    def step_over(self, addr):
        """Move the CPU one instruction past the hardware breakpoint at addr
        and put the breakpoint back, the way gdb resumes from one. A plain
        cont from the breakpoint's own address stops there again at once on
        some QEMU versions (7.2, the one on CI), so the CPU never moves."""
        self.delete_hbreak(addr)
        self._send("s")
        self.wait_stop(10)
        self.hbreak(addr)

    def wait_stop(self, timeout):
        r = self._packet(timeout)
        if not r.startswith(("T", "S")):
            raise TestFailure("gdb stub: unexpected stop reply %r" % r)
        return r

    def detach(self):
        """Removes nothing by itself: delete the breakpoints first. The CPU
        runs on."""
        self._send("D")
        try:
            self._packet(5)
        finally:
            self.sock.close()


OVMF_CODE_CANDIDATES = [
    "/usr/share/OVMF/OVMF_CODE.fd", "/usr/share/OVMF/OVMF_CODE_4M.fd",
    "/usr/share/edk2/ovmf/OVMF_CODE.fd", "/usr/share/edk2/x64/OVMF_CODE.fd",
    "/usr/share/qemu/OVMF_CODE.fd",
]


def find_ovmf():
    """(code, vars) paths of the OVMF UEFI firmware (Debian/Ubuntu package
    ovmf, Fedora edk2-ovmf, Arch edk2-ovmf)."""
    for code in OVMF_CODE_CANDIDATES:
        vars_ = code.replace("OVMF_CODE", "OVMF_VARS")
        if os.path.exists(code) and os.path.exists(vars_):
            return code, vars_
    raise TestFailure("no OVMF firmware found (install ovmf / edk2-ovmf); tried %s"
                      % ", ".join(OVMF_CODE_CANDIDATES))


# GRUB under UEFI draws its menu on the firmware console, which OVMF copies
# to the serial port as ANSI: the highlighted entry is written black on
# white (ESC[30m ESC[47m), at column 3 of its row. A firmware with a wider
# console (Fedora's OVMF) pads the numbers to three digits.
_UEFI_HIGHLIGHT_RE = re.compile(r"\x1b\[30m\x1b\[47m\x1b\[\d+;0*3H\*?([^\x1b]+)")


def uefi_menu_highlight(vm):
    """The title of the GRUB entry highlighted last, read off the serial."""
    hits = _UEFI_HIGHLIGHT_RE.findall(vm.serial())
    return hits[-1].strip() if hits else None


def uefi_grub_boot(vm, title_regex, timeout=60):
    """grub_boot for a VM made with uefi=True: wait for the menu on serial,
    walk down until the highlighted title matches title_regex (each step is
    checked on serial before the next key, so a lost key fails here instead
    of booting the wrong entry), then Enter. Returns the title."""
    vm.wait_serial(r"The highlighted entry will be executed automatically", timeout,
                   advance=False)
    seen = []
    for _ in range(12):
        deadline = time.monotonic() + 10
        title = uefi_menu_highlight(vm)
        while title is None and time.monotonic() < deadline:
            time.sleep(POLL)
            title = uefi_menu_highlight(vm)
        if title and re.search(title_regex, title):
            vm.press("ret")
            return title
        if title in seen:
            break                      # wrapped or stuck at the bottom
        seen.append(title)
        n = len(_UEFI_HIGHLIGHT_RE.findall(vm.serial()))
        vm.press("down")
        deadline = time.monotonic() + 10
        while len(_UEFI_HIGHLIGHT_RE.findall(vm.serial())) == n:
            if time.monotonic() > deadline:
                raise Timeout("UEFI GRUB menu did not move after a Down key")
            time.sleep(POLL)
    raise TestFailure("no UEFI GRUB entry matches %r; saw %r" % (title_regex, seen))


def Vm(case, **kw):
    """A VM on the hypervisor that BOOLEOS_TEST_DRIVER names (Phase 33): a
    QemuVm by default, a bochs_driver.BochsVm with "bochs". Both have the
    same interface (start, quit, serial and its waits, screen_text, press and
    the typing helpers on top of it); a need that a driver cannot meet raises
    Skip, at construction (Vm(ahci=True) on Bochs) or at the call (vm.hmp()
    on Bochs)."""
    if DRIVER == "qemu":
        return QemuVm(case, **kw)
    if DRIVER == "bochs":
        import bochs_driver
        return bochs_driver.BochsVm(case, **kw)
    if DRIVER == "virtualbox":
        # Phase 33 planned VirtualBox too. VirtualBox 7 runs only with VT-x
        # or AMD-V, and the hosts the suite runs on so far (CI, the cloud
        # sessions) have neither, so there is no driver yet: every case
        # reports SKIP with this reason. docs/TODO.md.
        raise Skip("no VirtualBox driver yet (VirtualBox needs VT-x or AMD-V, "
                   "which the test hosts lack)")
    raise TestFailure("unknown BOOLEOS_TEST_DRIVER %r (have: qemu, bochs, virtualbox)"
                      % DRIVER)


NO_DISK_MSG = "ATA probe reported no disk"


def grub_titles(vm, timeout=30):
    """The GRUB menu's entry titles, top to bottom, read off the screen.
    The menu differs between builds (GUI debug is only in nightly builds,
    the previous release only with a snapshot), so a case finds an entry by
    its title, never by a fixed position."""
    # GRUB draws the countdown line last, after every entry and the help
    # text: the screen can be read in the middle of the drawing (an entry cut
    # at "(previous rel" was seen), so wait for the countdown. It is there
    # until the first key, and this is called before any key.
    if vm.driver == "bochs":
        # Bochs reads the CD slowly on a loaded CI runner: the menu has
        # taken more than 30 s to appear there.
        return _held_grub_titles(vm, timeout * 3)
    vm.wait_screen(r"BooleOS \(Safe Mode\)[\s\S]*executed automatically in", timeout)
    return _titles(vm.last_screen)


def _titles(screen):
    titles = []
    for line in screen.splitlines():
        m = re.match(r"^\s*\*?(BooleOS\b.*?)\s*$", line)
        if m:
            titles.append(m.group(1))
    return titles


def _held_grub_titles(vm, timeout):
    """grub_titles on Bochs, whose VM was made with hold_menu=True: the menu
    waits for a key and shows no countdown, so the list counts as complete
    when two reads of the screen agree."""
    deadline = time.monotonic() + timeout
    last = []
    while True:
        titles = _titles(vm.screen_text())
        if titles and titles == last and any("(Safe Mode)" in t for t in titles):
            return titles
        last = titles
        if time.monotonic() > deadline:
            raise Timeout("GRUB menu did not appear within %ss" % timeout)
        time.sleep(0.3)


def grub_boot(vm, title_regex, timeout=30):
    """Boot the first GRUB entry whose title matches title_regex. The first
    key stops GRUB's 3 s countdown. Returns the entry's index."""
    titles = grub_titles(vm, timeout)
    for i, t in enumerate(titles):
        if re.search(title_regex, t):
            for _ in range(i):
                vm.press("down")
            vm.press("ret")
            return i
    raise TestFailure("no GRUB entry matches %r; the menu has %r" % (title_regex, titles))


RASTER_AT_BOOT_RE = r"raster: entries \d+"


def boot_to_shell(vm, timeout=60, require_disk=True):
    """Wait for the shell prompt. The default GRUB entry boots into Raster
    (the shell opens it before its first prompt, Phase 28): Esc leaves it.
    With require_disk, a boot where the ATA
    probe found no disk fails with a reason that names it (the "no disk"
    boot_flake measures; fixed in 0.24.2), instead of failing later on a
    file test with a confusing message."""
    vm.wait_serial(r"Shell started!", timeout)
    m = vm.wait_serial(PROMPT_RE + "|" + RASTER_AT_BOOT_RE, 15)
    if m.group(0).startswith("raster"):
        vm.press("esc")
        vm.wait_serial(r"raster: done", 10)
        vm.wait_prompt(10)
    if require_disk and not re.search(r"\[FAT(16|32)\] Initializing\.\.\. OK", vm.serial()):
        raise NoDisk("boot: %s; FAT16 not mounted (see boot_flake)" % NO_DISK_MSG)


class NoDisk(TestFailure):
    pass


def booted_vm(ctx, attempts=1, **kw):
    """Start a VM and boot it to the shell with the disk mounted. A boot where
    the ATA probe found no disk (boot_flake measures that) is retried, up to
    `attempts` boots (1 by default: no retry, since 0.24.2 it is a failure),
    and every retry is reported with ctx.note(). Returns a started Vm; the caller
    must use it as a context manager: `with booted_vm(ctx) as vm:`."""
    for n in range(1, attempts + 1):
        vm = Vm(ctx.name, **kw)
        vm.start()
        try:
            boot_to_shell(vm)
            return _Booted(vm)
        except NoDisk:
            vm.quit()
            ctx.note("boot %d: ATA probe found no disk (known, docs/TODO.md), rebooting" % n)
            if n == attempts:
                raise
        except BaseException:
            vm.screen_text_safe()
            vm.save_artifacts()
            vm.quit()
            raise


class _Booted:
    """Context manager around an already started and booted Vm."""

    def __init__(self, vm):
        self.vm = vm

    def __enter__(self):
        return self.vm

    def __exit__(self, *exc):
        return self.vm.__exit__(*exc)
