# Installing BooleOS on a disk (Phase 32-B)

Until 0.32 BooleOS ran only from its ISO, with a disk for files. The
installer puts the whole system on a disk of its own, which then boots with
no ISO at all.

## Using it

Boot the ISO on a machine (or VM) whose only disk is the one to install to,
and type at the shell:

```
run install
```

It prints the disk it found, the partition it makes and each file it copies,
and ends with `BooleOS is installed.` Power off, remove the ISO and boot from
the disk: GRUB shows the same menu as the ISO (minus the previous release
entry, which lives only on the ISO).

The installer refuses, and writes nothing, when:

- there is no disk (`no disk found`);
- the disk holds a FAT volume that the system mounted at boot (`in use`):
  BooleOS never writes raw sectors under a mounted file system;
- the disk is smaller than 36 MB;
- sector 0 holds data (`not empty`): a disk with a partition table or a file
  system the kernel cannot mount. `run install --force` erases it. There is
  no undo.

Only test images and spare disks should be installed to: writing a boot disk
is the one thing in BooleOS that can make a real machine unbootable.

## What it writes

| Where | What |
|-------|------|
| sector 0 (MBR) | GRUB's `boot.img` (the first 440 bytes; the jump at 0x66 that skips its drive fix-up becomes two NOPs, as `grub-install` does on a hard disk, so a BIOS that passes a floppy-looking drive number gets 0x80), the disk signature, and one partition entry: active, type 0x0C (FAT32 LBA), from sector 2048 to the end of the disk, at most 32 GB |
| sectors 1 to 2047 | GRUB's `core.img`, made at build time by `grub-mkimage` with the modules `biosdisk part_msdos fat normal multiboot2 vbe video_bochs video_cirrus boot` (GRUB's `all_video` without `vga`, see the comment in `tools/grub.cfg.in`) and the prefix `(hd0,msdos1)/boot/grub` (about 150 KB, 300 sectors) |
| the partition | an empty FAT32 volume (`SYS_DISK_FORMAT`, docs/filesystem.md "Formatting"), label `BOOLEOS` |
| `/boot/booleos.elf` | the kernel the ISO booted with |
| `/boot/ramfs.img` | the ramfs image the ISO booted with, copied from memory (`SYS_BOOT_IMAGE`) |
| `/boot/grub/grub.cfg` | the ISO's menu without the previous release entry |

The boot code is GRUB's own, never written by hand: the build (`tools/Makefile`)
copies `boot.img` from the host's GRUB (`/usr/lib/grub/i386-pc` or the
`grub2` paths) and runs `grub-mkimage` (or `grub2-mkimage`), and the four
install files go into the ramfs as `install-boot.img`, `install-core.img`,
`install-grub.cfg` and `install-kernel`, beside the `install` program. The
installer reads all of them before it writes anything.

The order of the writes is GRUB's core image, then the MBR, then the format,
then the files. A power cut in the middle leaves a disk that does not boot;
`run install` again starts over (with `--force` once the MBR was written,
since sector 0 then holds data).

## System calls

The installer is an ordinary program (`user/install.c`) on four calls added
for it in 0.32 (docs/syscalls.md, 46 to 49): `SYS_DISK_INFO`, `SYS_DISK_IO`
(raw sectors, only while no volume is mounted), `SYS_DISK_FORMAT` and
`SYS_BOOT_IMAGE`. Their structures (`kernel/disk_api.h`) carry their own size
and 64-bit sector numbers.

## Test

The `installer` case (docs/testing.md) boots the ISO with a blank 64 MB AHCI
disk, runs `install`, checks the MBR and the partition on the host
(`fsck.vfat`, mtools, the files equal to the build's), then boots that disk
alone (QEMU `-boot c`, no CD) and runs the selftest there. It also checks the
three refusals above.
