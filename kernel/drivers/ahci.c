// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/ahci.c — AHCI (SATA) disk driver. Phase 25.
//
// Polling only, one command at a time, one port (the first with an ATA disk).
// Every buffer is static, so the driver works before the PMM/VMM/heap/
// scheduler exist, which is what Safe Mode and the boot config need. Each
// command runs with interrupts off from the doorbell to the completion (a
// sector takes a few microseconds on QEMU), so two processes can never
// interleave on the port and no lock is needed.

#include <stdint.h>
#include "ahci.h"
#include "pci.h"
#include "../serial.h"
#include "../memory/vmm.h"

/* ── HBA registers (byte offsets from ABAR) ─────────────────────────── */
#define HBA_GHC        0x04
#define HBA_IS         0x08
#define HBA_PI         0x0C
#define HBA_PORT(n)    (0x100u + (n) * 0x80u)

#define GHC_AE         0x80000000u

#define P_CLB   0x00
#define P_CLBU  0x04
#define P_FB    0x08
#define P_FBU   0x0C
#define P_IS    0x10
#define P_IE    0x14
#define P_CMD   0x18
#define P_TFD   0x20
#define P_SIG   0x24
#define P_SSTS  0x28
#define P_SERR  0x30
#define P_SACT  0x34
#define P_CI    0x38

#define CMD_ST   0x0001u
#define CMD_FRE  0x0010u
#define CMD_FR   0x4000u
#define CMD_CR   0x8000u

#define TFD_ERR  0x01u
#define TFD_DRQ  0x08u
#define TFD_BSY  0x80u

#define IS_TFES  (1u << 30)

#define SIG_ATA  0x00000101u

#define ATA_CMD_IDENTIFY       0xEC
#define ATA_CMD_READ_DMA_EXT   0x25
#define ATA_CMD_WRITE_DMA_EXT  0x35

/* Upper bound for every MMIO polling loop (reads of an uncached register). */
#define SPIN_LIMIT 2000000u

/* ── DMA structures ─────────────────────────────────────────────────── */

typedef struct {
    uint32_t dw0;        /* CFL (bits 4:0), W (bit 6), PRDTL (bits 31:16) */
    uint32_t prdbc;
    uint32_t ctba;
    uint32_t ctbau;
    uint32_t rsv[4];
} ahci_cmd_header_t;

typedef struct {
    uint8_t  cfis[64];
    uint8_t  acmd[16];
    uint8_t  rsv[48];
    uint32_t dba;
    uint32_t dbau;
    uint32_t rsv2;
    uint32_t dbc;        /* byte count - 1, bit 31 = interrupt on completion */
} ahci_cmd_table_t;

static ahci_cmd_header_t g_cmd_list[32] __attribute__((aligned(1024)));
static uint8_t           g_fis[256]     __attribute__((aligned(256)));
static ahci_cmd_table_t  g_table        __attribute__((aligned(128)));
static uint8_t           g_bounce[512]  __attribute__((aligned(16)));

static uint32_t g_abar = 0;          /* physical = virtual until ahci_vmm_ready() */
static int      g_port = -1;
static int      g_ready = 0;
static uint32_t g_sectors = 0;

static void log_s(const char *s) { while (*s) serial_putchar(*s++); }
static void log_u(uint32_t v) {
    char b[11];
    int i = 10;
    b[i] = 0;
    do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v);
    log_s(b + i);
}

static inline uint32_t rd(uint32_t off) { return *(volatile uint32_t *)(g_abar + off); }
static inline void     wr(uint32_t off, uint32_t v) { *(volatile uint32_t *)(g_abar + off) = v; }
#define PRD(off) (HBA_PORT((uint32_t)g_port) + (off))

static inline uint32_t irq_save_off(void) {
    uint32_t f;
    __asm__ volatile ("pushfl; popl %0; cli" : "=r"(f) :: "memory");
    return f;
}
static inline void irq_restore_flags(uint32_t f) {
    __asm__ volatile ("pushl %0; popfl" :: "r"(f) : "memory", "cc");
}

/* ── port control ───────────────────────────────────────────────────── */

/* Clears ST and FRE and waits (bounded) for CR and FR to drop. */
static int port_stop(void) {
    uint32_t cmd = rd(PRD(P_CMD));
    cmd &= ~(CMD_ST | CMD_FRE);
    wr(PRD(P_CMD), cmd);
    for (uint32_t i = 0; i < SPIN_LIMIT; i++) {
        if (!(rd(PRD(P_CMD)) & (CMD_CR | CMD_FR))) return 0;
    }
    return -1;
}

static int port_start(void) {
    for (uint32_t i = 0; i < SPIN_LIMIT; i++) {
        if (!(rd(PRD(P_TFD)) & (TFD_BSY | TFD_DRQ))) break;
        if (i == SPIN_LIMIT - 1) return -1;
    }
    for (uint32_t i = 0; i < SPIN_LIMIT && (rd(PRD(P_CMD)) & CMD_CR); i++) { }
    wr(PRD(P_CMD), rd(PRD(P_CMD)) | CMD_FRE);
    wr(PRD(P_CMD), rd(PRD(P_CMD)) | CMD_ST);
    return 0;
}

/* Brings the port back after an error: stop, clear the error bits, start. */
static void port_recover(void) {
    port_stop();
    wr(PRD(P_SERR), 0xFFFFFFFFu);
    wr(PRD(P_IS), 0xFFFFFFFFu);
    port_start();
}

/* Runs one DMA command on slot 0 with g_bounce as the data buffer. Interrupts
   are off for the whole call. Returns 0 or -1. */
static int run_command(uint8_t ata_cmd, uint32_t lba, int write, int count) {
    uint32_t flags = irq_save_off();
    int rc = -1;

    for (uint32_t i = 0; i < SPIN_LIMIT; i++) {
        if (!(rd(PRD(P_TFD)) & (TFD_BSY | TFD_DRQ))) break;
        if (i == SPIN_LIMIT - 1) goto out_recover;
    }

    g_cmd_list[0].dw0 = 5u | (write ? (1u << 6) : 0u) | (1u << 16);
    g_cmd_list[0].prdbc = 0;
    g_cmd_list[0].ctba = (uint32_t)(uintptr_t)&g_table;
    g_cmd_list[0].ctbau = 0;

    uint8_t *c = g_table.cfis;
    for (int i = 0; i < 64; i++) c[i] = 0;
    c[0]  = 0x27;                 /* register host-to-device FIS */
    c[1]  = 0x80;                 /* C: this is a command */
    c[2]  = ata_cmd;
    c[4]  = (uint8_t)(lba);
    c[5]  = (uint8_t)(lba >> 8);
    c[6]  = (uint8_t)(lba >> 16);
    c[7]  = 0x40;                 /* LBA mode */
    c[8]  = (uint8_t)(lba >> 24); /* LBA 47:24: upper 16 bits stay 0 */
    c[12] = (uint8_t)count;
    g_table.dba = (uint32_t)(uintptr_t)g_bounce;
    g_table.dbau = 0;
    g_table.dbc = 511u;           /* 512 bytes, no interrupt */

    wr(PRD(P_IS), 0xFFFFFFFFu);
    wr(PRD(P_SERR), 0xFFFFFFFFu);
    __asm__ volatile ("" ::: "memory");
    wr(PRD(P_CI), 1u);

    for (uint32_t i = 0; i < SPIN_LIMIT; i++) {
        uint32_t is = rd(PRD(P_IS));
        if (is & IS_TFES) goto out_recover;
        if (!(rd(PRD(P_CI)) & 1u)) {
            if (rd(PRD(P_TFD)) & TFD_ERR) goto out_recover;
            rc = 0;
            goto out;
        }
    }

out_recover:
    log_s("[AHCI] command failed or timed out (cmd 0x");
    log_u(ata_cmd);
    log_s("): port reset\n");
    port_recover();
out:
    irq_restore_flags(flags);
    return rc;
}

/* ── init ───────────────────────────────────────────────────────────── */

static int find_controller(uint8_t *bus, uint8_t *dev, uint8_t *fn) {
    for (uint32_t b = 0; b < 256; b++) {
        for (uint32_t d = 0; d < 32; d++) {
            if (pci_config_read16((uint8_t)b, (uint8_t)d, 0, 0x00) == 0xFFFF) continue;
            uint8_t ht = pci_config_read8((uint8_t)b, (uint8_t)d, 0, 0x0E);
            uint8_t nf = (ht & 0x80) ? 8 : 1;
            for (uint8_t f = 0; f < nf; f++) {
                if (pci_config_read16((uint8_t)b, (uint8_t)d, f, 0x00) == 0xFFFF) continue;
                uint32_t cls = pci_config_read32((uint8_t)b, (uint8_t)d, f, 0x08);
                if ((cls >> 8) == 0x010601u) {   /* mass storage / SATA / AHCI 1.0 */
                    *bus = (uint8_t)b; *dev = (uint8_t)d; *fn = f;
                    return 1;
                }
            }
        }
    }
    return 0;
}

int ahci_init(void) {
    uint8_t bus, dev, fn;
    g_ready = 0;
    if (!find_controller(&bus, &dev, &fn)) return 0;

    uint32_t bar5 = pci_config_read32(bus, dev, fn, 0x24);
    if ((bar5 & 0x7) != 0 || (bar5 & 0xFFFFFFF0u) == 0) {
        log_s("[AHCI] BAR5 is not a 32-bit memory BAR\n");
        return 0;
    }
    g_abar = bar5 & 0xFFFFFFF0u;
    pci_config_write16(bus, dev, fn, 0x04,
        (uint16_t)(pci_config_read16(bus, dev, fn, 0x04) | PCI_CMD_MEM_SPACE | PCI_CMD_BUS_MASTER));

    wr(HBA_GHC, rd(HBA_GHC) | GHC_AE);
    uint32_t pi = rd(HBA_PI);

    g_port = -1;
    for (int p = 0; p < 32; p++) {
        if (!(pi & (1u << p))) continue;
        uint32_t ssts = rd(HBA_PORT((uint32_t)p) + P_SSTS);
        if ((ssts & 0xF) != 3 || ((ssts >> 8) & 0xF) != 1) continue;   /* no device / no link */
        if (rd(HBA_PORT((uint32_t)p) + P_SIG) != SIG_ATA) continue;     /* ATAPI, bridge... */
        g_port = p;
        break;
    }
    if (g_port < 0) { log_s("[AHCI] controller found, no SATA disk on any port\n"); return 0; }

    if (port_stop() != 0) { log_s("[AHCI] port would not stop\n"); return 0; }
    for (int i = 0; i < 32; i++) { g_cmd_list[i].dw0 = 0; }
    wr(PRD(P_CLB), (uint32_t)(uintptr_t)g_cmd_list);
    wr(PRD(P_CLBU), 0);
    wr(PRD(P_FB), (uint32_t)(uintptr_t)g_fis);
    wr(PRD(P_FBU), 0);
    wr(PRD(P_IE), 0);                       /* polling: no port interrupts */
    wr(PRD(P_SERR), 0xFFFFFFFFu);
    wr(PRD(P_IS), 0xFFFFFFFFu);
    if (port_start() != 0) { log_s("[AHCI] port would not start (device busy)\n"); return 0; }

    /* IDENTIFY DEVICE: needs LBA48 (READ/WRITE DMA EXT) and gives the size. */
    if (run_command(ATA_CMD_IDENTIFY, 0, 0, 0) != 0) { log_s("[AHCI] IDENTIFY failed\n"); return 0; }
    uint16_t *id = (uint16_t *)g_bounce;
    if (!(id[83] & (1u << 10))) { log_s("[AHCI] disk has no LBA48\n"); return 0; }
    uint32_t lo = (uint32_t)id[100] | ((uint32_t)id[101] << 16);
    uint32_t hi = (uint32_t)id[102] | ((uint32_t)id[103] << 16);
    g_sectors = hi ? 0xFFFFFFFFu : lo;      /* the block API has 32-bit LBAs */

    g_ready = 1;
    log_s("[AHCI] port ");
    log_u((uint32_t)g_port);
    log_s(": SATA disk, ");
    log_u(g_sectors);
    log_s(" sectors\n");
    return 1;
}

int ahci_vmm_ready(void) {
    if (!g_ready) return 0;
    /* ports 0-31 end at 0x100 + 32 * 0x80 = 0x1100: two pages */
    uint32_t first = g_abar & ~0xFFFu;
    for (uint32_t off = 0; off < 0x2000; off += 0x1000) {
        if (vmm_map_page(first + off, first + off, VMM_KERNEL | VMM_PCD | VMM_PWT) != 0) {
            log_s("[AHCI] cannot map the registers: driver off\n");
            g_ready = 0;
            return -1;
        }
    }
    return 0;
}

uint32_t ahci_sector_count(void) { return g_ready ? g_sectors : 0; }

int ahci_read_sector(uint32_t lba, void *buf) {
    if (!g_ready || !buf || lba >= g_sectors) return -1;
    uint32_t flags = irq_save_off();
    int rc = run_command(ATA_CMD_READ_DMA_EXT, lba, 0, 1);
    if (rc == 0) {
        uint8_t *d = (uint8_t *)buf;
        for (int i = 0; i < 512; i++) d[i] = g_bounce[i];
    }
    irq_restore_flags(flags);
    return rc;
}

int ahci_write_sector(uint32_t lba, const void *buf) {
    if (!g_ready || !buf || lba >= g_sectors) return -1;
    uint32_t flags = irq_save_off();
    const uint8_t *s = (const uint8_t *)buf;
    for (int i = 0; i < 512; i++) g_bounce[i] = s[i];
    int rc = run_command(ATA_CMD_WRITE_DMA_EXT, lba, 1, 1);
    irq_restore_flags(flags);
    return rc;
}
