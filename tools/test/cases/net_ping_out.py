# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""`ping 10.0.2.2` from the shell, over QEMU's user-mode network (slirp
answers ICMP echo for its gateway address itself). Checked on the screen
(four replies, "4 sent, 4 received") and on the wire (net.pcap): the ARP
exchange for the gateway, then four request/reply pairs with valid IPv4 and
ICMP checksums, our id, seq 1..4, the same payload both ways, TTL 64 on
ours. Takes over the ARP checks of the former net_arp case: who-has from
us, broadcast, and the gateway's reply to us."""

from qemu_driver import Skip, booted_vm, TestFailure
import netpkt as n

ORDER = 4
COST = 5   # seconds on CI, for run.py --shard
PING_ID = 0x424F   # kernel/net/icmp.h, PING_ID


def run(ctx):
    with booted_vm(ctx) as vm:
        out = vm.command("ping " + n.GW_IP, timeout=60)
        screen = vm.screen_text()
    for line in out.strip().splitlines():
        ctx.note("guest: " + line.strip())
    for seq in range(1, 5):
        if ("Reply from %s: seq=%d time=" % (n.GW_IP, seq)) not in out:
            raise TestFailure("no reply line for seq=%d in the shell output" % seq)
    if "Packets: 4 sent, 4 received" not in out:
        raise TestFailure("summary line missing or not 4/4")
    if "Packets: 4 sent, 4 received" not in screen:
        raise TestFailure("summary line not on the screen")
    if vm.pcap_path is None:
        # Bochs: the ping and its screen output passed, but nothing records
        # the frames, so the wire half cannot run. SKIP, not PASS.
        raise Skip("the ping passed (4/4, on screen); the wire half needs QEMU's filter-dump")

    frames = [n.parse(f) for f in n.read_pcap(vm.pcap_path)]
    arp = [d for d in frames if d["kind"] == "arp"]
    who = [d for d in arp if d["op"] == 1 and d["spa"] == n.GUEST_IP and d["tpa"] == n.GW_IP]
    if not who:
        raise TestFailure("no who-has %s from %s on the wire" % (n.GW_IP, n.GUEST_IP))
    # QEMU's e1000 holds received frames ~1 s after RCTL is written
    # (docs/network.md), so a ping typed early can need a second who-has.
    # More than ARP_TRIES (3) would mean the retry logic is broken.
    if len(who) > 3:
        raise TestFailure("%d who-has %s, more than the 3 a resolution may send" % (len(who), n.GW_IP))
    for w in who:
        if w["sha"] != n.GUEST_MAC or w["eth_dst"] != n.BROADCAST or w["eth_src"] != n.GUEST_MAC:
            raise TestFailure("who-has has wrong addresses: %s" % n.describe(w))
    if not [d for d in arp if d["op"] == 2 and d["spa"] == n.GW_IP and d["tpa"] == n.GUEST_IP
            and d["tha"] == n.GUEST_MAC]:
        raise TestFailure("no ARP reply from %s to %s" % (n.GW_IP, n.GUEST_IP))
    ctx.note("ARP: %d who-has %s, reply seen" % (len(who), n.GW_IP))

    icmp = [d for d in frames if d["kind"] == "icmp"]
    reqs = [d for d in icmp if d["icmp_type"] == 8 and d["src"] == n.GUEST_IP and d["dst"] == n.GW_IP]
    reps = [d for d in icmp if d["icmp_type"] == 0 and d["src"] == n.GW_IP and d["dst"] == n.GUEST_IP]
    for d in reqs + reps:
        ctx.note(n.describe(d))
    if [d["icmp_seq"] for d in reqs] != [1, 2, 3, 4]:
        raise TestFailure("echo requests on the wire have seq %r, expected [1, 2, 3, 4]"
                          % [d["icmp_seq"] for d in reqs])
    for q in reqs:
        if not (q["ip_csum_ok"] and q["icmp_csum_ok"]):
            raise TestFailure("echo request seq=%d has a bad checksum" % q["icmp_seq"])
        if q["ttl"] != 64 or q["ihl"] != 20 or q["flags_frag"] & 0x3FFF or q["icmp_code"] != 0:
            raise TestFailure("echo request seq=%d: bad header (%s)" % (q["icmp_seq"], n.describe(q)))
        if q["icmp_id"] != PING_ID or len(q["data"]) != 32:
            raise TestFailure("echo request seq=%d: id 0x%04x, %d data bytes"
                              % (q["icmp_seq"], q["icmp_id"], len(q["data"])))
        if q["eth_src"] != n.GUEST_MAC:
            raise TestFailure("echo request from MAC %s" % q["eth_src"])
        r = [d for d in reps if d["icmp_id"] == q["icmp_id"] and d["icmp_seq"] == q["icmp_seq"]]
        if len(r) != 1:
            raise TestFailure("%d replies to seq=%d on the wire, expected 1" % (len(r), q["icmp_seq"]))
        if not (r[0]["ip_csum_ok"] and r[0]["icmp_csum_ok"]):
            raise TestFailure("echo reply seq=%d has a bad checksum" % q["icmp_seq"])
        if r[0]["data"] != q["data"]:
            raise TestFailure("echo reply seq=%d carries other data than the request" % q["icmp_seq"])
    idents = [d["ident"] for d in reqs]
    if len(set(idents)) != len(idents):
        raise TestFailure("IPv4 identification repeats across requests: %r" % idents)
