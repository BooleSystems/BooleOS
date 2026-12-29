// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/usb_hid.h — HID boot-protocol keyboard and mouse
// reports to Deflection events. Phase 26.

#ifndef USB_HID_H
#define USB_HID_H

#include <stdint.h>
#include "xhci.h"

/* A boot keyboard or mouse finished enumeration. */
void usb_hid_attach(const xhci_device_t *dev);

/* One interrupt report of `len` bytes arrived from `dev`. */
void usb_hid_report(const xhci_device_t *dev, const uint8_t *data, uint32_t len);

/* Called every timer tick: host-side key repeat for USB keyboards. */
void usb_hid_detach(uint8_t slot);
void usb_hid_tick(void);

#endif
