# BooleOS

**English** | [Português](translations/README.pt-BR.md) | [Español](translations/README.es.md) | [简体中文](translations/README.zh-CN.md) | [हिन्दी](translations/README.hi.md) | [Français](translations/README.fr.md)

```
  ____                 _         ___   ____  
 | __ )   ___    ___  | |  ___  / _ \ / ___| 
 |  _ \  / _ \  / _ \ | | / _ \| | | |\___ \ 
 | |_) || (_) || (_) || ||  __/| |_| | ___) |
 |____/  \___/  \___/ |_| \___| \___/ |____/ 

 BooleOS v1.0.0-rc.6 - Phase 35: ABI 1.0 release candidate
```

BooleOS is a small operating system for PCs, written from zero. It has its own kernel, so there is no Linux or BSD underneath. You start it, you get a launcher, and from there a shell, a text editor and DOOM.

It is a hobby project. All of the code is written by AI (Claude), under the direction of the project's owner.

## What you can do with it

**Start programs.** It boots into **Raster**, a graphical launcher you drive with the keyboard or the mouse. The Super (Windows) key brings Raster back over whatever is running, and the program underneath waits where it was. If you prefer to type, leave Raster and you are at the shell.

**Work with files.** The shell lists and enters folders, copies, moves and deletes files, joins programs with pipes, redirects their input and output, and takes several commands on one line. `edit` is a small text editor. Files live on a real disk (FAT16 or FAT32), so they are still there after a reboot.

**Play DOOM.** Type `run doom`, or pick DOOM in Raster: BooleOS comes with the first level of Freedoom (censored). For the whole game, put your own `doom1.wad` or Freedoom on the disk. Saving and loading work. There is no sound and no mouse in the game.

**Look around the machine.** `ps` shows what is running, `mem` how much memory is free, `lspci` the hardware it found, and `ping` checks whether another machine on the network answers.

**Install it.** `run install` puts BooleOS on a blank disk, which then boots on its own, without the ISO.

**Write programs for it.** The SDK has a template, a C library and a guide. A program you build can go on the disk and run without rebuilding the system.

## When something goes wrong

A program that crashes is closed and the rest keeps running. If the system itself fails, or does not manage to start three times in a row, it comes back in **Safe Mode**: a plain menu where you can see what happened, look at the disk and reboot. The boot menu also keeps the previous version around, in case a new one does not work on your machine.

## What it runs on

A PC with a 32-bit x86 processor, or anything that emulates one. It takes keyboards and mice over PS/2 or USB, and disks on IDE or SATA.

## Try it

The quickest way is in your browser: [try BooleOS on the site](https://boolesystems.github.io/booleos/try/), with nothing to install.

To run it on your own machine you do not need to compile anything. Download the zip from the newest release on the [releases page](https://github.com/BooleSystems/BooleOS/releases), install [QEMU](https://www.qemu.org/download/) and follow the `README.txt` inside. The [quick start](docs/quickstart.md) has the same steps with more detail. At the prompt, `help` lists the commands.

## What it is not

You cannot use BooleOS in place of your everyday system. There is no web browser, no sound and no Wi-Fi, and it is tested in emulators (QEMU and Bochs), not yet on real PCs. It runs only its own programs.

To run BooleOS programs on Linux or Windows, without a virtual machine, there is [Balun](https://github.com/BooleSystems/balun).

## Where it is going

This is a release candidate for version 1.0: from 1.0 on, a program built for BooleOS should keep working on every later 1.x release. The [roadmap](ROADMAP.md) says what is left.

## For developers

How it works, how to build it and how to write programs for it are in [the documentation](docs/README.md). To contribute, read [CONTRIBUTING.md](CONTRIBUTING.md).

## License

GPL-3.0-or-later, with an exception so that your programs for BooleOS do not have to be GPL. The libraries programs link against and the SDK template are MIT. Releases up to 0.24.2 were MIT. Details in [LICENSE](LICENSE).
