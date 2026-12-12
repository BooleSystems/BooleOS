// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/net/net.h — network layer above the e1000 driver (Phase 24).
//
// Context (24-C, docs/network.md "Concurrency"): the whole stack, driver
// included, runs in ONE context, the "network context": kmain before the
// scheduler starts, then the idle loop through net_service(). The idle loop
// is never preempted into a process (the timer only preempts a running
// process), so that context is never interleaved with itself and nothing
// below is locked. A process never calls into the stack: the only way in
// from a syscall is icmp_ping(), which hands its request over through a
// small state block guarded by irq_save()/irq_restore(). No IRQ handler
// touches the network (the e1000 interrupt stays masked).
//
// Headers are read and written byte by byte with the big-endian helpers
// below; no struct is laid over a frame.

#ifndef NET_H
#define NET_H

#include <stdint.h>

#define ETH_HDR_LEN    14
#define ETH_TYPE_ARP   0x0806
#define ETH_TYPE_IPV4  0x0800

/* IPv4 addresses are uint32_t in host order: 10.0.2.15 is 0x0A00020F. */
#define NET_IP(a, b, c, d) \
    (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))

/* Our addressing. The values are the defaults of QEMU's user-mode (slirp)
   network: the guest is 10.0.2.15/24 and the gateway 10.0.2.2. There is no
   DHCP; these are fixed. */
typedef struct {
    uint32_t ip;
    uint32_t netmask;
    uint32_t gateway;
    uint8_t  mac[6];   /* copied from the driver by net_init() */
} net_config_t;

extern net_config_t net_config;

/* Big-endian (network order) access to a byte buffer. */
uint16_t net_get_be16(const uint8_t *p);
uint32_t net_get_be32(const uint8_t *p);
void     net_put_be16(uint8_t *p, uint16_t v);
void     net_put_be32(uint8_t *p, uint32_t v);

/* Internet checksum (RFC 1071) over len bytes: the one's complement of the
   one's complement sum of the 16-bit big-endian words, an odd last byte
   padded with zero. Over data that already holds a correct checksum field
   it returns 0. */
uint16_t net_checksum(const uint8_t *p, uint32_t len);

/* 1 if ip is on our subnet (10.0.2.0/24). */
int net_is_local(uint32_t ip);

/* Copies the MAC from the driver into net_config. Call once, after
   e1000_init() succeeded. */
void net_init(void);

/* The idle loop's network step: receives what is waiting (net_poll()) and
   moves the pending ping along (icmp_service()). Returns at once if there
   is no card. Called from kmain's idle loop on every iteration, with
   interrupts on and no current process. */
void net_service(void);

/* Drains up to 16 received frames from the driver and hands each to
   net_input(). Returns how many frames it took (dropped ones included). */
int net_poll(void);

/* Dispatches one received Ethernet frame by ethertype: ARP goes to
   arp_input(), IPv4 to ip_input(), everything else is dropped. Frames
   shorter than an Ethernet header are ignored. */
void net_input(const uint8_t *frame, uint16_t len);

/* Prints "a.b.c.d" / "xx:xx:xx:xx:xx:xx" on the console. */
void net_print_ip(uint32_t ip);
void net_print_mac(const uint8_t mac[6]);

#endif
