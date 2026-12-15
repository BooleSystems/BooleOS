// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/user/install.c - installs BooleOS on the disk (Phase 32-B,
   docs/install.md).

   Run from the install media (the ISO), with the target disk as the only
   disk. Usage: `run install` or `run install --force`.

   1. Refuses a disk that is not blank (anything in sector 0: a partition
      table, a boot sector, any data) unless --force, and a disk with a
      mounted volume always (its files are in use).
   2. Writes GRUB's core image (install-core.img, built by grub-mkimage
      with the prefix (hd0,msdos1)/boot/grub) to sectors 1 onward, then the
      MBR: GRUB's boot code (the first 440 bytes of install-boot.img) and
      one active FAT32 partition (type 0x0C) from sector 2048 to the end of
      the disk, at most 32 GB.
   3. Formats the partition as FAT32 (the kernel does it and mounts it) and
      copies /boot/booleos.elf, /boot/ramfs.img (the image the system
      booted with) and /boot/grub/grub.cfg.

   Nothing is written before every check has passed. */
#include "lib/booleos.h"

#define PART_START     2048u
#define MAX_PART       (32u * 1024u * 1024u * 2u)   /* 32 GB in sectors */
#define MIN_PART       70000u                       /* about 34 MB: FAT32 needs 65525 clusters */

static uint8_t g_sec[512];
static uint8_t g_core[PART_START * 512u];           /* sectors 1..2047 at most */
static char    g_buf[16384];

static void say(const char *s) { nos_write(1, s, (unsigned)strlen(s)); }

static void fail(const char *what) {
    say("install: ");
    say(what);
    say("\n");
    nos_exit(1);
}

static void say_err(const char *what, int e) {
    printf("install: %s (error %d)\n", what, -e);
    nos_exit(1);
}

static int disk_io(uint32_t op, uint32_t lba, void *buf, uint32_t count) {
    nos_disk_io_t req;
    memset(&req, 0, sizeof req);
    req.size = sizeof req;
    req.op = op;
    req.lba = lba;
    req.buf = (uint64_t)(uintptr_t)buf;
    req.count = count;
    return nos_disk_io(&req);
}

/* Reads a whole ramfs file into buf; returns its size, or -1 if it is
   missing or larger than max. */
static int read_file(const char *name, uint8_t *buf, unsigned max) {
    int fd = nos_open(name);
    if (fd < 0) return -1;
    unsigned n = 0;
    for (;;) {
        if (n == max) {             /* full: only end of file may follow */
            char extra;
            int r = nos_read(fd, &extra, 1);
            nos_close(fd);
            return r == 0 ? (int)n : -1;
        }
        int r = nos_read(fd, (char *)buf + n, max - n);
        if (r < 0) { nos_close(fd); return -1; }
        if (r == 0) break;
        n += (unsigned)r;
    }
    nos_close(fd);
    return (int)n;
}

/* Copies the ramfs file src to the disk file dst. */
static void copy_file(const char *src, const char *dst) {
    int in = nos_open(src);
    if (in < 0) { printf("install: %s is missing from the install media\n", src); nos_exit(1); }
    int out = nos_create(dst);
    if (out < 0) say_err(dst, out);
    unsigned total = 0;
    for (;;) {
        int r = nos_read(in, g_buf, sizeof g_buf);
        if (r < 0) say_err(src, r);
        if (r == 0) break;
        int w = nos_write(out, g_buf, (unsigned)r);
        if (w != r) say_err(dst, w < 0 ? w : -NOS_ENOSPC);   /* short: the disk is full */
        total += (unsigned)r;
    }
    nos_close(in);
    nos_close(out);
    printf("  %s (%u bytes)\n", dst, total);
}

/* Copies the ramfs image itself (SYS_BOOT_IMAGE). */
static void copy_boot_image(const char *dst) {
    int out = nos_create(dst);
    if (out < 0) say_err(dst, out);
    uint32_t off = 0;
    for (;;) {
        int r = nos_boot_image(off, g_buf, sizeof g_buf);
        if (r < 0) say_err("reading the ramfs image", r);
        if (r == 0) break;
        int w = nos_write(out, g_buf, (unsigned)r);
        if (w != r) say_err(dst, w < 0 ? w : -NOS_ENOSPC);   /* short: the disk is full */
        off += (uint32_t)r;
    }
    nos_close(out);
    if (off == 0) fail("the system booted with no ramfs image");
    printf("  %s (%u bytes)\n", dst, off);
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

void _start(void) {
    char arg[256];   /* a path of up to 255 bytes (0.35) */
    int force = 0;
    int n = nos_getarg(arg, sizeof arg);
    if (n > 0 && arg[0]) {
        if (strcmp(arg, "--force") == 0) force = 1;
        else fail("usage: install [--force]");
    }

    nos_disk_info_t info;
    memset(&info, 0, sizeof info);
    info.size = sizeof info;
    int e = nos_disk_info(&info);
    if (e < 0) say_err("cannot read the disk information", e);
    if (!(info.flags & NOS_DISK_PRESENT)) fail("no disk found");
    if (info.flags & NOS_DISK_MOUNTED)
        fail("the disk holds a FAT volume that is in use; install writes only to a disk with no mounted volume");
    if (info.sectors <= PART_START + MIN_PART)
        fail("the disk is too small (at least 36 MB)");
    uint32_t part = (uint32_t)(info.sectors - PART_START);
    if (info.sectors - PART_START > MAX_PART) part = MAX_PART;

    e = disk_io(NOS_DISK_READ, 0, g_sec, 1);
    if (e < 0) say_err("cannot read sector 0", e);
    int blank = 1;
    for (int i = 0; i < 512; i++) if (g_sec[i]) { blank = 0; break; }
    if (!blank && !force)
        fail("the disk is not empty (sector 0 holds data); run install --force to erase it");

    /* the install files, all read before anything is written */
    static uint8_t boot[512];
    if (read_file("install-boot.img", boot, sizeof boot) != 512)
        fail("install-boot.img is missing from the install media");
    int core = read_file("install-core.img", g_core, sizeof g_core);
    if (core <= 512) fail("install-core.img is missing from the install media, or too big");
    uint32_t core_sectors = ((uint32_t)core + 511u) / 512u;
    for (uint32_t i = (uint32_t)core; i < core_sectors * 512u; i++) g_core[i] = 0;

    printf("Installing BooleOS on the %s disk (%u MB): FAT32 partition of %u MB at sector %u.\n",
           info.backend, (unsigned)(info.sectors / 2048u), (unsigned)(part / 2048u), PART_START);

    /* 1. GRUB's core image in the gap before the partition */
    for (uint32_t s = 0; s < core_sectors; s += NOS_DISK_IO_MAX) {
        uint32_t c = core_sectors - s < NOS_DISK_IO_MAX ? core_sectors - s : NOS_DISK_IO_MAX;
        e = disk_io(NOS_DISK_WRITE, 1 + s, g_core + s * 512u, c);
        if (e < 0) say_err("writing GRUB's core image", e);
    }

    /* 2. the MBR: GRUB's boot code, then one partition. boot.img keeps its
       defaults: core image at sector 1, boot drive from the BIOS (0xff).
       The jump at 0x66 that skips the drive fix-up becomes two NOPs, as
       grub-install does on a hard disk, so a BIOS that passes a
       floppy-looking drive number gets 0x80 and still boots. */
    memset(g_sec, 0, sizeof g_sec);
    memcpy(g_sec, boot, 440);
    g_sec[0x66] = 0x90;
    g_sec[0x67] = 0x90;
    uint64_t now = 0;
    nos_clock(NOS_CLOCK_MONOTONIC, &now);
    put32(g_sec + 440, 0xB0010000u ^ (uint32_t)now);      /* disk signature */
    uint8_t *pe = g_sec + 446;
    pe[0] = 0x80;                                          /* active */
    pe[1] = 0xFE; pe[2] = 0xFF; pe[3] = 0xFF;              /* CHS: use the LBA fields */
    pe[4] = 0x0C;                                          /* FAT32 with LBA */
    pe[5] = 0xFE; pe[6] = 0xFF; pe[7] = 0xFF;
    put32(pe + 8, PART_START);
    put32(pe + 12, part);
    g_sec[510] = 0x55;
    g_sec[511] = 0xAA;
    e = disk_io(NOS_DISK_WRITE, 0, g_sec, 1);
    if (e < 0) say_err("writing the partition table", e);

    /* 3. the file system */
    nos_disk_format_t fmt;
    memset(&fmt, 0, sizeof fmt);
    fmt.size = sizeof fmt;
    fmt.start = PART_START;
    fmt.sectors = part;
    memcpy(fmt.label, "BOOLEOS", 8);
    e = nos_disk_format(&fmt);
    if (e < 0) say_err("formatting the partition", e);
    say("Formatted FAT32. Copying files:\n");

    if ((e = nos_mkdir("/boot")) < 0) say_err("/boot", e);
    if ((e = nos_mkdir("/boot/grub")) < 0) say_err("/boot/grub", e);
    copy_file("install-kernel", "/boot/booleos.elf");
    copy_boot_image("/boot/ramfs.img");
    copy_file("install-grub.cfg", "/boot/grub/grub.cfg");

    say("BooleOS is installed. Power off, remove the install media and boot from the disk.\n");
    nos_exit(0);
}
