// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/pci.c — PCI configuration space access and bus
// enumeration via the legacy Configuration Mechanism #1 (CONFIG_ADDRESS/
// CONFIG_DATA at ports 0xCF8/0xCFC). This is the discovery path future
// drivers (AHCI, xHCI, ...) will use instead of fixed I/O ports.

#include "pci.h"
#include "../hal.h"
#include "../messages.h"
#include "arch/io.h"
#include <stdint.h>

#define PCI_CONFIG_ADDRESS 0xCF8
#define PCI_CONFIG_DATA    0xCFC

#define PCI_MAX_DEVICES 64


static uint32_t pci_make_address(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset) {
    return 0x80000000u
         | ((uint32_t)bus << 16)
         | ((uint32_t)(device & 0x1F) << 11)
         | ((uint32_t)(function & 0x07) << 8)
         | (offset & 0xFC);
}

uint32_t pci_config_read32(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset) {
    outl(PCI_CONFIG_ADDRESS, pci_make_address(bus, device, function, offset));
    return inl(PCI_CONFIG_DATA);
}

uint16_t pci_config_read16(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset) {
    uint32_t dword = pci_config_read32(bus, device, function, (uint8_t)(offset & 0xFC));
    return (uint16_t)(dword >> ((offset & 2) * 8));
}

uint8_t pci_config_read8(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset) {
    uint32_t dword = pci_config_read32(bus, device, function, (uint8_t)(offset & 0xFC));
    return (uint8_t)(dword >> ((offset & 3) * 8));
}

void pci_config_write32(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset, uint32_t value) {
    outl(PCI_CONFIG_ADDRESS, pci_make_address(bus, device, function, offset));
    outl(PCI_CONFIG_DATA, value);
}

void pci_config_write16(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset, uint16_t value) {
    outl(PCI_CONFIG_ADDRESS, pci_make_address(bus, device, function, offset));
    outw((uint16_t)(PCI_CONFIG_DATA + (offset & 2)), value);
}

uint32_t pci_bar_size(uint8_t bus, uint8_t device, uint8_t function, int index) {
    if (index < 0 || index > 5) return 0;
    uint8_t  off = (uint8_t)(0x10 + index * 4);
    uint16_t cmd = pci_config_read16(bus, device, function, 0x04);
    uint32_t old = pci_config_read32(bus, device, function, off);

    /* With decode on, the device would answer at the all-ones address for
       the moment the BAR holds it. */
    pci_config_write16(bus, device, function, 0x04,
                       (uint16_t)(cmd & ~(PCI_CMD_IO_SPACE | PCI_CMD_MEM_SPACE)));
    pci_config_write32(bus, device, function, off, 0xFFFFFFFFu);
    uint32_t mask = pci_config_read32(bus, device, function, off);
    pci_config_write32(bus, device, function, off, old);
    pci_config_write16(bus, device, function, 0x04, cmd);

    if (mask == 0 || mask == 0xFFFFFFFFu) return 0;
    mask &= (old & 1) ? 0xFFFFFFFCu : 0xFFFFFFF0u;   /* drop the type bits */
    return ~mask + 1;
}

/* ── device table, filled by pci_scan_bus() ─────────────────────── */

static pci_device_t g_devices[PCI_MAX_DEVICES];
static uint32_t     g_device_count = 0;

/* Number of real BARs for a header type. Bit 7 of the raw value only
   says "multi-function device", it is NOT part of the layout type, so
   it is masked off first: 0x80 is a general device (type 0) that
   happens to be multi-function, not a bridge.
     type 0 (general device): BAR0-BAR5
     type 1 (PCI-PCI bridge): BAR0-BAR1
     type 2 (CardBus bridge): none in the BAR0 sense (its 0x10 dword is a
                              single memory base register, reported as one)
   Any other type is unknown, so no BARs are assumed. */
static int pci_bar_count(uint8_t header_type) {
    switch (header_type & 0x7F) {
    case 0x00: return 6;
    case 0x01: return 2;
    case 0x02: return 1;
    default:   return 0;
    }
}

static void scan_function(uint8_t bus, uint8_t device, uint8_t function) {
    uint16_t vendor_id = pci_config_read16(bus, device, function, 0x00);
    if (vendor_id == 0xFFFF) return;   /* no device in this slot */
    if (g_device_count >= PCI_MAX_DEVICES) return;

    pci_device_t *d = &g_devices[g_device_count];
    d->bus         = bus;
    d->device      = device;
    d->function    = function;
    d->vendor_id   = vendor_id;
    d->device_id   = pci_config_read16(bus, device, function, 0x02);
    d->prog_if     = pci_config_read8 (bus, device, function, 0x09);
    d->subclass    = pci_config_read8 (bus, device, function, 0x0A);
    d->class_code  = pci_config_read8 (bus, device, function, 0x0B);
    d->header_type = pci_config_read8 (bus, device, function, 0x0E);

    /* Only read the BARs this header layout actually has; the rest stay
       zero. Past them, the same config-space offsets mean something else
       (e.g. a PCI-PCI bridge's bus numbers / I/O base+limit), which is
       not a BAR and must not be reported as one. */
    int nbars = pci_bar_count(d->header_type);
    for (int i = 0; i < 6; i++)
        d->bar[i] = (i < nbars)
            ? pci_config_read32(bus, device, function, (uint8_t)(0x10 + i * 4))
            : 0;

    g_device_count++;
}

int pci_scan_bus(void) {
    g_device_count = 0;

    for (uint32_t bus = 0; bus < 256; bus++) {
        for (uint32_t device = 0; device < 32; device++) {
            uint16_t vendor_id = pci_config_read16((uint8_t)bus, (uint8_t)device, 0, 0x00);
            if (vendor_id == 0xFFFF) continue;   /* empty slot */

            scan_function((uint8_t)bus, (uint8_t)device, 0);

            /* only probe functions 1-7 if the device declares itself
               multi-function (header type bit 7) */
            uint8_t header_type = pci_config_read8((uint8_t)bus, (uint8_t)device, 0, 0x0E);
            if (header_type & 0x80) {
                for (uint8_t function = 1; function < 8; function++)
                    scan_function((uint8_t)bus, (uint8_t)device, function);
            }
        }
    }

    return (int)g_device_count;
}

/* Looks vendor/device up in the table built by the last pci_scan_bus(). */
int pci_find_device(uint16_t vendor_id, uint16_t device_id,
                    uint8_t *bus, uint8_t *device, uint8_t *function) {
    for (uint32_t i = 0; i < g_device_count; i++) {
        const pci_device_t *d = &g_devices[i];
        if (d->vendor_id == vendor_id && d->device_id == device_id) {
            if (bus)      *bus      = d->bus;
            if (device)   *device   = d->device;
            if (function) *function = d->function;
            return 1;
        }
    }
    return 0;
}

/* Same, by class/subclass/programming interface (e.g. 0x0C/0x03/0x30 for an
   xHCI controller): the first match in bus order. */
int pci_find_class(uint8_t class_code, uint8_t subclass, uint8_t prog_if,
                   uint8_t *bus, uint8_t *device, uint8_t *function) {
    return pci_find_class_nth(class_code, subclass, prog_if, 0, bus, device, function);
}

/* The n-th match (0 = the first), in bus order. A laptop can have two xHCI
   controllers (Intel's chipset one and the one next to Thunderbolt). */
int pci_find_class_nth(uint8_t class_code, uint8_t subclass, uint8_t prog_if, int n,
                       uint8_t *bus, uint8_t *device, uint8_t *function) {
    for (uint32_t i = 0; i < g_device_count; i++) {
        const pci_device_t *d = &g_devices[i];
        if (d->class_code == class_code && d->subclass == subclass && d->prog_if == prog_if) {
            if (n-- > 0) continue;
            if (bus)      *bus      = d->bus;
            if (device)   *device   = d->device;
            if (function) *function = d->function;
            return 1;
        }
    }
    return 0;
}

/* Puts the function in power state D0 through its power management
   capability, if it has one and is in another state. Firmware may leave a
   controller it did not use in D3hot, where its registers read as all
   ones. Returns the state it was in (0-3), 0 if there is no capability.
   The caller waits 10 ms after a change from D3hot (PCI PM 1.2, 5.6.1). */
int pci_power_on(uint8_t bus, uint8_t device, uint8_t function) {
    if (!(pci_config_read16(bus, device, function, 0x06) & 0x10)) return 0;   /* no capability list */
    uint8_t at = pci_config_read8(bus, device, function, 0x34) & 0xFC;
    for (int guard = 0; at && guard < 48; guard++) {
        uint8_t id = pci_config_read8(bus, device, function, at);
        if (id == 0x01) {                                  /* power management */
            uint16_t pmcsr = pci_config_read16(bus, device, function, (uint8_t)(at + 4));
            int state = pmcsr & 3;
            if (state)
                pci_config_write16(bus, device, function, (uint8_t)(at + 4),
                                   (uint16_t)(pmcsr & ~3u & ~0x8000u));   /* D0; PME status (RW1C) left alone */
            return state;
        }
        at = pci_config_read8(bus, device, function, (uint8_t)(at + 1)) & 0xFC;
    }
    return 0;
}

/* Returns the count from the last pci_scan_bus() call, without
   rescanning — the numeric counterpart to pci_print_list()'s VGA
   dump, so a caller (e.g. SYS_PCI_LIST) can check "found anything?"
   without parsing text output. */
int pci_device_count(void) {
    return (int)g_device_count;
}

/* ── reporting ───────────────────────────────────────────────────── */

static void print_hex_padded(uint32_t value, int digits) {
    static const char *hex = "0123456789ABCDEF";
    for (int shift = (digits - 1) * 4; shift >= 0; shift -= 4)
        console_putc(hex[(value >> shift) & 0xF]);
}

void pci_print_list(void) {
    if (g_device_count == 0) {
        console_puts(msg(MSG_PCI_NO_PCI_DEVICES_FOUND));
        return;
    }

    for (uint32_t i = 0; i < g_device_count; i++) {
        const pci_device_t *d = &g_devices[i];

        console_puts("  ");
        print_hex_padded(d->bus, 2);
        console_putc(':');
        print_hex_padded(d->device, 2);
        console_putc('.');
        print_hex_padded(d->function, 1);
        console_puts(msg(MSG_PCI_VENDOR));
        print_hex_padded(d->vendor_id, 4);
        console_puts(msg(MSG_PCI_DEVICE));
        print_hex_padded(d->device_id, 4);
        console_puts(msg(MSG_PCI_CLASS));
        print_hex_padded(d->class_code, 2);
        console_putc('/');
        print_hex_padded(d->subclass, 2);
        console_puts(msg(MSG_PCI_PROGIF));
        print_hex_padded(d->prog_if, 2);
        console_puts(msg(MSG_PCI_HTYPE));
        print_hex_padded(d->header_type, 2);
        console_puts("\n");

        int nbars = pci_bar_count(d->header_type);
        int any_bar = 0;
        for (int b = 0; b < nbars; b++)
            if (d->bar[b] != 0) { any_bar = 1; break; }

        if (any_bar) {
            console_puts(msg(MSG_PCI_BARS));
            for (int b = 0; b < nbars; b++) {
                if (d->bar[b] == 0) continue;
                console_puts(msg(MSG_PCI_BAR));
                console_putc((char)('0' + b));
                console_putc('=');
                print_hex_padded(d->bar[b], 8);
            }
            console_puts("\n");
        }
    }
}
