// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// COM1 serial driver — mirrors kernel output for QEMU -serial stdio
#include "serial.h"
#include "arch/io.h"
#include <stdint.h>

#define COM1 0x3F8


void serial_init(void) {
    outb(COM1 + 1, 0x00);  // disable interrupts
    outb(COM1 + 3, 0x80);  // DLAB on
    outb(COM1 + 0, 0x03);  // 38400 baud (divisor lo)
    outb(COM1 + 1, 0x00);  // divisor hi
    outb(COM1 + 3, 0x03);  // 8N1, DLAB off
    outb(COM1 + 2, 0xC7);  // enable FIFO, 14-byte threshold
    outb(COM1 + 4, 0x0B);  // RTS + DTR
}

/* Reads of the status port before a character is given up: about 0.2 s on
   real hardware, far longer than a working UART takes to drain its FIFO. */
#define SPIN_LIMIT 200000u

static int g_stuck;

/* Waits for the transmit holding register. A UART that never gets ready (off
   or broken) must not hang the console: after one full wait each character is
   tried once, until the port answers again. */
static int tx_ready(void) {
    for (uint32_t i = g_stuck ? 1u : SPIN_LIMIT; i; i--) {
        if (inb(COM1 + 5) & 0x20) {
            g_stuck = 0;
            return 1;
        }
    }
    g_stuck = 1;
    return 0;
}

void serial_putchar(char c) {
    if (!tx_ready()) return;
    if (c == '\n') {
        outb(COM1, '\r');
        if (!tx_ready()) return;
    }
    outb(COM1, (uint8_t)c);
}
