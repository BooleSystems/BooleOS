// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/net/arp.h — ARP over Ethernet/IPv4 (Phase 24-B, 24-C).
// Same calling context as net.h: the network context only (boot, or the
// idle loop through net_service()), never a process or an IRQ handler.

#ifndef ARP_H
#define ARP_H

#include <stdint.h>

#define ARP_CACHE_SIZE   8
#define ARP_TTL_TICKS    6000   /* 60 s at the PIT's 100 Hz */
#define ARP_TRIES        3      /* requests before a resolution gives up */
#define ARP_WAIT_TICKS   50     /* ~500 ms between requests */

/* Looks ip up in the cache. An entry younger than ARP_TTL_TICKS copies its
   MAC into mac_out and returns 0; otherwise returns -1 and sends nothing.
   Never waits: a caller that needs an address sends arp_request() and looks
   again later (icmp.c's ping does this, one request every ARP_WAIT_TICKS). */
int arp_lookup(uint32_t ip, uint8_t mac_out[6]);

/* Broadcasts one "who-has ip, tell <our ip>". Returns e1000_send()'s
   result. The reply is learned by arp_input() when it arrives. */
int arp_request(uint32_t ip);

/* Handles one received ARP frame (Ethernet header included). Ignores
   anything that is not Ethernet/IPv4 ARP or shorter than 42 bytes; reads
   only the ARP fields, so padding after them does not matter. A request for
   our IP: learns the sender and sends a unicast reply. A reply: learns the
   sender (unless its IP is 0.0.0.0). */
void arp_input(const uint8_t *frame, uint16_t len);

#endif
