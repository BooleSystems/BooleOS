// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/net/net.c — network layer above the e1000 driver (Phase 24).
// Context: the network context only (see net.h).

#include "net.h"
#include "arp.h"
#include "ip.h"
#include "icmp.h"
#include "../drivers/e1000.h"
#include "../hal.h"
#include <stdint.h>

#define NET_POLL_MAX 16   /* frames per net_poll() call */

net_config_t net_config = {
    NET_IP(10, 0, 2, 15),     /* QEMU user-mode guest address */
    NET_IP(255, 255, 255, 0),
    NET_IP(10, 0, 2, 2),      /* QEMU user-mode gateway */
    { 0, 0, 0, 0, 0, 0 },
};

uint16_t net_get_be16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

uint32_t net_get_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |  (uint32_t)p[3];
}

void net_put_be16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

void net_put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

uint16_t net_checksum(const uint8_t *p, uint32_t len) {
    uint32_t sum = 0;
    while (len > 1) {
        sum += ((uint32_t)p[0] << 8) | p[1];
        p += 2;
        len -= 2;
    }
    if (len) sum += (uint32_t)p[0] << 8;
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return (uint16_t)~sum;
}

int net_is_local(uint32_t ip) {
    return (ip & net_config.netmask) == (net_config.ip & net_config.netmask);
}

void net_init(void) {
    e1000_get_mac(net_config.mac);
}

void net_service(void) {
    if (!e1000_ready()) return;
    net_poll();
    icmp_service();
}

void net_input(const uint8_t *frame, uint16_t len) {
    if (!frame || len < ETH_HDR_LEN) return;
    switch (net_get_be16(frame + 12)) {
    case ETH_TYPE_ARP:
        arp_input(frame, len);
        break;
    case ETH_TYPE_IPV4:
        ip_input(frame, len);
        break;
    default:
        break;
    }
}

int net_poll(void) {
    static uint8_t rx[E1000_MAX_FRAME];
    int taken = 0;
    for (int i = 0; i < NET_POLL_MAX; i++) {
        int n = e1000_poll_rx(rx, sizeof(rx));
        if (n == 0) break;          /* ring empty */
        taken++;
        if (n > 0) net_input(rx, (uint16_t)n);   /* n < 0: dropped by the driver */
    }
    return taken;
}

/* ── console helpers ──────────────────────────────────────────────── */

void net_print_ip(uint32_t ip) {
    for (int i = 3; i >= 0; i--) {
        console_put_dec((ip >> (8 * i)) & 0xFF);
        if (i) console_putc('.');
    }
}

void net_print_mac(const uint8_t mac[6]) {
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 6; i++) {
        if (i) console_putc(':');
        console_putc(hex[mac[i] >> 4]);
        console_putc(hex[mac[i] & 0xF]);
    }
}
