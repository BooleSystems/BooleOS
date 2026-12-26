# AHCI (SATA) disk driver — Phase 25

BooleOS reads and writes its FAT16 disk through the block functions of the HAL
(`block_read_sector()` and friends, `kernel/hal.h`). Until Phase 24 the only
thing behind them was the legacy IDE driver (`kernel/drivers/ata.c`, ATA PIO).
Phase 25 adds a second one, `kernel/drivers/ahci.c`, for a SATA disk behind an
AHCI controller, which is what every PC made in the last fifteen years has and
what QEMU's `-machine q35` gives the guest.

Nothing above the HAL changed: FAT16, the VFS, Safe Mode, the boot config and
the crash dump call the same `block_*` functions as before.

## Which disk is used

`block_init()` (called from `kmain` in place of `ata_init()`) tries the IDE
disk first and the AHCI disk second:

1. `ata_init()` finds a disk: the ATA driver is the backend, as before.
2. Otherwise `ahci_init()` looks for an AHCI controller: the AHCI driver is
   the backend.
3. Neither: no disk (`[FAT16] Initializing... no FAT16 disk`, as before).

IDE wins when both exist, so a machine that booted before keeps its disk.
`block_backend_name()` returns `"ATA"`, `"AHCI"` or `"none"`.

## The driver

- **Finding the controller.** A PCI scan with the config-space functions
  (class `01:06`, prog-if `01`), without the PCI table (that is built much
  later in boot). BAR5 (the ABAR) holds the registers. The driver turns on
  Memory Space and Bus Master in the PCI command register and sets `GHC.AE`.
  Where `CAP2.BOH` says the firmware may still own the controller, the driver
  asks for it (`BOHC.OOS`) and waits up to 2 s.
- **Finding the disk.** The first port that is implemented (`PI`), has a device
  with the link up (`SSTS.DET = 3`, `IPM = 1`) and the ATA signature
  (`0x00000101`; ATAPI and port multipliers are skipped).
- **Starting the port.** Stop it (`ST` and `FRE` off, wait for `CR`/`FR`),
  point `CLB` and `FB` at the static command list and received-FIS area, clear
  `SERR` and `IS`, turn `FRE` on, wait for the disk, turn `ST` on. Port interrupts stay off.
- **IDENTIFY DEVICE** through the same command path gives the size and
  requires LBA48 (`READ DMA EXT` / `WRITE DMA EXT` are the only commands used).
  The size is capped at 2^32 - 1 sectors because the block API has 32-bit LBAs.
- **One command at a time, in slot 0**, with a 512-byte bounce buffer: fill
  the command header, the register FIS and one PRDT entry, clear `IS`/`SERR`,
  set `CI` bit 0, poll until `CI` bit 0 clears. `IS.TFES`, `TFD.ERR` or no
  completion in 30 s means failure. After an error the disk reported, the port
  is stopped, its error bits cleared and it is started again; after a timeout,
  or if the port does not start, the disk is reset first (COMRESET,
  `PxSCTL.DET`). Waits read the register a while and then count time with the
  polled timer, up to 10 s for a busy disk. Starting a port sets `FRE` before
  it waits for `BSY` to clear: the task file is only updated once the port can
  receive from the disk. On failure the call returns -1
  and `[AHCI] command failed or timed out` goes to the serial port.
- **Interrupts off for the whole command.** A sector takes microseconds, so
  the driver does not block the calling process, takes no lock and cannot be
  interleaved by the scheduler. This also makes the same functions safe for the
  crash path (`block_read_sector_polled()` maps to them) and for Safe Mode.
  Contrast with the ATA driver's IRQ wait, gate and kill handling
  (docs/filesystem.md): none of that is needed here because nothing ever sleeps
  inside the driver.
- **All buffers are static** (command list 1 KiB aligned, FIS area 256 B,
  command table 128 B, bounce 512 B), so the driver needs no PMM, no heap and
  no scheduler. That is what Safe Mode and the boot config need, and why the
  disk can be brought up at the same place in boot as the ATA one.
- **Before and after paging.** The ABAR sits near 4 GB. Before `vmm_init()`
  paging is off and the physical address is used directly. Right after
  `vmm_init()` (in `kmain`, and in Safe Mode's own initialisation) `block_vmm_ready()`
  maps the two pages of registers uncached into the kernel's device window with
  `vmm_map_mmio()` and the driver switches to that virtual address. The device
  window's page tables exist from `vmm_init()` on and are shared by every
  directory (docs/memory.md, "Address space"), so the mapping reaches every
  process whenever it is made.
- Reads and writes at or past the end of the disk fail without touching the
  controller.

Not done on purpose: NCQ and several slots (one command at a time is enough
for a disk whose callers are already serialised), interrupts (nothing waits),
hot-plug, port multipliers, ATAPI, a write-cache flush after each write
(`FLUSH CACHE EXT`; QEMU's raw backend has no volatile cache, and real
hardware is out of scope until it can be tested), and a second disk.

## QEMU

On the default `pc` machine the disk is IDE and the AHCI driver is not used.
Two ways to exercise it:

```
# a SATA disk behind an ICH9 AHCI controller, no IDE disk
qemu-system-i386 -cdrom build/booleos.iso -boot d -m 256M \
    -drive file=build/disk.img,format=raw,if=none,id=d0 \
    -device ich9-ahci,id=ahci -device ide-hd,drive=d0,bus=ahci.0

# the q35 chipset: a plain -drive if=ide disk lands on its AHCI controller
qemu-system-i386 -machine q35 -cdrom build/booleos.iso -boot d -m 256M \
    -drive file=build/disk.img,format=raw,if=ide
```

The roadmap said `-machine q35` was required; it is not, since QEMU can put an
`ich9-ahci` on the default machine. Under q35 the selftest's "Intel 440FX host
bridge" check fails by design (different chipset IDs), so the test case runs
the selftest on the default machine with the AHCI controller added.

## Tests

`make test`, case `ahci_disk` (`tools/test/cases/ahci_disk.py`):

1. AHCI-only boot: the `[AHCI] port 0: SATA disk, 65536 sectors` line,
   FAT16 mounted, `ls` shows `readme.txt`.
2. `run selftest` passes every selftest (file create, write, read, delete and
   directories go through the driver).
3. `mkdir` and `touch`, power off, boot the same image again: both are there.
4. IDE disk plus an AHCI disk: the IDE one is used, no `[AHCI]` line.
5. `-machine q35` with a plain `if=ide` drive: boots through the chipset's
   AHCI controller.

`safemode` walks Safe Mode (menu, disk info, hexdump, restricted shell) twice,
once with the IDE disk and once with the AHCI one: Safe Mode reads the disk
before paging, which the first run of the driver had to get right.

## Files

`kernel/drivers/ahci.c`, `kernel/drivers/ahci.h`, `kernel/hal.c` (`block_init`,
`block_vmm_ready`, `block_backend_name`, the backend switch), `kernel/main.c`,
`kernel/safemode.c`, `tools/test/cases/ahci_disk.py`, `tools/test/qemu_driver.py`
(`Vm(ahci=...)`).
