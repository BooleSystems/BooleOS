// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/net/ip.c — IPv4, receive and send (Phase 24-C).
//
// Headers are read and written by explicit offset with the big-endian
// helpers of net.c; no struct is laid over a frame. One static frame buffer
// for sending: e1000_send() copies it into the card's TX buffer before it
// returns, so the next send can reuse it.
//
// Context: the network context only (see net.h).

#include "ip.h"
#include "net.h"
#include "arp.h"
#include "icmp.h"
#include "../drivers/e1000.h"
#include <stdint.h>

/* IPv4 header, offsets from its first byte. */
#define IP_VER_IHL   0
#define IP_TOTLEN    2
#define IP_ID        4
#define IP_FLAGS_OFF 6
#define IP_TTL_OFF   8
#define IP_PROTO     9
#define IP_CSUM      10
#define IP_SRC       12
#define IP_DST       16

#define IP_FLAG_MF   0x2000
#define IP_FRAG_MASK 0x1FFF

static uint8_t  g_tx[ETH_HDR_LEN + IP_MTU];
static uint16_t g_next_id = 1;

void ip_input(const uint8_t *frame, uint16_t len) {
    if (!frame || len < ETH_HDR_LEN + IP_HDR_LEN) return;
    const uint8_t *ip = frame + ETH_HDR_LEN;
    uint16_t avail = (uint16_t)(len - ETH_HDR_LEN);

    if ((ip[IP_VER_IHL] >> 4) != 4) return;
    uint16_t hlen = (uint16_t)((ip[IP_VER_IHL] & 0x0F) * 4);
    if (hlen < IP_HDR_LEN) return;
    uint16_t total = net_get_be16(ip + IP_TOTLEN);
    if (total < hlen || total > avail) return;
    if (net_checksum(ip, hlen) != 0) return;
    if (net_get_be16(ip + IP_FLAGS_OFF) & (IP_FLAG_MF | IP_FRAG_MASK)) return;
    if (net_get_be32(ip + IP_DST) != net_config.ip) return;

    uint32_t src = net_get_be32(ip + IP_SRC);
    switch (ip[IP_PROTO]) {
    case IP_PROTO_ICMP:
        /* frame + 6: the sender's MAC, where a reply goes (no ARP lookup) */
        icmp_input(frame + 6, src, ip + hlen, (uint16_t)(total - hlen));
        break;
    default:
        break;
    }
}

uint32_t ip_next_hop(uint32_t dst) {
    return net_is_local(dst) ? dst : net_config.gateway;
}

int ip_send_to(const uint8_t dst_mac[6], uint32_t dst, uint8_t proto,
               const uint8_t *payload, uint16_t len) {
    if (len > IP_MAX_PAYLOAD) return -1;
    for (int i = 0; i < 6; i++) {
        g_tx[i] = dst_mac[i];
        g_tx[6 + i] = net_config.mac[i];
    }
    net_put_be16(g_tx + 12, ETH_TYPE_IPV4);

    uint8_t *ip = g_tx + ETH_HDR_LEN;
    ip[IP_VER_IHL] = 0x45;                     /* version 4, 5 words */
    ip[1] = 0;                                 /* DSCP/ECN */
    net_put_be16(ip + IP_TOTLEN, (uint16_t)(IP_HDR_LEN + len));
    net_put_be16(ip + IP_ID, g_next_id++);
    net_put_be16(ip + IP_FLAGS_OFF, 0);        /* DF clear, not a fragment */
    ip[IP_TTL_OFF] = IP_TTL;
    ip[IP_PROTO] = proto;
    net_put_be16(ip + IP_CSUM, 0);
    net_put_be32(ip + IP_SRC, net_config.ip);
    net_put_be32(ip + IP_DST, dst);
    net_put_be16(ip + IP_CSUM, net_checksum(ip, IP_HDR_LEN));

    for (uint16_t i = 0; i < len; i++)
        ip[IP_HDR_LEN + i] = payload[i];
    return e1000_send(g_tx, (uint16_t)(ETH_HDR_LEN + IP_HDR_LEN + len)) == 0 ? 0 : -1;
}

int ip_send(uint32_t dst, uint8_t proto, const uint8_t *payload, uint16_t len) {
    uint8_t mac[6];
    if (arp_lookup(ip_next_hop(dst), mac) != 0) return -2;
    return ip_send_to(mac, dst, proto, payload, len);
}
