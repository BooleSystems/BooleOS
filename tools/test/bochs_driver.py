# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Bochs driver for the BooleOS test harness (Phase 33, host tool, stdlib only).

QEMU hides some bugs (its IDE, timer and e1000 models are forgiving), so the
same cases also run on Bochs: BOOLEOS_TEST_DRIVER=bochs (make test-bochs).
BochsVm has the interface of the QEMU Vm (qemu_driver.QemuVm), so a case does
not know which one it got:

- start / quit: Bochs with a generated bochsrc, SeaBIOS (Bochs' own
  BIOS-bochs-latest triple-faults in its 32-bit init on the Bochs 2.7 of
  Ubuntu 24.04; QEMU uses SeaBIOS too), the disk on the first IDE channel
  and the ISO on the second, like QEMU's -drive if=ide and -cdrom.
- serial: COM1 to serial.log, as on QEMU (Bochs flushes it per byte).
- screen: the VGA has no VBE (BOCHS_VGA_EXT), so every boot is in VGA text
  mode, and `xp` cannot see the VGA's memory: the cells are read back from
  the RFB display's pixels, each 9x16 cell matched against the VGA BIOS's
  own 8x16 font (the font Bochs draws with), its two colors giving the
  attribute. With BOCHS_VGA_EXT=vbe the kernel draws on a framebuffer, and
  the cells are its console_screen array, read from guest memory through
  Bochs' debugger (SIGINT stops the guest at the debugger prompt, `xp`
  reads physical memory, `c` goes on).
- the VGA is the PCI one (pcivga): SeaBIOS runs a VGA BIOS only from a
  PCI card's ROM, so with the ISA VGA the screen stayed blank.
- keys: Bochs' RFB (VNC) display. The driver is the VNC client and sends
  RFB KeyEvents; Bochs turns them into PS/2 scancodes. A QEMU qcode maps to
  an X11 keysym (_KEYSYMS).
- crashes: reset_on_triple_fault=0 makes a triple fault a Bochs panic, which
  ends Bochs (QEMU's -no-reboot); _alive_check() then fails the case.

What Bochs cannot do here raises Skip, so the case is reported SKIP on Bochs,
never PASS: an AHCI controller (Bochs has none), the USB keyboard and mouse
bound to a console (QMP), frame injection and capture (QEMU's dgram netdev and
filter-dump), the gdb stub (a separate Bochs build), QMP itself, screendump.
"""

import contextlib
import fcntl
import os
import re
import shutil
import signal
import socket
import struct
import subprocess
import tempfile
import threading
import time

import qemu_driver
from qemu_driver import (QemuVm, Skip, TestFailure, Timeout, POLL,
                         copy_disk, make_disk_template)

BOCHS = os.environ.get("BOCHS", "bochs")
# SeaBIOS from Ubuntu's seabios package (a QEMU dependency, so already on
# every host that runs the suite) and Bochs' own VGA BIOS, the one made for
# its VBE extension (GRUB's framebuffer mode needs VBE).
BOCHS_BIOS = os.environ.get("BOCHS_BIOS", "/usr/share/seabios/bios.bin")
BOCHS_VGABIOS = os.environ.get("BOCHS_VGABIOS", "/usr/share/bochs/VGABIOS-lgpl-latest")
# The VGA without Bochs' VBE extension, so GRUB finds no graphics mode and
# every entry boots on the VGA text console. With VBE, GRUB sets the
# kernel's 1024x768x32 framebuffer, which Bochs' RFB display cannot draw
# (it draws 8 bpp at most): its panic "32 bpp graphics mode not supported
# yet" is only a report, but it goes on with a screen buffer of the wrong
# size and Bochs then dies (std::bad_alloc or a segfault) once keys and
# screen updates come in. The framebuffer is tested on QEMU; on Bochs the
# no-VBE path is itself worth testing (a PC whose VGA has no VBE mode).
# BOCHS_VGA_EXT=vbe brings VBE back, to look at it by hand.
BOCHS_VGA_EXT = os.environ.get("BOCHS_VGA_EXT", "none")
# Emulated instructions per second: how Bochs turns instructions into guest
# time.
BOCHS_IPS = int(os.environ.get("BOCHS_IPS", "50000000"))
# Bochs' clock sync. "slowdown": guest time never runs ahead of the host's
# clock, and falls behind it when the host cannot emulate fast enough. With
# "realtime" a loaded host (a CI runner) kept the guest's clock at wall
# speed while Bochs drew the screen far less often, so GRUB's 3 s countdown
# ran out before the harness saw the menu (safemode failed on CI, and
# locally on a loaded host). With "slowdown" the countdown and the screen
# updates slow down together, but time already lost is still caught up, so
# the harness also stops the countdown (qemu_driver._held_grub_titles). Timeouts in the harness are wall time and
# stay as they are.
BOCHS_CLOCK_SYNC = os.environ.get("BOCHS_CLOCK_SYNC", "slowdown")

PROMPT = re.compile(rb"<bochs:\d+> ")

# Bochs' RFB display: a 32-pixel button bar above the guest's screen, 8-bit
# pixels as BGR233 (red in bits 0-2, green 3-5, blue 6-7).
RFB_TOP = 32
CELL_W, CELL_H = 9, 16
# The 16 colors of the VGA text palette, 0-255 per channel.
VGA_RGB = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0),
           (170, 0, 170), (170, 85, 0), (170, 170, 170), (85, 85, 85),
           (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85),
           (255, 85, 255), (255, 255, 85), (255, 255, 255)]


def _rgb233(v):
    return ((v & 7) * 255 // 7, ((v >> 3) & 7) * 255 // 7, ((v >> 6) & 3) * 255 // 3)


def _vga_color(v):
    """Index of the VGA palette color nearest to the BGR233 pixel v."""
    r, g, b = _rgb233(v)
    return min(range(16), key=lambda i: (VGA_RGB[i][0] - r) ** 2
               + (VGA_RGB[i][1] - g) ** 2 + (VGA_RGB[i][2] - b) ** 2)


_FONT = None


def vga_font():
    """{glyph rows (16 bytes): code} and {first 14 rows: code} from the 8x16
    font of BOCHS_VGABIOS, found by its glyph 1 (the smiley). Where codes
    share a glyph, the printable ASCII one wins."""
    global _FONT
    if _FONT is None:
        with open(BOCHS_VGABIOS, "rb") as f:
            rom = f.read()
        smiley = bytes.fromhex("00007e81a58181bd9981817e00000000")
        at = rom.find(smiley)
        if at < 16:
            raise TestFailure("no 8x16 font found in %s" % BOCHS_VGABIOS)
        base = at - 16
        full, top = {}, {}
        order = list(range(32, 127)) + [c for c in range(256) if not 32 <= c < 127]
        for c in order:
            g = rom[base + c * 16:base + c * 16 + 16]
            full.setdefault(g, c)
            top.setdefault(g[:14], c)
        _FONT = (full, top)
    return _FONT

# QEMU qcode -> X11 keysym (the RFB KeyEvent's key). Letters and digits are
# their lowercase ASCII code; the shifted forms come from a separate "shift".
_KEYSYMS = {"spc": 0x20, "ret": 0xFF0D, "tab": 0xFF09, "esc": 0xFF1B,
            "backspace": 0xFF08, "delete": 0xFFFF, "insert": 0xFF63,
            "home": 0xFF50, "end": 0xFF57, "pgup": 0xFF55, "pgdn": 0xFF56,
            "left": 0xFF51, "up": 0xFF52, "right": 0xFF53, "down": 0xFF54,
            "shift": 0xFFE1, "shift_r": 0xFFE2, "ctrl": 0xFFE3, "ctrl_r": 0xFFE4,
            "alt": 0xFFE9, "alt_r": 0xFFEA, "meta_l": 0xFFEB, "meta_r": 0xFFEC,
            "caps_lock": 0xFFE5,
            "dot": ord("."), "slash": ord("/"), "minus": ord("-"), "equal": ord("="),
            "comma": ord(","), "semicolon": ord(";"), "apostrophe": ord("'"),
            "backslash": ord("\\"), "bracket_left": ord("["), "bracket_right": ord("]"),
            "grave_accent": ord("`")}
for _c in "abcdefghijklmnopqrstuvwxyz0123456789":
    _KEYSYMS[_c] = ord(_c)
for _n in range(1, 13):
    _KEYSYMS["f%d" % _n] = 0xFFBE + _n - 1


def available():
    """(True, "") when Bochs and its BIOS files are here, else (False, why)."""
    if not shutil.which(BOCHS):
        return False, "%s not found (apt install bochs bochsbios vgabios bochs-x)" % BOCHS
    for f in (BOCHS_BIOS, BOCHS_VGABIOS):
        if not os.path.exists(f):
            return False, "%s not found" % f
    return True, ""


def _held_iso(iso, directory):
    """A copy of `iso` whose GRUB menu waits for a key instead of counting
    down. On Bochs the 3 s countdown cannot be relied on: with clock sync
    "slowdown", guest time that fell behind is caught up at full speed, so
    the whole countdown can pass between two looks at the screen, and keys
    sent early do not reach GRUB. Only the timeout line changes; QEMU's run
    of the same cases uses the ISO as it is."""
    # The bytes are changed in a copy, at the same length (one blank line
    # goes): xorriso cannot rewrite this hybrid BIOS+UEFI image.
    old = b"set timeout=3\nset default=0\n\n"
    new = b"set timeout=-1\nset default=0\n"
    with open(iso, "rb") as f:
        data = f.read()
    # The ISO also carries the installer's grub.cfg (in the ramfs) with the
    # same lines; changing those too does not matter to the menu cases.
    if old not in data:
        raise TestFailure("no %r in %s" % (old, iso))
    out = os.path.join(directory, "held.iso")
    with open(out, "wb") as f:
        f.write(data.replace(old, new))
    return out


@contextlib.contextmanager
def _rfb_port_lock():
    """Held from the start of Bochs until its RFB display listens: one Bochs
    at a time, across threads and harness processes. Bochs 2.7 takes the
    first of ports 5900-5949 it can bind, with SO_REUSEADDR, which on Linux
    lets two of them bind the same port while neither listens yet. The
    loser's listen() then fails, its socket stays bound, every later bind()
    fails on it, and Bochs panics with "RFB could not bind any port" (and
    may segfault while quitting): 4 of 100 boots of `stability`."""
    path = os.path.join(tempfile.gettempdir(), "booleos-bochs-rfb-%d.lock" % os.getuid())
    with open(path, "w") as f:
        fcntl.flock(f, fcntl.LOCK_EX)
        yield


class BochsVm(QemuVm):
    """A Vm on Bochs. Takes QemuVm's arguments; the ones Bochs cannot honour
    raise Skip at construction, before anything starts."""

    driver = "bochs"

    def __init__(self, case, subdir=None, keep_dir=False, netdev=None, ahci=False, usb=False,
                 disk_files=(), mem="256M", gdb=False, disk="fat16", cdrom=True,
                 disk_image=None, iso=None, framebuffer=False, hold_menu=False):
        if framebuffer and BOCHS_VGA_EXT != "vbe":
            raise Skip("no framebuffer: Bochs runs without VBE, since its RFB display "
                       "cannot draw 32 bpp (BOCHS_VGA_EXT)")
        if ahci == "prefer":
            ahci = False                 # the disk goes on IDE, see QemuVm
        if ahci:
            raise Skip("Bochs has no AHCI (SATA) controller")
        if usb:
            raise Skip("the USB keyboard and mouse are injected through QEMU's QMP")
        if netdev is not None:
            raise Skip("frame injection and capture need QEMU's dgram netdev and filter-dump")
        if gdb:
            raise Skip("Bochs' gdb stub is a separate build of Bochs")
        super().__init__(case, subdir=subdir, keep_dir=keep_dir, disk_files=disk_files,
                         mem=mem, disk=disk, cdrom=cdrom, disk_image=disk_image, iso=iso)
        self.hold_menu = hold_menu
        self.bochsrc_path = os.path.join(self.dir, "bochsrc")
        self.pcap_path = None            # no filter-dump: nothing records the wire
        self.log_path = os.path.join(self.dir, "bochs.log")
        self._out = bytearray()          # Bochs' stdout: the debugger's console
        self._out_lock = threading.Lock()
        self._rfb = None
        self._running = False            # True between `c` and the next prompt
        self._resumed_at = 0             # console offset of the last `c`

    # ── lifecycle ────────────────────────────────────────────────

    def _megs(self):
        m = re.fullmatch(r"(\d+)([MG]?)", self.mem)
        if not m:
            raise TestFailure("Bochs driver: cannot read mem=%r" % self.mem)
        return int(m.group(1)) * (1024 if m.group(2) == "G" else 1)

    def bochsrc(self):
        lines = [
            "megs: %d" % self._megs(),
            "romimage: file=%s" % BOCHS_BIOS,
            "vgaromimage: file=%s" % BOCHS_VGABIOS,
            # SeaBIOS (see BOCHS_BIOS) runs a VGA BIOS only from a PCI
            # card's ROM, so the VGA must be the PCI one: with Bochs' ISA
            # VGA nothing sets up text mode and the screen stays blank.
            "pci: enabled=1, chipset=i440fx, slot1=pcivga, slot2=e1000",
            "vga: extension=%s" % BOCHS_VGA_EXT,
            "ata0-master: type=disk, path=%s, mode=flat" % self.disk_path,
        ]
        if self.cdrom:
            lines += ["ata1-master: type=cdrom, path=%s, status=inserted" % self.iso, "boot: cdrom"]
        else:
            lines += ["boot: disk"]
        lines += [
            "com1: enabled=1, mode=file, dev=%s" % self.serial_path,
            # The RFB display is how keys get in; timeout=0: do not wait
            # for a viewer before running.
            'display_library: rfb, options="timeout=0"',
            "log: %s" % self.log_path,
            # Bochs' RFB display cannot draw a 32 bpp mode: with
            # BOCHS_VGA_EXT=vbe it reports that as a panic and goes on (see
            # BOCHS_VGA_EXT). Only that one module's panic is a report.
            "panic: action=fatal, rfb=report",
            "error: action=report",
            "info: action=report",
            "debug: action=ignore",
            "cpu: count=1, ips=%d, reset_on_triple_fault=0" % BOCHS_IPS,
            "clock: sync=%s, time0=local" % BOCHS_CLOCK_SYNC,
            "speaker: enabled=0",
            # Without this Bochs 2.7 starts its ALSA mixer thread even with
            # the speaker off, and on a host with no sound card that thread
            # can abort Bochs with "buffer overflow detected".
            "sound: waveoutdrv=dummy, waveindrv=dummy, midioutdrv=dummy",
            # Same NIC and MAC as QEMU's default, with Bochs' user-mode
            # network (its slirp gives the same 10.0.2.x addresses).
            "e1000: enabled=1, mac=52:54:00:12:34:56, ethmod=slirp",
        ]
        return "\n".join(lines) + "\n"

    def start(self, timeout=30):
        ok, why = available()
        if not ok:
            raise Skip(why)
        copy_disk(self.disk_image or make_disk_template(self.disk_kind), self.disk_path)
        self._copy_disk_files()
        for p in (self.serial_path, self.log_path):
            if os.path.exists(p):
                os.remove(p)
        if self.hold_menu and self.cdrom:
            self.iso = _held_iso(self.iso, self.dir)
        with open(self.bochsrc_path, "w") as f:
            f.write(self.bochsrc())
        args = [BOCHS, "-q", "-f", self.bochsrc_path]
        self.cmdline = " ".join(args)
        with open(os.path.join(self.dir, "cmdline.txt"), "w") as f:
            f.write(self.cmdline + "\n" + self.bochsrc())
        self._console = open(os.path.join(self.dir, "bochs.console"), "wb")
        with _rfb_port_lock():
            self.t_start = time.monotonic()
            self.proc = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                         stderr=subprocess.STDOUT, cwd=self.dir)
            threading.Thread(target=self._read_console, daemon=True).start()
            # This Bochs has its debugger built in: it stops before the first
            # instruction and waits for a command.
            self._wait_prompt(0, timeout)
            self._resume()
            # A slow CI runner has taken more than 30 s to open the display.
            port = self._wait_rfb_port(max(timeout, 90))
        self._connect_rfb(port)

    def _read_console(self):
        while True:
            try:
                chunk = self.proc.stdout.read1(65536)
            except (OSError, ValueError):
                break
            if not chunk:
                break
            with self._out_lock:
                self._out.extend(chunk)
            try:
                self._console.write(chunk)
                self._console.flush()
            except (OSError, ValueError):
                pass

    def _death_tail(self, lines=12):
        """The last lines of bochs.log and of Bochs' console, for a failure
        message: on CI the artifacts are not always at hand, the log is."""
        parts = []
        try:
            with open(self.log_path, "rb") as f:
                log = f.read().decode("latin-1").splitlines()
            parts.append("bochs.log tail:\n  " + "\n  ".join(log[-lines:]))
        except OSError:
            parts.append("no bochs.log")
        with self._out_lock:
            out = bytes(self._out).decode("latin-1").splitlines()
        if out:
            parts.append("console tail:\n  " + "\n  ".join(out[-lines:]))
        return "\n" + "\n".join(parts)

    def _wait_prompt(self, start, timeout):
        """Offset just past the first debugger prompt after `start`."""
        deadline = time.monotonic() + timeout
        while True:
            with self._out_lock:
                m = PROMPT.search(bytes(self._out[start:]))
            if m:
                return start + m.end()
            if self.proc.poll() is not None:
                raise TestFailure("Bochs exited (code %d) before its debugger prompt, see %s%s"
                                  % (self.proc.returncode, self.log_path, self._death_tail()))
            if time.monotonic() > deadline:
                raise Timeout("Bochs debugger prompt did not come within %ss" % timeout)
            time.sleep(0.01)

    def _resume(self):
        """`c` at the debugger prompt. Bochs reads the prompt with readline,
        which takes a SIGINT as "drop the line being read": a SIGINT that
        lands before readline has taken the `c` loses the `c`, and the guest
        stays stopped at a prompt that never shows again. So this waits for
        readline's echo of the `c` (it echoes what it reads), then gives the
        command 50 ms to leave readline before a later _stop() may signal."""
        with self._out_lock:
            mark = len(self._out)
        self._send("c")
        deadline = time.monotonic() + 10
        while True:
            with self._out_lock:
                echoed = b"c" in self._out[mark:]
            if echoed:
                break
            if self.proc.poll() is not None or time.monotonic() > deadline:
                raise TestFailure("Bochs did not take the debugger's `c`, see bochs.console")
            time.sleep(0.005)
        time.sleep(0.05)
        with self._out_lock:
            self._resumed_at = len(self._out)
        self._running = True

    def _send(self, line):
        self.proc.stdin.write(line.encode() + b"\n")
        self.proc.stdin.flush()

    def _wait_rfb_port(self, timeout):
        """The port Bochs' RFB display listens on, from bochs.log."""
        deadline = time.monotonic() + timeout
        while True:
            try:
                with open(self.log_path, encoding="latin-1") as f:
                    m = re.search(r"listening for connections on port (\d+)", f.read())
                if m:
                    return int(m.group(1))
            except FileNotFoundError:
                pass
            self._alive_check()
            if time.monotonic() > deadline:
                raise Timeout("Bochs' RFB display did not come up in %ss" % timeout)
            time.sleep(POLL)

    def _connect_rfb(self, port):
        s = socket.create_connection(("127.0.0.1", port), timeout=10)

        def recv_n(n):
            data = b""
            while len(data) < n:
                c = s.recv(n - len(data))
                if not c:
                    raise TestFailure("Bochs RFB: connection closed during the handshake")
                data += c
            return data

        version = recv_n(12)                     # "RFB 003.003\n"
        if not version.startswith(b"RFB "):
            raise TestFailure("Bochs RFB: unexpected greeting %r" % version)
        s.sendall(version)
        if struct.unpack(">I", recv_n(4))[0] != 1:  # security type 1: none
            raise TestFailure("Bochs RFB: the display asks for authentication")
        s.sendall(b"\x01")                        # ClientInit: shared
        init = recv_n(24)
        self._rfb_init = init
        recv_n(struct.unpack(">I", init[20:24])[0])
        s.settimeout(None)
        self._rfb = s
        self._fb_w, self._fb_h = struct.unpack(">HH", init[0:4])
        if init[4] != 8:
            raise TestFailure("Bochs RFB: %d bits per pixel, the driver reads 8" % init[4])
        self._fb = bytearray(self._fb_w * self._fb_h)
        self._fb_updates = 0
        self._fb_cond = threading.Condition()
        # Bochs sends display updates on its own: read them all, so its
        # socket never fills up and blocks the emulator, and keep the screen.
        threading.Thread(target=self._read_rfb, daemon=True).start()

    def _read_rfb(self):
        s = self._rfb

        def recv_n(n):
            data = bytearray()
            while len(data) < n:
                c = s.recv(n - len(data))
                if not c:
                    raise OSError("closed")
                data += c
            return bytes(data)

        try:
            while True:
                t = recv_n(1)[0]
                if t == 0:                                   # FramebufferUpdate
                    n = struct.unpack(">xH", recv_n(3))[0]
                    for _ in range(n):
                        x, y, w, h, enc = struct.unpack(">HHHHi", recv_n(12))
                        if enc != 0:
                            raise OSError("RFB encoding %d" % enc)
                        pix = recv_n(w * h)
                        with self._fb_cond:
                            for r in range(h):
                                if y + r < self._fb_h:
                                    o = (y + r) * self._fb_w + x
                                    self._fb[o:o + w] = pix[r * w:(r + 1) * w]
                    with self._fb_cond:
                        self._fb_updates += 1
                        self._fb_cond.notify_all()
                elif t == 1:                                 # SetColourMapEntries
                    n = struct.unpack(">xHH", recv_n(5))[1]
                    recv_n(6 * n)
                elif t == 2:                                 # Bell
                    pass
                elif t == 3:                                 # ServerCutText
                    n = struct.unpack(">3xI", recv_n(7))[0]
                    recv_n(n)
                else:
                    raise OSError("RFB message type %d" % t)
        except OSError:
            pass

    def _rfb_screen(self, timeout=10):
        """A fresh copy of the RFB display: asks for a full update and waits
        until an update that started after the ask has arrived. Bochs sends
        updates only when the screen changes: if none comes in time, what
        was received so far is the screen."""
        with self._fb_cond:
            seen = self._fb_updates
        self._rfb.sendall(struct.pack(">BBHHHH", 3, 0, 0, 0, self._fb_w, self._fb_h))
        if self._fb_updates:        # there is a picture: do not wait long
            timeout = min(timeout, 2)
        deadline = time.monotonic() + timeout
        with self._fb_cond:
            while self._fb_updates < seen + 2:
                left = deadline - time.monotonic()
                if left <= 0:
                    self._alive_check()
                    if self._fb_updates > 0:
                        break
                    raise Timeout("Bochs RFB: no display update within %ss" % timeout)
                self._fb_cond.wait(min(left, POLL))
            return bytes(self._fb)

    def text_cells(self):
        """The 80x25 text screen as (char, attribute) pairs, 4000 bytes, read
        from the RFB display. A cell that matches no glyph (a graphics mode,
        the cursor over a character) reads as '?'."""
        full, top = vga_font()
        fb = self._rfb_screen()
        w = self._fb_w
        out = bytearray(4000)
        for row in range(25):
            for col in range(80):
                x0, y0 = col * CELL_W, RFB_TOP + row * CELL_H
                rows = [fb[(y0 + r) * w + x0:(y0 + r) * w + x0 + 8] for r in range(CELL_H)]
                colors = {}
                for line in rows:
                    for v in line:
                        colors[v] = colors.get(v, 0) + 1
                ch, fg, bg = ord("?"), 7, 0
                if len(colors) == 1:
                    ch, bg = 32, _vga_color(next(iter(colors)))
                    fg = bg
                elif len(colors) == 2:
                    a, b = sorted(colors, key=colors.get, reverse=True)
                    for on, off in ((b, a), (a, b)):
                        glyph = bytes(sum(0x80 >> i for i, v in enumerate(line) if v == on)
                                      for line in rows)
                        code = full.get(glyph)
                        if code is None:
                            code = top.get(glyph[:14])
                        if code is not None:
                            ch, fg, bg = code, _vga_color(on), _vga_color(off)
                            break
                i = (row * 80 + col) * 2
                out[i], out[i + 1] = ch, (bg << 4) | fg
        return bytes(out)

    def screen_raw(self):
        """console_screen's cells on the framebuffer, as on QEMU; the RFB
        display's text otherwise (GRUB, text mode)."""
        addr = qemu_driver.elf_symbols().get("console_screen")
        if addr:
            magic, on_fb = struct.unpack("<II", self._pmem(addr, 8))
            if magic == qemu_driver.CONSOLE_SCREEN_MAGIC and on_fb == 1:
                self.screen_source = "framebuffer"
                return self._pmem(addr + 8, 4000)
        self.screen_source = "text"
        return self.text_cells()

    def quit(self, timeout=3):
        if self.proc is None:
            return
        if self._rfb:
            try:
                self._rfb.close()
            except OSError:
                pass
            self._rfb = None
        if self.proc.poll() is None:
            try:
                self._stop()
                self._send("q")
                self.proc.wait(timeout=timeout)
            except Exception:  # noqa: BLE001 - kill below
                pass
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait(timeout=5)
        for f in (self.proc.stdin, self.proc.stdout):
            try:
                f.close()
            except OSError:
                pass
        self._console.close()
        self.proc = None

    # ── liveness ────────────────────────────────────────────────

    def _alive_check(self):
        self.track()
        if self.proc is None:
            return
        if self.proc.poll() is not None:
            raise TestFailure("Bochs exited unexpectedly (code %d), see %s"
                              % (self.proc.returncode, self.log_path))
        if self._running:
            with self._out_lock:
                stopped = PROMPT.search(bytes(self._out[self._resumed_at:]))
            if stopped:
                # A panic (triple fault with reset_on_triple_fault=0)
                # drops into the debugger instead of ending Bochs. A
                # repeated SIGINT of _stop() that Bochs took late stops it
                # too: that one has no panic in the log and is resumed.
                try:
                    with open(self.log_path, encoding="latin-1") as f:
                        panic = re.search(r"^\d+p\[(?!RFB ).*$", f.read(), re.M)
                except FileNotFoundError:
                    panic = None
                if panic:
                    raise TestFailure("Bochs panic: %s (see %s)" % (panic.group(0), self.log_path))
                self._resume()

    # ── memory ──────────────────────────────────────────────────

    def _stop(self):
        """Stops the guest in the debugger. Returns the console offset just
        past the prompt."""
        with self._out_lock:
            start = len(self._out)
        self._running = False
        # A SIGINT that lands while Bochs is still starting the last `c`
        # is dropped (the continue command clears the stop request), so
        # the signal is repeated until the prompt shows.
        deadline = time.monotonic() + 10
        while True:
            os.kill(self.proc.pid, signal.SIGINT)
            try:
                return self._wait_prompt(start, 0.5)
            except Timeout:
                if time.monotonic() > deadline:
                    raise Timeout("Bochs did not stop for its debugger within 10s, see %s"
                                  % self.log_path)

    def _pmem(self, addr, size):
        """size bytes of guest physical memory at addr (debugger `xp`)."""
        self._alive_check()
        pos = self._stop()
        try:
            data = bytearray()
            while len(data) < size:
                n = min(size - len(data), 4096)
                self._send("xp /%dbx %#x" % (n, addr + len(data)))
                end = self._wait_prompt(pos, 10)
                with self._out_lock:
                    text = bytes(self._out[pos:end]).decode("latin-1")
                pos = end
                for line in text.splitlines():
                    if re.match(r"0x[0-9a-f]+ <", line) and ":" in line:
                        data.extend(int(t, 16) for t in line.split(":", 1)[1].split())
        finally:
            self._resume()
        if len(data) != size:
            raise TestFailure("Bochs xp: read %d of %d bytes at %#x" % (len(data), size, addr))
        return bytes(data)

    def read_u32(self, addr, signed=False):
        return struct.unpack("<i" if signed else "<I", self._pmem(addr, 4))[0]

    # ── what Bochs has no equivalent for here ────────────────────

    def _qmp_cmd(self, cmd, **arguments):
        raise Skip("QMP %s: QEMU only" % cmd)

    def hmp(self, command):
        raise Skip("QEMU's monitor: QEMU only")

    def screendump(self, path):
        raise Skip("screendump (pixels of the screen): QEMU only")

    def key_events(self, device, keys, down):
        raise Skip("keys bound to a USB device: QEMU only")

    def mouse_move(self, dx, dy):
        raise Skip("mouse injection: QEMU only for now")

    def mouse_button(self, button, down):
        raise Skip("mouse injection: QEMU only for now")

    def gdb_stub(self, timeout=10):
        raise Skip("gdb stub: QEMU only")

    def dump_state(self, out_dir):
        """The kernel state part of QEMU's state.txt (no monitor here)."""
        os.makedirs(out_dir, exist_ok=True)
        try:
            text = "== kernel state\n" + "\n".join(self._kernel_state())
        except Exception as e:  # noqa: BLE001
            text = "== kernel state\n(failed: %s)" % e
        with open(os.path.join(out_dir, "state.txt"), "w") as f:
            f.write(text + "\n")

    def _kernel_state(self):
        # QemuVm's reads the process table with pmemsave (QMP).
        syms = qemu_driver.elf_symbols()
        lines = []
        for name in ("ticks", "g_ata_busy", "g_irq_fired"):
            if name in syms:
                lines.append("%s = %s" % (name, self.read_u32(syms[name], name != "ticks")))
        return lines

    # ── keyboard ────────────────────────────────────────────────

    def _key(self, keysym, down):
        self._rfb.sendall(struct.pack(">BBHI", 4, 1 if down else 0, 0, keysym))

    def press(self, *keys, hold_ms=20, device=None):
        if device is not None:
            raise Skip("keys bound to a USB device: QEMU only")
        self._alive_check()
        syms = []
        for k in keys:
            if k not in _KEYSYMS:
                raise TestFailure("Bochs driver: no keysym for qcode %r" % k)
            syms.append(_KEYSYMS[k])
        for ks in syms:
            self._key(ks, True)
        time.sleep(hold_ms / 1000.0)
        for ks in reversed(syms):
            self._key(ks, False)
        # Bochs reads RFB events on its own thread and queues them for the
        # emulated keyboard: leave room between chords so two of them never
        # merge (the same 30 ms as the USB path of QemuVm.press).
        time.sleep(0.03)
