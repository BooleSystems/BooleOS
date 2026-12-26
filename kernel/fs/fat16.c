// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/kernel/fs/fat16.c — FAT16 and FAT32 read/write, subdirectories,
   over the HAL's block device. The file keeps its FAT16 name (and the
   fat16_* API) from before Phase 32: one implementation serves both types,
   picked at mount time from the cluster count, so a fix lands in both by
   construction (docs/filesystem.md, "FAT32"). */
#include "fat16.h"
#include "../nos_errno.h"
#include "../hal.h"
#include "volume.h"
#include "../messages.h"
#include "../memory/heap.h"
#include "../process.h"
#include "../scheduler.h"
#include "arch/cpu.h"
#include <stdint.h>

/* ── BPB (BIOS Parameter Block) — fixed on-disk layout ─────── */
typedef struct __attribute__((packed)) {
    uint8_t  jmp[3];
    uint8_t  oem[8];
    uint16_t bytes_per_sector;
    uint8_t  sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t  num_fats;
    uint16_t root_entry_count;
    uint16_t total_sectors_16;
    uint8_t  media;
    uint16_t fat_size_sectors;
    uint16_t sectors_per_track;
    uint16_t num_heads;
    uint32_t hidden_sectors;
    uint32_t total_sectors_32;
} bpb_t;

/* FAT32's extended BPB, right after the common part (offset 36). */
typedef struct __attribute__((packed)) {
    uint32_t fat_size_32;
    uint16_t ext_flags;      /* bit 7: only one FAT is active (not supported) */
    uint16_t fs_version;     /* must be 0 */
    uint32_t root_cluster;
    uint16_t fsinfo_sector;
    uint16_t backup_boot_sector;
} bpb32_t;

#define FSINFO_LEAD   0x41615252u
#define FSINFO_STRUC  0x61417272u
#define FSINFO_TRAIL  0xAA550000u
#define FSINFO_UNKNOWN 0xFFFFFFFFu

/* The whole FAT is cached in the kernel heap. Above this size the volume is
   refused instead of eating the heap (a FAT32 volume with 4 KB clusters
   reaches it at about 16 GB); docs/filesystem.md. */
#define FAT_CACHE_MAX_BYTES (16u * 1024u * 1024u)

/* ── FAT dir entry (32 bytes) ───────────────────────────────── */
typedef struct __attribute__((packed)) {
    uint8_t  name[8];
    uint8_t  ext[3];
    uint8_t  attr;
    uint8_t  reserved[8];
    uint16_t first_cluster_hi;   /* FAT32: high 16 bits of the first cluster; 0 on FAT16 */
    uint16_t time;
    uint16_t date;
    uint16_t first_cluster;
    uint32_t size;
} fat16_dirent_t;

#define ATTR_VOLUME_ID 0x08
#define ATTR_DIRECTORY 0x10
#define ATTR_ARCHIVE   0x20
#define DIRENT_EMPTY   0x00
#define DIRENT_DELETED 0xE5

/* ── global state ──────────────────────────────────────────── */
static int      g_ready             = 0;
static uint32_t g_fat_start_lba     = 0;
static uint32_t g_root_start_lba    = 0;
static uint32_t g_data_start_lba    = 0;
static uint32_t g_root_sector_count = 0;
static uint32_t g_sectors_per_cluster = 0;
static void     *g_fat              = 0;   /* FAT cached in the heap: uint16_t or uint32_t entries */
static uint32_t  g_fat_size_sectors = 0;
static uint32_t  g_total_clusters   = 0;   /* highest valid cluster number + 1 */
static uint8_t   g_num_fats         = 0;
static uint32_t  g_fat_type         = 0;   /* 16 or 32 */
static uint32_t  g_eoc              = 0;   /* end-of-chain mark written: 0xFFFF / 0x0FFFFFFF */
static uint32_t  g_root_clus        = 0;   /* FAT32: first cluster of the root directory */
static uint32_t  g_fsinfo_lba       = 0;   /* FAT32: FSInfo sector, 0 if none */
static uint32_t  g_free_count       = 0;   /* free clusters, kept current by alloc/free */
static uint32_t  g_next_free        = 2;   /* where the next allocation starts looking */
static uint8_t  *g_fat_dirty        = 0;
static int       g_init_error       = -1;  /* msg id of why the last mount failed, -1 for none */   /* one bit per FAT sector changed since the last flush */

/* FAT entry access. Everything in this file goes through these three, so
   the 16/32-bit difference lives here only. FAT32 entries are 28 bits: the
   top 4 are reserved and kept as they are on a write (FAT spec). */
static uint32_t fat_get(uint32_t c) {
    /* An index outside the table, or a link that points outside the volume,
       reads as an end-of-chain mark, so a damaged or hostile FAT cannot send
       a caller to a cluster (and a sector) that does not exist. Values 0
       (free), 1 and the reserved/end range are returned as they are. */
    if (c >= g_total_clusters) return g_eoc;
    uint32_t v = g_fat_type == 32 ? ((uint32_t *)g_fat)[c] & 0x0FFFFFFFu
                                  : ((uint16_t *)g_fat)[c];
    uint32_t end = g_fat_type == 32 ? 0x0FFFFFF7u : 0xFFF7u;
    if (v >= g_total_clusters && v < end) return g_eoc;
    return v;
}

static void fat_mark_dirty(uint32_t c) {
    uint32_t sector = (c * (g_fat_type == 32 ? 4u : 2u)) / 512u;
    if (g_fat_dirty && sector < g_fat_size_sectors)
        g_fat_dirty[sector / 8] |= (uint8_t)(1u << (sector % 8));
}

/* Changes whenever the FAT does (and on every mount): an open file's cached first cluster and
   size are only trusted while this is the value they were read at (vfs.c). */
static uint32_t g_fat_gen = 1;

uint32_t fat16_generation(void) { return g_fat_gen; }

static void fat_set(uint32_t c, uint32_t v) {
    if (c >= g_total_clusters) return;   /* never write outside the cached FAT */
    g_fat_gen++;
    if (g_fat_type == 32) {
        uint32_t *e = &((uint32_t *)g_fat)[c];
        *e = (*e & 0xF0000000u) | (v & 0x0FFFFFFFu);
    } else {
        ((uint16_t *)g_fat)[c] = (uint16_t)v;
    }
    fat_mark_dirty(c);
}

/* An entry value that ends a chain (or is the bad-cluster mark). */
static int fat_is_end(uint32_t v) {
    return g_fat_type == 32 ? v >= 0x0FFFFFF7u : v >= 0xFFF7u;
}

/* A directory entry's first cluster. On FAT32 a directory entry that names
   the root directory's own cluster is read as 0, the same "root" value the
   rest of the file uses on both types (a ".." of a child of the root holds 0
   on disk already, as the spec says). */
static uint32_t de_first(const fat16_dirent_t *e) {
    uint32_t c = e->first_cluster;
    if (g_fat_type == 32) {
        c |= (uint32_t)e->first_cluster_hi << 16;
        if (c == g_root_clus) c = 0;
    }
    return c;
}

static void de_set_first(fat16_dirent_t *e, uint32_t cluster) {
    e->first_cluster    = (uint16_t)(cluster & 0xFFFFu);
    e->first_cluster_hi = g_fat_type == 32 ? (uint16_t)(cluster >> 16) : 0;
}

/* ── helpers ────────────────────────────────────────────────── */

static uint8_t sector_buf[512];   /* working buffer (static): raw file data */
static uint8_t dir_buf[512];      /* working buffer (static): directory sectors —
                                      reused (never nested) by dir_lookup, dir_insert,
                                      fat16_readdir, fat16_mkdir and fat16_write_file.
                                      Kept as a module-level static rather than a
                                      per-function local: several of these functions
                                      build/zero a whole 512-byte sector at once, and
                                      this file runs on the small per-process kernel
                                      stack (PROCESS_STACK_SIZE, kernel/process.h) —
                                      stacking several such locals across a nested
                                      call chain (e.g. fat16_mkdir -> dir_insert) adds
                                      up fast on bare metal. Safe to share: every use
                                      writes the sector it needs and either returns or
                                      moves on before any other function touches it —
                                      none of these call chains need two live sectors
                                      of *this* buffer at once (fat16_write_file's own
                                      dirent-vs-payload split instead keeps sector_buf
                                      separate from dir_buf, since those two truly are
                                      needed at the same time — see that function). */

static uint8_t fat16_toupper(uint8_t c) {
    return (c >= 'a' && c <= 'z') ? (uint8_t)(c - 32) : c;
}

/* Converts "name.ext" → 11-byte FAT-style array (spaces, uppercase) */
static void to_8_3(const char *name, uint8_t out[11]) {
    for (int i = 0; i < 11; i++) out[i] = ' ';

    /* "." and ".." are reserved directory-navigation names, not a
       filename with an empty base and a "." extension — encode them
       directly instead of running them through the name/extension
       split below, which treats the very first '.' as the extension
       separator and would otherwise silently produce the WRONG 8.3
       bytes for both (all-spaces for ".", garbage for ".."). That
       would make dir_lookup() never find the "." / ".." entries
       fat16_mkdir writes with this same direct encoding, breaking
       "cd ." and "cd .." (and any path that walks through them)
       inside every subdirectory, not just at the root. */
    if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) {
        out[0] = '.';
        if (name[1] == '.') out[1] = '.';
        return;
    }

    int i = 0;
    /* base name: up to 8 chars, stopping early at '.' if there is one */
    while (*name && *name != '.' && i < 8)
        out[i++] = fat16_toupper((uint8_t)*name++);

    /* If the base name was longer than 8 characters, the loop above
       stopped at the 8-char cap with `name` sitting mid-string (e.g.
       on the '_' of "selftest_tmp.txt") instead of on the real '.' —
       it never got a chance to see whether an extension exists further
       along. Skip ahead to find it (or confirm there isn't one) before
       deciding: without this, two names that only differ after the
       8th character before a '.' (like "selftest_tmp.txt" and
       "selftest_dir", both "selftest" for their first 8 chars) would
       silently produce the SAME 8.3 name and collide on disk — the
       extension wasn't just truncated, it was never even looked for. */
    while (*name && *name != '.') name++;

    /* extension: up to 3 chars after the '.', if any */
    if (*name == '.') {
        name++;
        int k = 8;
        while (*name && k < 11)
            out[k++] = fat16_toupper((uint8_t)*name++);
    }
}

/* ── public API ────────────────────────────────────────────── */

/* Frees what a failed or repeated mount left behind. */
static void fat_release_cache(void) {
    if (g_fat)       { kfree(g_fat);       g_fat = 0; }
    if (g_fat_dirty) { kfree(g_fat_dirty); g_fat_dirty = 0; }
}

int fat16_init(void) {
    g_ready = 0;
    g_init_error = -1;
    g_fat_gen++;
    fat_release_cache();

    /* The volume may start inside an MBR partition (volume.h). */
    uint32_t base = volume_base();
    if (block_read_sector(base, sector_buf) < 0) return 0;

    bpb_t *bpb = (bpb_t *)sector_buf;
    const bpb32_t *bpb32 = (const bpb32_t *)(sector_buf + 36);

    /* minimal sanity check */
    if (bpb->bytes_per_sector != 512) return 0;
    if (bpb->num_fats == 0)           return 0;
    if (bpb->sectors_per_cluster == 0) {
        /* would divide by zero in the cluster count below and break every
           cluster -> LBA computation afterward; fail before any state is
           set. fat16_init_error() names it; kmain prints it before "no FAT16 or FAT32 disk". */
        g_init_error = MSG_FAT16_INVALID_BPB;
        return 0;
    }

    if (bpb->sectors_per_cluster & (bpb->sectors_per_cluster - 1)) {   /* not a power of two */
        g_init_error = MSG_FAT16_INVALID_BPB;
        return 0;
    }
    uint32_t fat_size = bpb->fat_size_sectors ? bpb->fat_size_sectors : bpb32->fat_size_32;
    if (fat_size == 0) return 0;
    uint32_t total_sec = bpb->total_sectors_16 ? bpb->total_sectors_16 : bpb->total_sectors_32;
    uint32_t root_sectors = ((uint32_t)bpb->root_entry_count * 32 + 511) / 512;
    /* 64-bit: a hostile BPB (fat_size near 2^32, 255 FATs) must not wrap the
       size of the metadata or of the FAT cache below. */
    uint64_t meta64 = (uint64_t)bpb->reserved_sectors + (uint64_t)bpb->num_fats * fat_size + root_sectors;
    if (bpb->reserved_sectors == 0 || meta64 >= total_sec) return 0;
    uint32_t meta = (uint32_t)meta64;
    /* The volume must lie inside its partition (or the disk): every sector
       number computed from this BPB is then inside it as well. */
    uint32_t vol_limit = volume_sectors();
    if (vol_limit && total_sec > vol_limit) {
        g_init_error = MSG_FAT16_INVALID_BPB;
        return 0;
    }
    uint32_t data_clusters = (total_sec - meta) / bpb->sectors_per_cluster;

    /* The FAT type comes from the cluster count alone, as the FAT spec says
       (not from the label or from which size field is set). */
    if (data_clusters < 4085) {
        g_init_error = MSG_FAT_UNSUPPORTED_FAT12;
        return 0;
    }
    uint32_t type = data_clusters < 65525 ? 16 : 32;
    if (type == 32) {
        if (bpb->root_entry_count != 0 || bpb->fat_size_sectors != 0 ||
            bpb32->fs_version != 0 || bpb32->root_cluster < 2 ||
            bpb32->root_cluster >= data_clusters + 2) {
            g_init_error = MSG_FAT_INVALID_FAT32;
            return 0;
        }
        if (bpb32->ext_flags & 0x80) {
            /* Only one FAT active: every writer here keeps all copies the
               same, so mounting this would turn the copies back into
               mirrors behind the formatter's back. */
            g_init_error = MSG_FAT_SINGLE_FAT;
            return 0;
        }
    }

    uint32_t entry_bytes = type == 32 ? 4 : 2;
    if ((uint64_t)fat_size * 512 > FAT_CACHE_MAX_BYTES) {
        g_init_error = MSG_FAT_TOO_BIG;
        return 0;
    }
    uint32_t fat_bytes = fat_size * 512;

    g_fat_type            = type;
    g_eoc                 = type == 32 ? 0x0FFFFFFFu : 0xFFFFu;
    g_sectors_per_cluster = bpb->sectors_per_cluster;
    g_num_fats            = bpb->num_fats;
    g_fat_start_lba       = base + bpb->reserved_sectors;
    g_fat_size_sectors    = fat_size;
    g_root_start_lba      = g_fat_start_lba + (uint32_t)bpb->num_fats * fat_size;
    g_root_sector_count   = root_sectors;
    g_data_start_lba      = g_root_start_lba + g_root_sector_count;
    g_root_clus           = type == 32 ? bpb32->root_cluster : 0;
    g_fsinfo_lba          = (type == 32 && bpb32->fsinfo_sector != 0 &&
                             bpb32->fsinfo_sector != 0xFFFF &&
                             bpb32->fsinfo_sector < bpb->reserved_sectors)
                            ? base + bpb32->fsinfo_sector : 0;
    g_total_clusters = data_clusters + 2;
    if (g_total_clusters > fat_bytes / entry_bytes)   /* a FAT shorter than the volume */
        g_total_clusters = fat_bytes / entry_bytes;

    /* cache the entire FAT in the heap */
    g_fat = kmalloc(fat_bytes);
    g_fat_dirty = (uint8_t *)kmalloc((fat_size + 7) / 8);
    if (!g_fat || !g_fat_dirty) { fat_release_cache(); return 0; }
    for (uint32_t i = 0; i < (fat_size + 7) / 8; i++) g_fat_dirty[i] = 0;

    uint8_t *dst = (uint8_t *)g_fat;
    for (uint32_t s = 0; s < g_fat_size_sectors; s++) {
        if (block_read_sector(g_fat_start_lba + s, dst + s * 512) < 0) {
            fat_release_cache();
            return 0;
        }
    }

    /* The free count is counted here once (the FSInfo hint may be stale
       after another system wrote the disk) and kept current afterwards. */
    g_free_count = 0;
    g_next_free = 2;
    for (uint32_t c = 2; c < g_total_clusters; c++)
        if (fat_get(c) == 0) g_free_count++;

    g_ready = 1;
    return 1;
}

int fat16_remount(void) {
    if (g_ready) return 0;
    volume_rescan();
    return fat16_init();
}

int fat16_available(void) { return g_ready; }

int fat16_type(void) { return g_ready ? (int)g_fat_type : 0; }

int fat16_init_error(void) { return g_init_error; }

uint32_t fat16_bytes_per_cluster(void) {
    return g_sectors_per_cluster * 512;
}

uint32_t fat16_next_cluster(uint32_t cluster) {
    if (!g_fat || cluster < 2 || cluster >= g_total_clusters) return g_eoc;
    return fat_get(cluster);
}

uint32_t fat16_cluster_to_lba(uint32_t cluster) {
    return g_data_start_lba + (cluster - 2) * g_sectors_per_cluster;
}

/* ── write helpers (used by dir_insert/fat16_mkdir below, so they must
      come before those) ───────────────────────────────────────────── */

/* FAT32: the FSInfo sector's free count and next-free hint. A hint only
   (other systems recount when they doubt it), written with the FAT. */
static int fat_write_fsinfo(void) {
    if (g_fat_type != 32 || g_fsinfo_lba == 0) return 0;
    static uint32_t w[128];   /* the sector as 32-bit words (little-endian) */
    if (block_read_sector(g_fsinfo_lba, w) < 0) return -1;
    if (w[0] != FSINFO_LEAD || w[121] != FSINFO_STRUC || w[127] != FSINFO_TRAIL)
        return 0;   /* not a valid FSInfo: leave the sector alone */
    uint32_t free_now = g_free_count, hint = g_next_free;
    if (w[122] == free_now && w[123] == hint) return 0;
    w[122] = free_now;
    w[123] = hint;
    return block_write_sector(g_fsinfo_lba, w) < 0 ? -1 : 0;
}

/* Writes the FAT sectors changed since the last flush to every FAT copy
   (before Phase 32 every flush wrote the whole FAT: 128 sectors per copy on
   the 32 MB test disk, thousands on a FAT32 volume). A sector's dirty bit
   is cleared before it is written, with interrupts off, so a change made
   while the write blocks marks it again and the next flush writes it. */
static int fat16_flush_fat(void) {
    uint8_t *src = (uint8_t *)g_fat;
    for (uint32_t s = 0; s < g_fat_size_sectors; s++) {
        uint32_t flags = irq_save();
        int dirty = (g_fat_dirty[s / 8] >> (s % 8)) & 1;
        if (dirty) g_fat_dirty[s / 8] &= (uint8_t)~(1u << (s % 8));
        irq_restore(flags);
        if (!dirty) continue;
        for (uint8_t f = 0; f < g_num_fats; f++) {
            uint32_t base = g_fat_start_lba + (uint32_t)f * g_fat_size_sectors;
            if (block_write_sector(base + s, src + s * 512) < 0) {
                fat_mark_dirty(s * 512 / (g_fat_type == 32 ? 4u : 2u));
                return -1;
            }
        }
    }
    return fat_write_fsinfo();
}

/* The FAT cache is shared by every process. Freeing a chain and claiming a
   free cluster are read-modify-writes on it, so both run with interrupts
   off: a timer tick in the middle could otherwise let another process claim
   a cluster this one is freeing, or both claim the same free cluster. Only
   the in-memory cache is covered; writing it to disk (fat16_flush_fat())
   blocks on the disk IRQ and cannot run with interrupts off. */
static void fat16_free_chain(uint32_t cluster) {
    uint32_t flags = irq_save();
    uint32_t n = 0;
    while (cluster >= 2 && !fat_is_end(cluster) && cluster < g_total_clusters &&
           n < g_total_clusters) {
        uint32_t next = fat_get(cluster);
        if (next == 0) break;          /* already free: a broken chain, stop */
        fat_set(cluster, 0);
        g_free_count++;
        if (cluster < g_next_free) g_next_free = cluster;
        cluster = next;
        n++;
    }
    irq_restore(flags);
}

/* Number of clusters in the chain starting at `cluster` (0 for none). */
static uint32_t fat16_chain_length(uint32_t cluster) {
    uint32_t n = 0;
    while (cluster >= 2 && !fat_is_end(cluster) && cluster < g_total_clusters && n < g_total_clusters) {
        n++;
        cluster = fat_get(cluster);
    }
    return n;
}

/* Number of free clusters (kept current, no scan). */
static uint32_t fat16_free_cluster_count(void) {
    return g_free_count;
}

/* allocates a free cluster, marks it as end-of-chain, returns the cluster or 0.
   The search starts at the next-free hint and wraps around once. */
static uint32_t fat16_alloc_cluster(void) {
    uint32_t flags = irq_save();
    uint32_t span = g_total_clusters > 2 ? g_total_clusters - 2 : 0;
    uint32_t c = (g_next_free >= 2 && g_next_free < g_total_clusters) ? g_next_free : 2;
    for (uint32_t i = 0; i < span; i++) {
        if (fat_get(c) == 0) {
            fat_set(c, g_eoc);
            g_free_count--;
            g_next_free = c + 1 < g_total_clusters ? c + 1 : 2;
            irq_restore(flags);
            return c;
        }
        c = c + 1 < g_total_clusters ? c + 1 : 2;
    }
    irq_restore(flags);
    return 0;  /* disk full */
}

/* ── directory iteration (shared between the root and subdirectories) ──
   The root directory is a fixed-size region at a fixed LBA with no
   cluster chain and no "." / ".." entries on FAT16; on FAT32 it is a
   cluster chain like any directory, still without "." / "..", starting at
   BPB_RootClus. A normal subdirectory is an
   entry with ATTR_DIRECTORY whose first_cluster starts a regular FAT
   chain, exactly like a file's data — it grows the same way a file's
   chain does. dir_cluster == 0 means "the root"; anything else is a
   subdirectory's first_cluster. Every place in this file that needs to
   scan a directory's entries — find-by-name, listing, or find-a-free-
   slot-to-insert — goes through this single stepper, so "how do I walk
   this directory" exists in exactly one place. */
typedef struct {
    uint32_t dir_cluster;
    uint32_t root_sector;     /* next root sector index (root only) */
    uint32_t cluster;         /* current cluster (subdirectory only) */
    uint32_t cluster_sector;  /* next sector within the current cluster */
    uint32_t hops;            /* clusters walked: a looping chain stops at the volume size */
} dir_iter_t;

static void dir_iter_init(dir_iter_t *it, uint32_t dir_cluster) {
    it->dir_cluster    = dir_cluster;
    it->root_sector    = 0;
    /* FAT32's root is an ordinary cluster chain starting at BPB_RootClus;
       only FAT16 has the fixed root region. */
    it->cluster        = (dir_cluster == 0 && g_fat_type == 32) ? g_root_clus : dir_cluster;
    it->cluster_sector = 0;
    it->hops           = 0;
}

/* Loads the next 512-byte sector of dirents into buf. Returns 1 on
   success (*out_lba set, if non-NULL, to the sector's LBA — so a caller
   that needs to rewrite this exact sector can do so without re-deriving
   it), 0 when the directory has no more sectors (root: fixed region
   exhausted; subdirectory: end of the FAT chain), -1 on I/O error. */
static int dir_iter_next_sector(dir_iter_t *it, uint8_t *buf, uint32_t *out_lba) {
    if (it->dir_cluster == 0 && g_fat_type == 16) {
        if (it->root_sector >= g_root_sector_count) return 0;
        uint32_t lba = g_root_start_lba + it->root_sector;
        if (block_read_sector(lba, buf) < 0) return -1;
        if (out_lba) *out_lba = lba;
        it->root_sector++;
        return 1;
    }

    if (it->cluster < 2 || it->cluster >= g_total_clusters || fat_is_end(it->cluster)) return 0;
    if (it->cluster_sector >= g_sectors_per_cluster) {
        uint32_t next = fat16_next_cluster(it->cluster);
        if (next < 2 || next >= g_total_clusters || fat_is_end(next)) return 0;
        if (++it->hops > g_total_clusters) return 0;   /* the chain loops */
        it->cluster = next;
        it->cluster_sector = 0;
    }
    uint32_t lba = fat16_cluster_to_lba(it->cluster) + it->cluster_sector;
    if (block_read_sector(lba, buf) < 0) return -1;
    if (out_lba) *out_lba = lba;
    it->cluster_sector++;
    return 1;
}

/* Searches directory dir_cluster for an entry whose name matches
   name83 (files AND directories both match — the caller decides based
   on out_entry->attr). This is the ONLY place in the file that builds
   the combined 11-byte name to compare (name[8] and ext[3] are separate
   struct fields — indexing past name[7] to compare the extension inline
   is undefined behavior and was the root cause of a Phase 10 bug; see
   docs/filesystem.md). Returns 1=found (fills *out_entry / *out_lba /
   *out_index, whichever are non-NULL), 0=not found (end of directory),
   -1=I/O error. */
static int dir_lookup(uint32_t dir_cluster, const uint8_t name83[11],
                       fat16_dirent_t *out_entry, uint32_t *out_lba, uint32_t *out_index) {
    dir_iter_t it;
    dir_iter_init(&it, dir_cluster);
    uint32_t lba;
    int r;

    while ((r = dir_iter_next_sector(&it, dir_buf, &lba)) == 1) {
        fat16_dirent_t *entries = (fat16_dirent_t *)dir_buf;
        uint32_t per_sector = 512 / sizeof(fat16_dirent_t);

        for (uint32_t i = 0; i < per_sector; i++) {
            fat16_dirent_t *e = &entries[i];
            if (e->name[0] == DIRENT_EMPTY)   return 0;  /* end of dir */
            if (e->name[0] == DIRENT_DELETED)  continue;
            if (e->attr & ATTR_VOLUME_ID)      continue;

            uint8_t e_name83[11];
            for (int j = 0; j < 8; j++) e_name83[j]     = e->name[j];
            for (int j = 0; j < 3; j++) e_name83[8 + j] = e->ext[j];

            int match = 1;
            for (int j = 0; j < 11; j++) {
                if (e_name83[j] != name83[j]) { match = 0; break; }
            }
            if (match) {
                if (out_entry) *out_entry = *e;
                if (out_lba)   *out_lba   = lba;
                if (out_index) *out_index = i;
                return 1;
            }
        }
    }
    return r;  /* 0 (end of dir) or -1 (I/O error) */
}

/* Finds a free (or deleted) slot in dir_cluster and writes *entry into
   it, extending the subdirectory's cluster chain (freshly zeroed) if
   it's completely full — the root directory can't grow, so it still
   fails with -1 when full, matching the original fat16_create's
   behavior. This is the ONLY place that inserts a new dirent, shared by
   fat16_create and fat16_mkdir. */
static int dir_insert(uint32_t dir_cluster, const fat16_dirent_t *entry) {
    dir_iter_t it;
    dir_iter_init(&it, dir_cluster);
    uint32_t lba;
    int r;
    const uint8_t *entry_bytes = (const uint8_t *)entry;

    while ((r = dir_iter_next_sector(&it, dir_buf, &lba)) == 1) {
        fat16_dirent_t *entries = (fat16_dirent_t *)dir_buf;
        uint32_t per_sector = 512 / sizeof(fat16_dirent_t);

        for (uint32_t i = 0; i < per_sector; i++) {
            fat16_dirent_t *e = &entries[i];
            if (e->name[0] == DIRENT_EMPTY || e->name[0] == DIRENT_DELETED) {
                /* byte-for-byte copy instead of a whole-struct assignment
                   through the type-punned dir_buf pointer — GCC's
                   strict-aliasing analysis at -O2 flags that form as
                   undefined behavior (the object's effective type is
                   uint8_t[512]) even though field-by-field access
                   through the same cast (used elsewhere in this file,
                   matching the original pre-Phase-17 code) doesn't
                   trigger it. */
                uint8_t *dst = (uint8_t *)e;
                for (uint32_t b = 0; b < sizeof(fat16_dirent_t); b++) dst[b] = entry_bytes[b];
                if (block_write_sector(lba, dir_buf) < 0) return -NOS_EIO;
                return 0;
            }
        }
    }
    if (r < 0) return -NOS_EIO;           /* I/O error mid-scan */
    if (dir_cluster == 0 && g_fat_type == 16)
        return -NOS_ENOSPC;  /* FAT16 root directory full, can't grow (FAT32's can) */

    /* subdirectory is full: allocate + zero a new cluster, link it at
       the end of the chain, and write the entry as its first slot. The
       scan above already consumed dir_buf's old content, so reusing it
       here (first for the zero-fill, then for the new entry's sector)
       is safe. */
    uint32_t new_cluster = fat16_alloc_cluster();
    if (new_cluster == 0) return -NOS_ENOSPC;  /* disk full */

    for (int i = 0; i < 512; i++) dir_buf[i] = 0;
    uint32_t new_lba = fat16_cluster_to_lba(new_cluster);
    for (uint32_t s = 0; s < g_sectors_per_cluster; s++) {
        if (block_write_sector(new_lba + s, dir_buf) < 0) return -NOS_EIO;
    }

    for (uint32_t b = 0; b < sizeof(fat16_dirent_t); b++) dir_buf[b] = entry_bytes[b];
    if (block_write_sector(new_lba, dir_buf) < 0) return -NOS_EIO;

    uint32_t last_cluster = it.cluster;   /* last cluster visited above */
    fat_set(last_cluster, new_cluster);
    fat_set(new_cluster, g_eoc);
    return fat16_flush_fat() < 0 ? -NOS_EIO : 0;
}

/* ── path resolution ──────────────────────────────────────────────── */

/* Splits the next '/'-separated component off path into comp (raw text,
   up to comp_size-1 bytes, NUL-terminated). Returns a pointer to what
   follows this component — an empty string if it was the last one.
   Assumes path is non-empty with no leading '/' (callers strip that). */
static const char *path_next_component(const char *path, char *comp, uint32_t comp_size) {
    uint32_t i = 0;
    while (*path && *path != '/' && i < comp_size - 1) comp[i++] = *path++;
    comp[i] = '\0';
    while (*path == '/') path++;
    return path;
}

/* Walks path component by component via dir_lookup(), stopping right
   before the LAST component. cwd_cluster is the base for a relative
   path (one that doesn't start with '/'); an absolute path always
   starts from the root regardless of cwd_cluster. On success (1),
   *out_parent_cluster is the cluster of the directory that directly
   contains the final component (0 = root) and out_final_name83 is its
   8.3-encoded name — the final component itself is deliberately NOT
   looked up here, since callers need it for different things
   (fat16_find looks it up as a file, fat16_create/fat16_mkdir insert
   it, fat16_resolve_dir requires it to already be a directory).
   Returns 0 if an intermediate component doesn't exist, isn't a
   directory, or the path has no final component at all (e.g. "", "/"),
   -1 on I/O error. */
static int resolve_path(uint32_t cwd_cluster, const char *path,
                         uint32_t *out_parent_cluster, uint8_t out_final_name83[11]) {
    /* Defensive zero-init: every return-0/-1 path below leaves these
       untouched, and callers must never read them on failure — but a
       future bug in a caller that forgets to check the return value
       should see 0/all-spaces instead of raw stack garbage. */
    if (out_parent_cluster) *out_parent_cluster = 0;
    if (out_final_name83)   for (int j = 0; j < 11; j++) out_final_name83[j] = ' ';

    if (!path) return 0;

    uint32_t dir = cwd_cluster;
    if (*path == '/') { dir = 0; path++; }
    while (*path == '/') path++;
    if (!*path) return 0;   /* "", "/", "///" — no final component */

    /* PATH_COMPONENT_MAX, not FAT's 8.3 on-disk limit (8+1+3=12): this
       holds a RAW path component before to_8_3() converts it, and a
       raw component can be longer than 12 characters (e.g.
       "selftest_sub.txt" — 16 chars, with a 12-char base name). Sizing
       this at 13 caused path_next_component() to truncate a long
       component at its length cap instead of at the next '/' — with
       no way to tell those two cases apart afterward, resolve_path()
       then misread the truncated remainder ("_sub.txt"'s tail) as an
       extra path component and looked it up as an intermediate
       directory that doesn't exist, failing the whole resolve. Sized
       to match kernel/syscall.c's USER_STR_MAX (64) — a component can
       never be longer than the whole path copied from userland. */
    char comp[64];
    path = path_next_component(path, comp, sizeof(comp));

    while (*path) {
        /* comp is an intermediate component: must exist and be a directory */
        uint8_t name83[11];
        to_8_3(comp, name83);
        fat16_dirent_t e;
        int r = dir_lookup(dir, name83, &e, 0, 0);
        if (r != 1) return r;
        if (!(e.attr & ATTR_DIRECTORY)) return 0;
        dir = de_first(&e);

        path = path_next_component(path, comp, sizeof(comp));
    }

    if (out_parent_cluster) *out_parent_cluster = dir;
    if (out_final_name83)   to_8_3(comp, out_final_name83);
    return 1;
}

static int fat16_resolve_dir_l(uint32_t cwd_cluster, const char *path, uint32_t *out_cluster) {
    if (!g_ready) return -1;
    if (!path || !*path || (path[0] == '/' && path[1] == '\0')) {
        if (out_cluster) *out_cluster = 0;
        return 1;
    }

    uint32_t parent = 0;
    uint8_t name83[11] = {0};
    int r = resolve_path(cwd_cluster, path, &parent, name83);
    if (r != 1) return r;

    fat16_dirent_t e;
    r = dir_lookup(parent, name83, &e, 0, 0);
    if (r != 1) return r;
    if (!(e.attr & ATTR_DIRECTORY)) return -2;

    if (out_cluster) *out_cluster = de_first(&e);
    return 1;
}

/* ── lookup / listing ─────────────────────────────────────────────── */

static int fat16_find_l(uint32_t dir_cluster, const char *path,
               uint32_t *first_cluster, uint32_t *size, uint32_t *out_parent_cluster) {
    if (!g_ready || !path) return 0;

    uint32_t parent = 0;
    uint8_t name83[11] = {0};
    int r = resolve_path(dir_cluster, path, &parent, name83);
    if (r != 1) return r;

    fat16_dirent_t e;
    r = dir_lookup(parent, name83, &e, 0, 0);
    if (r != 1) return r;
    if (e.attr & (ATTR_VOLUME_ID | ATTR_DIRECTORY)) return 0;  /* not a plain file */

    if (first_cluster)      *first_cluster      = de_first(&e);
    if (size)               *size               = e.size;
    if (out_parent_cluster) *out_parent_cluster = parent;
    return 1;
}

/* Converts a dirent's 8.3 name back to "name.ext" (at most 12 chars +
   '\0'). The single place that does this: fat16_readdir_l() and
   fat16_get_path_l() both use it. */
static void dirent_display_name(const fat16_dirent_t *e, char out[13]) {
    int p = 0;
    for (int j = 0; j < 8 && e->name[j] != ' '; j++)
        out[p++] = (char)e->name[j];
    int has_ext = 0;
    for (int j = 0; j < 3; j++) if (e->ext[j] != ' ') { has_ext = 1; break; }
    if (has_ext) {
        out[p++] = '.';
        for (int j = 0; j < 3 && e->ext[j] != ' '; j++)
            out[p++] = (char)e->ext[j];
    }
    out[p] = '\0';
}

static int fat16_readdir_l(uint32_t dir_cluster, uint32_t idx, char name[13],
                   uint32_t *size, uint8_t *is_dir) {
    if (!g_ready) return 0;

    dir_iter_t it;
    dir_iter_init(&it, dir_cluster);
    uint32_t found = 0;
    int r;

    while ((r = dir_iter_next_sector(&it, dir_buf, 0)) == 1) {
        fat16_dirent_t *entries = (fat16_dirent_t *)dir_buf;
        uint32_t per_sector = 512 / sizeof(fat16_dirent_t);

        for (uint32_t i = 0; i < per_sector; i++) {
            fat16_dirent_t *e = &entries[i];
            if (e->name[0] == DIRENT_EMPTY)   return 0;
            if (e->name[0] == DIRENT_DELETED)  continue;
            if (e->attr & ATTR_VOLUME_ID)      continue;
            if (e->name[0] == '.')             continue;  /* skip "." / ".." */

            if (found == idx) {
                dirent_display_name(e, name);
                if (size)   *size   = e->size;
                if (is_dir) *is_dir = (e->attr & ATTR_DIRECTORY) ? 1 : 0;
                return 1;
            }
            found++;
        }
    }
    return 0;
}

/* ── file / directory creation ────────────────────────────────────── */

static int fat16_create_l(uint32_t dir_cluster, const char *path, uint32_t *out_parent_cluster) {
    if (!g_ready) return -NOS_ENODEV;
    if (!path) return -NOS_EINVAL;

    uint32_t parent = 0;
    uint8_t name83[11] = {0};
    int r = resolve_path(dir_cluster, path, &parent, name83);
    if (r != 1) return r < 0 ? -NOS_EIO : -NOS_ENOENT;   /* intermediate component missing, or I/O error */

    /* idempotent: if a FILE already exists, that's not an error. A
       DIRECTORY of the same name is a real conflict, unlike before this
       phase (only files existed, so this case couldn't happen). If the
       check fails due to an I/O error, abort without writing anything —
       don't risk creating a duplicate entry from not knowing whether it
       already exists. */
    fat16_dirent_t existing;
    int found = dir_lookup(parent, name83, &existing, 0, 0);
    if (found == 1) {
        if (existing.attr & ATTR_DIRECTORY) return -NOS_EISDIR;
        if (out_parent_cluster) *out_parent_cluster = parent;
        return 0;
    }
    if (found < 0) return -NOS_EIO;

    fat16_dirent_t e;
    for (int j = 0; j < 8; j++) e.name[j] = name83[j];
    for (int j = 0; j < 3; j++) e.ext[j]  = name83[8 + j];
    e.attr = ATTR_ARCHIVE;
    for (int j = 0; j < 8; j++) e.reserved[j] = 0;
    e.first_cluster_hi = 0;
    e.time = 0;
    e.date = 0;
    de_set_first(&e, 0);
    e.size = 0;

    r = dir_insert(parent, &e);
    if (r < 0) return r;

    if (out_parent_cluster) *out_parent_cluster = parent;
    return 0;
}

static int fat16_mkdir_l(uint32_t dir_cluster, const char *path) {
    if (!g_ready) return -NOS_ENODEV;
    if (!path) return -NOS_EINVAL;

    uint32_t parent = 0;
    uint8_t name83[11] = {0};
    int r = resolve_path(dir_cluster, path, &parent, name83);
    if (r != 1) return r < 0 ? -NOS_EIO : -NOS_ENOENT;

    /* same idempotent/conflict policy as fat16_create, mirrored */
    fat16_dirent_t existing;
    int found = dir_lookup(parent, name83, &existing, 0, 0);
    if (found == 1) {
        if (existing.attr & ATTR_DIRECTORY) return 0;  /* idempotent */
        return -NOS_EEXIST;                             /* collides with a file */
    }
    if (found < 0) return -NOS_EIO;

    uint32_t new_cluster = fat16_alloc_cluster();
    if (new_cluster == 0) return -NOS_ENOSPC;  /* disk full */

    /* Zero the WHOLE new cluster before writing "." / ".." — a freshly
       allocated cluster carries whatever was on disk before (leftover
       file data, a stale directory, ...). Without this, anything past
       the two special entries could be misread as real dirents the
       first time this directory is scanned by dir_lookup/fat16_readdir. */
    for (int i = 0; i < 512; i++) dir_buf[i] = 0;
    uint32_t new_lba = fat16_cluster_to_lba(new_cluster);
    for (uint32_t s = 0; s < g_sectors_per_cluster; s++) {
        if (block_write_sector(new_lba + s, dir_buf) < 0) return -NOS_EIO;
    }

    /* "." and ".." occupy the first two entries of the first sector —
       dir_buf is still all-zero here from the fill loop above, so only
       the two entries below need to be set explicitly. */
    fat16_dirent_t *entries = (fat16_dirent_t *)dir_buf;

    entries[0].name[0] = '.';
    for (int j = 1; j < 8; j++) entries[0].name[j] = ' ';
    for (int j = 0; j < 3; j++) entries[0].ext[j] = ' ';
    entries[0].attr = ATTR_DIRECTORY;
    de_set_first(&entries[0], new_cluster);
    entries[0].size = 0;

    entries[1].name[0] = '.';
    entries[1].name[1] = '.';
    for (int j = 2; j < 8; j++) entries[1].name[j] = ' ';
    for (int j = 0; j < 3; j++) entries[1].ext[j] = ' ';
    entries[1].attr = ATTR_DIRECTORY;
    de_set_first(&entries[1], parent);  /* 0 if parent is root */
    entries[1].size = 0;

    if (block_write_sector(new_lba, dir_buf) < 0) return -NOS_EIO;

    fat16_dirent_t e;
    for (int j = 0; j < 8; j++) e.name[j] = name83[j];
    for (int j = 0; j < 3; j++) e.ext[j]  = name83[8 + j];
    e.attr = ATTR_DIRECTORY;
    for (int j = 0; j < 8; j++) e.reserved[j] = 0;
    e.first_cluster_hi = 0;
    e.time = 0;
    e.date = 0;
    de_set_first(&e, new_cluster);
    e.size = 0;

    r = dir_insert(parent, &e);
    if (r < 0) {
        fat16_free_chain(new_cluster);
        return r;
    }

    return fat16_flush_fat() < 0 ? -NOS_EIO : 0;
}

/* ── fat16_write_file ───────────────────────────────────────── */

static int fat16_write_file_l(uint32_t parent_cluster, const char *name, const char *buf, uint32_t len) {
    if (!g_ready || !name || (!buf && len > 0)) return -1;

    uint8_t name83[11];
    to_8_3(name, name83);

    fat16_dirent_t existing;
    uint32_t lba, index;
    int found = dir_lookup(parent_cluster, name83, &existing, &lba, &index);
    if (found != 1) return -1;

    /* dir_lookup() matches files AND directories (see its comment); a
       plain-file write must never free a directory's cluster chain and
       overwrite its entry as if it were a file. */
    if (existing.attr & ATTR_DIRECTORY) return -1;

    /* dir_lookup() returned right after reading the matching sector
       into dir_buf, with no other disk access in between, so dir_buf
       already holds that sector — no re-read needed. Its content (entry)
       must stay valid across the whole cluster-allocation loop below,
       which is why that loop uses the separate sector_buf for the
       actual file payload instead. (dir_buf is a single global buffer
       shared by every FAT16 caller, so another process's FAT16 call
       during that loop's blocking disk writes could still clobber it —
       known, tracked as Phase 30's whole-operation FAT16 lock.) */
    fat16_dirent_t *entry = (fat16_dirent_t *)dir_buf + index;
    uint32_t old_first = de_first(entry);
    uint32_t bpc = g_sectors_per_cluster * 512;
    uint32_t needed = (len + bpc - 1) / bpc;

    /* Room check first (Phase 27, found by the selftest's disk-full test):
       this used to free the old chain, then fail part way when the new data
       did not fit, leaving the dirent on freed clusters already overwritten
       with new data and the half-built new chain allocated for good.
       - Enough free clusters for the new data: write it to fresh clusters,
         update the dirent, and only then free the old chain. Any failure
         before the dirent write leaves the old file exactly as it was.
       - Not enough free, but enough once the old chain is freed: the old
         way (free first); the old content cannot be kept anyway.
       - Not enough either way: -1 with nothing changed. */
    uint32_t free_now = fat16_free_cluster_count();
    int replace_in_place = 0;
    if (needed > free_now) {
        if (needed > free_now + fat16_chain_length(old_first)) return -1;  /* disk full */
        replace_in_place = 1;
        fat16_free_chain(old_first);
    }

    /* allocate a new chain and write the data */
    uint32_t first_new = 0;
    uint32_t prev_cluster = 0;
    uint32_t written = 0;

    while (written < len) {
        uint32_t c = fat16_alloc_cluster();
        if (c == 0) goto fail;  /* only if another writer took the space meanwhile */

        if (prev_cluster == 0) first_new = c;
        else                   fat_set(prev_cluster, c);
        fat_set(c, g_eoc);     /* provisional end */
        prev_cluster = c;

        uint32_t clba = fat16_cluster_to_lba(c);
        uint32_t cluster_written = 0;

        for (uint32_t sec = 0; sec < g_sectors_per_cluster; sec++) {
            /* build the sector: copy data or zero-pad */
            for (uint32_t b = 0; b < 512; b++) {
                uint32_t pos = written + cluster_written + b;
                sector_buf[b] = (pos < len) ? (uint8_t)buf[pos] : 0;
            }
            if (block_write_sector(clba + sec, sector_buf) < 0) goto fail;
            cluster_written += 512;
        }
        written += (bpc < (len - written)) ? bpc : (len - written);
    }

    /* update the dir entry: first_cluster and size */
    de_set_first(entry, (len == 0) ? 0 : first_new);
    entry->size          = len;
    if (block_write_sector(lba, dir_buf) < 0) goto fail;

    /* the dirent now points at the new chain: the old one can go */
    if (!replace_in_place) fat16_free_chain(old_first);

    /* flush the FAT to disk */
    return fat16_flush_fat();

fail:
    /* Give back the clusters of the new chain (nothing on disk refers to
       them; the FAT on disk was not written). Without replace_in_place the
       old chain was never touched, so the file reads as before. */
    fat16_free_chain(first_new);
    return -1;
}

/* ── fat16_get_path (cluster -> path, for pwd) ──────────────── */

/* Searches directory `parent` for the subdirectory whose first cluster is
   `child`, and fills name with its "name.ext". Returns 1 found, 0 not
   found, -1 I/O error. ("." / ".." are skipped: they also carry a
   directory cluster, but are never the entry we want.) */
static int dir_find_child_name(uint32_t parent, uint32_t child, char name[13]) {
    dir_iter_t it;
    dir_iter_init(&it, parent);
    int r;

    while ((r = dir_iter_next_sector(&it, dir_buf, 0)) == 1) {
        fat16_dirent_t *entries = (fat16_dirent_t *)dir_buf;
        uint32_t per_sector = 512 / sizeof(fat16_dirent_t);

        for (uint32_t i = 0; i < per_sector; i++) {
            fat16_dirent_t *e = &entries[i];
            if (e->name[0] == DIRENT_EMPTY)   return 0;
            if (e->name[0] == DIRENT_DELETED)  continue;
            if (e->attr & ATTR_VOLUME_ID)      continue;
            if (!(e->attr & ATTR_DIRECTORY))   continue;
            if (e->name[0] == '.')             continue;
            if (de_first(e) != child)     continue;
            dirent_display_name(e, name);
            return 1;
        }
    }
    return r;
}

/* Guards against a corrupted ".." chain (a loop, or one that never
   reaches the root): a path deeper than this fails instead of spinning. */
#define FAT16_PATH_MAX_DEPTH 16

static int fat16_get_path_l(uint32_t dir_cluster, char *out, uint32_t out_size) {
    if (!out || out_size < 2) return -1;

    if (dir_cluster == 0) {            /* the root needs no disk access */
        out[0] = '/';
        out[1] = '\0';
        return 1;
    }
    if (!g_ready) return -1;

    uint8_t dotdot83[11];
    to_8_3("..", dotdot83);

    /* Walks UP from dir_cluster to the root: each subdirectory's ".."
       entry gives its parent's cluster, then the parent is searched for
       the entry pointing back at this cluster to learn its name. The path
       is therefore discovered leaf-first, so it is assembled from the END
       of tmp toward the start. */
    char tmp[128];
    uint32_t p = sizeof(tmp) - 1;
    tmp[p] = '\0';

    uint32_t cluster = dir_cluster;
    for (uint32_t depth = 0; cluster != 0; depth++) {
        if (depth >= FAT16_PATH_MAX_DEPTH) return -1;
        if (cluster < 2 || fat_is_end(cluster)) return -1;

        fat16_dirent_t up;
        if (dir_lookup(cluster, dotdot83, &up, 0, 0) != 1) return -1;
        uint32_t parent = de_first(&up);

        char name[13];
        if (dir_find_child_name(parent, cluster, name) != 1) return -1;

        uint32_t nlen = 0;
        while (name[nlen]) nlen++;
        if (nlen + 1 > p) return -1;           /* would not fit tmp */
        p -= nlen;
        for (uint32_t i = 0; i < nlen; i++) tmp[p + i] = name[i];
        tmp[--p] = '/';

        cluster = parent;
    }

    uint32_t len = (uint32_t)(sizeof(tmp) - 1) - p;
    if (len + 1 > out_size) return -1;
    for (uint32_t i = 0; i <= len; i++) out[i] = tmp[p + i];   /* incl. '\0' */
    return (int)len;
}

/* ── fat16_write_at ─────────────────────────────────────────── */

/* Positional write, the counterpart of fat16_read_at_l(): stores len bytes
   at byte offset pos WITHOUT replacing the rest of the file, growing the
   cluster chain as needed. fat16_write_file_l() (whole-file replace) can't
   be used for a stream of consecutive writes — each call would throw the
   previous one away.

   The file is identified by (parent_cluster, name), like
   fat16_write_file, and NOT by its first cluster: the dirent (size, and
   first_cluster for a file that was empty) has to be updated too, and
   the dirent is looked up fresh here on every call, so a caller holding
   a stale cached first_cluster/size (a vfs_fd_t after a truncate) is
   harmless.

   pos must be <= the current size (no sparse files). Data goes to disk
   first, then the FAT, and only then the dirent, so an I/O failure part
   way never leaves a dirent claiming more than was written. dir_buf is
   deliberately NOT held across the data writes (unlike
   fat16_write_file): the dirent is looked up a second time at the end.

   Returns the number of bytes written (== len, or less if the disk filled
   up part way — what was written is kept and reflected in the size), or
   -1 if nothing could be written. *out_first_cluster / *out_size (each
   optional) receive the file's first cluster and size afterward. */
static int fat16_write_at_l(uint32_t parent_cluster, const char *name, uint32_t pos,
                   const char *buf, uint32_t len,
                   uint32_t *out_first_cluster, uint32_t *out_size) {
    if (!g_ready || !name || (!buf && len > 0)) return -1;

    uint8_t name83[11];
    to_8_3(name, name83);

    fat16_dirent_t existing;
    if (dir_lookup(parent_cluster, name83, &existing, 0, 0) != 1) return -1;
    if (existing.attr & ATTR_DIRECTORY) return -1;

    uint32_t first = de_first(&existing);
    uint32_t size  = existing.size;

    if (pos > size) return -1;                 /* no sparse files */
    if (len > 0xFFFFFFFFu - pos) return -1;    /* pos + len would overflow */
    if (first < 2 && pos != 0) return -1;      /* inconsistent: no chain but pos > 0 */
    if (first >= g_total_clusters) return -1;  /* a dirent that points outside the volume */

    if (len == 0) {
        if (out_first_cluster) *out_first_cluster = first;
        if (out_size)          *out_size          = size;
        return 0;
    }

    uint32_t bpc      = g_sectors_per_cluster * 512;
    uint32_t written  = 0;
    int      fat_dirty = 0;
    int      fresh    = 0;   /* current cluster was allocated by THIS call, so
                                its old on-disk content is stale garbage */
    uint32_t cluster;

    /* ── 1. find (or allocate) the cluster that holds byte `pos` ── */
    if (first < 2) {
        cluster = fat16_alloc_cluster();
        if (cluster == 0) return -1;           /* disk full, nothing changed */
        first     = cluster;
        fat_dirty = 1;
        fresh     = 1;
    } else {
        cluster = first;
        uint32_t target = pos / bpc;
        for (uint32_t idx = 0; idx < target; idx++) {
            uint32_t next = fat_get(cluster);
            if (next < 2 || fat_is_end(next)) {
                /* chain ends exactly at pos (EOF on a cluster boundary):
                   grow it */
                next = fat16_alloc_cluster();
                if (next == 0) {
                    if (fat_dirty) fat16_flush_fat();
                    return -1;
                }
                fat_set(cluster, next);
                fat_dirty = 1;
                fresh     = 1;
            } else {
                fresh = 0;
            }
            cluster = next;
        }
    }

    /* ── 2. write the data sector by sector (read-modify-write for a
          partial sector), growing the chain when a cluster fills up ── */
    uint32_t off = pos % bpc;
    while (written < len) {
        uint32_t sec_idx = off / 512;
        uint32_t sec_off = off % 512;
        uint32_t lba     = fat16_cluster_to_lba(cluster) + sec_idx;
        uint32_t n       = 512 - sec_off;
        if (n > len - written) n = len - written;

        if (n < 512) {
            if (fresh) {
                for (int i = 0; i < 512; i++) sector_buf[i] = 0;
            } else if (block_read_sector(lba, sector_buf) < 0) {
                break;
            }
        }
        for (uint32_t i = 0; i < n; i++)
            sector_buf[sec_off + i] = (uint8_t)buf[written + i];
        if (block_write_sector(lba, sector_buf) < 0) break;

        written += n;
        off     += n;

        if (off >= bpc && written < len) {
            uint32_t next = fat_get(cluster);
            if (next < 2 || fat_is_end(next)) {
                next = fat16_alloc_cluster();
                if (next == 0) break;          /* disk full: keep what we have */
                fat_set(cluster, next);
                fat_dirty = 1;
                fresh     = 1;
            } else {
                fresh = 0;
            }
            cluster = next;
            off     = 0;
        }
    }

    /* ── 3. commit: FAT first (only if it changed), then the dirent ── */
    uint32_t new_size = size;
    if (pos + written > new_size) new_size = pos + written;

    if (fat_dirty && fat16_flush_fat() < 0) return -1;

    if (new_size != size || first != de_first(&existing)) {
        fat16_dirent_t again;
        uint32_t dlba, dindex;
        if (dir_lookup(parent_cluster, name83, &again, &dlba, &dindex) != 1) return -1;
        fat16_dirent_t *entry = (fat16_dirent_t *)dir_buf + dindex;
        de_set_first(entry, first);
        entry->size          = new_size;
        if (block_write_sector(dlba, dir_buf) < 0) return -1;
    }

    if (out_first_cluster) *out_first_cluster = first;
    if (out_size)          *out_size          = new_size;
    return (written > 0) ? (int)written : -1;
}

static int fat16_read_at_l(uint32_t first_cluster, uint32_t pos,
                  char *buf, uint32_t len, uint32_t file_size) {
    if (!g_ready || !buf || len == 0) return -1;
    if (pos >= file_size) return 0;
    if (len > file_size - pos) len = file_size - pos;   /* not pos + len: that wraps near 4 GB */

    uint32_t bpc = fat16_bytes_per_cluster();
    uint32_t read = 0;

    /* finds the cluster corresponding to byte pos */
    uint32_t cluster     = first_cluster;
    uint32_t cluster_idx = 0;
    uint32_t target_idx  = pos / bpc;

    while (cluster_idx < target_idx) {
        uint32_t next = fat16_next_cluster(cluster);
        if (next < 2 || fat_is_end(next)) return (int)read;  /* premature end */
        cluster = next;
        cluster_idx++;
    }

    /* offset within the current cluster */
    uint32_t cluster_off = pos % bpc;

    /* cluster < 2 (a size with no chain) or past the volume: stop, never
       turn it into an LBA before the data region */
    while (read < len && cluster >= 2 && cluster < g_total_clusters && !fat_is_end(cluster)) {
        uint32_t lba = fat16_cluster_to_lba(cluster);

        /* sector within the cluster that contains cluster_off */
        uint32_t sec_idx = cluster_off / 512;
        uint32_t sec_off = cluster_off % 512;

        while (sec_idx < g_sectors_per_cluster && read < len) {
            if (block_read_sector(lba + sec_idx, sector_buf) < 0) {
                return (int)read;
            }

            uint32_t avail = 512 - sec_off;
            uint32_t copy  = len - read;
            if (copy > avail) copy = avail;

            for (uint32_t i = 0; i < copy; i++)
                buf[read + i] = (char)sector_buf[sec_off + i];

            read     += copy;
            cluster_off += copy;
            sec_off   = 0;
            sec_idx++;
        }

        if (read < len) {
            cluster = fat16_next_cluster(cluster);
            cluster_off = 0;
        }
    }

    return (int)read;
}

/* ── deletion (unlink / rmdir) ────────────────────────────────────── */

void fat16_name83(const char *name, uint8_t out[11]) {
    to_8_3(name, out);
}

static int name83_equal(const fat16_dirent_t *e, const uint8_t name83[11]) {
    uint8_t n[11];
    for (int j = 0; j < 8; j++) n[j]     = e->name[j];
    for (int j = 0; j < 3; j++) n[8 + j] = e->ext[j];
    for (int j = 0; j < 11; j++) if (n[j] != name83[j]) return 0;
    return 1;
}

static int name83_is_dot(const uint8_t name83[11]) {
    if (name83[0] != '.') return 0;
    for (int j = (name83[1] == '.') ? 2 : 1; j < 11; j++) if (name83[j] != ' ') return 0;
    return 1;
}

/* Resolves path to its dirent: the parent directory, the 8.3 name, a copy of
   the entry, and where it lives (sector LBA + index in the sector). Returns
   1 if found, 0 if not (or path names the root / "." / ".."), -1 on I/O
   error. */
static int find_entry(uint32_t dir_cluster, const char *path, uint32_t *parent,
                      uint8_t name83[11], fat16_dirent_t *e, uint32_t *lba, uint32_t *idx) {
    int r = resolve_path(dir_cluster, path, parent, name83);
    if (r != 1) return r;
    if (name83_is_dot(name83)) return 0;
    return dir_lookup(*parent, name83, e, lba, idx);
}

/* Asks busy() with interrupts off, then deletes: marks the dirent 0xE5
   (re-reading its sector first, since dir_buf may have been reused since the
   lookup, and checking the slot still holds the same name), then frees the
   cluster chain and writes the FAT to every copy. The dirent goes first: a
   crash between the two steps leaves lost clusters (space that is never
   reused), never a live entry pointing at clusters marked free. */
static int delete_entry(uint32_t parent, const uint8_t name83[11], const fat16_dirent_t *found,
                        uint32_t lba, uint32_t idx, int is_dir, fat16_busy_fn busy) {
    uint32_t first = de_first(found);

    if (busy) {
        uint32_t flags = irq_save();
        int in_use = busy(parent, name83, first, is_dir);
        irq_restore(flags);
        if (in_use) return -NOS_EBUSY;
    }

    if (block_read_sector(lba, dir_buf) < 0) return -NOS_EIO;
    fat16_dirent_t *e = &((fat16_dirent_t *)dir_buf)[idx];
    if (e->name[0] == DIRENT_EMPTY || e->name[0] == DIRENT_DELETED || !name83_equal(e, name83))
        return -NOS_ENOENT;   /* changed under us since the lookup */
    e->name[0] = DIRENT_DELETED;
    if (block_write_sector(lba, dir_buf) < 0) return -NOS_EIO;

    if (first < 2) return 0;   /* empty file: no chain */
    fat16_free_chain(first);
    return fat16_flush_fat() < 0 ? -NOS_EIO : 0;
}

static int fat16_unlink_l(uint32_t dir_cluster, const char *path, fat16_busy_fn busy) {
    if (!g_ready) return -NOS_ENODEV;

    uint32_t parent, lba, idx;
    uint8_t name83[11];
    fat16_dirent_t e;
    int r = find_entry(dir_cluster, path, &parent, name83, &e, &lba, &idx);
    if (r != 1) return r < 0 ? -NOS_EIO : -NOS_ENOENT;
    if (e.attr & ATTR_DIRECTORY) return -NOS_EISDIR;   /* rmdir, not unlink */

    return delete_entry(parent, name83, &e, lba, idx, 0, busy);
}

/* 1 if directory `cluster` holds nothing but "." / ".." and deleted or free
   slots, 0 if it holds anything else (a long-name entry counts, it belongs
   to a real file), -1 on I/O error. */
static int dir_is_empty(uint32_t cluster) {
    dir_iter_t it;
    dir_iter_init(&it, cluster);
    int r;

    while ((r = dir_iter_next_sector(&it, dir_buf, 0)) == 1) {
        fat16_dirent_t *entries = (fat16_dirent_t *)dir_buf;
        for (uint32_t i = 0; i < 512 / sizeof(fat16_dirent_t); i++) {
            fat16_dirent_t *e = &entries[i];
            if (e->name[0] == DIRENT_EMPTY)   return 1;   /* end of directory */
            if (e->name[0] == DIRENT_DELETED) continue;
            uint8_t n[11];
            for (int j = 0; j < 8; j++) n[j]     = e->name[j];
            for (int j = 0; j < 3; j++) n[8 + j] = e->ext[j];
            if ((e->attr & ATTR_DIRECTORY) && name83_is_dot(n)) continue;
            return 0;
        }
    }
    return r < 0 ? -1 : 1;
}

static int fat16_rmdir_l(uint32_t dir_cluster, const char *path, fat16_busy_fn busy) {
    if (!g_ready) return -NOS_ENODEV;

    uint32_t parent, lba, idx;
    uint8_t name83[11];
    fat16_dirent_t e;
    int r = find_entry(dir_cluster, path, &parent, name83, &e, &lba, &idx);
    if (r != 1) return r < 0 ? -NOS_EIO : -NOS_ENOENT;
    if (!(e.attr & ATTR_DIRECTORY)) return -NOS_ENOTDIR;   /* unlink, not rmdir */
    if (de_first(&e) < 2) return -NOS_EINVAL;           /* a subdirectory always has a cluster */

    r = dir_is_empty(de_first(&e));
    if (r < 0) return -NOS_EIO;
    if (r == 0) return -NOS_ENOTEMPTY;

    return delete_entry(parent, name83, &e, lba, idx, 1, busy);
}

/* ── One file system operation at a time (Phase 30) ─────────────────────
   Each public call below runs whole under one lock, so two processes can no
   longer interleave inside it: before 0.30 only each disk sector was
   protected (the ATA gate), and two writers could both pick the same free
   cluster or directory slot, or one could read a FAT half updated by the
   other. The lock sleeps a tick at a time while another process holds it.
   It is recursive for its owner (a call that ends up in another public call
   takes it again), and process_exit() releases it if its owner is killed in
   the middle (fat16_process_exited()). Code that runs with no current process
   (boot, the idle loop) takes no lock: nothing else runs then. */
static process_t *g_fs_owner;
static uint32_t   g_fs_depth;

static void fs_lock(void) {
    process_t *me = process_current();
    if (!me) return;
    for (;;) {
        uint32_t f = irq_save();
        /* A process being killed takes no new operation: its killer is
           waiting for it to be outside one (sys_kill()). */
        if (g_fs_owner == me || (!g_fs_owner && (!me->dying || me->hold))) {
            g_fs_owner = me;
            g_fs_depth++;
            irq_restore(f);
            return;
        }
        irq_restore(f);
        scheduler_sleep_current(1);
    }
}

static void fs_unlock(void) {
    process_t *me = process_current();
    if (!me) return;
    uint32_t f = irq_save();
    if (g_fs_owner == me && g_fs_depth && --g_fs_depth == 0)
        g_fs_owner = 0;
    irq_restore(f);
}

void fat16_process_exited(process_t *process) {
    uint32_t f = irq_save();
    if (g_fs_owner == process) {
        g_fs_owner = 0;
        g_fs_depth = 0;
    }
    irq_restore(f);
}

int fat16_held_by(const process_t *process) { return g_fs_owner == process; }

void fat16_hold(void) { fs_lock(); }
void fat16_release(void) { fs_unlock(); }

#define FS_LOCKED(call) do { fs_lock(); int r_ = (call); fs_unlock(); return r_; } while (0)

int fat16_find(uint32_t dir_cluster, const char *path, uint32_t *first_cluster,
               uint32_t *size, uint32_t *out_parent_cluster) {
    FS_LOCKED(fat16_find_l(dir_cluster, path, first_cluster, size, out_parent_cluster));
}
int fat16_read_at(uint32_t first_cluster, uint32_t pos, char *buf, uint32_t len,
                  uint32_t file_size) {
    FS_LOCKED(fat16_read_at_l(first_cluster, pos, buf, len, file_size));
}
int fat16_create(uint32_t dir_cluster, const char *path, uint32_t *out_parent_cluster) {
    FS_LOCKED(fat16_create_l(dir_cluster, path, out_parent_cluster));
}
int fat16_mkdir(uint32_t dir_cluster, const char *path) {
    FS_LOCKED(fat16_mkdir_l(dir_cluster, path));
}
int fat16_write_file(uint32_t parent_cluster, const char *name, const char *buf, uint32_t len) {
    FS_LOCKED(fat16_write_file_l(parent_cluster, name, buf, len));
}
int fat16_write_at(uint32_t parent_cluster, const char *name, uint32_t pos,
                   const char *buf, uint32_t len,
                   uint32_t *out_first_cluster, uint32_t *out_size) {
    FS_LOCKED(fat16_write_at_l(parent_cluster, name, pos, buf, len, out_first_cluster, out_size));
}
int fat16_readdir(uint32_t dir_cluster, uint32_t idx, char name[13],
                  uint32_t *size, uint8_t *is_dir) {
    FS_LOCKED(fat16_readdir_l(dir_cluster, idx, name, size, is_dir));
}
int fat16_resolve_dir(uint32_t cwd_cluster, const char *path, uint32_t *out_cluster) {
    FS_LOCKED(fat16_resolve_dir_l(cwd_cluster, path, out_cluster));
}
int fat16_get_path(uint32_t dir_cluster, char *out, uint32_t out_size) {
    FS_LOCKED(fat16_get_path_l(dir_cluster, out, out_size));
}
int fat16_unlink(uint32_t dir_cluster, const char *path, fat16_busy_fn busy) {
    FS_LOCKED(fat16_unlink_l(dir_cluster, path, busy));
}
int fat16_rmdir(uint32_t dir_cluster, const char *path, fat16_busy_fn busy) {
    FS_LOCKED(fat16_rmdir_l(dir_cluster, path, busy));
}
