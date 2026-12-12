// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/net/ip.h — IPv4, receive and send (Phase 24-C).
// Context: the network context only (see net.h).
//
// Receive checks, in order (a frame that fails any of them is dropped
// without a reply): room for an Ethernet and a 20-byte IPv4 header; version
// 4; IHL >= 5 (options are accepted and skipped); total length >= the
// header and <= what the frame holds (Ethernet padding after it is
// ignored); header checksum; not a fragment (MF clear and offset 0);
// destination is our IP (no broadcast, no multicast).

#ifndef IP_H
#define IP_H

#include <stdint.h>

#define IP_HDR_LEN      20      /* the header we send: no options */
#define IP_MTU          1500
#define IP_MAX_PAYLOAD  (IP_MTU - IP_HDR_LEN)
#define IP_TTL          64
#define IP_PROTO_ICMP   1

/* Handles one received Ethernet frame whose ethertype is IPv4. */
void ip_input(const uint8_t *frame, uint16_t len);

/* Next hop for dst: dst itself when it is on our subnet, the gateway
   otherwise. */
uint32_t ip_next_hop(uint32_t dst);

/* Sends one IPv4 packet from our IP to dst, in an Ethernet frame to
   dst_mac (the caller resolved it). TTL 64, DF clear, no options, a new
   identification per packet. len is the payload length, at most
   IP_MAX_PAYLOAD. Returns 0, or -1 on a bad length or a failed send. */
int ip_send_to(const uint8_t dst_mac[6], uint32_t dst, uint8_t proto,
               const uint8_t *payload, uint16_t len);

/* Like ip_send_to(), with the MAC of ip_next_hop(dst) taken from the ARP
   cache. Returns -2 if the cache has no fresh entry for the next hop (it
   does not resolve: the caller sends arp_request() and tries again; see
   icmp.c). */
int ip_send(uint32_t dst, uint8_t proto, const uint8_t *payload, uint16_t len);

#endif
