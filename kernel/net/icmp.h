// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/net/icmp.h — ICMP echo (ping), both ways (Phase 24-C).
//
// icmp_input() and icmp_service() run in the network context (see net.h).
// icmp_ping() is the one entry point for process context (SYS_ICMP_ECHO): it
// never touches the stack itself, it posts a request that the idle loop
// carries out and sleeps on the scheduler until it is answered.

#ifndef ICMP_H
#define ICMP_H

#include <stdint.h>

#define ICMP_ECHO_REPLY    0
#define ICMP_ECHO_REQUEST  8

#define PING_ID            0x424F   /* "BO": the identifier of our echo requests */
#define PING_PAYLOAD_LEN   32
#define PING_DEFAULT_TICKS 100      /* wait for the reply: 1 s */
#define PING_MAX_TICKS     1000

/* icmp_ping() results (negative; >= 0 is the round trip in ticks) */
#define PING_ERR_NO_CARD   (-1)
#define PING_ERR_NO_ARP    (-2)     /* the next hop did not answer ARP_TRIES who-has */
#define PING_ERR_TIMEOUT   (-3)     /* no matching reply within the wait */
#define PING_ERR_BUSY      (-4)     /* another process has a ping in flight */
#define PING_ERR_SEND      (-5)     /* the card did not take the frame */

/* One received ICMP message (the IPv4 payload), from src, whose frame came
   from src_mac. Checks length >= 8 and the checksum, then: an echo request
   gets an echo reply to src_mac (same identifier, sequence and data); an
   echo reply that matches the pending ping completes it; anything else is
   dropped. */
void icmp_input(const uint8_t src_mac[6], uint32_t src,
                const uint8_t *msg, uint16_t len);

/* The idle loop's step for the pending ping: resolves the next hop
   (one who-has every ARP_WAIT_TICKS, ARP_TRIES at most) and sends the echo
   request. Does nothing when no ping is pending. */
void icmp_service(void);

/* Process context only (SYS_ICMP_ECHO). Sends one echo request to dst with the
   given sequence number and waits up to timeout_ticks for its reply, after
   the next hop is resolved (0 means PING_DEFAULT_TICKS; capped at
   PING_MAX_TICKS). The wait sleeps one tick at a time on the scheduler;
   the idle loop does the sending and receiving. Returns the round trip in
   ticks (10 ms each; 0 means under one tick), or a PING_ERR_* value. One
   ping at a time in the whole system. */
int icmp_ping(uint32_t dst, uint16_t seq, uint32_t timeout_ticks);

#endif
