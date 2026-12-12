# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Ethernet/ARP/IPv4/ICMP frames for the network cases, built and parsed by
hand with struct (stdlib only, no scapy), plus pcap reading and a UDP
socket backend that lets a case inject frames into the guest.

Everything here is independent of the kernel's code on purpose: the
checksum and the header layouts follow RFC 791, RFC 792 and RFC 826, not
kernel/net/*.c, so a mistake in the kernel is not repeated here."""

import os
import socket
import struct
import time

from qemu_driver import TestFailure, Timeout, POLL

GUEST_IP = "10.0.2.15"
GUEST_MAC = "52:54:00:12:34:56"   # QEMU's default MAC for the first NIC
GW_IP = "10.0.2.2"
PEER_IP = "10.0.2.99"
PEER_MAC = "02:00:00:00:00:99"     # locally administered, never a real card
BROADCAST = "ff:ff:ff:ff:ff:ff"

ETH_ARP = 0x0806
ETH_IPV4 = 0x0800


def mac_b(s):
    return bytes(int(x, 16) for x in s.split(":"))


def mac_s(b):
    return ":".join("%02x" % x for x in b)


def ip_b(s):
    return bytes(int(x) for x in s.split("."))


def ip_s(b):
    return ".".join(str(x) for x in b)


def checksum(data):
    """RFC 1071 Internet checksum. Over data that holds a correct checksum
    field the result is 0."""
    if len(data) % 2:
        data += b"\0"
    s = sum(struct.unpack("!%dH" % (len(data) // 2), data))
    while s >> 16:
        s = (s & 0xFFFF) + (s >> 16)
    return (~s) & 0xFFFF


# ── building ────────────────────────────────────────────────────────

def eth(dst, src, etype, payload):
    return mac_b(dst) + mac_b(src) + struct.pack("!H", etype) + payload


def arp_request(src_mac, src_ip, target_ip):
    body = struct.pack("!HHBBH", 1, ETH_IPV4, 6, 4, 1) + mac_b(src_mac) + ip_b(src_ip) \
        + b"\0" * 6 + ip_b(target_ip)
    return eth(BROADCAST, src_mac, ETH_ARP, body)


def ipv4(src, dst, proto, payload, ident=0x1000, ttl=64, flags_frag=0,
         total_len=None, version=4, ihl=5, csum=None):
    """An IPv4 header plus payload. total_len, version, ihl and csum can be
    forced to build malformed packets; csum=None computes the right one
    (over the 20 bytes built here)."""
    tl = 20 + len(payload) if total_len is None else total_len
    hdr = struct.pack("!BBHHHBBH4s4s", (version << 4) | ihl, 0, tl, ident, flags_frag,
                      ttl, proto, 0, ip_b(src), ip_b(dst))
    if csum is None:
        csum = checksum(hdr)
    hdr = hdr[:10] + struct.pack("!H", csum) + hdr[12:]
    return hdr + payload


def icmp(type_, code, ident, seq, data, csum=None):
    m = struct.pack("!BBHHH", type_, code, 0, ident, seq) + data
    if csum is None:
        csum = checksum(m)
    return m[:2] + struct.pack("!H", csum) + m[4:]


def echo_request_frame(seq, data, ident=0x1234, src_ip=PEER_IP, dst_ip=GUEST_IP,
                       dst_mac=GUEST_MAC, **ipkw):
    return eth(dst_mac, PEER_MAC, ETH_IPV4,
               ipv4(src_ip, dst_ip, 1, icmp(8, 0, ident, seq, data), **ipkw))


# ── parsing ─────────────────────────────────────────────────────────

def parse(frame):
    """A dict describing frame: always eth_dst, eth_src, type; for ARP the
    ARP fields; for IPv4 the header fields, ip_csum_ok, and for ICMP the
    ICMP fields and icmp_csum_ok. Short or odd frames get kind 'other'."""
    if len(frame) < 14:
        return {"kind": "other", "len": len(frame)}
    d = {"eth_dst": mac_s(frame[0:6]), "eth_src": mac_s(frame[6:12]),
         "type": struct.unpack("!H", frame[12:14])[0], "len": len(frame), "kind": "other"}
    p = frame[14:]
    if d["type"] == ETH_ARP and len(p) >= 28:
        d.update(kind="arp", op=struct.unpack("!H", p[6:8])[0],
                 sha=mac_s(p[8:14]), spa=ip_s(p[14:18]),
                 tha=mac_s(p[18:24]), tpa=ip_s(p[24:28]))
    elif d["type"] == ETH_IPV4 and len(p) >= 20:
        ihl = (p[0] & 0xF) * 4
        tl = struct.unpack("!H", p[2:4])[0]
        d.update(kind="ipv4", version=p[0] >> 4, ihl=ihl, total_len=tl,
                 ident=struct.unpack("!H", p[4:6])[0],
                 flags_frag=struct.unpack("!H", p[6:8])[0], ttl=p[8], proto=p[9],
                 src=ip_s(p[12:16]), dst=ip_s(p[16:20]),
                 ip_csum_ok=checksum(p[:ihl]) == 0)
        if d["proto"] == 1 and tl <= len(p) and tl >= ihl + 8:
            m = p[ihl:tl]
            d.update(kind="icmp", icmp_type=m[0], icmp_code=m[1],
                     icmp_id=struct.unpack("!H", m[4:6])[0],
                     icmp_seq=struct.unpack("!H", m[6:8])[0], data=m[8:],
                     icmp_csum_ok=checksum(m) == 0)
    return d


def describe(d):
    if d["kind"] == "arp":
        return "ARP op=%d %s(%s) -> %s(%s)" % (d["op"], d["spa"], d["sha"], d["tpa"], d["tha"])
    if d["kind"] == "icmp":
        return "ICMP type=%d id=0x%04x seq=%d %s -> %s len=%d ttl=%d csum ip=%s icmp=%s" % (
            d["icmp_type"], d["icmp_id"], d["icmp_seq"], d["src"], d["dst"], len(d["data"]),
            d["ttl"], d["ip_csum_ok"], d["icmp_csum_ok"])
    if d["kind"] == "ipv4":
        return "IPv4 proto=%d %s -> %s" % (d["proto"], d["src"], d["dst"])
    return "frame type=0x%04x len=%d" % (d.get("type", 0), d["len"])


def read_pcap(path):
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 24:
        raise TestFailure("pcap too short (%d bytes)" % len(data))
    magic = struct.unpack("<I", data[:4])[0]
    if magic in (0xA1B2C3D4, 0xA1B23C4D):
        e = "<"
    elif magic in (0xD4C3B2A1, 0x4D3CB2A1):
        e = ">"
    else:
        raise TestFailure("not a pcap file (magic %08x)" % magic)
    linktype = struct.unpack(e + "I", data[20:24])[0]
    if linktype != 1:
        raise TestFailure("pcap linktype %d, expected 1 (Ethernet)" % linktype)
    off, frames = 24, []
    while off + 16 <= len(data):
        _, _, incl, _ = struct.unpack(e + "IIII", data[off:off + 16])
        off += 16
        frames.append(data[off:off + incl])
        off += incl
    return frames


# ── the guest's wire, over a UDP socket ─────────────────────────────

def _free_udp_port():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


class Wire:
    """The other end of the guest's network card. QEMU's dgram backend
    carries each Ethernet frame in one UDP datagram (no header); this
    socket is the remote end. Pass .netdev to Vm(netdev=...). Every frame
    the guest sends is kept in .received, in order."""

    def __init__(self):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(("127.0.0.1", 0))
        self.sock.setblocking(False)
        self.port = self.sock.getsockname()[1]
        self.qemu_port = _free_udp_port()
        self.netdev = ("dgram,id=n0,local.type=inet,local.host=127.0.0.1,local.port=%d,"
                       "remote.type=inet,remote.host=127.0.0.1,remote.port=%d"
                       % (self.qemu_port, self.port))
        self.received = []
        self._seen = 0

    def close(self):
        self.sock.close()

    def send(self, frame):
        self.sock.sendto(frame, ("127.0.0.1", self.qemu_port))

    def _drain(self):
        while True:
            try:
                data, _ = self.sock.recvfrom(65536)
            except BlockingIOError:
                return
            self.received.append(data)

    def wait_for(self, pred, timeout, vm=None, what="frame"):
        """Wait for a frame from the guest (sent after the last match) for
        which pred(parse(frame)) is true. Returns the parsed frame."""
        deadline = time.monotonic() + timeout
        while True:
            self._drain()
            while self._seen < len(self.received):
                d = parse(self.received[self._seen])
                self._seen += 1
                if pred(d):
                    return d
            if vm is not None:
                vm._alive_check()
            if time.monotonic() > deadline:
                raise Timeout("wire: no %s from the guest within %ss" % (what, timeout))
            time.sleep(POLL)

    def all_parsed(self):
        self._drain()
        return [parse(f) for f in self.received]
