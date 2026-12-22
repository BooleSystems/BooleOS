// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/ahci.h — AHCI (SATA) disk driver, polling, one port.
// See docs/ahci.md.

#ifndef AHCI_H
#define AHCI_H

#include <stdint.h>

/* Finds an AHCI controller on the PCI bus (class 01:06, prog-if 01), starts
   the first port with an ATA disk behind it and reads its IDENTIFY data.
   Works before paging (the controller's registers are used at their physical
   address) and without the PMM, the heap or the scheduler: only static
   buffers. Returns 1 if a disk is ready, 0 otherwise. */
int  ahci_init(void);

/* Call right after vmm_init(): maps the controller's registers into the
   kernel directory (they sit near 4 GB, outside the identity map). Returns 0
   on success; on failure the driver disables itself (every access then
   returns -1). */
int  ahci_vmm_ready(void);

/* One 512-byte sector at `lba`. 0 on success, -1 on error or timeout. They
   poll with interrupts off for the length of one command, so they are safe
   from any context (process, Safe Mode, crash handler) and take no lock. */
int  ahci_read_sector (uint32_t lba, void *buf);
int  ahci_write_sector(uint32_t lba, const void *buf);
/* FLUSH CACHE EXT: what was written is on the medium. 0 or -1. */
int  ahci_flush(void);

/* Sectors on the disk (IDENTIFY words 100-103, LBA48) or 0 if not ready. */
uint32_t ahci_sector_count(void);

#endif
