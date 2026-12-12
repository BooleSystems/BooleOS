# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Malformed and foreign packets get no reply and do not hurt the kernel.
Same dgram backend as net_ping_in: after one valid echo request (answered,
so the path works), a batch of bad frames, then a last valid echo request
(seq 100). Frames are handled in order, so once the reply to seq 100 is
back, a reply to anything before it would already be here: the only ICMP
the guest may send after the first reply is that one. Then the shell must
still run a command and no crash banner may be on the screen."""

from qemu_driver import booted_vm, TestFailure
import netpkt as n

ORDER = 4
COST = 5   # seconds on CI, for run.py --shard
WAIT = 20
DATA = b"booleos-malformed-0123456789abcd"


def frames():
    """(name, frame); each echo request has its own seq, 10 and up."""
    def echo(seq, **kw):
        return n.echo_request_frame(seq, DATA, **kw)
    def raw_ip(seq, payload_icmp, **kw):
        return n.eth(n.GUEST_MAC, n.PEER_MAC, n.ETH_IPV4,
                     n.ipv4(n.PEER_IP, n.GUEST_IP, 1, payload_icmp, **kw))
    good = echo(10)
    bad_ip_csum = bytearray(good)
    bad_ip_csum[24] ^= 0xFF                      # IPv4 header checksum
    bad_icmp_csum = bytearray(echo(11))
    bad_icmp_csum[36] ^= 0xFF                    # ICMP checksum
    out = [
        ("bad IPv4 header checksum", bytes(bad_ip_csum)),
        ("bad ICMP checksum", bytes(bad_icmp_csum)),
        ("short frame (IPv4 header cut at 10 bytes)", echo(12)[:24]),
        ("total length larger than the frame", echo(13, total_len=1000)),
        ("fragment, MF set", echo(14, flags_frag=0x2000)),
        ("fragment, offset 8", echo(15, flags_frag=0x0001)),
        ("foreign destination 10.0.2.77", echo(16, dst_ip="10.0.2.77")),
        ("broadcast destination 10.0.2.255", echo(17, dst_ip="10.0.2.255", dst_mac=n.BROADCAST)),
        ("IHL 4", echo(18, ihl=4)),
        ("IP version 6 in an IPv4 frame", echo(19, version=6)),
        ("total length shorter than the header", echo(20, total_len=12)),
        ("ICMP shorter than 8 bytes", raw_ip(21, b"\x08\x00\xf7\xff")),
        ("echo request with code 1", raw_ip(22, n.icmp(8, 1, 0x1234, 22, DATA))),
        ("ICMP timestamp request (type 13)", raw_ip(23, n.icmp(13, 0, 0x1234, 23, b"\0" * 12))),
        ("unknown IP protocol 253", n.eth(n.GUEST_MAC, n.PEER_MAC, n.ETH_IPV4,
                                         n.ipv4(n.PEER_IP, n.GUEST_IP, 253, DATA))),
        ("unknown ethertype 0x88b5", n.eth(n.GUEST_MAC, n.PEER_MAC, 0x88B5, DATA)),
        ("echo reply nobody asked for", raw_ip(24, n.icmp(0, 0, 0x424F, 24, DATA))),
    ]
    return out


def run(ctx):
    wire = n.Wire()
    try:
        with booted_vm(ctx, netdev=wire.netdev) as vm:
            wire.send(n.echo_request_frame(1, DATA))
            r = wire.wait_for(lambda d: d["kind"] == "icmp", WAIT, vm, "reply to the first echo")
            if r["icmp_type"] != 0 or r["icmp_seq"] != 1:
                raise TestFailure("first reply is not seq=1: %s" % n.describe(r))
            mark = len(wire.received)

            bad = frames()
            for name, f in bad:
                wire.send(f)
            ctx.note("sent %d malformed or foreign frames" % len(bad))
            wire.send(n.echo_request_frame(100, DATA))
            last = wire.wait_for(lambda d: d["kind"] == "icmp", WAIT, vm, "reply to seq=100")

            after = [n.parse(f) for f in wire.received[mark:]]
            for d in after:
                ctx.note("guest sent: " + n.describe(d))
            if last["icmp_type"] != 0 or last["icmp_seq"] != 100:
                raise TestFailure("the guest answered a bad frame (each has its own seq, "
                                  "see frames()): %s" % n.describe(last))
            if len(after) != 1:
                raise TestFailure("the guest sent %d frames after the batch, expected only "
                                  "the reply to seq=100" % len(after))

            out = vm.command("uname", timeout=30)
            if "BooleOS" not in out:
                raise TestFailure("shell did not answer uname after the batch: %r" % out)
            if vm.red_cells():
                raise TestFailure("crash banner on the screen")
    finally:
        wire.close()
