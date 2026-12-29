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
static uint32_t  g_fat_span         = 0;   /* first bad-cluster value minus g_total_clusters: fat_get()'s one-compare range check */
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
    /* total <= v < bad in one unsigned compare (this runs once per cluster of
       every chain walk, which Bochs makes expensive) */
    if (v - g_total_clusters < g_fat_span) return g_eoc;
    return v;
}

static void fat_mark_dirty(uint32_t c) {
    uint32_t sector = (c * (g_fat_type == 32 ? 4u : 2u)) / 512u;
    if (g_fat_dirty && sector < g_fat_size_sectors)
        g_fat_dirty[sector / 8] |= (uint8_t)(1u << (sector % 8));
}

/* Bumped on every FAT change and every mount: a remembered position in a
   cluster chain (fat16_read_at_l()) is only used while it is unchanged. */
static uint32_t g_fat_gen = 1;

/* Bumped when a write changes a file's size in its directory entry. A write
   that stays inside the last cluster leaves the FAT alone, and another fd of
   the file still has to read the new size (vfs_refresh()). */
static uint32_t g_size_gen = 0;

uint32_t fat16_generation(void) { return g_fat_gen + g_size_gen; }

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
                                      reused (never nested) by dir_find, dir_insert,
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
    {
        uint32_t bad = type == 32 ? 0x0FFFFFF7u : 0xFFF7u;
        g_fat_span = bad > g_total_clusters ? bad - g_total_clusters : 0;
    }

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

    g_fat_gen++;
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

/* A cluster a chain can go through (not free, reserved, end or outside). */
static int dir_cluster_ok(uint32_t c) {
    return c >= 2 && c < g_total_clusters && !fat_is_end(c);
}

/* How many distinct clusters the chain from `first` has, and whether it then
   loops (Brent's method, on the FAT in memory), so that a loop is known
   before any cluster is read twice. */
static uint32_t chain_span(uint32_t first, uint32_t *loops) {
    *loops = 0;
    if (!dir_cluster_ok(first)) return 0;
    uint32_t power = 1, lam = 1, n = 1;
    uint32_t mark = first, c = fat16_next_cluster(first);
    while (dir_cluster_ok(c) && c != mark && n / 4 < g_total_clusters) {
        if (lam == power) { mark = c; power *= 2; lam = 0; }
        c = fat16_next_cluster(c);
        lam++;
        n++;
    }
    if (!dir_cluster_ok(c)) return n;
    /* lam is the loop's length; mu, the clusters before it */
    uint32_t p = first, q = first, mu = 0;
    for (uint32_t i = 0; i < lam; i++) q = fat16_next_cluster(q);
    while (p != q && mu < g_total_clusters) {
        p = fat16_next_cluster(p);
        q = fat16_next_cluster(q);
        mu++;
    }
    *loops = 1;
    return mu + lam;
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
    uint32_t sectors;         /* sectors handed out, up to DIR_MAX_SECTORS */
    uint32_t left;            /* distinct clusters of the chain from this one on */
    uint32_t loops;           /* the chain comes back on itself after them */
} dir_iter_t;

/* FAT allows no more than 65536 entries in a directory: a longer chain is
   read no further. */
#define DIR_MAX_SECTORS (65536u * 32u / 512u)

/* Bumped on every directory sector written: a listing's remembered place
   (fat16_readdir_l()) is only used while it is unchanged. */
static uint32_t g_dir_gen = 1;

static int dir_write(uint32_t lba) {
    g_dir_gen++;
    return block_write_sector(lba, dir_buf);
}

static void dir_iter_init(dir_iter_t *it, uint32_t dir_cluster) {
    it->dir_cluster    = dir_cluster;
    it->root_sector    = 0;
    /* FAT32's root is an ordinary cluster chain starting at BPB_RootClus;
       only FAT16 has the fixed root region. */
    it->cluster        = (dir_cluster == 0 && g_fat_type == 32) ? g_root_clus : dir_cluster;
    it->cluster_sector = 0;
    it->sectors        = 0;
    it->loops          = 0;
    it->left           = (dir_cluster == 0 && g_fat_type == 16) ? 0 : chain_span(it->cluster, &it->loops);
}

/* Loads the next 512-byte sector of dirents into buf. Returns 1 on
   success (*out_lba set, if non-NULL, to the sector's LBA — so a caller
   that needs to rewrite this exact sector can do so without re-deriving
   it), 0 when the directory has no more sectors (root: fixed region
   exhausted; subdirectory: end of the FAT chain or DIR_MAX_SECTORS), -1 on
   I/O error or a chain that loops. */
static int dir_iter_next_sector(dir_iter_t *it, uint8_t *buf, uint32_t *out_lba) {
    if (it->sectors >= DIR_MAX_SECTORS) {
        /* a chain that goes on past the largest directory is damaged */
        if (it->dir_cluster == 0 && g_fat_type == 16) return 0;
        return dir_cluster_ok(fat16_next_cluster(it->cluster)) ? -1 : 0;
    }
    if (it->dir_cluster == 0 && g_fat_type == 16) {
        if (it->root_sector >= g_root_sector_count) return 0;
        uint32_t lba = g_root_start_lba + it->root_sector;
        if (block_read_sector(lba, buf) < 0) return -1;
        if (out_lba) *out_lba = lba;
        it->root_sector++;
        it->sectors++;
        return 1;
    }

    if (it->cluster < 2 || it->cluster >= g_total_clusters || fat_is_end(it->cluster)) return 0;
    if (it->cluster_sector >= g_sectors_per_cluster) {
        uint32_t next = fat16_next_cluster(it->cluster);
        if (next < 2 || next >= g_total_clusters || fat_is_end(next)) return 0;
        if (it->left <= 1) return it->loops ? -1 : 0;  /* every cluster seen */
        it->left--;
        it->cluster = next;
        it->cluster_sector = 0;
    }
    uint32_t lba = fat16_cluster_to_lba(it->cluster) + it->cluster_sector;
    if (block_read_sector(lba, buf) < 0) return -1;
    if (out_lba) *out_lba = lba;
    it->cluster_sector++;
    it->sectors++;
    return 1;
}

/* ── long names (VFAT) ──────────────────────────────────────────────
   Since 0.35 a name that is not a plain 8.3 name is kept whole: one to
   twenty long-name entries (attribute 0x0F, 13 characters each) right
   before an ordinary entry whose 8.3 name is a generated alias
   ("FREEDO~1.WAD"), the layout Windows and Linux write and read
   (docs/filesystem.md, "Long names"). A lookup matches the long name or
   the alias, without regard to case. Characters outside ASCII read as '?'
   and cannot be written. */

#define ATTR_LFN          0x0F
#define LFN_MAX_ENTRIES   20     /* 20 x 13 = 260 characters, past FAT_NAME_MAX */
#define FAT_NAME_MAX      FAT16_NAME_MAX
#define NTRES_BASE_LOWER  0x08   /* reserved[0]: the 8.3 base is in lower case */
#define NTRES_EXT_LOWER   0x10   /* reserved[0]: the extension is in lower case */

/* Where the 13 UCS-2 characters sit in a long-name entry. */
static const uint8_t lfn_off[13] = { 1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30 };

static int is_lfn(const fat16_dirent_t *e) { return (e->attr & 0x3F) == ATTR_LFN; }

static char ascii_lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

static int name_eq_ci(const char *a, const char *b) {
    while (*a && *b) {
        if (ascii_lower(*a) != ascii_lower(*b)) return 0;
        a++; b++;
    }
    return *a == *b;
}

static void entry_name83(const fat16_dirent_t *e, uint8_t n[11]) {
    for (int j = 0; j < 8; j++) n[j]     = e->name[j];
    for (int j = 0; j < 3; j++) n[8 + j] = e->ext[j];
}

static int is_dot_name(const char *name) {
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/* A character an 8.3 name may hold (letters in either case). */
static int short_char_ok(char c) {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) return 1;
    for (const char *x = "$%'-_@~`!(){}^#&"; *x; x++) if (c == *x) return 1;
    return 0;
}

/* 1 if name is a plain 8.3 name (1 to 8 allowed characters, then
   optionally a dot and 1 to 3 more; "." and ".." too), with out set to its
   on-disk form: upper case, padded with spaces. 0 for anything else, which
   only a long name can hold. Unlike to_8_3() it never cuts a name short. */
static int short_form(const char *name, uint8_t out[11]) {
    for (int i = 0; i < 11; i++) out[i] = ' ';
    if (is_dot_name(name)) {
        out[0] = '.';
        if (name[1] == '.') out[1] = '.';
        return 1;
    }
    int i = 0, k = 0;
    while (name[i] && name[i] != '.') {
        if (k == 8 || !short_char_ok(name[i])) return 0;
        out[k++] = fat16_toupper((uint8_t)name[i++]);
    }
    if (k == 0) return 0;
    if (name[i] == '.') {
        i++;
        k = 8;
        if (!name[i]) return 0;               /* "name." */
        while (name[i]) {
            if (k == 11 || !short_char_ok(name[i])) return 0;
            out[k++] = fat16_toupper((uint8_t)name[i++]);
        }
    }
    return 1;
}

/* The reserved[0] case bits that keep a plain 8.3 name's case, as Windows
   and Linux set them: a part all in lower case gets its bit. -1 when a part
   mixes cases ("ReadMe.txt"), which takes a long name to keep. */
static int short_case(const char *name) {
    int bu = 0, bl = 0, eu = 0, el = 0, ext = 0;
    for (; *name; name++) {
        char c = *name;
        if (c == '.') { ext = 1; continue; }
        if (c >= 'A' && c <= 'Z') { if (ext) eu = 1; else bu = 1; }
        if (c >= 'a' && c <= 'z') { if (ext) el = 1; else bl = 1; }
    }
    if ((bu && bl) || (eu && el)) return -1;
    return (bl ? NTRES_BASE_LOWER : 0) | (el ? NTRES_EXT_LOWER : 0);
}

/* 1 if name can be the name of a new file or directory: 1 to 255 printable
   ASCII characters, none of \ / : * ? " < > |, not ending in a dot or a
   space (Windows drops those, so the name would not come back the same),
   and not "." or "..". */
static int long_name_ok(const char *name) {
    uint32_t n = 0;
    for (; name[n]; n++) {
        unsigned char c = (unsigned char)name[n];
        if (n >= FAT_NAME_MAX || c < 0x20 || c >= 0x7F) return 0;
        for (const char *bad = "\\/:*?\"<>|"; *bad; bad++) if (c == (unsigned char)*bad) return 0;
    }
    return n > 0 && name[n - 1] != '.' && name[n - 1] != ' ';
}

/* The checksum a long-name entry carries of its short entry's 8.3 name. */
static uint8_t short_sum(const uint8_t n83[11]) {
    uint8_t s = 0;
    for (int i = 0; i < 11; i++) s = (uint8_t)(((s & 1) << 7) + (s >> 1) + n83[i]);
    return s;
}

/* "NAME.EXT" from an entry's 8.3 name, with the case its reserved[0] bits
   ask for (at most 12 characters + '\0'). */
static void dirent_display_name(const fat16_dirent_t *e, char out[13]) {
    uint8_t nt = e->reserved[0];
    int p = 0;
    for (int j = 0; j < 8 && e->name[j] != ' '; j++)
        out[p++] = (nt & NTRES_BASE_LOWER) ? ascii_lower((char)e->name[j]) : (char)e->name[j];
    int has_ext = 0;
    for (int j = 0; j < 3; j++) if (e->ext[j] != ' ') { has_ext = 1; break; }
    if (has_ext) {
        out[p++] = '.';
        for (int j = 0; j < 3 && e->ext[j] != ' '; j++)
            out[p++] = (nt & NTRES_EXT_LOWER) ? ascii_lower((char)e->ext[j]) : (char)e->ext[j];
    }
    out[p] = '\0';
}

static void entry_key(const fat16_dirent_t *e, char out[FAT16_SHORT_MAX]) {
    uint8_t n[11];
    entry_name83(e, n);
    out[0] = FAT16_KEY_MARK;
    for (int i = 0; i < 11; i++) {
        out[1 + 2 * i] = "0123456789abcdef"[n[i] >> 4];
        out[2 + 2 * i] = "0123456789abcdef"[n[i] & 15];
    }
    out[23] = '\0';
}

/* 1 if name is an entry key, with out set to the 11 bytes it stands for. */
static int key_bytes(const char *name, uint8_t out[11]) {
    if (name[0] != FAT16_KEY_MARK) return 0;
    for (int i = 0; i < 22; i++) {
        char c = name[1 + i];
        int v = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
        if (v < 0) return 0;
        if (i & 1) out[i / 2] = (uint8_t)(out[i / 2] | v);
        else       out[i / 2] = (uint8_t)(v << 4);
    }
    return name[23] == '\0';
}

/* The long-name entries seen so far while walking a directory: they come
   last piece first, each numbered, and belong to the short entry right
   after them only if none is missing and their checksum matches it. */
typedef struct {
    uint8_t  next;     /* number the next entry must carry; 0: nothing pending */
    uint8_t  count;    /* entries the name has */
    uint8_t  sum;
    uint8_t  n;        /* entries gathered */
    uint32_t lba[LFN_MAX_ENTRIES];
    uint8_t  idx[LFN_MAX_ENTRIES];
    char     name[LFN_MAX_ENTRIES * 13 + 1];
} lfn_acc_t;

/* Static, not on the 8 KB kernel stack: every user runs under the file
   system lock and no two directory walks are live at once. */
static lfn_acc_t g_lfn;

static void lfn_reset(lfn_acc_t *l) { l->next = 0; l->n = 0; l->count = 0; }

static void lfn_feed(lfn_acc_t *l, const fat16_dirent_t *e, uint32_t lba, uint32_t idx) {
    const uint8_t *b = (const uint8_t *)e;
    uint8_t seq = b[0] & 0x1F;
    if (b[0] & 0x40) {
        if (seq == 0 || seq > LFN_MAX_ENTRIES) { lfn_reset(l); return; }
        l->count = seq;
        l->sum   = b[13];
        l->n     = 0;
        for (uint32_t i = 0; i <= (uint32_t)seq * 13; i++) l->name[i] = 0;
    } else if (l->next == 0 || seq != l->next || b[13] != l->sum) {
        lfn_reset(l);
        return;
    }
    for (int k = 0; k < 13; k++) {
        uint16_t c = (uint16_t)(b[lfn_off[k]] | (b[lfn_off[k] + 1] << 8));
        if (c == 0 || c == 0xFFFF) continue;    /* the end, and the padding after it */
        l->name[(seq - 1) * 13 + k] = c < 0x80 ? (char)c : '?';
    }
    l->lba[l->n] = lba;
    l->idx[l->n] = (uint8_t)idx;
    l->n++;
    l->next = (uint8_t)(seq - 1);
}

/* The long name of short entry e, or 0 if the entries before it do not
   make one for it. */
static const char *lfn_take(const lfn_acc_t *l, const fat16_dirent_t *e) {
    if (l->n == 0 || l->next != 0 || l->n != l->count) return 0;
    uint8_t n83[11];
    entry_name83(e, n83);
    if (short_sum(n83) != l->sum) return 0;
    uint32_t len = 0;
    while (l->name[len]) len++;
    if (len == 0 || len > FAT_NAME_MAX) return 0;
    return l->name;
}

/* Copies an entry's name, the long one when it has one, into out. */
static void entry_display(const fat16_dirent_t *e, const char *lname, char *out, uint32_t size) {
    char s[13];
    const char *src = lname;
    if (!src) { dirent_display_name(e, s); src = s; }
    uint32_t i = 0;
    while (src[i] && i + 1 < size) { out[i] = src[i]; i++; }
    out[i] = '\0';
}

/* Walks a directory one 32-byte slot at a time on top of dir_iter_t, so a
   long name that runs over a sector or cluster boundary reads as one. The
   slot lives in dir_buf; lba and i - 1 say where it is. */
typedef struct {
    dir_iter_t it;
    uint32_t   lba;
    uint32_t   i;
} slot_iter_t;

#define SLOTS_PER_SECTOR (512 / sizeof(fat16_dirent_t))

static void slot_init(slot_iter_t *s, uint32_t dir_cluster) {
    dir_iter_init(&s->it, dir_cluster);
    s->lba = 0;
    s->i   = SLOTS_PER_SECTOR;
}

/* 1 with *e set, 0 past the directory's last sector, -1 on I/O error. */
static int slot_next(slot_iter_t *s, fat16_dirent_t **e) {
    if (s->i >= SLOTS_PER_SECTOR) {
        int r = dir_iter_next_sector(&s->it, dir_buf, &s->lba);
        if (r != 1) return r;
        s->i = 0;
    }
    *e = (fat16_dirent_t *)dir_buf + s->i;
    s->i++;
    return 1;
}

/* What dir_find() found: the short entry, where it is, its 8.3 name (the
   alias, for a long name) and where its long-name entries are. */
typedef struct {
    fat16_dirent_t e;
    uint32_t lba;
    uint32_t idx;
    uint8_t  n83[11];
    uint8_t  nlfn;
    uint32_t lfn_lba[LFN_MAX_ENTRIES];
    uint8_t  lfn_idx[LFN_MAX_ENTRIES];
} found_t;

/* Searches directory dir_cluster for name: its long name or its 8.3 name,
   either case (files AND directories both match — the caller decides from
   f->e.attr). Returns 1 found (f filled, if not NULL, and dir_buf still
   holding the short entry's sector), 0 not found, -1 on I/O error. The
   8.3 bytes are built with entry_name83(), never by indexing past name[7]
   (name[8] and ext[3] are separate fields; doing so was the root cause of
   a Phase 10 bug, docs/filesystem.md). */
static int dir_find(uint32_t dir_cluster, const char *name, found_t *f) {
    uint8_t want[11];
    int by_key = key_bytes(name, want);
    int has_short = by_key || short_form(name, want);
    slot_iter_t s;
    slot_init(&s, dir_cluster);
    fat16_dirent_t *e;
    int r;

    lfn_reset(&g_lfn);
    while ((r = slot_next(&s, &e)) == 1) {
        if (e->name[0] == DIRENT_EMPTY)   return 0;   /* end of directory */
        if (e->name[0] == DIRENT_DELETED) { lfn_reset(&g_lfn); continue; }
        if (is_lfn(e))                    { lfn_feed(&g_lfn, e, s.lba, s.i - 1); continue; }
        if (e->attr & ATTR_VOLUME_ID)     { lfn_reset(&g_lfn); continue; }

        const char *ln = lfn_take(&g_lfn, e);
        uint8_t n83[11];
        entry_name83(e, n83);
        int match = !by_key && ln && name_eq_ci(ln, name);
        if (!match && has_short) {
            match = 1;
            for (int j = 0; j < 11; j++) if (n83[j] != want[j]) { match = 0; break; }
        }
        if (match) {
            if (f) {
                f->e   = *e;
                f->lba = s.lba;
                f->idx = s.i - 1;
                for (int j = 0; j < 11; j++) f->n83[j] = n83[j];
                f->nlfn = ln ? g_lfn.n : 0;
                for (uint32_t k = 0; k < f->nlfn; k++) {
                    f->lfn_lba[k] = g_lfn.lba[k];
                    f->lfn_idx[k] = g_lfn.idx[k];
                }
            }
            return 1;
        }
        lfn_reset(&g_lfn);
    }
    return r;  /* 0 (no more sectors) or -1 (I/O error) */
}

/* The 8.3 alias for long name `name` in directory dir, Windows' way: the
   name's characters before its last dot in upper case (spaces and dots
   left out, anything 8.3 cannot hold as '_'), cut to make room for "~N",
   then the first three of the extension. N is the lowest number not
   taken by an alias or a name. Returns 0, -NOS_EEXIST if none is free,
   -NOS_EIO. */
static int make_alias(uint32_t dir, const char *name, uint8_t out[11]) {
    const char *dot = 0;
    for (const char *p = name + 1; *p; p++) if (*p == '.') dot = p;

    char base[8];
    int nb = 0;
    for (const char *p = name; *p && p != dot && nb < 8; p++) {
        if (*p == '.' || *p == ' ') continue;
        base[nb++] = short_char_ok(*p) ? (char)fat16_toupper((uint8_t)*p) : '_';
    }
    if (nb == 0) base[nb++] = '_';

    char ext[3];
    int ne = 0;
    if (dot) {
        for (const char *p = dot + 1; *p && ne < 3; p++) {
            if (*p == ' ') continue;
            ext[ne++] = short_char_ok(*p) ? (char)fat16_toupper((uint8_t)*p) : '_';
        }
    }

    char text[13];
    for (uint32_t n = 1; n < 1000000; n++) {
        char digits[7];
        int nd = 0;
        for (uint32_t v = n; v; v /= 10) digits[nd++] = (char)('0' + v % 10);
        int keep = nb < 8 - (nd + 1) ? nb : 8 - (nd + 1);
        int t = 0;
        for (int i = 0; i < keep; i++) text[t++] = base[i];
        text[t++] = '~';
        while (nd) text[t++] = digits[--nd];
        if (ne) {
            text[t++] = '.';
            for (int i = 0; i < ne; i++) text[t++] = ext[i];
        }
        text[t] = '\0';
        int r = dir_find(dir, text, 0);
        if (r < 0) return -NOS_EIO;
        if (r == 0) { short_form(text, out); return 0; }
    }
    return -NOS_EEXIST;
}

/* Makes the short entry for a new file or directory called name in dir:
   the name itself when it is a plain 8.3 name with one case per part (the
   case kept in reserved[0]), an alias with *need_lfn set otherwise.
   -NOS_EINVAL for a name a FAT disk cannot hold. */
static int new_short_entry(uint32_t dir, const char *name, uint8_t attr,
                           fat16_dirent_t *e, int *need_lfn) {
    if (!long_name_ok(name)) return -NOS_EINVAL;
    uint8_t n83[11];
    int ntres = -1;
    if (short_form(name, n83)) ntres = short_case(name);
    if (ntres >= 0) {
        *need_lfn = 0;
    } else {
        int r = make_alias(dir, name, n83);
        if (r < 0) return r;
        *need_lfn = 1;
        ntres = 0;
    }
    uint8_t *b = (uint8_t *)e;
    for (uint32_t i = 0; i < sizeof(fat16_dirent_t); i++) b[i] = 0;
    for (int j = 0; j < 8; j++) e->name[j] = n83[j];
    for (int j = 0; j < 3; j++) e->ext[j]  = n83[8 + j];
    e->attr = attr;
    e->reserved[0] = (uint8_t)ntres;
    return 0;
}

/* The entries dir_insert() writes for one new name: its long-name entries,
   last piece first, then the short entry. Static for the kernel stack's
   sake, like dir_buf. */
static fat16_dirent_t g_new[LFN_MAX_ENTRIES + 1];

static uint32_t build_entries(const char *name, int need_lfn, const fat16_dirent_t *short_e) {
    uint32_t count = 0;
    if (need_lfn) {
        uint32_t len = 0;
        while (name[len]) len++;
        uint32_t n = (len + 12) / 13;
        uint8_t n83[11];
        entry_name83(short_e, n83);
        uint8_t sum = short_sum(n83);
        for (uint32_t k = 0; k < n; k++) {
            uint32_t seq = n - k;
            uint8_t *b = (uint8_t *)&g_new[k];
            for (int i = 0; i < 32; i++) b[i] = 0;
            b[0]  = (uint8_t)(seq | (k == 0 ? 0x40 : 0));
            b[11] = ATTR_LFN;
            b[13] = sum;
            for (int j = 0; j < 13; j++) {
                uint32_t pos = (seq - 1) * 13 + (uint32_t)j;
                uint16_t c = pos < len ? (uint8_t)name[pos] : (pos == len ? 0 : 0xFFFF);
                b[lfn_off[j]]     = (uint8_t)c;
                b[lfn_off[j] + 1] = (uint8_t)(c >> 8);
            }
        }
        count = n;
    }
    const uint8_t *src = (const uint8_t *)short_e;
    uint8_t *dst = (uint8_t *)&g_new[count];
    for (uint32_t b = 0; b < sizeof(fat16_dirent_t); b++) dst[b] = src[b];
    return count + 1;
}

/* Writes count entries (a name's long-name entries and its short entry)
   into count free slots in a row of dir_cluster, growing a subdirectory
   (or FAT32's root) by a zeroed cluster when no such run is free — the
   FAT16 root cannot grow and gives -NOS_ENOSPC. The run may cross sector
   and cluster boundaries. This is the ONLY place that inserts entries,
   shared by fat16_create and fat16_mkdir. Entries are copied byte by byte,
   not by struct assignment through the type-punned dir_buf pointer, which
   GCC's strict-aliasing analysis flags at -O2. */
static int dir_insert(uint32_t dir_cluster, const fat16_dirent_t *ents, uint32_t count) {
    static uint32_t run_lba[LFN_MAX_ENTRIES + 1];
    static uint8_t  run_idx[LFN_MAX_ENTRIES + 1];

    for (int tries = 0; tries < 4; tries++) {
        slot_iter_t s;
        slot_init(&s, dir_cluster);
        fat16_dirent_t *e;
        uint32_t run = 0;
        int r;
        while ((r = slot_next(&s, &e)) == 1) {
            if (e->name[0] == DIRENT_EMPTY || e->name[0] == DIRENT_DELETED) {
                run_lba[run] = s.lba;
                run_idx[run] = (uint8_t)(s.i - 1);
                if (++run == count) break;
            } else {
                run = 0;
            }
        }
        if (r < 0) return -NOS_EIO;
        if (r == 1) {
            uint32_t k = 0;
            while (k < count) {
                uint32_t lba = run_lba[k];
                if (block_read_sector(lba, dir_buf) < 0) return -NOS_EIO;
                while (k < count && run_lba[k] == lba) {
                    const uint8_t *src = (const uint8_t *)&ents[k];
                    uint8_t *dst = dir_buf + (uint32_t)run_idx[k] * sizeof(fat16_dirent_t);
                    for (uint32_t b = 0; b < sizeof(fat16_dirent_t); b++) dst[b] = src[b];
                    k++;
                }
                if (dir_write(lba) < 0) return -NOS_EIO;
            }
            return 0;
        }

        if (dir_cluster == 0 && g_fat_type == 16)
            return -NOS_ENOSPC;   /* FAT16 root directory full, can't grow (FAT32's can) */
        if (s.it.sectors >= DIR_MAX_SECTORS)
            return -NOS_ENOSPC;   /* 65536 entries: as large as a directory gets */

        /* A walk that stopped on a cluster that is none (a damaged entry)
           looks like a full directory: there is nothing to link to. */
        if (!dir_cluster_ok(s.it.cluster)) return -NOS_EIO;

        /* No free run long enough: allocate + zero a new cluster, link it at
           the end of the chain and look again (the run can start in the old
           last cluster's free tail). */
        uint32_t new_cluster = fat16_alloc_cluster();
        if (new_cluster == 0) return -NOS_ENOSPC;   /* disk full */
        for (int i = 0; i < 512; i++) dir_buf[i] = 0;
        uint32_t new_lba = fat16_cluster_to_lba(new_cluster);
        for (uint32_t sct = 0; sct < g_sectors_per_cluster; sct++) {
            if (dir_write(new_lba + sct) < 0) {
                fat16_free_chain(new_cluster);
                return -NOS_EIO;
            }
        }
        fat_set(s.it.cluster, new_cluster);   /* the last cluster the walk reached */
        fat_set(new_cluster, g_eoc);
        if (fat16_flush_fat() < 0) return -NOS_EIO;
    }
    return -NOS_ENOSPC;
}

/* ── path resolution ──────────────────────────────────────────────── */

/* Splits the next '/'-separated component off path into comp (raw text,
   up to comp_size-1 bytes, NUL-terminated). Returns a pointer to what
   follows this component — an empty string if it was the last one — or 0
   if the component does not fit comp.
   Assumes path is non-empty with no leading '/' (callers strip that). */
static const char *path_next_component(const char *path, char *comp, uint32_t comp_size) {
    uint32_t i = 0;
    while (*path && *path != '/') {
        if (i == comp_size - 1) return 0;
        comp[i++] = *path++;
    }
    comp[i] = '\0';
    while (*path == '/') path++;
    return path;
}

/* The component resolve_path() hands back: static, since a long name has
   room for 255 bytes, too much for the kernel stack. Valid until the next
   resolve_path(). */
static char g_comp[FAT_NAME_MAX + 1];

/* Walks path component by component via dir_find(), stopping right
   before the LAST component. cwd_cluster is the base for a relative path
   (one that doesn't start with '/'); an absolute path always starts from
   the root regardless of cwd_cluster. On success (1), *out_parent_cluster
   is the cluster of the directory that directly contains the final
   component (0 = root) and *out_name points at that component's text —
   the final component itself is deliberately NOT looked up here, since
   callers need it for different things (fat16_find looks it up as a file,
   fat16_create/fat16_mkdir insert it, fat16_resolve_dir requires it to
   already be a directory).
   Returns 0 if an intermediate component doesn't exist, isn't a
   directory, a component is longer than 255 bytes, or the path has no
   final component at all (e.g. "", "/"), -1 on I/O error. */
static int resolve_path(uint32_t cwd_cluster, const char *path,
                        uint32_t *out_parent_cluster, const char **out_name) {
    /* Defensive init: callers must never read these on failure, but one
       that forgets to check sees root/"" instead of stack garbage. */
    if (out_parent_cluster) *out_parent_cluster = 0;
    g_comp[0] = '\0';
    if (out_name) *out_name = g_comp;

    if (!path) return 0;

    uint32_t dir = cwd_cluster;
    if (*path == '/') { dir = 0; path++; }
    while (*path == '/') path++;
    if (!*path) return 0;   /* "", "/", "///" — no final component */

    path = path_next_component(path, g_comp, sizeof(g_comp));
    if (!path) return 0;

    while (*path) {
        /* g_comp is an intermediate component: must exist and be a directory */
        found_t f;
        int r = dir_find(dir, g_comp, &f);
        if (r != 1) return r;
        if (!(f.e.attr & ATTR_DIRECTORY)) return 0;
        dir = de_first(&f.e);

        path = path_next_component(path, g_comp, sizeof(g_comp));
        if (!path) return 0;
    }

    if (out_parent_cluster) *out_parent_cluster = dir;
    return 1;
}

static int fat16_resolve_dir_l(uint32_t cwd_cluster, const char *path, uint32_t *out_cluster) {
    if (!g_ready) return -1;
    if (!path || !*path || (path[0] == '/' && path[1] == '\0')) {
        if (out_cluster) *out_cluster = 0;
        return 1;
    }

    uint32_t parent = 0;
    const char *name;
    int r = resolve_path(cwd_cluster, path, &parent, &name);
    if (r != 1) return r;

    found_t f;
    r = dir_find(parent, name, &f);
    if (r != 1) return r;
    if (!(f.e.attr & ATTR_DIRECTORY)) return -2;

    if (out_cluster) *out_cluster = de_first(&f.e);
    return 1;
}

/* ── lookup / listing ─────────────────────────────────────────────── */

static int fat16_find_l(uint32_t dir_cluster, const char *path,
               uint32_t *first_cluster, uint32_t *size, uint32_t *out_parent_cluster,
               char *out_short) {
    if (!g_ready || !path) return 0;

    uint32_t parent = 0;
    const char *name;
    int r = resolve_path(dir_cluster, path, &parent, &name);
    if (r != 1) return r;

    found_t f;
    r = dir_find(parent, name, &f);
    if (r != 1) return r;
    if (f.e.attr & (ATTR_VOLUME_ID | ATTR_DIRECTORY)) return 0;  /* not a plain file */

    if (first_cluster)      *first_cluster      = de_first(&f.e);
    if (size)               *size               = f.e.size;
    if (out_parent_cluster) *out_parent_cluster = parent;
    if (out_short)          entry_key(&f.e, out_short);
    return 1;
}

#define LIST_POS 4
typedef struct {
    uint32_t dir, idx, fat_gen, dir_gen, used;   /* used 0: empty */
    slot_iter_t s;
} list_pos_t;
static list_pos_t g_list_pos[LIST_POS];
static uint32_t   g_list_tick;

static int fat16_readdir_l(uint32_t dir_cluster, uint32_t idx, char *name, uint32_t name_size,
                   uint32_t *size, uint8_t *is_dir) {
    if (!g_ready || !name || name_size == 0) return 0;

    /* A listing asks for one index after another: carry on from where the
       last call stopped instead of walking the directory again each time. */
    list_pos_t *p = &g_list_pos[0];
    for (int i = 0; i < LIST_POS; i++) {
        list_pos_t *q = &g_list_pos[i];
        if (q->used && q->dir == dir_cluster) { p = q; break; }
        if (q->used < p->used) p = q;
    }

    slot_iter_t s;
    fat16_dirent_t *e;
    uint32_t found = 0;
    if (p->used && p->dir == dir_cluster && p->idx <= idx &&
        p->fat_gen == g_fat_gen && p->dir_gen == g_dir_gen) {
        s = p->s;
        found = p->idx;
        if (s.i < SLOTS_PER_SECTOR && block_read_sector(s.lba, dir_buf) < 0) return 0;
    } else {
        slot_init(&s, dir_cluster);
    }

    lfn_reset(&g_lfn);
    while (slot_next(&s, &e) == 1) {
        if (e->name[0] == DIRENT_EMPTY)   return 0;
        if (e->name[0] == DIRENT_DELETED) { lfn_reset(&g_lfn); continue; }
        if (is_lfn(e))                    { lfn_feed(&g_lfn, e, s.lba, s.i - 1); continue; }
        if ((e->attr & ATTR_VOLUME_ID) || e->name[0] == '.') {   /* skip "." / ".." */
            lfn_reset(&g_lfn);
            continue;
        }

        if (found == idx) {
            entry_display(e, lfn_take(&g_lfn, e), name, name_size);
            if (size)   *size   = e->size;
            if (is_dir) *is_dir = (e->attr & ATTR_DIRECTORY) ? 1 : 0;
            p->dir = dir_cluster;
            p->idx = idx + 1;
            p->s = s;
            p->fat_gen = g_fat_gen;
            p->dir_gen = g_dir_gen;
            p->used = ++g_list_tick;
            return 1;
        }
        found++;
        lfn_reset(&g_lfn);
    }
    return 0;
}

/* ── file / directory creation ────────────────────────────────────── */

static int fat16_create_l(uint32_t dir_cluster, const char *path, uint32_t *out_parent_cluster,
                          char *out_short) {
    if (!g_ready) return -NOS_ENODEV;
    if (!path) return -NOS_EINVAL;

    uint32_t parent = 0;
    const char *name;
    int r = resolve_path(dir_cluster, path, &parent, &name);
    if (r != 1) return r < 0 ? -NOS_EIO : -NOS_ENOENT;   /* intermediate component missing, or I/O error */

    /* idempotent: if a FILE already exists, that's not an error. A
       DIRECTORY of the same name is a real conflict. If the check fails
       due to an I/O error, abort without writing anything — don't risk
       creating a duplicate entry from not knowing whether it already
       exists. */
    found_t f;
    int found = dir_find(parent, name, &f);
    if (found == 1) {
        if (f.e.attr & ATTR_DIRECTORY) return -NOS_EISDIR;
        if (out_parent_cluster) *out_parent_cluster = parent;
        if (out_short) entry_key(&f.e, out_short);
        return 0;
    }
    if (found < 0) return -NOS_EIO;

    fat16_dirent_t e;
    int need_lfn;
    r = new_short_entry(parent, name, ATTR_ARCHIVE, &e, &need_lfn);
    if (r < 0) return r;
    de_set_first(&e, 0);

    r = dir_insert(parent, g_new, build_entries(name, need_lfn, &e));
    if (r < 0) return r;

    if (out_parent_cluster) *out_parent_cluster = parent;
    if (out_short) entry_key(&e, out_short);
    return 0;
}

static int fat16_mkdir_l(uint32_t dir_cluster, const char *path) {
    if (!g_ready) return -NOS_ENODEV;
    if (!path) return -NOS_EINVAL;

    uint32_t parent = 0;
    const char *name;
    int r = resolve_path(dir_cluster, path, &parent, &name);
    if (r != 1) return r < 0 ? -NOS_EIO : -NOS_ENOENT;

    /* same idempotent/conflict policy as fat16_create, mirrored */
    found_t f;
    int found = dir_find(parent, name, &f);
    if (found == 1) {
        if (f.e.attr & ATTR_DIRECTORY) return 0;   /* idempotent */
        return -NOS_EEXIST;                         /* collides with a file */
    }
    if (found < 0) return -NOS_EIO;

    /* The name is checked (and its alias picked) before a cluster is taken. */
    fat16_dirent_t e;
    int need_lfn;
    r = new_short_entry(parent, name, ATTR_DIRECTORY, &e, &need_lfn);
    if (r < 0) return r;

    uint32_t new_cluster = fat16_alloc_cluster();
    if (new_cluster == 0) return -NOS_ENOSPC;  /* disk full */

    /* Zero the WHOLE new cluster before writing "." / ".." — a freshly
       allocated cluster carries whatever was on disk before (leftover
       file data, a stale directory, ...). Without this, anything past
       the two special entries could be misread as real dirents the
       first time this directory is scanned. */
    for (int i = 0; i < 512; i++) dir_buf[i] = 0;
    uint32_t new_lba = fat16_cluster_to_lba(new_cluster);
    for (uint32_t s = 0; s < g_sectors_per_cluster; s++) {
        if (dir_write(new_lba + s) < 0) {
            fat16_free_chain(new_cluster);
            return -NOS_EIO;
        }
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

    if (dir_write(new_lba) < 0) {
        fat16_free_chain(new_cluster);
        return -NOS_EIO;
    }

    de_set_first(&e, new_cluster);
    r = dir_insert(parent, g_new, build_entries(name, need_lfn, &e));
    if (r < 0) {
        fat16_free_chain(new_cluster);
        return r;
    }

    return fat16_flush_fat() < 0 ? -NOS_EIO : 0;
}

/* ── fat16_write_file ───────────────────────────────────────── */

static int fat16_write_file_l(uint32_t parent_cluster, const char *name, const char *buf, uint32_t len) {
    if (!g_ready) return -NOS_ENODEV;
    if (!name || (!buf && len > 0)) return -NOS_EINVAL;

    found_t f;
    int found = dir_find(parent_cluster, name, &f);
    if (found != 1) return (found < 0) ? -NOS_EIO : -NOS_ENOENT;   /* gone since open */
    uint32_t lba = f.lba, index = f.idx;

    /* dir_find() matches files AND directories (see its comment); a
       plain-file write must never free a directory's cluster chain and
       overwrite its entry as if it were a file. */
    if (f.e.attr & ATTR_DIRECTORY) return -NOS_EISDIR;

    /* dir_find() returned right after reading the matching sector
       into dir_buf, with no other disk access in between, so dir_buf
       already holds that sector — no re-read needed. Its content (entry)
       must stay valid across the whole cluster-allocation loop below,
       which is why that loop uses the separate sector_buf for the
       actual file payload instead. (dir_buf is a single global buffer
       shared by every FAT16 caller, so another process's FAT16 call
       during that loop's blocking disk writes could clobber it — which
       the whole-operation FAT16 lock (fs_lock(), Phase 30) rules out.) */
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
       - Not enough either way: -ENOSPC with nothing changed. */
    /* A chain that loops counts no more clusters than it has, and is not a
       file to replace: nothing is touched. */
    uint32_t old_loops;
    uint32_t old_len = chain_span(old_first, &old_loops);
    if (old_loops) return -NOS_EIO;

    uint32_t free_now = fat16_free_cluster_count();
    int replace_in_place = 0;
    if (needed > free_now) {
        if (needed > free_now + old_len) return -NOS_ENOSPC;
        replace_in_place = 1;
        /* The file is emptied on disk before its clusters are reused: a
           write cut short leaves an empty file, never a name that points at
           freed or half-written clusters. */
        de_set_first(entry, 0);
        entry->size = 0;
        if (dir_write(lba) < 0) return -NOS_EIO;
        fat16_free_chain(old_first);
    }

    /* allocate a new chain and write the data */
    uint32_t first_new = 0;
    uint32_t prev_cluster = 0;
    uint32_t written = 0;
    int err = -NOS_EIO;      /* what fail: returns */

    while (written < len) {
        uint32_t c = fat16_alloc_cluster();
        if (c == 0) { err = -NOS_ENOSPC; goto fail; }  /* another writer took the space meanwhile */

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

    /* The new chain is on disk before anything points at it. */
    if (fat16_flush_fat() < 0) goto fail;

    /* update the dir entry: first_cluster and size */
    de_set_first(entry, (len == 0) ? 0 : first_new);
    entry->size          = len;
    if (dir_write(lba) < 0) goto fail;

    /* the dirent now points at the new chain: the old one can go */
    if (!replace_in_place) fat16_free_chain(old_first);

    /* flush the FAT to disk */
    return (fat16_flush_fat() < 0) ? -NOS_EIO : 0;

fail:
    /* Give back the clusters of the new chain (nothing on disk refers to
       them; the FAT on disk was not written). Without replace_in_place the
       old chain was never touched, so the file reads as before. */
    fat16_free_chain(first_new);
    return err;
}

/* ── fat16_get_path (cluster -> path, for pwd) ──────────────── */

/* Searches directory `parent` for the subdirectory whose first cluster is
   `child`, and fills name with its name, the long one when it has one.
   Returns 1 found, 0 not found, -1 I/O error. ("." / ".." are skipped:
   they also carry a directory cluster, but are never the entry we want.) */
static int dir_find_child_name(uint32_t parent, uint32_t child, char *name, uint32_t size) {
    slot_iter_t s;
    slot_init(&s, parent);
    fat16_dirent_t *e;
    int r;

    lfn_reset(&g_lfn);
    while ((r = slot_next(&s, &e)) == 1) {
        if (e->name[0] == DIRENT_EMPTY)   return 0;
        if (e->name[0] == DIRENT_DELETED) { lfn_reset(&g_lfn); continue; }
        if (is_lfn(e))                    { lfn_feed(&g_lfn, e, s.lba, s.i - 1); continue; }
        if (!(e->attr & ATTR_VOLUME_ID) && (e->attr & ATTR_DIRECTORY) &&
            e->name[0] != '.' && de_first(e) == child) {
            entry_display(e, lfn_take(&g_lfn, e), name, size);
            return 1;
        }
        lfn_reset(&g_lfn);
    }
    return r;
}

/* Guards against a corrupted ".." chain (a loop, or one that never
   reaches the root): a path deeper than this fails instead of spinning. */
#define FAT16_PATH_MAX_DEPTH 16

/* Static: long names make these too big for the kernel stack. */
static char g_path_tmp[FAT16_PATH_MAX + 1];
static char g_path_name[FAT_NAME_MAX + 1];

static int fat16_get_path_l(uint32_t dir_cluster, char *out, uint32_t out_size) {
    if (!out || out_size < 2) return -1;

    if (dir_cluster == 0) {            /* the root needs no disk access */
        out[0] = '/';
        out[1] = '\0';
        return 1;
    }
    if (!g_ready) return -1;

    /* Walks UP from dir_cluster to the root: each subdirectory's ".."
       entry gives its parent's cluster, then the parent is searched for
       the entry pointing back at this cluster to learn its name. The path
       is therefore discovered leaf-first, so it is assembled from the END
       of g_path_tmp toward the start. */
    char *tmp = g_path_tmp;
    uint32_t p = sizeof(g_path_tmp) - 1;
    tmp[p] = '\0';

    uint32_t cluster = dir_cluster;
    for (uint32_t depth = 0; cluster != 0; depth++) {
        if (depth >= FAT16_PATH_MAX_DEPTH) return -1;
        if (cluster < 2 || fat_is_end(cluster)) return -1;

        found_t up;
        if (dir_find(cluster, "..", &up) != 1) return -1;
        uint32_t parent = de_first(&up.e);

        if (dir_find_child_name(parent, cluster, g_path_name, sizeof(g_path_name)) != 1) return -1;

        uint32_t nlen = 0;
        while (g_path_name[nlen]) nlen++;
        if (nlen + 1 > p) return -1;           /* would not fit */
        p -= nlen;
        for (uint32_t i = 0; i < nlen; i++) tmp[p + i] = g_path_name[i];
        tmp[--p] = '/';

        cluster = parent;
    }

    uint32_t len = (uint32_t)(sizeof(g_path_tmp) - 1) - p;
    if (len + 1 > out_size) return -1;
    for (uint32_t i = 0; i <= len; i++) out[i] = tmp[p + i];   /* incl. '\0' */
    return (int)len;
}

/* The chain the last stream write found, or left, without a loop. */
static uint32_t g_sound_first, g_sound_gen;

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
    if (!g_ready) return -NOS_ENODEV;
    if (!name || (!buf && len > 0)) return -NOS_EINVAL;

    found_t f;
    int found = dir_find(parent_cluster, name, &f);
    if (found != 1) return (found < 0) ? -NOS_EIO : -NOS_ENOENT;   /* gone since open */
    if (f.e.attr & ATTR_DIRECTORY) return -NOS_EISDIR;
    fat16_dirent_t existing = f.e;

    uint32_t first = de_first(&existing);
    uint32_t size  = existing.size;

    if (pos > size) return -NOS_EINVAL;               /* no sparse files */
    if (len > 0xFFFFFFFFu - pos) return -NOS_EINVAL;  /* pos + len would overflow */
    if (first < 2 && pos != 0) return -NOS_EIO;       /* inconsistent: no chain but pos > 0 */
    if (first >= g_total_clusters) return -NOS_EIO;   /* a dirent that points outside the volume */

    if (len == 0) {
        if (out_first_cluster) *out_first_cluster = first;
        if (out_size)          *out_size          = size;
        return 0;
    }

    /* A chain that loops would be written over itself: refused before any
       cluster is allocated or written. The walk is the whole chain, so it is
       not repeated while the FAT stays as the last write of it left it. */
    if (first != g_sound_first || g_fat_gen != g_sound_gen) {
        uint32_t loops;
        chain_span(first, &loops);
        if (loops) return -NOS_EIO;
    }

    uint32_t bpc      = g_sectors_per_cluster * 512;
    uint32_t written  = 0;
    int      fat_dirty = 0;
    int      fresh    = 0;   /* current cluster was allocated by THIS call, so
                                its old on-disk content is stale garbage */
    uint32_t cluster;
    int      stop_err = 0;   /* why step 2 stopped early: returned when
                                nothing was written */

    /* ── 1. find (or allocate) the cluster that holds byte `pos` ── */
    if (first < 2) {
        cluster = fat16_alloc_cluster();
        if (cluster == 0) return -NOS_ENOSPC;  /* disk full, nothing changed */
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
                    return -NOS_ENOSPC;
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
                stop_err = -NOS_EIO;
                break;
            }
        }
        for (uint32_t i = 0; i < n; i++)
            sector_buf[sec_off + i] = (uint8_t)buf[written + i];
        if (block_write_sector(lba, sector_buf) < 0) { stop_err = -NOS_EIO; break; }

        written += n;
        off     += n;

        if (off >= bpc && written < len) {
            uint32_t next = fat_get(cluster);
            if (next < 2 || fat_is_end(next)) {
                next = fat16_alloc_cluster();
                if (next == 0) { stop_err = -NOS_ENOSPC; break; }  /* disk full: keep what we have */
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

    if (fat_dirty && fat16_flush_fat() < 0) return -NOS_EIO;

    if (new_size != size || first != de_first(&existing)) {
        int again_found = dir_find(parent_cluster, name, &f);
        if (again_found != 1) return (again_found < 0) ? -NOS_EIO : -NOS_ENOENT;
        uint32_t dlba = f.lba;
        fat16_dirent_t *entry = (fat16_dirent_t *)dir_buf + f.idx;
        de_set_first(entry, first);
        entry->size          = new_size;
        g_size_gen++;
        if (dir_write(dlba) < 0) return -NOS_EIO;
    }

    if (out_first_cluster) *out_first_cluster = first;
    if (out_size)          *out_size          = new_size;
    /* This call added only clusters that were free: the chain still ends. */
    g_sound_first = first;
    g_sound_gen   = g_fat_gen;
    /* A short count (some bytes, then the disk filled up or failed) is
       returned as it is; the caller sees the reason on its next write. */
    if (written > 0) return (int)written;
    return stop_err ? stop_err : -NOS_EIO;
}

/* Where the last reads of a few chains stopped: chain, cluster index, and
   that cluster. Four, so DOOM's WAD and a few other open files each keep
   their place; the least recently used one is replaced. Each also keeps
   every READ_POS_STRIDE-th cluster of the chain as it is walked, so a seek
   back (a WAD is read out of order) walks at most that many links. */
#define READ_POS_STRIDE 128u
#define READ_POS_MARKS  256u   /* 32768 clusters: 128 MB at 4 KB a cluster */
typedef struct {
    uint32_t first, idx, cluster, gen, used;
    uint32_t nmarks;                    /* marks[0 .. nmarks-1] are known */
    uint32_t marks[READ_POS_MARKS];     /* cluster number k * STRIDE */
} read_pos_t;
static read_pos_t g_read_pos[4];
static uint32_t   g_read_tick;

static read_pos_t *read_pos_find(uint32_t first) {
    for (int i = 0; i < 4; i++) {
        read_pos_t *r = &g_read_pos[i];
        if (r->first == first && r->gen == g_fat_gen && first >= 2) {
            r->used = ++g_read_tick;
            return r;
        }
    }
    return 0;
}

static void read_pos_keep(uint32_t first, uint32_t idx, uint32_t cluster) {
    if (first < 2) return;
    read_pos_t *r = 0;
    for (int i = 0; i < 4 && !r; i++)
        if (g_read_pos[i].first == first) r = &g_read_pos[i];
    for (int i = 0; i < 4 && !r; i++)
        if (g_read_pos[i].gen != g_fat_gen) r = &g_read_pos[i];
    if (!r) {
        r = &g_read_pos[0];
        for (int i = 1; i < 4; i++)
            if (g_read_pos[i].used < r->used) r = &g_read_pos[i];
    }
    if (r->first != first || r->gen != g_fat_gen) r->nmarks = 0;
    r->first = first;
    r->idx = idx;
    r->cluster = cluster;
    r->gen = g_fat_gen;
    r->used = ++g_read_tick;
}

static int fat16_read_at_l(uint32_t first_cluster, uint32_t pos,
                  char *buf, uint32_t len, uint32_t file_size) {
    if (!g_ready || !buf || len == 0) return -1;
    if (pos >= file_size) return 0;
    if (len > file_size - pos) len = file_size - pos;   /* not pos + len: that wraps near 4 GB */

    uint32_t bpc = fat16_bytes_per_cluster();
    uint32_t read = 0;

    /* finds the cluster corresponding to byte pos. Walking the chain from
       its start on every call made reading a big file in small pieces
       quadratic (a 28 MB WAD took over a minute to open), so where the last
       reads of this chain stopped is remembered and the walk starts there
       when it is not past pos. The FAT generation drops a stale memory. */
    uint32_t cluster     = first_cluster;
    uint32_t cluster_idx = 0;
    uint32_t target_idx  = pos / bpc;

    read_pos_t *rp = read_pos_find(first_cluster);
    if (!rp) {
        read_pos_keep(first_cluster, 0, first_cluster);
        rp = read_pos_find(first_cluster);
    }
    if (rp) {
        if (rp->nmarks == 0) { rp->marks[0] = first_cluster; rp->nmarks = 1; }
        uint32_t k = target_idx / READ_POS_STRIDE;
        if (k >= rp->nmarks) k = rp->nmarks - 1;
        cluster     = rp->marks[k];
        cluster_idx = k * READ_POS_STRIDE;
        if (rp->idx <= target_idx && rp->idx > cluster_idx) {
            cluster     = rp->cluster;
            cluster_idx = rp->idx;
        }
    }
    while (cluster_idx < target_idx) {
        uint32_t next = fat16_next_cluster(cluster);
        if (next < 2 || fat_is_end(next)) return -1;   /* the chain ends before the size */
        cluster = next;
        cluster_idx++;
        if (rp && cluster_idx % READ_POS_STRIDE == 0) {
            uint32_t m = cluster_idx / READ_POS_STRIDE;
            if (m == rp->nmarks && m < READ_POS_MARKS) rp->marks[rp->nmarks++] = cluster;
        }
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
                /* what was read so far; the next call starts here and fails */
                return read ? (int)read : -1;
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
            cluster_idx++;
            cluster_off = 0;
            if (rp && cluster_idx % READ_POS_STRIDE == 0 && !fat_is_end(cluster)) {
                uint32_t m = cluster_idx / READ_POS_STRIDE;
                if (m == rp->nmarks && m < READ_POS_MARKS) rp->marks[rp->nmarks++] = cluster;
            }
        }
    }

    if (cluster >= 2 && cluster < g_total_clusters && !fat_is_end(cluster))
        read_pos_keep(first_cluster, cluster_idx, cluster);
    /* nothing read with pos below the size is a damaged chain, not the end */
    return read ? (int)read : -1;
}

/* ── deletion (unlink / rmdir) ────────────────────────────────────── */

void fat16_name83(const char *name, uint8_t out[11]) {
    if (!key_bytes(name, out)) to_8_3(name, out);
}

static int name83_is_dot(const uint8_t name83[11]) {
    if (name83[0] != '.') return 0;
    for (int j = (name83[1] == '.') ? 2 : 1; j < 11; j++) if (name83[j] != ' ') return 0;
    return 1;
}

/* Resolves path to its entry: the parent directory and what dir_find()
   found there. Returns 1 if found, 0 if not (or path names the root / "."
   / ".."), -1 on I/O error. */
static int find_entry(uint32_t dir_cluster, const char *path, uint32_t *parent, found_t *f) {
    const char *name;
    int r = resolve_path(dir_cluster, path, parent, &name);
    if (r != 1) return r;
    if (is_dot_name(name)) return 0;
    return dir_find(*parent, name, f);
}

/* Marks one slot deleted, re-reading its sector first (dir_buf may have
   been reused since the lookup). want_lfn: the slot must still be a
   long-name entry; otherwise its 8.3 name must still be n83. */
static int mark_deleted(uint32_t lba, uint32_t idx, int want_lfn, const uint8_t n83[11]) {
    if (block_read_sector(lba, dir_buf) < 0) return -NOS_EIO;
    fat16_dirent_t *e = &((fat16_dirent_t *)dir_buf)[idx];
    if (e->name[0] == DIRENT_EMPTY || e->name[0] == DIRENT_DELETED) return -NOS_ENOENT;
    if (want_lfn) {
        if (!is_lfn(e)) return -NOS_ENOENT;
    } else {
        uint8_t n[11];
        entry_name83(e, n);
        for (int j = 0; j < 11; j++) if (n[j] != n83[j]) return -NOS_ENOENT;
    }
    e->name[0] = DIRENT_DELETED;
    return dir_write(lba) < 0 ? -NOS_EIO : 0;
}

/* Asks busy() with interrupts off, then deletes: marks the short entry
   0xE5 (checking the slot still holds the same 8.3 name — it changed
   under us otherwise), then its long-name entries, then frees the cluster
   chain and writes the FAT to every copy. The entries go first: a crash
   between the steps leaves lost clusters (space that is never reused),
   never a live entry pointing at clusters marked free. Before 0.35 the
   long-name entries of a name written by another system stayed behind. */
static int delete_entry(uint32_t parent, const found_t *f, int is_dir, fat16_busy_fn busy) {
    uint32_t first = de_first(&f->e);

    if (busy) {
        uint32_t flags = irq_save();
        int in_use = busy(parent, f->n83, first, is_dir);
        irq_restore(flags);
        if (in_use) return -NOS_EBUSY;
    }

    int r = mark_deleted(f->lba, f->idx, 0, f->n83);
    if (r < 0) return r;
    for (uint32_t k = 0; k < f->nlfn; k++) {
        r = mark_deleted(f->lfn_lba[k], f->lfn_idx[k], 1, f->n83);
        if (r == -NOS_EIO) return r;    /* one already gone is no reason to stop */
    }

    if (first < 2) return 0;   /* empty file: no chain */
    fat16_free_chain(first);
    return fat16_flush_fat() < 0 ? -NOS_EIO : 0;
}

static int fat16_unlink_l(uint32_t dir_cluster, const char *path, fat16_busy_fn busy) {
    if (!g_ready) return -NOS_ENODEV;

    uint32_t parent;
    found_t f;
    int r = find_entry(dir_cluster, path, &parent, &f);
    if (r != 1) return r < 0 ? -NOS_EIO : -NOS_ENOENT;
    if (f.e.attr & ATTR_DIRECTORY) return -NOS_EISDIR;   /* rmdir, not unlink */

    return delete_entry(parent, &f, 0, busy);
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
            entry_name83(e, n);
            if ((e->attr & ATTR_DIRECTORY) && name83_is_dot(n)) continue;
            return 0;
        }
    }
    return r < 0 ? -1 : 1;
}

static int fat16_rmdir_l(uint32_t dir_cluster, const char *path, fat16_busy_fn busy) {
    if (!g_ready) return -NOS_ENODEV;

    uint32_t parent;
    found_t f;
    int r = find_entry(dir_cluster, path, &parent, &f);
    if (r != 1) return r < 0 ? -NOS_EIO : -NOS_ENOENT;
    if (!(f.e.attr & ATTR_DIRECTORY)) return -NOS_ENOTDIR;   /* unlink, not rmdir */
    if (de_first(&f.e) < 2) return -NOS_EINVAL;           /* a subdirectory always has a cluster */

    r = dir_is_empty(de_first(&f.e));
    if (r < 0) return -NOS_EIO;
    if (r == 0) return -NOS_ENOTEMPTY;

    return delete_entry(parent, &f, 1, busy);
}

/* ── rename (0.35) ──────────────────────────────────────────────────────
   Gives an entry a new name, in the same directory or another one on the
   same volume, without copying its data. The new entries (long name and
   short entry, every other field copied from the old short entry) are
   written first and the old ones marked deleted after: a crash between the
   two leaves the file under both names, never under none. A directory that
   moves gets its ".." pointed at the new parent. */
static found_t g_ren_old, g_ren_new;   /* under the fs lock, too big for the stack */

static int fat16_rename_l(uint32_t dir_cluster, const char *old_path, const char *new_path,
                          fat16_busy_fn busy) {
    if (!g_ready) return -NOS_ENODEV;
    if (!old_path || !new_path) return -NOS_EINVAL;

    uint32_t oparent;
    int r = find_entry(dir_cluster, old_path, &oparent, &g_ren_old);
    if (r != 1) return r < 0 ? -NOS_EIO : -NOS_ENOENT;
    int is_dir = (g_ren_old.e.attr & ATTR_DIRECTORY) != 0;
    uint32_t first = de_first(&g_ren_old.e);

    uint32_t nparent;
    const char *nname;
    r = resolve_path(dir_cluster, new_path, &nparent, &nname);
    if (r != 1) return r < 0 ? -NOS_EIO : -NOS_ENOENT;
    if (is_dot_name(nname)) return -NOS_EINVAL;
    if (!long_name_ok(nname)) return -NOS_EINVAL;

    /* The checks that would refuse the move whatever the new name is come
       first, so a caller that removes an existing target on EEXIST and
       tries again never loses that target to a move that then fails. */
    if (is_dir && nparent != oparent) {
        /* not into itself or one of its own subdirectories */
        uint32_t c = nparent;
        for (int depth = 0; c != 0; depth++) {
            if (c == first || depth > 64) return -NOS_EINVAL;
            found_t *up = &g_ren_new;
            r = dir_find(c, "..", up);
            if (r != 1) return r < 0 ? -NOS_EIO : -NOS_EINVAL;
            c = de_first(&up->e);
        }
    }

    if (!is_dir && busy) {
        /* an open file keeps its 8.3 name, which may change */
        uint32_t flags = irq_save();
        int in_use = busy(oparent, g_ren_old.n83, first, 0);
        irq_restore(flags);
        if (in_use) return -NOS_EBUSY;
    }

    r = dir_find(nparent, nname, &g_ren_new);
    if (r < 0) return -NOS_EIO;
    if (r == 1 && (g_ren_new.lba != g_ren_old.lba || g_ren_new.idx != g_ren_old.idx))
        return -NOS_EEXIST;   /* another entry has that name: never replaced */

    fat16_dirent_t e;
    int need_lfn;
    r = new_short_entry(nparent, nname, g_ren_old.e.attr, &e, &need_lfn);
    if (r < 0) return r;
    uint8_t ntres = e.reserved[0];
    uint8_t name[8], ext[3];
    for (int j = 0; j < 8; j++) name[j] = e.name[j];
    for (int j = 0; j < 3; j++) ext[j] = e.ext[j];
    e = g_ren_old.e;                       /* size, first cluster, times, attributes */
    for (int j = 0; j < 8; j++) e.name[j] = name[j];
    for (int j = 0; j < 3; j++) e.ext[j] = ext[j];
    e.reserved[0] = ntres;

    r = dir_insert(nparent, g_new, build_entries(nname, need_lfn, &e));
    if (r < 0) return r;

    r = mark_deleted(g_ren_old.lba, g_ren_old.idx, 0, g_ren_old.n83);
    if (r < 0) return r == -NOS_ENOENT ? -NOS_EIO : r;
    for (uint32_t k = 0; k < g_ren_old.nlfn; k++) {
        r = mark_deleted(g_ren_old.lfn_lba[k], g_ren_old.lfn_idx[k], 1, g_ren_old.n83);
        if (r == -NOS_EIO) return r;
    }

    if (is_dir && nparent != oparent && first >= 2) {
        uint32_t lba = fat16_cluster_to_lba(first);
        if (block_read_sector(lba, dir_buf) < 0) return -NOS_EIO;
        fat16_dirent_t *dd = &((fat16_dirent_t *)dir_buf)[1];
        if (dd->name[0] == '.' && dd->name[1] == '.') {
            de_set_first(dd, nparent);     /* 0 when the new parent is the root */
            if (dir_write(lba) < 0) return -NOS_EIO;
        }
    }
    return 0;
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

int fat16_held_by(const process_t *process) { return g_fs_owner == process; }

void fat16_process_exited(process_t *process) {
    uint32_t f = irq_save();
    if (g_fs_owner == process) {
        g_fs_owner = 0;
        g_fs_depth = 0;
    }
    irq_restore(f);
}

void fat16_hold(void) { fs_lock(); }
void fat16_release(void) { fs_unlock(); }

#define FS_LOCKED(call) do { fs_lock(); int r_ = (call); fs_unlock(); return r_; } while (0)

int fat16_find(uint32_t dir_cluster, const char *path, uint32_t *first_cluster,
               uint32_t *size, uint32_t *out_parent_cluster, char *out_short) {
    FS_LOCKED(fat16_find_l(dir_cluster, path, first_cluster, size, out_parent_cluster, out_short));
}
int fat16_read_at(uint32_t first_cluster, uint32_t pos, char *buf, uint32_t len,
                  uint32_t file_size) {
    FS_LOCKED(fat16_read_at_l(first_cluster, pos, buf, len, file_size));
}
int fat16_create(uint32_t dir_cluster, const char *path, uint32_t *out_parent_cluster,
                 char *out_short) {
    FS_LOCKED(fat16_create_l(dir_cluster, path, out_parent_cluster, out_short));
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
int fat16_readdir(uint32_t dir_cluster, uint32_t idx, char *name, uint32_t name_size,
                  uint32_t *size, uint8_t *is_dir) {
    FS_LOCKED(fat16_readdir_l(dir_cluster, idx, name, name_size, size, is_dir));
}
int fat16_resolve_dir(uint32_t cwd_cluster, const char *path, uint32_t *out_cluster) {
    FS_LOCKED(fat16_resolve_dir_l(cwd_cluster, path, out_cluster));
}
int fat16_get_path(uint32_t dir_cluster, char *out, uint32_t out_size) {
    FS_LOCKED(fat16_get_path_l(dir_cluster, out, out_size));
}
/* chdir: finds the directory and stores it in *cwd under the one lock, so a
   rmdir of that directory cannot run between the two steps and leave the
   process in a directory that no longer exists (minor item, rc.2). *cwd
   changes only when the result is 1. */
int fat16_chdir(uint32_t *cwd, const char *path) {
    fs_lock();
    uint32_t cluster = 0;
    int r = fat16_resolve_dir_l(*cwd, path, &cluster);
    if (r == 1) *cwd = cluster;
    fs_unlock();
    return r;
}
int fat16_unlink(uint32_t dir_cluster, const char *path, fat16_busy_fn busy) {
    FS_LOCKED(fat16_unlink_l(dir_cluster, path, busy));
}
int fat16_rmdir(uint32_t dir_cluster, const char *path, fat16_busy_fn busy) {
    FS_LOCKED(fat16_rmdir_l(dir_cluster, path, busy));
}
int fat16_rename(uint32_t dir_cluster, const char *old_path, const char *new_path,
                 fat16_busy_fn busy) {
    FS_LOCKED(fat16_rename_l(dir_cluster, old_path, new_path, busy));
}
