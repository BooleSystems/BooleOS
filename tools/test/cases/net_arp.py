"""The network boot self-test, checked on the wire (net.pcap): exactly one
who-has 10.0.2.2 from 10.0.2.15, its reply, and the responder's reply to
the synthetic peer 02:00:00:00:00:99. Validates timer_poll_delay_ms()
(commit 907fe01): a short RX-window wait puts a second who-has on the wire."""

import struct

from qemu_driver import Vm, TestFailure

ORDER = 4

OUR_IP, GW_IP, PEER_IP = "10.0.2.15", "10.0.2.2", "10.0.2.99"
OUR_MAC, PEER_MAC = "52:54:00:12:34:56", "02:00:00:00:00:99"


def mac(b):
    return ":".join("%02x" % x for x in b)


def ip(b):
    return ".".join(str(x) for x in b)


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


def arps(frames):
    out = []
    for f in frames:
        if len(f) < 42 or f[12:14] != b"\x08\x06":
            continue
        op = struct.unpack(">H", f[20:22])[0]
        out.append({"op": op, "eth_dst": mac(f[0:6]), "eth_src": mac(f[6:12]),
                    "sha": mac(f[22:28]), "spa": ip(f[28:32]),
                    "tha": mac(f[32:38]), "tpa": ip(f[38:42])})
    return out


def run(ctx):
    with Vm(ctx.name) as vm:
        vm.wait_serial(r"\[NET\] ARP responder: reply sent", 60)
        vm.wait_serial(r"Shell started!", 30)
    frames = read_pcap(vm.pcap_path)
    a = arps(frames)
    for x in a:
        ctx.note("ARP op=%d %s -> %s  %s(%s) -> %s(%s)" % (
            x["op"], x["eth_src"], x["eth_dst"], x["spa"], x["sha"], x["tpa"], x["tha"]))
    who = [x for x in a if x["op"] == 1 and x["spa"] == OUR_IP and x["tpa"] == GW_IP]
    if len(who) != 1:
        raise TestFailure("%d who-has %s from %s on the wire, expected exactly 1"
                          % (len(who), GW_IP, OUR_IP))
    if who[0]["sha"] != OUR_MAC or who[0]["eth_dst"] != "ff:ff:ff:ff:ff:ff":
        raise TestFailure("who-has has wrong addresses: %r" % who[0])
    rep = [x for x in a if x["op"] == 2 and x["spa"] == GW_IP and x["tpa"] == OUR_IP
           and x["tha"] == OUR_MAC]
    if not rep:
        raise TestFailure("no ARP reply from %s to %s" % (GW_IP, OUR_IP))
    resp = [x for x in a if x["op"] == 2 and x["spa"] == OUR_IP and x["sha"] == OUR_MAC
            and x["eth_dst"] == PEER_MAC and x["tha"] == PEER_MAC and x["tpa"] == PEER_IP]
    if len(resp) != 1:
        raise TestFailure("%d responder replies to %s, expected exactly 1" % (len(resp), PEER_MAC))
