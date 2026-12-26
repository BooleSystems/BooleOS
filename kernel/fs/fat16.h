// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
#ifndef FAT16_H
#define FAT16_H

#include <stdint.h>

/* Longest name of one file or directory, and longest path, in bytes
   (without the '\0'). Since 0.35 names are long names (VFAT), not 8.3. */
#define FAT16_NAME_MAX 255
#define FAT16_PATH_MAX 255

/* An entry's key: FAT16_KEY_MARK and its 11 on-disk name bytes in hex, + '\0'.
   fat16_find() and fat16_create() return it and the calls that write an open
   file take it back, so they reach that entry again whatever its bytes are: a
   name read as text ("A B" shown as "A") can name another file. No new name
   can start with the mark (control characters are refused). */
#define FAT16_KEY_MARK  '\x01'
#define FAT16_SHORT_MAX 24

/* Reads the BPB from sector 0, caches the FAT in the heap.
   Returns 1 if a disk is present and FAT16 is valid, 0 otherwise. */
int fat16_init(void);

/* Looks for the volume again (volume_rescan()) and mounts it: after the
   installer wrote a partition table and formatted it (Phase 32-B). Only
   while nothing is mounted. Returns what fat16_init() returns. */
int fat16_remount(void);

/* Looks up a file by path ("/"-separated components, each matched against
   an entry's long name or its 8.3 name without regard to case, e.g.
   "docs/notes.txt"). dir_cluster is the base directory a relative
   path (one that doesn't start with "/") is resolved against — 0 means
   the root directory; pass the caller's cwd_cluster for a normal lookup.
   An absolute path (starting with "/") always resolves from the root
   regardless of dir_cluster. Fills *first_cluster and *size, and, if
   out_parent_cluster is non-NULL, the cluster of the directory that
   directly contains the entry (0 = root) — callers that need to write
   the file later (see vfs_fd_t.parent_cluster) cache this instead of
   re-resolving the whole path on every write. out_short (may be NULL,
   else FAT16_SHORT_MAX bytes) receives the entry's key (FAT16_KEY_MARK),
   for a long name — which names it unambiguously in later calls.
   Returns 1 if found, 0 if it doesn't exist (or names a directory, not
   a file), -1 if an I/O error prevented confirming (the caller must NOT
   treat -1 as "doesn't exist", or it risks creating duplicate entries). */
int fat16_find(uint32_t dir_cluster, const char *path,
                uint32_t *first_cluster, uint32_t *size,
                uint32_t *out_parent_cluster, char *out_short);

/* Reads len bytes from the file starting at byte offset pos in the cluster chain.
   Returns bytes read, or -1 on error.                                             */
int fat16_read_at(uint32_t first_cluster, uint32_t pos,
                  char *buf, uint32_t len, uint32_t file_size);

/* Returns the next cluster in the chain: an end-of-chain value (0xFFF7 and
   up on FAT16, 0x0FFFFFF7 and up on FAT32) ends it. */
uint32_t fat16_next_cluster(uint32_t cluster);

/* Size of a cluster in bytes. */
uint32_t fat16_bytes_per_cluster(void);

/* 1 if the driver initialized successfully. */
int fat16_available(void);

/* Changes whenever the FAT does (and on every mount). An open file's cached first cluster and
   size are only trusted while this is the value they were read at (vfs.c). */
uint32_t fat16_generation(void);

/* The file system lock, for a caller that needs two operations with no other
   process between them: a descriptor's cluster chain is looked up and then
   read. Nests with the lock each operation takes. */
void fat16_hold(void);
void fat16_release(void);
/* 16 or 32 once mounted (Phase 32), 0 if no volume is mounted. */
int fat16_type(void);
/* The msg() id of why the last fat16_init() failed, -1 if it did not fail
   for a reason it can name (no disk, a read error). */
int fat16_init_error(void);

/* Creates an empty entry (size=0) for path, if it doesn't exist yet, in
   the directory it names (same dir_cluster/path convention as
   fat16_find). Idempotent: if a FILE by that name already exists,
   returns 0 without changing anything. Fails if a DIRECTORY already
   exists under that name, or if an intermediate path component doesn't
   exist / isn't a directory. out_parent_cluster (may be NULL) receives
   the cluster of the containing directory, and out_short (may be NULL)
   its 8.3 name, same as fat16_find. A name that is not a plain 8.3 name
   with one case per part is stored as a long name with an alias
   ("FREEDO~1.WAD"); one FAT cannot hold (control characters, \ / : * ? " < > |,
   past 255 bytes, ending in a dot or a space) is -EINVAL.
   Returns 0 on success, or a negative NOS_* code: ENOENT (an
   intermediate component missing), EISDIR (name is a directory), EINVAL,
   ENOSPC (directory or disk full), EEXIST (no alias free), EIO, ENODEV. */
int fat16_create(uint32_t dir_cluster, const char *path, uint32_t *out_parent_cluster,
                 char *out_short);

/* Creates a new, empty subdirectory named by path (same dir_cluster/path
   convention as fat16_find), with freshly zeroed "." (points to itself)
   and ".." (points to the parent, 0 if the parent is the root) entries
   already written. Idempotent: if a DIRECTORY by that name already
   exists, returns 0 without changing anything. Fails if a FILE already
   exists under that name, or if an intermediate path component doesn't
   exist / isn't a directory.
   Returns 0 on success, -1 on error (parent directory full, disk full,
   an intermediate component missing, name collides with a file, or the
   disk is unavailable). */
int fat16_mkdir(uint32_t dir_cluster, const char *path);

/* Writes buf (len bytes) to the file named `name` (a single path
   component — no "/" — already resolved to live directly inside
   parent_cluster; 0 = root). Must already exist there.
   Frees the old chain, allocates a new one, writes the data, updates the FAT and dir entry.
   Returns 0 on success or a negative NOS_* code (nos_errno.h): ENODEV, EINVAL,
   ENOENT (the file is gone), EISDIR, ENOSPC, EIO.                            */
int fat16_write_file(uint32_t parent_cluster, const char *name, const char *buf, uint32_t len);

/* Positional counterpart of fat16_read_at(): writes len bytes at byte offset
   pos of the existing file `name` inside parent_cluster (same file addressing
   as fat16_write_file), WITHOUT replacing the rest of the file, extending the
   cluster chain and updating the dirent's size as needed. pos must be <= the
   current file size (no sparse files). Returns bytes written (== len, or
   fewer if the disk filled up or failed part way) or, when nothing was
   written, a negative NOS_* code as for fat16_write_file. The optional
   out params receive the file's first cluster and size afterward.           */
int fat16_write_at(uint32_t parent_cluster, const char *name, uint32_t pos,
                   const char *buf, uint32_t len,
                   uint32_t *out_first_cluster, uint32_t *out_size);

/* Iterates valid entries of the directory at dir_cluster (0-based; 0 =
   root). "." and ".." are never returned. Fills name (the long name when
   there is one, cut to name_size - 1 bytes + '\0'), *size, and, if is_dir is non-NULL, whether the entry is itself
   a directory (in which case *size is always 0 and should be ignored).
   Returns 1 if an entry was found at index idx, 0 if there are no more. */
int fat16_readdir(uint32_t dir_cluster, uint32_t idx, char *name, uint32_t name_size,
                   uint32_t *size, uint8_t *is_dir);

/* Resolves path (same dir_cluster/path convention as fat16_find) to the
   cluster of the DIRECTORY it names — used by both "cd" (SYS_CHDIR) and
   "ls <path>" (SYS_READDIR). "" and "/" resolve to the root (cluster 0)
   without touching disk.
   Returns 1 (and fills *out_cluster) on success, 0 if it doesn't exist,
   -1 on I/O error, -2 if it exists but names a file, not a directory. */
int fat16_resolve_dir(uint32_t cwd_cluster, const char *path, uint32_t *out_cluster);
/* chdir: resolve path from *cwd and store the result in *cwd under one lock: 1 and *cwd changed, 0 missing, -2 not a directory, -1 I/O error. */
int fat16_chdir(uint32_t *cwd, const char *path);

/* Reconstructs the absolute path ("/", "/FOO", "/FOO/BAR") of the
   directory at dir_cluster into out (NUL-terminated), by walking up
   through each directory's ".." entry — the only place a directory's
   name lives is its parent's dirent, so the path is not stored anywhere.
   Names come back as `ls` shows them: the long name, or the 8.3 name in
   the case its entry keeps. dir_cluster 0 is "/" and needs no disk.
   Returns the path length (excluding the '\\0'), or -1 if out is too
   small, the ".." chain is corrupt/too deep (>16 levels), or on I/O
   error. */
int fat16_get_path(uint32_t dir_cluster, char *out, uint32_t out_size);

/* Encodes one path component into the 11-byte on-disk 8.3 form (uppercase,
   space-padded, "." and ".." kept as-is) — the same encoding every lookup
   uses, so two spellings of one name ("a.txt", "A.TXT") compare equal. */
void fat16_name83(const char *name, uint8_t out[11]);

/* Asked by fat16_unlink()/fat16_rmdir(), with interrupts off, whether the
   entry about to be deleted is still in use: parent_cluster/name83 (its
   8.3 name as stored: the alias, for a long name) identify the entry, first_cluster is its data (or, for a directory, the directory
   itself), is_dir tells which. Return nonzero to refuse the deletion. */
typedef int (*fat16_busy_fn)(uint32_t parent_cluster, const uint8_t name83[11],
                             uint32_t first_cluster, int is_dir);

/* Deletes the FILE at path (same dir_cluster/path convention as fat16_find):
   marks its dirent 0xE5 and returns its cluster chain to the FAT's free list
   (every FAT copy). Returns 0 on success, -1 if it doesn't exist, is a
   directory, busy() says it is in use, or on I/O error. */
int fat16_unlink(uint32_t dir_cluster, const char *path, fat16_busy_fn busy);

/* Deletes the EMPTY directory at path: refuses the root, "." and "..", a
   file, and a directory holding anything besides its "." / ".." entries and
   deleted/free slots; otherwise same as fat16_unlink(). Returns 0 or -1. */
int fat16_rmdir(uint32_t dir_cluster, const char *path, fat16_busy_fn busy);

/* Renames or moves the entry at old_path to new_path (both resolved like
   fat16_find, on the same volume), keeping its data where it is (0.35).
   Returns 0, -NOS_ENOENT (old_path or new_path's directory missing),
   -NOS_EEXIST (another entry already has the new name; nothing is
   replaced), -NOS_EINVAL (a name FAT cannot hold, ".", "..", or a
   directory into itself), -NOS_EBUSY (busy() says the file is open),
   -NOS_ENOSPC, -NOS_ENODEV or -NOS_EIO. A directory that is someone's cwd
   may move: a cwd is kept as a cluster, which does not change. */
int fat16_rename(uint32_t dir_cluster, const char *old_path, const char *new_path,
                 fat16_busy_fn busy);

/* process_exit() calls this: a process killed in the middle of a file system
   call gives the lock back (Phase 30). */
struct process;
/* 1 while the process is inside a file system operation (holds the lock). */
int fat16_held_by(const struct process *process);
void fat16_process_exited(struct process *process);

#endif
