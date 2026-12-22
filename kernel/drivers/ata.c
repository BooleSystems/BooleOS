// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
/* booleos/kernel/drivers/ata.c — ATA PIO, tries all 4 slots. Sector I/O
   (ata_read_sector/ata_write_sector) waits for command completion via
   IRQ14/15 + the scheduler's block/wake primitive instead of busy-wait
   polling, whenever it's called from a scheduled process. probe() and
   the reset/detect path stay pure polling — that only ever runs once
   at boot, before there's anything else to schedule. */
#include "ata.h"
#include "../timer.h"
#include "../process.h"
#include "../scheduler.h"
#include "arch/interrupts.h"
#include "arch/io.h"
#include "../serial.h"
#include "arch/cpu.h"
#include <stdint.h>

/* ── register offsets relative to the channel base ───────── */
#define REG_DATA        0   /* 0x1F0 / 0x170 */
#define REG_ERROR       1
#define REG_FEATURES    1
#define REG_SECCOUNT    2
#define REG_LBA_LO      3
#define REG_LBA_MID     4
#define REG_LBA_HI      5
#define REG_DRIVE_HEAD  6
#define REG_STATUS      7
#define REG_CMD         7

/* control register offsets (base_ctrl) */
/* just write/read base_ctrl+0 */

/* status bits */
#define ATA_SR_BSY  0x80
#define ATA_SR_DRDY 0x40
#define ATA_SR_DRQ  0x08
#define ATA_SR_ERR  0x01

/* drive selector in the DRIVE_HEAD register */
#define DRIVE_MASTER 0xA0
#define DRIVE_SLAVE  0xB0
/* LBA version (bits 6 and 4 set) */
#define DRIVE_LBA_MASTER 0xE0
#define DRIVE_LBA_SLAVE  0xF0

/* commands */
#define CMD_READ     0x20
#define CMD_WRITE    0x30
#define CMD_IDENTIFY 0xEC
#define CMD_FLUSH    0xE7

/* ATAPI signatures on LBA_MID/HI after IDENTIFY */
#define ATAPI_MID 0x14
#define ATAPI_HI  0xEB

/* ── known channels ───────────────────────────────────────── */
static const uint16_t BASES[2]      = { 0x1F0, 0x170 };
static const uint16_t CTRL_BASES[2] = { 0x3F6, 0x376 };

/* ── state of the selected drive ────────────────────────────── */
static int      g_present   = 0;
static uint16_t g_base      = 0;    /* data base (e.g. 0x1F0) */
static uint16_t g_ctrl      = 0;    /* control base (e.g. 0x3F6) */
static uint8_t  g_drive_sel = 0;    /* 0xA0=master, 0xB0=slave */
static uint8_t  g_lba_sel   = 0;    /* 0xE0=master LBA, 0xF0=slave LBA */
static uint32_t g_probe_sectors = 0; /* IDENTIFY words 60-61 of the last probe */
static uint32_t g_sectors   = 0;    /* LBA28 sectors on the disk in use (Phase 32-B) */

/* ── IRQ-driven completion wait ──────────────────────────────
   Only one ATA command is ever in flight at a time (serialized by
   the exclusion gate below), so a single flag/waiter pair is enough
   — there is never more than one process legitimately waiting here.

   IMPORTANT (found via instrumentation while debugging Phase 15):
   g_irq_fired reflects "an IRQ arrived", not "the command *I* care
   about completed" — the drive raises a real completion IRQ for
   EVERY command, including ones serviced through the early-boot
   polling path below (used while process_current() is still NULL,
   e.g. fat16_init()'s ~65 BPB/FAT reads), which never calls
   ata_wait_irq() and therefore never consumes this flag. Left dirty
   like that, a later IRQ-driven wait can see a stale "already fired"
   from a completely unrelated, already-serviced command and skip
   waiting for its OWN command's real completion — intermittently,
   depending on whether the drive happens to already be ready by the
   time it checks DRQ. ata_read_sector()/ata_write_sector() close this
   by resetting g_irq_fired to 0 for EACH new command (not just when a
   wait finishes), so no leftover value from a prior command, polled or
   IRQ-driven, can be mistaken for the one just issued.

   The reset goes right BEFORE outb(REG_CMD), never after it: the drive
   can raise the new command's IRQ as soon as the command is written, and
   a reset placed after the outb would erase that IRQ, leaving
   ata_wait_irq() blocked with nothing left to wake it. Before the outb,
   the only IRQ that can still land is a late one from the previous
   command, and that one is delivered as soon as interrupts are on (every
   caller runs with IF=1), i.e. before the reset. */
static volatile int  g_irq_fired  = 0;
static process_t    *g_irq_waiter = 0;

/* Short by design: just acknowledges the drive's IRQ line and flips
   the waiter (if any) back to READY. Never touches the scheduler or
   does a context switch, so it can't race with one being in progress. */
static void ata_irq_handler(uint32_t int_no) {
    (void)int_no;
    (void)inb(g_base + REG_STATUS);   /* reading Status clears the drive's IRQ line */
    g_irq_fired = 1;
    if (g_irq_waiter) {
        /* only wake it if it's still in the wait we set up (SLEEPING with
           the timeout as its wake tick, see ata_wait_irq()). If it was
           killed (and its slot possibly reused) while waiting,
           process_exit() already moved it out of that state. */
        if (g_irq_waiter->state == PROCESS_SLEEPING)
            g_irq_waiter->state = PROCESS_READY;
        g_irq_waiter = 0;
    }
}

/* Registers the IRQ handler for whichever channel was detected and
   unmasks it (plus the master's cascade line IRQ2, required for any
   slave-PIC IRQ — 8-15 — to ever reach the CPU). channel: 0=primary
   (IRQ14/vector 46), 1=secondary (IRQ15/vector 47). */
static void ata_irq_init(int channel) {
    arch_irq_install(channel == 0 ? 14 : 15, ata_irq_handler);
}

/* Safety net for ata_wait_irq(): how long a command may take before the
   wait gives up. 500 ticks = 5 s at 100 Hz. Nothing in QEMU comes near it
   (a wait there takes 0-1 tick); a real drive spinning up can take a few
   seconds. Reaching it means the IRQ was lost or the drive hung: the wait
   logs it on the serial port and returns -1 instead of blocking forever. */
#define ATA_IRQ_TIMEOUT_TICKS 500u

static void ata_log_s(const char *s) { while (*s) serial_putchar(*s++); }
static void ata_log_u(uint32_t v) {
    char b[11];
    int i = 10;
    b[i] = 0;
    do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v);
    ata_log_s(b + i);
}

static int wait_bsy_clear_after_reset(uint16_t ctrl);
static void ata_delay(void);

/* After a timed-out command the drive may still be BSY, or sitting in DRQ
   with a sector nobody read; an ATA drive (QEMU's included) ignores every
   new command in that state, so without this one lost IRQ would leave the
   disk dead until reboot. Software reset of the channel (SRST, then nIEN=0
   so the drive raises IRQs again, as probe() does), wait for BSY to clear
   (bounded in ticks), select the drive again. Called with the gate held. */
static void ata_recover_after_timeout(void) {
    outb(g_ctrl, 0x04);                               /* SRST */
    for (int i = 0; i < 8; i++) (void)inb(g_ctrl);    /* >= 5 us */
    outb(g_ctrl, 0x00);                               /* SRST off, nIEN=0 */
    for (int i = 0; i < 8; i++) (void)inb(g_ctrl);
    int ok = wait_bsy_clear_after_reset(g_ctrl) == 0;
    outb(g_base + REG_DRIVE_HEAD, g_lba_sel);
    ata_delay();
    g_irq_fired = 0;
    ata_log_s(ok ? "[ATA] channel reset after the timeout\n"
                 : "[ATA] channel reset after the timeout: still BSY\n");
}

/* Waits for the ATA IRQ that signals the current command finished.
   Returns 0 when it arrived, -1 on timeout (ATA_IRQ_TIMEOUT_TICKS), after
   resetting the channel (ata_recover_after_timeout()).
   Must only be called with a current process (the caller is
   responsible for falling back to polling otherwise — see the
   process_current() checks in ata_read_sector/ata_write_sector).

   Race-free by construction: the "did it already fire?" check and
   the "go to sleep" transition happen in the same irq_save/irq_restore
   section, so an IRQ that arrives early (before we decided to block) is
   never missed: we just see the flag already set and skip blocking.

   The process sleeps (PROCESS_SLEEPING) with the timeout as its wake
   tick, so either the IRQ handler or the timer's process_wake_sleepers()
   makes it READY, whichever comes first. Which one it was is decided
   again with interrupts off: the handler clears g_irq_waiter, so if it
   still points at us, the IRQ never came. Clearing it there also means
   a late IRQ wakes nobody; its g_irq_fired is discarded by the next
   command, which resets the flag before its outb(REG_CMD). */
static int ata_wait_irq(const char *what) {
    process_t *self = process_current();
    if (!self) return 0;

    uint32_t flags = irq_save();
    if (g_irq_fired) {
        g_irq_fired = 0;
        irq_restore(flags);
        return 0;
    }
    uint32_t start = timer_get_ticks();
    g_irq_waiter = self;
    process_sleep(self, start, ATA_IRQ_TIMEOUT_TICKS);
    irq_restore(flags);

    scheduler_block_current();   /* resumes on the IRQ or on the timeout */

    flags = irq_save();
    int timed_out = (g_irq_waiter == self);
    if (timed_out) g_irq_waiter = 0;
    g_irq_fired = 0;             /* consume it for the next operation */
    irq_restore(flags);

    if (timed_out) {
        ata_log_s("[ATA] IRQ timeout: ");
        ata_log_s(what);
        ata_log_s(" after ");
        ata_log_u(timer_get_ticks() - start);
        ata_log_s(" ticks\n");
        ata_recover_after_timeout();
        return -1;
    }
    return 0;
}

/* ── exclusion gate ───────────────────────────────────────────
   Serializes access to the (single, global) ATA controller state
   across processes: with IRQ-driven waits a process no longer holds
   the CPU for the whole operation, so a second process could
   otherwise issue a competing command on the same registers while
   the first is still waiting on its IRQ. Waiters block for real
   (no polling) and recheck the flag after being woken, since more
   than one waiter can be released at once and only one can win it. */
static volatile int g_ata_busy               = 0;
static process_t   *g_gate_waiters[PROCESS_MAX];
static uint32_t     g_gate_waiter_count      = 0;
static process_t   *g_gate_owner             = 0;   /* who holds the gate (0: nobody, or the boot path) */

static void ata_gate_acquire(void) {
    for (;;) {
        cpu_irq_disable();
        process_t *self = process_current();
        if (!g_ata_busy) {
            g_ata_busy = 1;
            g_gate_owner = self;
            cpu_irq_enable();
            return;
        }

        if (!self) {
            /* boot path: single-threaded at this point, so this is not
               expected to actually happen — but don't hot-spin if it does */
            cpu_irq_enable_and_wait();
            continue;
        }

        if (g_gate_waiter_count < PROCESS_MAX)
            g_gate_waiters[g_gate_waiter_count++] = self;
        self->state = PROCESS_BLOCKED;
        cpu_irq_enable();

        scheduler_block_current();   /* woken by ata_gate_release(); recheck above */
    }
}

static void ata_gate_release(void) {
    cpu_irq_disable();
    g_ata_busy = 0;
    g_gate_owner = 0;
    for (uint32_t i = 0; i < g_gate_waiter_count; i++) {
        /* same guard as ata_irq_handler: don't resurrect a killed/reused slot */
        if (g_gate_waiters[i] && g_gate_waiters[i]->state == PROCESS_BLOCKED)
            g_gate_waiters[i]->state = PROCESS_READY;
    }
    g_gate_waiter_count = 0;
    cpu_irq_enable();
}

/* ── helpers (use g_base/g_ctrl) ───────────────────────────── */
/* How many status reads a poll may spend (minor item, rc.2). Each read of
   the port takes about a microsecond on real hardware, so this is some 16
   seconds, long enough for a drive spinning up and not the 4 minutes the old
   0x10000000 (268 million) reads would have taken on a dead one. */
#define ATA_POLL_LIMIT 0x01000000u
static void ata_delay(void) {
    inb(g_ctrl); inb(g_ctrl); inb(g_ctrl); inb(g_ctrl);
}
static int wait_not_busy(void) {
    for (uint32_t i = 0; i < ATA_POLL_LIMIT; i++)
        if (!(inb(g_base + REG_STATUS) & ATA_SR_BSY)) return 0;
    return -1;
}
static int wait_drq(void) {
    for (uint32_t i = 0; i < ATA_POLL_LIMIT; i++) {
        uint8_t s = inb(g_base + REG_STATUS);
        if (s & ATA_SR_ERR) return -1;
        if (s & ATA_SR_DRQ) return 0;
    }
    return -1;
}

/* reset timeout per the ATA datasheet: BSY can stay set for up to
   ~500ms-1s after a soft-reset (SRST). timer_init() runs at 100Hz
   (main.c), so 1 tick = 10ms; see the similar comment in timer.c. */
#define ATA_RESET_TIMEOUT_TICKS 100u  /* ~1s */

/* waits for BSY (bit 7) of the status register to clear after a
   soft-reset, using the PIT (timer_get_ticks) as a real timeout
   instead of a fixed delay — reset time varies between boots.
   reads via the control register (alternate status) so we don't
   disturb any pending IRQ state. returns 0 if it cleared, -1 if
   the timeout expired (treated as "no disk in this slot"). */
static int wait_bsy_clear_after_reset(uint16_t ctrl) {
    uint32_t start = timer_get_ticks();
    for (;;) {
        uint8_t s = inb(ctrl);
        if (!(s & ATA_SR_BSY)) return 0;
        /* 0xFF = floating bus (no controller/drive responding) —
           no point waiting out the full timeout; the real
           floating-bus check still happens after drive-select,
           this is just to avoid holding up boot */
        if (s == 0xFF) return -1;
        if ((timer_get_ticks() - start) >= ATA_RESET_TIMEOUT_TICKS) return -1;
    }
}

/* How long probe() waits for a freshly reset drive to report DRDY. A present
   drive takes a few ms in QEMU; 30 ticks (300 ms) is a wide margin for real
   hardware and costs only the empty slots (three of four on a typical box). */
#define ATA_READY_TIMEOUT_TICKS 30u
static void ata_delay_probe(uint16_t ctrl) { (void)inb(ctrl); (void)inb(ctrl); (void)inb(ctrl); (void)inb(ctrl); }

/* ── tries to identify a slot; returns 1 if ATA (not ATAPI) ── */
static int probe(uint16_t base, uint16_t ctrl, uint8_t drive_sel) {
    /* soft reset: SRST must stay set for a real while (the spec asks 5 us,
       and an emulated or real drive may only start the reset when it sees
       the bit for long enough), and the drive needs 2 ms after SRST clears
       before its status means anything. The old back-to-back toggle plus
       four reads let the master show status 0x00 (not BSY, not ready) right
       after the reset on about 1 boot in 100 (1 in 120 measured), and IDENTIFY
       was ignored. */
    outb(ctrl, 0x04);
    timer_poll_delay_ms(1);
    outb(ctrl, 0x00);
    timer_poll_delay_ms(2);

    /* really wait for BSY==0 (timeout ~1s), instead of a fixed
       400ns delay that doesn't guarantee the reset has finished */
    if (wait_bsy_clear_after_reset(ctrl) < 0) { return 0; }

    outb(base + REG_DRIVE_HEAD, drive_sel);
    /* ~400ns delay: 4 reads of the alternate status register */
    inb(ctrl); inb(ctrl); inb(ctrl); inb(ctrl);

    uint8_t status_after_select = inb(base + REG_STATUS);
    if (status_after_select == 0xFF) return 0;  /* floating bus */

    /* A present drive becomes ready (BSY=0, DRDY=1) a little after the
       reset; an absent one never does and reads 0x00 for good. Poll for up
       to ATA_READY_TIMEOUT_TICKS before giving up on this slot, instead of
       sending IDENTIFY to a drive that is still coming out of reset (it
       ignores the command and the slot is wrongly reported empty). */
    {
        uint32_t t0 = timer_get_ticks();
        uint8_t s = status_after_select;
        while (!((s & ATA_SR_DRDY) && !(s & ATA_SR_BSY)) &&
               (timer_get_ticks() - t0) < ATA_READY_TIMEOUT_TICKS) {
            ata_delay_probe(ctrl);
            s = inb(base + REG_STATUS);
        }
    }

    /* zero the registers and send IDENTIFY */
    outb(base + REG_SECCOUNT, 0);
    outb(base + REG_LBA_LO,   0);
    outb(base + REG_LBA_MID,  0);
    outb(base + REG_LBA_HI,   0);
    outb(base + REG_CMD,      CMD_IDENTIFY);
    inb(ctrl); inb(ctrl); inb(ctrl); inb(ctrl);

    uint8_t st = inb(base + REG_STATUS);
    if (st == 0x00) return 0;   /* drive doesn't exist */

    /* wait for BSY=0 (quick timeout) */
    for (uint32_t i = 0; i < ATA_POLL_LIMIT; i++) {
        if (!(inb(base + REG_STATUS) & ATA_SR_BSY)) break;
    }
    if (inb(base + REG_STATUS) & ATA_SR_BSY) return 0;   /* still busy: no drive worth using */

    uint8_t lba_mid = inb(base + REG_LBA_MID);
    uint8_t lba_hi  = inb(base + REG_LBA_HI);

    /* ATAPI sets LBA_MID=0x14, LBA_HI=0xEB — discard it */
    if (lba_mid == ATAPI_MID && lba_hi == ATAPI_HI) return 0;

    /* wait for DRQ */
    for (uint32_t i = 0; i < ATA_POLL_LIMIT; i++) {
        st = inb(base + REG_STATUS);
        if (st & ATA_SR_ERR) { return 0; }
        if (st & ATA_SR_DRQ) break;
    }
    if (!(st & ATA_SR_DRQ)) return 0;

    /* read the 256 IDENTIFY words; 60-61 are the LBA28 sector count */
    uint32_t lo = 0, hi = 0;
    for (int i = 0; i < 256; i++) {
        uint16_t w = inw(base + REG_DATA);
        if (i == 60) lo = w;
        if (i == 61) hi = w;
    }
    g_probe_sectors = lo | (hi << 16);
    return 1;
}

/* Called by process_exit() for every process that goes away, killed or not.
   A process killed while blocked on an ATA command used to leave its slot in
   g_irq_waiter or g_gate_waiters[]: if the slot was reused by a process that
   happened to be PROCESS_BLOCKED (a spawn reserves its slot that way) when
   the IRQ arrived, the handler woke the wrong process. If the dead process
   also held the gate (g_ata_busy), nobody released it and every later disk
   access blocked for good. Here the pointers are dropped and, for the gate
   holder, the channel is reset (its command may have been left half done,
   a sector waiting in DRQ) before the gate is released. */
void ata_process_exited(struct process *p) {
    if (!p) return;
    uint32_t flags = irq_save();
    if (g_irq_waiter == p) g_irq_waiter = 0;
    uint32_t n = 0;
    for (uint32_t i = 0; i < g_gate_waiter_count; i++)
        if (g_gate_waiters[i] != p)
            g_gate_waiters[n++] = g_gate_waiters[i];
    g_gate_waiter_count = n;
    int held = g_ata_busy && g_gate_owner == p;
    irq_restore(flags);

    if (held) {
        ata_log_s("[ATA] process killed holding the gate: channel reset\n");
        ata_recover_after_timeout();
        ata_gate_release();
    }
}

/* ── public API ─────────────────────────────────────────────── */

static int ata_scan(void);

/* The scan runs up to ATA_SCAN_ATTEMPTS times when nothing answers: a disk
   that is there but still waking up (or one slow reset the readiness poll in
   probe() did not cover) is found on the next pass, and a machine with no
   disk pays for it only once at boot. */
#define ATA_SCAN_ATTEMPTS 3
int ata_init(void) {
    g_present = 0;
    for (int attempt = 0; attempt < ATA_SCAN_ATTEMPTS; attempt++) {
        if (attempt) {
            ata_log_s("[ATA] no disk found, scanning again\n");
            timer_poll_delay_ms(50);
        }
        if (ata_scan()) return 1;
    }
    return 0;
}

static int ata_scan(void) {

    /* order: primary master, primary slave, secondary master, secondary slave */
    static const uint8_t drv_sel[2] = { DRIVE_MASTER, DRIVE_SLAVE   };
    static const uint8_t lba_sel[2] = { DRIVE_LBA_MASTER, DRIVE_LBA_SLAVE };

    for (int ch = 0; ch < 2; ch++) {
        for (int dr = 0; dr < 2; dr++) {
            if (probe(BASES[ch], CTRL_BASES[ch], drv_sel[dr])) {
                g_base      = BASES[ch];
                g_ctrl      = CTRL_BASES[ch];
                g_drive_sel = drv_sel[dr];
                g_lba_sel   = lba_sel[dr];
                g_present   = 1;
                g_sectors   = g_probe_sectors;
                ata_irq_init(ch);
                return 1;
            }
        }
    }
    return 0;
}

int ata_read_sector(uint32_t lba, void *buf) {
    if (!g_present) return -1;
    ata_gate_acquire();

    if (wait_not_busy() < 0) { ata_gate_release(); return -1; }

    outb(g_base + REG_DRIVE_HEAD, g_lba_sel | ((lba >> 24) & 0x0F));
    outb(g_base + REG_SECCOUNT,   1);
    outb(g_base + REG_LBA_LO,     (uint8_t)(lba));
    outb(g_base + REG_LBA_MID,    (uint8_t)(lba >> 8));
    outb(g_base + REG_LBA_HI,     (uint8_t)(lba >> 16));
    /* Discard whatever g_irq_fired held from a PREVIOUS command, before
       issuing this one (see the comment on g_irq_fired for why before). */
    g_irq_fired = 0;
    outb(g_base + REG_CMD,        CMD_READ);

    /* READ SECTORS asserts an IRQ once the sector is ready (BSY=0,
       DRQ=1 on success). If we're running inside a scheduled process,
       sleep for that IRQ instead of polling; otherwise (early boot,
       before the scheduler runs anything) fall back to the original
       polling wait — there's no process to block/wake yet. */
    if (process_current()) {
        if (ata_wait_irq("read") < 0) { ata_gate_release(); return -1; }
        uint8_t st = inb(g_base + REG_STATUS);
        if ((st & ATA_SR_ERR) || !(st & ATA_SR_DRQ)) { ata_gate_release(); return -1; }
    } else {
        ata_delay();
        if (wait_not_busy() < 0) { ata_gate_release(); return -1; }
        if (wait_drq()      < 0) { ata_gate_release(); return -1; }
    }

    uint16_t *dst = (uint16_t *)buf;
    for (int i = 0; i < 256; i++) dst[i] = inw(g_base + REG_DATA);

    ata_gate_release();
    return 0;
}

int ata_write_sector(uint32_t lba, const void *buf) {
    if (!g_present) return -1;
    ata_gate_acquire();

    if (wait_not_busy() < 0) { ata_gate_release(); return -1; }

    outb(g_base + REG_DRIVE_HEAD, g_lba_sel | ((lba >> 24) & 0x0F));
    outb(g_base + REG_SECCOUNT,   1);
    outb(g_base + REG_LBA_LO,     (uint8_t)(lba));
    outb(g_base + REG_LBA_MID,    (uint8_t)(lba >> 8));
    outb(g_base + REG_LBA_HI,     (uint8_t)(lba >> 16));
    g_irq_fired = 0;   /* before the outb: see the comment on g_irq_fired */
    outb(g_base + REG_CMD,        CMD_WRITE);
    ata_delay();

    /* WRITE SECTORS' initial "ready for data" transition (BSY->0,
       DRQ->1) is NOT IRQ-signaled per the ATA spec — the drive expects
       the host to already be watching for it, so this part always
       polls, with or without IRQ mode. It's a short, bounded wait. */
    if (wait_not_busy() < 0) { ata_gate_release(); return -1; }
    if (wait_drq()      < 0) { ata_gate_release(); return -1; }

    const uint16_t *src = (const uint16_t *)buf;
    for (int i = 0; i < 256; i++) outw(g_base + REG_DATA, src[i]);

    /* command completion (BSY=0), on the other hand, IS signaled by
       IRQ — this is the real, physically-written payload, BEFORE any
       flush. Issuing another command (FLUSH) while BSY is still set
       would be invalid per the ATA protocol. */
    if (process_current()) {
        if (ata_wait_irq("write") < 0) { ata_gate_release(); return -1; }
    } else {
        if (wait_not_busy() < 0) { ata_gate_release(); return -1; }
    }
    if (inb(g_base + REG_STATUS) & ATA_SR_ERR) { ata_gate_release(); return -1; }

    /* cache flush: best-effort. The data is already confirmed
       written by the WRITE above (checked right before this); a
       timeout here only means the drive didn't confirm the cache
       was committed to media within the deadline — it does NOT
       mean the data is gone, so this is NOT propagated as a write
       failure. */
    g_irq_fired = 0;   /* before the outb: see the comment on g_irq_fired */
    outb(g_base + REG_CMD, CMD_FLUSH);
    if (process_current()) {
        (void)ata_wait_irq("flush");   /* best effort: a timeout is logged, not a write failure */
    } else {
        wait_not_busy();
    }

    ata_gate_release();
    return 0;
}

int ata_flush(void) {
    if (!g_present) return -1;
    ata_gate_acquire();
    if (wait_not_busy() < 0) { ata_gate_release(); return -1; }
    g_irq_fired = 0;
    outb(g_base + REG_CMD, CMD_FLUSH);
    int r = process_current() ? ata_wait_irq("flush") : wait_not_busy();
    if (r >= 0 && (inb(g_base + REG_STATUS) & ATA_SR_ERR)) r = -1;
    ata_gate_release();
    return r < 0 ? -1 : 0;
}

/* ── crash path: polling-only sector I/O ────────────────────────
   Used ONLY from the exception handler (see ata.h). Deliberately does not use
   ata_gate_acquire()/ata_wait_irq()/process_current(): inside an exception
   interrupts are off and the scheduler cannot run, so the normal path would
   block for ever. The waits count status reads instead of PIT ticks (the timer
   IRQ is off too). */
#define CRASH_SPIN 2000000u

static int crash_wait_not_busy(void) {
    for (uint32_t i = 0; i < CRASH_SPIN; i++)
        if (!(inb(g_base + REG_STATUS) & ATA_SR_BSY)) return 0;
    return -1;
}

static int crash_wait_drq(void) {
    for (uint32_t i = 0; i < CRASH_SPIN; i++) {
        uint8_t s = inb(g_base + REG_STATUS);
        if (s & ATA_SR_ERR) return -1;
        if (!(s & ATA_SR_BSY) && (s & ATA_SR_DRQ)) return 0;
    }
    return -1;
}

/* Brings the channel to idle and addresses `lba`. Whatever crashed may have
   been in the middle of an ATA command (BSY or DRQ still set): a soft reset
   gets the drive back to a known state. */
static int crash_prepare(uint32_t lba) {
    if (!g_present) return -1;
    outb(g_ctrl, 0x02);                                  /* nIEN: no IRQs from the drive */
    if (inb(g_base + REG_STATUS) & (ATA_SR_BSY | ATA_SR_DRQ)) {
        outb(g_ctrl, 0x06);                              /* SRST (+nIEN) */
        for (int i = 0; i < 8; i++) inb(g_ctrl);         /* >= 5us hold */
        outb(g_ctrl, 0x02);
        for (int i = 0; i < 8; i++) inb(g_ctrl);
    }
    if (crash_wait_not_busy() < 0) return -1;
    outb(g_base + REG_DRIVE_HEAD, g_lba_sel | ((lba >> 24) & 0x0F));
    ata_delay();
    if (crash_wait_not_busy() < 0) return -1;
    outb(g_base + REG_SECCOUNT, 1);
    outb(g_base + REG_LBA_LO,   (uint8_t)(lba));
    outb(g_base + REG_LBA_MID,  (uint8_t)(lba >> 8));
    outb(g_base + REG_LBA_HI,   (uint8_t)(lba >> 16));
    return 0;
}

int ata_crash_read_sector(uint32_t lba, void *buf) {
    if (crash_prepare(lba) < 0) return -1;
    outb(g_base + REG_CMD, CMD_READ);
    ata_delay();
    if (crash_wait_drq() < 0) return -1;
    uint16_t *dst = (uint16_t *)buf;
    for (int i = 0; i < 256; i++) dst[i] = inw(g_base + REG_DATA);
    return 0;
}

int ata_crash_write_sector(uint32_t lba, const void *buf) {
    if (crash_prepare(lba) < 0) return -1;
    outb(g_base + REG_CMD, CMD_WRITE);
    ata_delay();
    if (crash_wait_drq() < 0) return -1;
    const uint16_t *src = (const uint16_t *)buf;
    for (int i = 0; i < 256; i++) outw(g_base + REG_DATA, src[i]);
    if (crash_wait_not_busy() < 0) return -1;
    if (inb(g_base + REG_STATUS) & ATA_SR_ERR) return -1;
    outb(g_base + REG_CMD, CMD_FLUSH);                   /* best effort, like the normal path */
    crash_wait_not_busy();
    return 0;
}

uint32_t ata_sector_count(void) { return g_present ? g_sectors : 0; }
