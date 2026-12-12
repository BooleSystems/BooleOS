# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""The guest answers ARP and ping from outside. QEMU's user-mode network
never delivers an echo request to the guest, so this case runs the e1000 on
a dgram (UDP socket) backend and is the other end of the wire itself
(tools/test/netpkt.py): it sends hand-built frames from a peer
10.0.2.99 / 02:00:00:00:00:99 and reads what the guest sends back.

1. ARP who-has 10.0.2.15: one reply, to the peer, with our MAC.
2. Echo requests with 0, 56 and 1472 data bytes (the last fills the
   1500-byte MTU): one echo reply each, to the peer's MAC and IP, type 0,
   same id, seq and data, valid IPv4 and ICMP checksums, TTL 64."""

from qemu_driver import booted_vm, TestFailure
import netpkt as n

ORDER = 4
COST = 5   # seconds on CI, for run.py --shard
WAIT = 20   # seconds; QEMU's e1000 may hold the first frames ~1 s


def check_reply(r, seq, data, ident=0x1234):
    if r["eth_dst"] != n.PEER_MAC or r["eth_src"] != n.GUEST_MAC:
        raise TestFailure("seq=%d: reply %s -> %s" % (seq, r["eth_src"], r["eth_dst"]))
    if r["src"] != n.GUEST_IP or r["dst"] != n.PEER_IP:
        raise TestFailure("seq=%d: reply %s -> %s" % (seq, r["src"], r["dst"]))
    if not (r["ip_csum_ok"] and r["icmp_csum_ok"]):
        raise TestFailure("seq=%d: reply has a bad checksum (%s)" % (seq, n.describe(r)))
    if r["icmp_code"] != 0 or r["icmp_id"] != ident:
        raise TestFailure("seq=%d: reply code %d id 0x%04x" % (seq, r["icmp_code"], r["icmp_id"]))
    if r["ttl"] != 64 or r["ihl"] != 20 or r["flags_frag"] & 0x3FFF:
        raise TestFailure("seq=%d: bad reply header (%s)" % (seq, n.describe(r)))
    if r["total_len"] != 20 + 8 + len(data):
        raise TestFailure("seq=%d: reply total length %d, expected %d"
                          % (seq, r["total_len"], 28 + len(data)))
    if r["data"] != data:
        raise TestFailure("seq=%d: reply data differs from the request" % seq)


def run(ctx):
    wire = n.Wire()
    try:
        with booted_vm(ctx, netdev=wire.netdev) as vm:
            wire.send(n.arp_request(n.PEER_MAC, n.PEER_IP, n.GUEST_IP))
            a = wire.wait_for(lambda d: d["kind"] == "arp", WAIT, vm, "ARP reply")
            ctx.note(n.describe(a))
            if not (a["op"] == 2 and a["sha"] == n.GUEST_MAC and a["spa"] == n.GUEST_IP
                    and a["tha"] == n.PEER_MAC and a["tpa"] == n.PEER_IP
                    and a["eth_dst"] == n.PEER_MAC and a["eth_src"] == n.GUEST_MAC):
                raise TestFailure("wrong ARP reply: %s" % n.describe(a))

            for seq, size in ((1, 0), (2, 56), (3, 1472)):
                data = bytes((i * 7 + seq) & 0xFF for i in range(size))
                wire.send(n.echo_request_frame(seq, data))
                r = wire.wait_for(lambda d: d["kind"] == "icmp", WAIT, vm, "echo reply seq=%d" % seq)
                ctx.note(n.describe(r))
                if r["icmp_type"] != 0 or r["icmp_seq"] != seq:
                    raise TestFailure("expected echo reply seq=%d, got %s" % (seq, n.describe(r)))
                check_reply(r, seq, data)

            extra = [d for d in wire.all_parsed()[4:]]
            if extra:
                raise TestFailure("the guest sent %d more frame(s): %s"
                                  % (len(extra), "; ".join(n.describe(d) for d in extra)))
            if vm.red_cells():
                raise TestFailure("crash banner on the screen")
    finally:
        wire.close()
