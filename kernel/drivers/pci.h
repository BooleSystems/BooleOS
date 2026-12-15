// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/pci.h — PCI configuration space access (legacy
// mechanism #1, ports 0xCF8/0xCFC) and bus enumeration.

#ifndef PCI_H
#define PCI_H

#include <stdint.h>

typedef struct {
    uint8_t  bus;
    uint8_t  device;
    uint8_t  function;
    uint16_t vendor_id;
    uint16_t device_id;
    uint8_t  class_code;
    uint8_t  subclass;
    uint8_t  prog_if;
    uint8_t  header_type;
    uint32_t bar[6];   /* raw BARs from offset 0x10; only as many as the header type has (0: 6, 1: 2, 2: 1), the rest are 0 */
} pci_device_t;

/* Raw configuration space access. offset must be within 0x00-0xFF;
   16/8-bit variants read the containing dword and shift/mask it. */
uint32_t pci_config_read32(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset);
uint16_t pci_config_read16(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset);
uint8_t  pci_config_read8 (uint8_t bus, uint8_t device, uint8_t function, uint8_t offset);

/* Raw configuration space writes. write16 uses a 16-bit access on the
   matching half of CONFIG_DATA, so writing the command register (0x04)
   never rewrites the status register (0x06), whose bits are write-1-to-clear. */
void pci_config_write32(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset, uint32_t value);
void pci_config_write16(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset, uint16_t value);

/* Command register (offset 0x04) bits. */
#define PCI_CMD_IO_SPACE     0x0001
#define PCI_CMD_MEM_SPACE    0x0002
#define PCI_CMD_BUS_MASTER   0x0004

/* Size in bytes of BAR `index` (0-5) of a type-0 device: memory and I/O
   decode are turned off, all ones written, the size mask read back, and the
   BAR and the command register restored. 0 if the BAR is unimplemented.
   Boot-time only: nothing else may touch the device meanwhile. */
uint32_t pci_bar_size(uint8_t bus, uint8_t device, uint8_t function, int index);

/* Scans bus 0-255 / device 0-31 / function 0-7 (skipping functions 1-7
   on single-function devices), storing every device found (vendor ID
   != 0xFFFF) in an internal static table. Returns the device count. */
int pci_scan_bus(void);

/* Prints the table built by the last pci_scan_bus() call via VGA, in
   the same style as the other boot-time device logs. */
void pci_print_list(void);

/* Returns the device count from the last pci_scan_bus() call, without
   rescanning (same table pci_print_list() reads from). */
int pci_device_count(void);

/* Finds the first device with this vendor/device ID in the table built by
   the last pci_scan_bus(); fills the (optional) location out params.
   Returns 1 if found, 0 if not. */
int pci_find_device(uint16_t vendor_id, uint16_t device_id,
                    uint8_t *bus, uint8_t *device, uint8_t *function);

/* Same lookup by class code, subclass and programming interface. */
int pci_find_class(uint8_t class_code, uint8_t subclass, uint8_t prog_if,
                   uint8_t *bus, uint8_t *device, uint8_t *function);

/* The n-th device (0 = the first, bus order) with this class code, subclass
   and programming interface. Returns 1 if there is one, 0 if not. */
int pci_find_class_nth(uint8_t class_code, uint8_t subclass, uint8_t prog_if, int n,
                       uint8_t *bus, uint8_t *device, uint8_t *function);

/* Moves the function to power state D0 if its power management capability
   says it is in D1-D3hot. Returns the state it was in, 0 if it was in D0 or
   has no such capability; after a change the caller waits 10 ms. */
int pci_power_on(uint8_t bus, uint8_t device, uint8_t function);

#endif
