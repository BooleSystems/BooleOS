// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
#ifndef VOLUME_H
#define VOLUME_H

#include <stdint.h>

/* Where the FAT volume starts on the disk (Phase 32-B, docs/filesystem.md
   "Partitioned disks"). A disk is either a "superfloppy" (the FAT boot
   sector is LBA 0, as every test disk before 0.32 and mkfs.vfat on a whole
   image make it) or an MBR disk whose first FAT partition holds the volume
   (what the installer writes). Every sector number the FAT driver and the
   boot config use is relative to this base.

   Heap-free and safe before the scheduler: the boot config and Safe Mode
   call it early. The answer is kept after the first successful read. */
uint32_t volume_base(void);

/* How many sectors, counted from volume_base(), the volume may touch: the
   partition's size from the MBR, or what is left of the disk. 0 if unknown.
   The FAT driver refuses a BPB that claims more (S4, rc.2). */
uint32_t volume_sectors(void);

/* Forgets the cached answer, so the next volume_base() looks again (after
   the installer writes a new partition table). */
void volume_rescan(void);

/* The MBR partition type ids taken as FAT: 0x04, 0x06, 0x0E (FAT16) and
   0x0B, 0x0C (FAT32). Exposed for the installer's own check. */
int volume_is_fat_type(uint8_t type);

#endif
