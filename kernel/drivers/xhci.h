// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/xhci.h — xHCI (USB 3) host controller. Phase 26.

#ifndef XHCI_H
#define XHCI_H

#include <stdint.h>

#define XHCI_MAX_DEVICES 16   /* every slot enabled: one without a driver holds one too */

#define USB_KIND_OTHER    0
#define USB_KIND_KEYBOARD 1
#define USB_KIND_MOUSE    2

typedef struct {
    uint8_t  slot;         /* xHCI slot id, 1..; the Deflection device id is 16 + slot */
    uint8_t  port;         /* root hub port, 1.. */
    uint8_t  speed;        /* 1 full, 2 low, 3 high, 4 super */
    uint8_t  kind;         /* USB_KIND_* */
    uint8_t  active;       /* reports are flowing */
    uint8_t  dev_class;
    uint8_t  config_value;
    uint8_t  interface;
    uint8_t  ep_addr;      /* interrupt IN endpoint address, 0 if none */
    uint8_t  ep_interval;  /* bInterval as the descriptor gives it */
    uint8_t  dci;          /* device context index of that endpoint */
    uint8_t  pad;
    uint16_t ep_mps;
    uint16_t vendor;
    uint16_t product;
    uint32_t reports;      /* interrupt reports received */
} xhci_device_t;

/* Finds the first xHCI controller, brings it up and enumerates what is
   plugged in. Call once at boot, after pci_scan_bus() and before the first
   exec() (it maps MMIO into the kernel page tables). Returns 1 if a
   controller is running, 0 if there is none or it failed (boot continues). */
int xhci_init(void);

/* Drains the event ring and hands HID reports to usb_hid.c. Called from the
   timer interrupt; does nothing until xhci_init() has finished. */
void xhci_poll(void);

int xhci_ready(void);
int xhci_device_count(void);
const xhci_device_t *xhci_device(int i);
uint32_t xhci_transfer_errors(void);

/* Prints one line per enumerated device on the console (lsusb). */
void xhci_print_list(void);

#endif
