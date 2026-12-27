// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/kernel/fs/vfs.c — filesystem dispatcher */
#include "vfs.h"
#include "../nos_errno.h"
#include "fat16.h"
#include "../ramfs.h"
#include "../pipe.h"
#include "arch/cpu.h"
#include <stdint.h>

/* Another fd of the same file may have grown, rewritten or truncated it since
   this one last looked (vfs_write_all() frees the old chain): then first and
   size are stale, and reading by them would follow freed clusters. They are
   read from the directory entry again whenever the FAT changed. */
int vfs_refresh(vfs_fd_t *fd) {
    if (fd->backend != VFS_FAT16) return 0;
    uint32_t g = fat16_generation();
    if (fd->gen == g) return 0;
    uint32_t cluster = 0, size = 0;
    int r = fat16_find(fd->parent_cluster, fd->name, &cluster, &size, 0, 0);
    if (r < 0) return -NOS_EIO;
    if (r == 0) return -NOS_ENOENT;
    fd->first = cluster;
    fd->size  = size;
    if (fd->pos > size) fd->pos = size;
    fd->gen = g;   /* from before the lookup: a change during it is seen next time */
    return 0;
}

static void vfs_store_name(vfs_fd_t *fd, const char *name) {
    uint32_t i = 0;
    while (i < sizeof(fd->name) - 1 && name[i]) { fd->name[i] = name[i]; i++; }
    fd->name[i] = '\0';
}

int vfs_open(uint32_t cwd_cluster, const char *name, vfs_fd_t *fd) {
    if (!name || !fd) return -NOS_EINVAL;

    /* try ramfs first (flat namespace, no subdirectories) */
    uint32_t off, sz;
    if (ramfs_find(name, &off, &sz)) {
        fd->used    = 1;
        fd->backend = VFS_RAMFS;
        fd->first   = off;
        fd->size    = sz;
        fd->pos     = 0;
        fd->parent_cluster = 0;   /* unused for ramfs */
        vfs_store_name(fd, name);
        return 0;
    }

    /* then try FAT16 */
    if (fat16_available()) {
        uint32_t cluster = 0, size = 0, parent = 0;
        char short_name[FAT16_SHORT_MAX];
        uint32_t gen = fat16_generation();   /* before the lookup, as vfs_refresh() */
        int found = fat16_find(cwd_cluster, name, &cluster, &size, &parent, short_name);
        if (found == 1) {
            fd->used    = 1;
            fd->backend = VFS_FAT16;
            fd->first   = cluster;
            fd->size    = size;
            fd->pos     = 0;
            fd->parent_cluster = parent;
            fd->gen     = gen;
            vfs_store_name(fd, short_name);
            return 0;
        }
        if (found < 0) return -NOS_EIO;
        uint32_t dir = 0;
        if (fat16_resolve_dir(cwd_cluster, name, &dir) == 1) return -NOS_EISDIR;
    }

    return -NOS_ENOENT;
}

int vfs_create(uint32_t cwd_cluster, const char *name, vfs_fd_t *fd) {
    if (!name || !fd) return -NOS_EINVAL;

    /* already exists (ramfs or FAT16)? just open it */
    if (vfs_open(cwd_cluster, name, fd) == 0) return 0;

    if (!fat16_available()) return -NOS_ENODEV;

    uint32_t parent = 0;
    char short_name[FAT16_SHORT_MAX];
    int r = fat16_create(cwd_cluster, name, &parent, short_name);
    if (r < 0) return r;

    uint32_t cluster = 0, size = 0;
    uint32_t gen = fat16_generation();
    if (fat16_find(parent, short_name, &cluster, &size, 0, 0) != 1) return -NOS_EIO;

    fd->used    = 1;
    fd->backend = VFS_FAT16;
    fd->first   = cluster;
    fd->size    = size;
    fd->pos     = 0;
    fd->gen     = gen;
    fd->parent_cluster = parent;
    vfs_store_name(fd, short_name);
    return 0;
}

int vfs_read(vfs_fd_t *fd, char *buf, uint32_t len) {
    if (!fd || !fd->used) return -NOS_EBADF;
    if (!buf || len == 0) return -NOS_EINVAL;

    if (fd->backend == VFS_RAMFS) {
        if (!ramfs_base) return -NOS_ENODEV;
        uint32_t avail = fd->size - fd->pos;
        if (avail == 0) return 0;
        if (len > avail) len = avail;
        uint8_t *src = ramfs_base + fd->first + fd->pos;
        for (uint32_t i = 0; i < len; i++) buf[i] = (char)src[i];
        fd->pos += len;
        return (int)len;
    }

    if (fd->backend == VFS_FAT16) {
        /* held across both: a rewrite in between would free the chain
           and could give it to another file */
        fat16_hold();
        int r = vfs_refresh(fd);
        if (r == 0) r = fat16_read_at(fd->first, fd->pos, buf, len, fd->size);
        if (r > 0) fd->pos += (uint32_t)r;
        fat16_release();
        return r;
    }

    if (fd->backend == VFS_PIPE_READ)
        return pipe_read(fd->first, buf, len);

    return -NOS_EBADF;   /* the write end of a pipe */
}

int vfs_write(vfs_fd_t *fd, const char *buf, uint32_t len) {
    if (!fd || !fd->used) return -NOS_EBADF;

    if (fd->backend == VFS_PIPE_WRITE) {
        int r = pipe_write(fd->first, buf, len);
        return (r < 0) ? r : (int)len;   /* a pipe write is never short */
    }

    /* the boot image is read-only (EROFS); a pipe's read end takes no writes */
    if (fd->backend == VFS_RAMFS) return -NOS_EROFS;
    if (fd->backend != VFS_FAT16) return -NOS_EBADF;
    if (len == 0) return 0;
    fat16_hold();
    int rf = vfs_refresh(fd);
    if (rf < 0) { fat16_release(); return rf; }

    /* stream write: goes to fd->pos and advances it, so consecutive
       calls accumulate instead of each replacing the whole file */
    uint32_t first = fd->first, size = fd->size;
    int r = fat16_write_at(fd->parent_cluster, fd->name, fd->pos, buf, len, &first, &size);
    if (r >= 0) {
        fd->first = first;
        fd->size  = size;
        fd->pos  += (uint32_t)r;
        fd->gen   = fat16_generation();
    }
    fat16_release();
    return r;   /* fewer than len: the disk filled up or failed part way */
}

int vfs_write_all(vfs_fd_t *fd, const char *buf, uint32_t len) {
    if (!fd || !fd->used) return -NOS_EBADF;
    if (fd->backend == VFS_RAMFS) return -NOS_EROFS;
    if (fd->backend != VFS_FAT16) return -NOS_EBADF;
    int r = fat16_write_file(fd->parent_cluster, fd->name, buf, len);
    /* The old chain was freed and a new one may start elsewhere: refresh
       this fd's first cluster and size, or a later stream read or write on
       the same fd would follow freed clusters (found in Phase 31). */
    uint32_t cluster = 0, size = 0;
    uint32_t gen = fat16_generation();
    if (fat16_find(fd->parent_cluster, fd->name, &cluster, &size, 0, 0) == 1) {
        fd->first = cluster;
        fd->size  = size;
        if (fd->pos > size) fd->pos = size;
        fd->gen   = gen;
    }
    return r;
}

void vfs_close(vfs_fd_t *fd) {
    if (!fd) return;
    /* The entry is marked closed before its pipe end is released, in one
       interrupt-off section: two closers of one fd (the process itself and a
       kill) must not release the same reference twice. */
    uint32_t flags = irq_save();
    if (fd->used) {
        fd->used = 0;
        if (fd->backend == VFS_PIPE_READ)  pipe_release_read(fd->first);
        if (fd->backend == VFS_PIPE_WRITE) pipe_release_write(fd->first);
    }
    irq_restore(flags);
}

void vfs_dup(vfs_fd_t *fd) {
    if (!fd || !fd->used) return;
    if (fd->backend == VFS_PIPE_READ)  pipe_add_read_ref(fd->first);
    if (fd->backend == VFS_PIPE_WRITE) pipe_add_write_ref(fd->first);
}
