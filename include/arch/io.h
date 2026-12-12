// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/include/arch/io.h - port I/O for the PC-platform drivers (Phase 27-B).
//
// The legacy PC devices (VGA text cursor, PS/2, COM1, the IDE controller,
// PCI configuration mechanism #1, the 8042 reset line) are reached through
// x86 I/O ports. Their drivers stay in kernel/ and use these functions;
// the instructions themselves live in the architecture's arch_io.h. A port
// to a machine without I/O ports builds without those drivers instead of
// implementing this header (docs/arch.md).
//
//   uint8_t  inb(uint16_t port)     void outb(uint16_t port, uint8_t value)
//   uint16_t inw(uint16_t port)     void outw(uint16_t port, uint16_t value)
//   uint32_t inl(uint16_t port)     void outl(uint16_t port, uint32_t value)

#ifndef BOOLEOS_ARCH_IO_H
#define BOOLEOS_ARCH_IO_H

#include <stdint.h>
#include "arch_io.h"

#endif // BOOLEOS_ARCH_IO_H
