@TITLE@

This package runs BooleOS without compiling anything. You need QEMU, the
x86-64 system emulator (the program called qemu-system-x86_64). Downloads for
every platform are at https://www.qemu.org/download/.

Files
-----

  booleos.iso   the bootable system image (BIOS and UEFI)
  disk.img      a blank 32 MB FAT16 disk (holds your files between runs)
  README.txt    this file

Run it
------

Extract the zip, open a terminal in the extracted folder and run:

    qemu-system-x86_64 -boot d -cdrom booleos.iso -drive file=disk.img,format=raw,if=ide -m 256M -serial stdio -no-shutdown

A window shows the GRUB menu, then the boot log and a shell prompt (> ). The
terminal you started QEMU from shows the kernel's serial log.

The GRUB menu has four entries: the normal boot (the default, after 3
seconds), a serial debug boot, Safe Mode, and the previous release's kernel.

At the prompt, type help for the list of commands. Some to try: ls, cat, mkdir,
touch, edit <file> (Ctrl+S saves, Ctrl+Q quits), mem, ps, lspci, fetch, ping 10.0.2.2, and
run selftest, the automated test suite (every line should say PASS).

QEMU gives the guest an e1000 network card on its own by default, so ping
10.0.2.2 (QEMU's gateway) works with the command above.

If QEMU captures your keyboard or mouse, press Ctrl+Alt+G to release it.

To start with an empty disk again, extract disk.img from the zip again.

Source code and documentation: https://github.com/BooleSystems/BooleOS
License: GPL-3.0-or-later for the kernel (programs that only use the system
calls are not covered), LGPL-3.0-or-later for the libraries. See LICENSE in the
repository.
