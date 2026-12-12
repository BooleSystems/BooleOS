// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/clock_ping.h - what SYS_CLOCK and SYS_ICMP_ECHO exchange
// with a program (Phase 29, docs/compatibility.md R4). Shared with userland,
// like fb_info.h: fixed-size types only, part of the syscall interface.
//
// Both replace calls that spoke in timer ticks (SYS_UPTIME, SYS_PING): a
// tick is 10 ms today, but a program that counts ticks breaks the day the
// timer runs faster. Times here are nanoseconds in 64 bits.

#ifndef CLOCK_PING_H
#define CLOCK_PING_H

#include <stdint.h>
#include "abi.h"

/* SYS_CLOCK(which, uint64_t *ns) */
#define NOS_CLOCK_MONOTONIC 0   /* since boot; never goes back */
#define NOS_CLOCK_REALTIME  1   /* wall clock since 1970-01-01 UTC; -ENODEV until there is an RTC driver */

/* SYS_ICMP_ECHO(req) sends one ICMP echo request and waits for its reply.
   The program fills size, ip, seq and timeout_ms; the kernel fills rtt_ns.
   24 bytes. size must be sizeof(nos_echo_t) (R5: a later, longer version
   of the structure keeps working with older programs). */
typedef struct {
    uint32_t size;        /* sizeof(nos_echo_t) */
    uint32_t ip;          /* host order: 10.0.2.2 is 0x0A000202 */
    uint32_t seq;         /* echo sequence number, 0..65535 */
    uint32_t timeout_ms;  /* 0 = 1000 ms; capped at 10000 */
    uint64_t rtt_ns;      /* out: round trip, measured in whole timer ticks */
} nos_echo_t;
ABI_SIZE(nos_echo_t, 24);
ABI_OFFSET(nos_echo_t, size, 0);
ABI_OFFSET(nos_echo_t, ip, 4);
ABI_OFFSET(nos_echo_t, seq, 8);
ABI_OFFSET(nos_echo_t, timeout_ms, 12);
ABI_OFFSET(nos_echo_t, rtt_ns, 16);

#endif
