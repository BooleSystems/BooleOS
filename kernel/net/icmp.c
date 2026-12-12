// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/net/icmp.c — ICMP echo (ping), both ways (Phase 24-C).
//
// The pending ping is one state block shared by two contexts:
//   - process context, icmp_ping(): posts a request, reads the result;
//   - the network context (idle loop), icmp_service() and icmp_input():
//     resolves, sends, matches the reply.
// The idle loop is never preempted into a process, so whatever it does to
// the block is atomic as far as the process is concerned. The process side
// can be preempted at any instruction, so every access it makes to the
// block is inside irq_save()/irq_restore(): with interrupts off the timer
// cannot preempt it and the idle loop cannot run. See docs/network.md.

#include "icmp.h"
#include "ip.h"
#include "net.h"
#include "arp.h"
#include "../drivers/e1000.h"
#include "arch/cpu.h"
#include "../process.h"
#include "../scheduler.h"
#include "../timer.h"
#include <stdint.h>

/* ICMP echo header, offsets from the first byte of the message. */
#define ICMP_TYPE  0
#define ICMP_CODE  1
#define ICMP_CSUM  2
#define ICMP_ID    4
#define ICMP_SEQ   6
#define ICMP_HDR   8

enum {
    PING_IDLE,        /* no ping */
    PING_QUEUED,      /* posted by icmp_ping(), not looked at yet */
    PING_RESOLVING,   /* who-has sent for the next hop, waiting for the cache */
    PING_SENT,        /* echo request on the wire, waiting for the reply */
    PING_DONE,        /* result is set; icmp_ping() collects it */
};

typedef struct {
    int      state;
    uint32_t dst;
    uint32_t hop;
    uint16_t seq;
    int      tries;       /* who-has sent for this ping */
    uint32_t tick;        /* last who-has, or the echo request once SENT */
    uint32_t deadline;    /* after it, a stale block may be taken over */
    int      result;
} ping_t;

static volatile ping_t g_ping;
static uint8_t g_msg[IP_MAX_PAYLOAD];   /* outgoing ICMP message */

static void payload_fill(uint8_t *p) {
    for (int i = 0; i < PING_PAYLOAD_LEN; i++)
        p[i] = (uint8_t)('a' + i % 26);
}

/* Network context. Builds and sends the echo request of the pending ping
   to mac; moves it to SENT or DONE. */
static void send_echo(const uint8_t mac[6]) {
    g_msg[ICMP_TYPE] = ICMP_ECHO_REQUEST;
    g_msg[ICMP_CODE] = 0;
    net_put_be16(g_msg + ICMP_CSUM, 0);
    net_put_be16(g_msg + ICMP_ID, PING_ID);
    net_put_be16(g_msg + ICMP_SEQ, g_ping.seq);
    payload_fill(g_msg + ICMP_HDR);
    uint16_t len = ICMP_HDR + PING_PAYLOAD_LEN;
    net_put_be16(g_msg + ICMP_CSUM, net_checksum(g_msg, len));

    if (ip_send_to(mac, g_ping.dst, IP_PROTO_ICMP, g_msg, len) != 0) {
        g_ping.result = PING_ERR_SEND;
        g_ping.state = PING_DONE;
        return;
    }
    g_ping.tick = timer_get_ticks();
    g_ping.state = PING_SENT;
}

void icmp_service(void) {
    uint8_t mac[6];
    uint32_t now = timer_get_ticks();

    switch (g_ping.state) {
    case PING_QUEUED:
        g_ping.hop = ip_next_hop(g_ping.dst);
        if (arp_lookup(g_ping.hop, mac) == 0) {
            send_echo(mac);
            return;
        }
        (void)arp_request(g_ping.hop);   /* a failed send just waits out its try */
        g_ping.tries = 1;
        g_ping.tick = now;
        g_ping.state = PING_RESOLVING;
        return;

    case PING_RESOLVING:
        if (arp_lookup(g_ping.hop, mac) == 0) {
            send_echo(mac);
            return;
        }
        if (now - g_ping.tick < ARP_WAIT_TICKS) return;
        if (g_ping.tries < ARP_TRIES) {
            (void)arp_request(g_ping.hop);
            g_ping.tries++;
            g_ping.tick = now;
            return;
        }
        e1000_rx_diag();                 /* serial only: why nothing came back */
        g_ping.result = PING_ERR_NO_ARP;
        g_ping.state = PING_DONE;
        return;

    default:
        return;   /* IDLE, SENT (icmp_input() completes it), DONE */
    }
}

void icmp_input(const uint8_t src_mac[6], uint32_t src,
                const uint8_t *msg, uint16_t len) {
    if (len < ICMP_HDR) return;
    if (net_checksum(msg, len) != 0) return;
    if (msg[ICMP_CODE] != 0) return;

    if (msg[ICMP_TYPE] == ICMP_ECHO_REQUEST) {
        if (len > IP_MAX_PAYLOAD) return;
        uint8_t mac[6];
        for (int i = 0; i < 6; i++) mac[i] = src_mac[i];   /* src_mac points into the RX buffer */
        for (uint16_t i = 0; i < len; i++) g_msg[i] = msg[i];
        g_msg[ICMP_TYPE] = ICMP_ECHO_REPLY;
        net_put_be16(g_msg + ICMP_CSUM, 0);
        net_put_be16(g_msg + ICMP_CSUM, net_checksum(g_msg, len));
        (void)ip_send_to(mac, src, IP_PROTO_ICMP, g_msg, len);
        return;
    }

    if (msg[ICMP_TYPE] == ICMP_ECHO_REPLY) {
        if (g_ping.state != PING_SENT) return;
        if (src != g_ping.dst) return;
        if (net_get_be16(msg + ICMP_ID) != PING_ID) return;
        if (net_get_be16(msg + ICMP_SEQ) != g_ping.seq) return;
        if (len != ICMP_HDR + PING_PAYLOAD_LEN) return;
        uint8_t expect[PING_PAYLOAD_LEN];
        payload_fill(expect);
        for (int i = 0; i < PING_PAYLOAD_LEN; i++)
            if (msg[ICMP_HDR + i] != expect[i]) return;
        g_ping.result = (int)(timer_get_ticks() - g_ping.tick);
        g_ping.state = PING_DONE;
    }
}

int icmp_ping(uint32_t dst, uint16_t seq, uint32_t timeout_ticks) {
    if (!e1000_ready() || !process_current()) return PING_ERR_NO_CARD;
    if (timeout_ticks == 0) timeout_ticks = PING_DEFAULT_TICKS;
    if (timeout_ticks > PING_MAX_TICKS) timeout_ticks = PING_MAX_TICKS;

    /* Worst case before the reply wait even starts: ARP_TRIES who-has,
       ARP_WAIT_TICKS each. Past start + this budget the block is stale
       (its owner was killed while waiting) and the next ping takes it. */
    uint32_t budget = ARP_TRIES * ARP_WAIT_TICKS + timeout_ticks + 10;

    uint32_t flags = irq_save();
    uint32_t start = timer_get_ticks();
    if (g_ping.state != PING_IDLE && (int32_t)(start - g_ping.deadline) < 0) {
        irq_restore(flags);
        return PING_ERR_BUSY;
    }
    g_ping.dst = dst;
    g_ping.seq = seq;
    g_ping.tries = 0;
    g_ping.result = 0;
    g_ping.deadline = start + budget;
    g_ping.state = PING_QUEUED;
    irq_restore(flags);

    for (;;) {
        flags = irq_save();
        uint32_t now = timer_get_ticks();
        int st = g_ping.state;
        if (st == PING_DONE) {
            int r = g_ping.result;
            g_ping.state = PING_IDLE;
            irq_restore(flags);
            return r;
        }
        if ((st == PING_SENT && now - g_ping.tick >= timeout_ticks) ||
            now - start >= budget) {
            g_ping.state = PING_IDLE;    /* a late reply finds no ping and is dropped */
            irq_restore(flags);
            return PING_ERR_TIMEOUT;
        }
        irq_restore(flags);
        scheduler_sleep_current(1);
    }
}
