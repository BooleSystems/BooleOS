// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/drivers/xhci.c — xHCI (USB 3) host controller driver. Phase 26.
//
// What it does, in the order of the sub-phases:
//   26-A  finds the controller on the PCI bus, takes it from the BIOS, resets
//         it and gives it a command ring, an event ring and the device
//         context array;
//   26-B  resets every root-hub port that has something connected;
//   26-C  enumerates each device: Enable Slot, Address Device, the device and
//         configuration descriptors, SET_CONFIGURATION, and for a HID boot
//         keyboard or mouse its interrupt IN endpoint (Configure Endpoint);
//   26-D/E hands every interrupt report to usb_hid.c, which turns it into
//         Deflection events (kernel/input.c).
//
// Everything during boot is polled. After the boot enumeration the event ring
// is drained from the timer interrupt (xhci_poll(), 100 Hz), so a USB key
// reaches the input queue within one tick even while a process is busy. No
// xHCI interrupt is used. Devices plugged in after boot are not seen (no
// hotplug yet, docs/usb.md). All memory the controller reads or writes is
// static and below 8 MB, where physical = virtual.

#include <stdint.h>
#include "xhci.h"
#include "usb_hid.h"
#include "pci.h"
#include "../hal.h"
#include "../messages.h"
#include "../serial.h"
#include "../timer.h"
#include "../memory/vmm.h"
#include "../memory/pmm.h"
#include "arch/cpu.h"

/* ── register offsets ──────────────────────────────────────────────── */
/* capability registers */
#define CAP_CAPLENGTH   0x00
#define CAP_HCSPARAMS1  0x04
#define CAP_HCSPARAMS2  0x08
#define CAP_HCCPARAMS1  0x10
#define CAP_DBOFF       0x14
#define CAP_RTSOFF      0x18
/* operational registers (from op base) */
#define OP_USBCMD       0x00
#define OP_USBSTS       0x04
#define OP_PAGESIZE     0x08
#define OP_DNCTRL       0x14
#define OP_CRCR_LO      0x18
#define OP_CRCR_HI      0x1C
#define OP_DCBAAP_LO    0x30
#define OP_DCBAAP_HI    0x34
#define OP_CONFIG       0x38
#define OP_PORTSC(p)    (0x400u + 0x10u * ((uint32_t)(p) - 1))
/* interrupter 0 (from runtime base) */
#define IR0_IMAN        0x20
#define IR0_IMOD        0x24
#define IR0_ERSTSZ      0x28
#define IR0_ERSTBA_LO   0x30
#define IR0_ERSTBA_HI   0x34
#define IR0_ERDP_LO     0x38
#define IR0_ERDP_HI     0x3C

#define CMD_RS          0x0001u
#define CMD_HCRST       0x0002u
#define STS_HCH         0x0001u
#define STS_CNR         0x0800u

#define PORTSC_CCS      0x00000001u
#define PORTSC_PED      0x00000002u
#define PORTSC_PR       0x00000010u
#define PORTSC_PP       0x00000200u
#define PORTSC_PRC      0x00200000u
/* Bits that must be written as 0 to change nothing: PED (writing 1 disables
   the port), PR, LWS, WPR and the RW1C change bits 17-23. */
#define PORTSC_KEEP_MASK (~0x80FF0012u)

/* TRB types */
#define TRB_NORMAL       1
#define TRB_SETUP        2
#define TRB_DATA         3
#define TRB_STATUS       4
#define TRB_LINK         6
#define TRB_ENABLE_SLOT  9
#define TRB_DISABLE_SLOT 10
#define TRB_ADDRESS_DEV  11
#define TRB_CONFIG_EP    12
#define TRB_EVAL_CTX     13
#define TRB_EV_TRANSFER  32
#define TRB_EV_CMD_DONE  33
#define TRB_EV_PORT      34

#define TRB_TYPE(t)      ((uint32_t)(t) << 10)
#define TRB_GET_TYPE(d3) (((d3) >> 10) & 0x3F)
#define TRB_IOC          (1u << 5)
#define TRB_IDT          (1u << 6)
#define TRB_ISP          (1u << 2)
#define TRB_TC           (1u << 1)

#define CC_SUCCESS       1
#define CC_SHORT_PACKET  13

#define SPEED_FS 1
#define SPEED_LS 2
#define SPEED_HS 3
#define SPEED_SS 4

#define CMD_RING_TRBS 64
#define EVT_RING_TRBS 256
#define EP0_RING_TRBS 64
#define INT_RING_TRBS 16
#define MAX_SLOTS_EN  16
#define MAX_SCRATCH   64
#define MMIO_MAX      0x100000u   /* map at most 1 MB of BAR0 */

typedef struct {
    uint32_t d0, d1, d2, d3;
} trb_t;

typedef struct {
    volatile trb_t *trbs;
    uint32_t size;
    uint32_t enq;
    uint32_t cycle;
} ring_t;

/* The 4096s in this file are the xHCI's own 4 KB unit (the controller's
   PAGESIZE register is at least 4 KB, and its contexts and rings follow it),
   not the CPU's page size, so they stay literal (docs/compatibility.md R8).
   One enumerated device. The first page holds what the controller writes
   (output context) and the two transfer rings; the input context starts on
   the second page so it never crosses a page boundary. */
typedef struct {
    uint8_t out_ctx[2048];
    trb_t   ep0_trbs[EP0_RING_TRBS];          /* 1024 bytes, offset 2048 */
    trb_t   int_trbs[INT_RING_TRBS];          /* 256 bytes, offset 3072 */
    uint8_t report[64];                       /* offset 3328 */
    uint8_t pad[4096 - 3392];
    uint8_t in_ctx[33 * 64];
} __attribute__((aligned(4096))) dev_mem_t;

static dev_mem_t g_devmem[XHCI_MAX_DEVICES];
static xhci_device_t g_dev[XHCI_MAX_DEVICES];
static ring_t g_ep0[XHCI_MAX_DEVICES];
static ring_t g_int[XHCI_MAX_DEVICES];
static int g_ndev = 0;

static volatile trb_t g_cmd_trbs[CMD_RING_TRBS] __attribute__((aligned(4096)));
static volatile trb_t g_evt_trbs[EVT_RING_TRBS] __attribute__((aligned(4096)));
static volatile uint32_t g_erst[4] __attribute__((aligned(64)));
static volatile uint32_t g_dcbaa[2 * 256] __attribute__((aligned(4096)));
static volatile uint32_t g_scratch_arr[2 * MAX_SCRATCH] __attribute__((aligned(4096)));
static uint8_t g_ctl_buf[256] __attribute__((aligned(64)));

static ring_t g_cmd;
static uint32_t g_evt_deq = 0;
static uint32_t g_evt_ccs = 1;

static uint32_t g_base = 0;       /* BAR0, physical */
static uintptr_t g_regs = 0;       /* BAR0 in the device window (vmm_map_mmio()) */
static uintptr_t g_op = 0;
static uintptr_t g_rt = 0;
static uintptr_t g_db = 0;
static uint32_t g_ctx_size = 32;
static uint32_t g_max_ports = 0;
static uint32_t g_max_slots = 0;
static int g_ready = 0;           /* controller running */
static int g_live = 0;            /* boot enumeration done: xhci_poll() may run */
static uint32_t g_xfer_errors = 0;

static uint8_t g_pci_bus, g_pci_dev, g_pci_fn;
static uint32_t g_nscratch = 0;   /* scratchpad pages taken from the PMM */

/* ── small helpers ─────────────────────────────────────────────────── */

static void log_s(const char *s) { while (*s) serial_putchar(*s++); }
static void log_u(uint32_t v) {
    char b[11];
    int i = 10;
    b[i] = 0;
    do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v);
    log_s(b + i);
}
static void log_x(uint32_t v, int digits) {
    static const char hx[] = "0123456789abcdef";
    for (int i = digits - 1; i >= 0; i--) serial_putchar(hx[(v >> (i * 4)) & 0xF]);
}

static inline uint32_t rd(uintptr_t addr) { return *(volatile uint32_t *)addr; }
static inline void wr(uintptr_t addr, uint32_t v) { *(volatile uint32_t *)addr = v; }
static inline uint8_t rd8(uintptr_t addr) { return *(volatile uint8_t *)addr; }

static void zero(void *p, uint32_t n) {
    uint8_t *b = (uint8_t *)p;
    while (n--) *b++ = 0;
}

/* The controller is handed physical addresses. Everything it reads lives in
   the kernel image or low memory, which i686 maps 1:1 (first 8 MB), so the
   virtual address is the physical one. A 64-bit port needs virt_to_phys()
   here (docs/compatibility.md, R8). */
static inline uint32_t phys(const volatile void *p) { return (uint32_t)(uintptr_t)p; }

/* Waits until (rd(addr) & mask) == want, at most ms milliseconds (PIT
   ticks; interrupts are on during the boot enumeration). */
static int wait_bits(uint32_t addr, uint32_t mask, uint32_t want, uint32_t ms) {
    uint32_t end = timer_get_ticks() + ms / 10 + 2;
    for (;;) {
        if ((rd(addr) & mask) == want) return 1;
        if ((int32_t)(timer_get_ticks() - end) > 0) return 0;
    }
}

/* ── rings ─────────────────────────────────────────────────────────── */

static void ring_init(ring_t *r, volatile trb_t *trbs, uint32_t size) {
    zero((void *)trbs, size * sizeof(trb_t));
    r->trbs = trbs;
    r->size = size;
    r->enq = 0;
    r->cycle = 1;
}

/* Writes the Link TRB in the last slot and wraps to the start. */
static void ring_wrap(ring_t *r) {
    volatile trb_t *l = &r->trbs[r->size - 1];
    l->d0 = phys(r->trbs);
    l->d1 = 0;
    l->d2 = 0;
    cpu_wmb();   /* the Link TRB's words before its cycle bit */
    l->d3 = TRB_TYPE(TRB_LINK) | TRB_TC | r->cycle;
    r->cycle ^= 1;
    r->enq = 0;
}

/* Makes sure the next n TRBs fit before the Link TRB, so a transfer
   descriptor never straddles it. */
static void ring_reserve(ring_t *r, uint32_t n) {
    if (r->enq + n > r->size - 1) ring_wrap(r);
}

static volatile trb_t *ring_push(ring_t *r, uint32_t d0, uint32_t d1, uint32_t d2, uint32_t d3) {
    if (r->enq >= r->size - 1) ring_wrap(r);
    volatile trb_t *t = &r->trbs[r->enq];
    t->d0 = d0;
    t->d1 = d1;
    t->d2 = d2;
    cpu_wmb();   /* the TRB's words before its cycle bit */
    t->d3 = (d3 & ~1u) | r->cycle;   /* the cycle bit hands the TRB over: last */
    r->enq++;
    return t;
}

static inline void doorbell(uint32_t slot, uint32_t target) {
    cpu_wmb();   /* every TRB of the transfer before the doorbell */
    wr(g_db + slot * 4, target);
}

/* ── event ring ────────────────────────────────────────────────────── */

static int evt_pop(trb_t *e) {
    volatile trb_t *t = &g_evt_trbs[g_evt_deq];
    uint32_t d3 = t->d3;
    if ((d3 & 1) != g_evt_ccs) return 0;
    cpu_rmb();   /* the cycle bit before the rest of the event */
    e->d0 = t->d0;
    e->d1 = t->d1;
    e->d2 = t->d2;
    e->d3 = d3;
    if (++g_evt_deq == EVT_RING_TRBS) {
        g_evt_deq = 0;
        g_evt_ccs ^= 1;
    }
    wr(g_rt + IR0_ERDP_LO, phys(&g_evt_trbs[g_evt_deq]) | (1u << 3));   /* EHB: write 1 to clear */
    wr(g_rt + IR0_ERDP_HI, 0);
    return 1;
}

static void handle_transfer(const trb_t *e);

/* Waits for an event of `type` (and, for transfer events, from slot/dci).
   Other events met meanwhile are handled or dropped. */
static int wait_event(uint32_t type, uint32_t slot, uint32_t dci, trb_t *out, uint32_t ms) {
    uint32_t end = timer_get_ticks() + ms / 10 + 2;
    trb_t e;
    for (;;) {
        while (evt_pop(&e)) {
            uint32_t t = TRB_GET_TYPE(e.d3);
            if (t == type) {
                if (t != TRB_EV_TRANSFER ||
                    ((e.d3 >> 24) == slot && ((e.d3 >> 16) & 0x1F) == dci)) {
                    *out = e;
                    return 1;
                }
                handle_transfer(&e);
            }
            /* port status change events during enumeration: nothing to do */
        }
        if ((int32_t)(timer_get_ticks() - end) > 0) return 0;
    }
}

/* Runs one command; returns the completion code (0 on timeout) and the slot
   id from the completion event in *slot_out. */
static uint32_t command(uint32_t d0, uint32_t d1, uint32_t d2, uint32_t d3, uint32_t *slot_out) {
    volatile trb_t *t = ring_push(&g_cmd, d0, d1, d2, d3);
    doorbell(0, 0);
    trb_t e;
    uint32_t end = timer_get_ticks() + 100 + 2;   /* 1 s */
    for (;;) {
        if (!wait_event(TRB_EV_CMD_DONE, 0, 0, &e, 1000)) return 0;
        if (e.d0 == phys(t)) break;
        if ((int32_t)(timer_get_ticks() - end) > 0) return 0;
    }
    if (slot_out) *slot_out = e.d3 >> 24;
    return e.d2 >> 24;
}

/* ── contexts ──────────────────────────────────────────────────────── */
/* in_ctx is 64-byte aligned and g_ctx_size is 32 or 64, so every context
   starts on a 4-byte boundary; the void cast tells the compiler so. */

static inline volatile uint32_t *in_ctrl(int i) {
    return (volatile uint32_t *)(volatile void *)&g_devmem[i].in_ctx[0];
}
static inline volatile uint32_t *in_slot(int i) {
    return (volatile uint32_t *)(volatile void *)&g_devmem[i].in_ctx[g_ctx_size];
}
static inline volatile uint32_t *in_ep(int i, uint32_t dci) {
    return (volatile uint32_t *)(volatile void *)&g_devmem[i].in_ctx[(dci + 1) * g_ctx_size];
}

/* ── control transfers on endpoint 0 ───────────────────────────────── */

/* Returns the number of bytes moved, or -1. Data goes through g_ctl_buf. */
static int control(int i, uint8_t req_type, uint8_t req, uint16_t value,
                   uint16_t index, uint16_t length) {
    ring_t *r = &g_ep0[i];
    int in = (req_type & 0x80) != 0;
    uint32_t trt = length ? (in ? 3u : 2u) : 0u;

    ring_reserve(r, 3);
    ring_push(r, (uint32_t)req_type | ((uint32_t)req << 8) | ((uint32_t)value << 16),
              (uint32_t)index | ((uint32_t)length << 16), 8,
              TRB_TYPE(TRB_SETUP) | TRB_IDT | (trt << 16));
    if (length)
        ring_push(r, phys(g_ctl_buf), 0, length,
                  TRB_TYPE(TRB_DATA) | (in ? (1u << 16) : 0));
    ring_push(r, 0, 0, 0,
              TRB_TYPE(TRB_STATUS) | TRB_IOC | ((length && in) ? 0 : (1u << 16)));
    doorbell(g_dev[i].slot, 1);

    trb_t e;
    if (!wait_event(TRB_EV_TRANSFER, g_dev[i].slot, 1, &e, 1000)) return -1;
    uint32_t cc = e.d2 >> 24;
    if (cc != CC_SUCCESS && cc != CC_SHORT_PACKET) {
        log_s("[USB] control request "); log_u(req);
        log_s(" failed, completion code "); log_u(cc); log_s("\n");
        return -1;
    }
    return (int)length;
}

static int get_descriptor(int i, uint8_t type, uint8_t idx, uint16_t len) {
    return control(i, 0x80, 6, (uint16_t)((type << 8) | idx), 0, len);
}

/* ── 26-C: device enumeration ──────────────────────────────────────── */

static const char *speed_name(uint32_t s) {
    switch (s) {
    case SPEED_FS: return "full";
    case SPEED_LS: return "low";
    case SPEED_HS: return "high";
    case SPEED_SS: return "super";
    default:       return "unknown";
    }
}

/* xHCI endpoint interval from bInterval (xHCI spec 6.2.3.6). */
static uint32_t ep_interval(uint32_t speed, uint32_t binterval) {
    if (speed == SPEED_HS || speed == SPEED_SS) {
        if (binterval < 1) binterval = 1;
        if (binterval > 16) binterval = 16;
        return binterval - 1;
    }
    /* full/low speed: bInterval in 1 ms frames -> 125 us units, log2 */
    uint32_t units = binterval * 8, e = 0;
    while ((1u << (e + 1)) <= units && e < 10) e++;
    if (e < 3) e = 3;
    return e;
}

/* Looks for a HID boot interface (keyboard or mouse) and its interrupt IN
   endpoint in the configuration descriptor in g_ctl_buf. */
static int parse_config(int i, uint32_t total) {
    xhci_device_t *d = &g_dev[i];
    uint32_t off = 0;
    int in_hid = 0;
    d->config_value = (total >= 6) ? g_ctl_buf[5] : 1;
    while (off + 2 <= total) {
        uint8_t len = g_ctl_buf[off], type = g_ctl_buf[off + 1];
        if (len < 2 || off + len > total) break;
        if (type == 4 && len >= 9) {                       /* interface */
            in_hid = 0;
            if (d->kind == USB_KIND_OTHER && g_ctl_buf[off + 5] == 3 &&
                g_ctl_buf[off + 6] == 1 &&
                (g_ctl_buf[off + 7] == 1 || g_ctl_buf[off + 7] == 2)) {
                in_hid = 1;
                d->interface = g_ctl_buf[off + 2];
                d->kind = (g_ctl_buf[off + 7] == 1) ? USB_KIND_KEYBOARD : USB_KIND_MOUSE;
            }
        } else if (type == 5 && len >= 7 && in_hid && d->ep_addr == 0) {   /* endpoint */
            uint8_t addr = g_ctl_buf[off + 2], attr = g_ctl_buf[off + 3];
            if ((addr & 0x80) && (attr & 3) == 3) {
                d->ep_addr = addr;
                d->ep_mps = (uint16_t)((g_ctl_buf[off + 4] | (g_ctl_buf[off + 5] << 8)) & 0x7FF);
                d->ep_interval = g_ctl_buf[off + 6];
            }
        }
        off += len;
    }
    if (d->kind != USB_KIND_OTHER && d->ep_addr == 0) d->kind = USB_KIND_OTHER;
    return d->kind != USB_KIND_OTHER;
}

/* Queues one interrupt IN transfer for the device's report buffer. */
static void queue_report(int i) {
    xhci_device_t *d = &g_dev[i];
    uint32_t len = d->ep_mps;
    if (len > sizeof g_devmem[i].report) len = sizeof g_devmem[i].report;
    ring_push(&g_int[i], phys(g_devmem[i].report), 0, len,
              TRB_TYPE(TRB_NORMAL) | TRB_IOC | TRB_ISP);
    doorbell(d->slot, d->dci);
}

static int setup_hid_endpoint(int i) {
    xhci_device_t *d = &g_dev[i];
    uint32_t dci = (uint32_t)(d->ep_addr & 0x0F) * 2 + 1;   /* IN endpoint */
    d->dci = (uint8_t)dci;

    ring_init(&g_int[i], g_devmem[i].int_trbs, INT_RING_TRBS);
    zero(g_devmem[i].in_ctx, sizeof g_devmem[i].in_ctx);
    in_ctrl(i)[1] = 1u | (1u << dci);                         /* add slot + endpoint */
    in_slot(i)[0] = ((uint32_t)d->speed << 20) | (dci << 27);
    in_slot(i)[1] = (uint32_t)d->port << 16;
    volatile uint32_t *ep = in_ep(i, dci);
    ep[0] = ep_interval(d->speed, d->ep_interval) << 16;
    ep[1] = (3u << 1) | (7u << 3) | ((uint32_t)d->ep_mps << 16);   /* CErr 3, Interrupt IN */
    ep[2] = phys(g_int[i].trbs) | 1u;
    ep[3] = 0;
    ep[4] = 8u | ((uint32_t)d->ep_mps << 16);                      /* avg TRB length, max ESIT */

    uint32_t cc = command(phys(g_devmem[i].in_ctx), 0, 0,
                          TRB_TYPE(TRB_CONFIG_EP) | ((uint32_t)d->slot << 24), 0);
    if (cc != CC_SUCCESS) {
        log_s("[USB] Configure Endpoint failed, code "); log_u(cc); log_s("\n");
        return 0;
    }
    return 1;
}

static void disable_slot(uint32_t slot) {
    if (command(0, 0, 0, TRB_TYPE(TRB_DISABLE_SLOT) | (slot << 24), 0) != CC_SUCCESS)
        log_s("[USB] Disable Slot failed\n");
    g_dcbaa[slot * 2] = 0;
    g_dcbaa[slot * 2 + 1] = 0;
}

/* One try at a device: a slot, an address and the first 8 bytes of its
   descriptor. 1 with the slot kept in g_dev[g_ndev], 0 with it given back. */
static int address_port(uint32_t port, uint32_t speed) {
    int i = g_ndev;
    xhci_device_t *d = &g_dev[i];
    zero(d, sizeof *d);
    zero(&g_devmem[i], sizeof g_devmem[i]);
    d->port = (uint8_t)port;
    d->speed = (uint8_t)speed;
    d->kind = USB_KIND_OTHER;

    uint32_t slot = 0;
    uint32_t cc = command(0, 0, 0, TRB_TYPE(TRB_ENABLE_SLOT), &slot);
    if (cc != CC_SUCCESS || slot == 0 || slot > g_max_slots) {
        log_s("[USB] port "); log_u(port); log_s(": Enable Slot failed\n");
        return 0;
    }
    d->slot = (uint8_t)slot;

    uint32_t mps0 = (speed == SPEED_SS) ? 512 : (speed == SPEED_HS) ? 64 : 8;
    ring_init(&g_ep0[i], g_devmem[i].ep0_trbs, EP0_RING_TRBS);
    in_ctrl(i)[1] = 0x3;                                        /* add slot + EP0 */
    in_slot(i)[0] = (speed << 20) | (1u << 27);
    in_slot(i)[1] = port << 16;
    volatile uint32_t *ep0 = in_ep(i, 1);
    ep0[1] = (3u << 1) | (4u << 3) | (mps0 << 16);              /* CErr 3, Control */
    ep0[2] = phys(g_ep0[i].trbs) | 1u;
    ep0[3] = 0;
    ep0[4] = 8;

    g_dcbaa[slot * 2] = phys(g_devmem[i].out_ctx);
    g_dcbaa[slot * 2 + 1] = 0;

    cc = command(phys(g_devmem[i].in_ctx), 0, 0,
                 TRB_TYPE(TRB_ADDRESS_DEV) | (slot << 24), 0);
    if (cc != CC_SUCCESS) {
        log_s("[USB] port "); log_u(port); log_s(": Address Device failed, code ");
        log_u(cc); log_s("\n");
        disable_slot(slot);
        return 0;
    }
    /* The device gets time to take its new address before the first request
       to it (USB 2.0, 9.2.6.3; some need more than the 2 ms it says). */
    timer_poll_delay_ms(10);

    if (get_descriptor(i, 1, 0, 8) < 0) {
        disable_slot(slot);
        return 0;
    }
    return 1;
}

static uint32_t port_reset(uint32_t p, int again);

static void enumerate_port(uint32_t port, uint32_t speed) {
    if (g_ndev >= XHCI_MAX_DEVICES) return;
    int i = g_ndev;
    /* A device that does not answer is often fine after another reset. */
    for (int tries = 1; !address_port(port, speed); tries++) {
        if (tries == 3) return;
        speed = port_reset(port, 1);
        if (!speed) return;
    }
    g_ndev++;   /* from here on the slot is ours: list it even if a later step fails */
    xhci_device_t *d = &g_dev[i];
    volatile uint32_t *ep0 = in_ep(i, 1);
    uint32_t slot = d->slot;
    uint32_t mps0 = (speed == SPEED_SS) ? 512 : (speed == SPEED_HS) ? 64 : 8;
    uint32_t real_mps = (speed == SPEED_SS) ? (1u << g_ctl_buf[7]) : g_ctl_buf[7];
    if (real_mps && real_mps != mps0) {
        in_ctrl(i)[0] = 0;
        in_ctrl(i)[1] = 0x2;                                    /* evaluate EP0 */
        ep0[1] = (3u << 1) | (4u << 3) | (real_mps << 16);
        if (command(phys(g_devmem[i].in_ctx), 0, 0,
                    TRB_TYPE(TRB_EVAL_CTX) | (slot << 24), 0) != CC_SUCCESS) {
            log_s("[USB] Evaluate Context failed\n");
            return;
        }
    }
    if (get_descriptor(i, 1, 0, 18) < 0) return;
    d->vendor = (uint16_t)(g_ctl_buf[8] | (g_ctl_buf[9] << 8));
    d->product = (uint16_t)(g_ctl_buf[10] | (g_ctl_buf[11] << 8));
    d->dev_class = g_ctl_buf[4];

    if (get_descriptor(i, 2, 0, 9) < 0) return;
    uint32_t total = (uint32_t)(g_ctl_buf[2] | (g_ctl_buf[3] << 8));
    if (total > sizeof g_ctl_buf) total = sizeof g_ctl_buf;
    if (get_descriptor(i, 2, 0, (uint16_t)total) < 0) return;
    parse_config(i, total);

    if (control(i, 0x00, 9, d->config_value, 0, 0) < 0) {     /* SET_CONFIGURATION */
        d->kind = USB_KIND_OTHER;
        return;
    }
    if (d->kind == USB_KIND_OTHER) return;

    /* HID class requests: boot protocol, no idle repeat. A device that
       stalls SET_IDLE still works (the request is optional). */
    if (control(i, 0x21, 0x0B, 0, d->interface, 0) < 0) {    /* SET_PROTOCOL(boot) */
        d->kind = USB_KIND_OTHER;
        return;
    }
    (void)control(i, 0x21, 0x0A, 0, d->interface, 0);         /* SET_IDLE(0) */

    if (!setup_hid_endpoint(i)) {
        d->kind = USB_KIND_OTHER;
        return;
    }
    usb_hid_attach(d);
    d->active = 1;
}

/* ── 26-A: controller bring-up ─────────────────────────────────────── */

static void bios_handoff(uint32_t hccparams1) {
    uint32_t off = (hccparams1 >> 16) << 2;
    while (off) {
        uint32_t cap = g_regs + off;
        uint32_t v = rd(cap);
        if ((v & 0xFF) == 1) {                                   /* USB Legacy Support */
            if (v & (1u << 16)) {
                wr(cap, v | (1u << 24));                         /* OS owned */
                if (!wait_bits(cap, (1u << 16), 0, 1000))
                    log_s("[USB] BIOS did not release the controller, taking it anyway\n");
            }
            wr(cap + 4, rd(cap + 4) & 0x1F1Eu);                  /* SMIs off, keep RW1C as 0 */
            return;
        }
        uint32_t next = (v >> 8) & 0xFF;
        off = next ? off + (next << 2) : 0;
    }
}

/* "00:14.0", the controller's PCI address, to the screen. */
static void console_bdf(void) {
    static const char hex[] = "0123456789ABCDEF";
    console_putc(hex[g_pci_bus >> 4]); console_putc(hex[g_pci_bus & 15]);
    console_putc(':');
    console_putc(hex[g_pci_dev >> 4]); console_putc(hex[g_pci_dev & 15]);
    console_putc('.');
    console_putc(hex[g_pci_fn & 7]);
}

static void log_bdf(void) {
    log_x(g_pci_bus, 2); log_s(":"); log_x(g_pci_dev, 2); log_s("."); log_u(g_pci_fn);
}

/* One controller could not be brought up. The reason goes to the screen
   too, not only to the serial port: a real machine has no serial port to
   read it from, and a photo of the boot log is all there is. (The console
   copies every line to the serial port too.) */
static int fail(const char *why) {
    console_puts(msg(MSG_USB_TAG));
    console_puts(msg(MSG_USB_XHCI_AT));
    console_bdf();
    console_puts(msg(MSG_USB_XHCI_SEP));
    console_puts(why);
    console_puts("\n");
    g_ready = 0;
    return 0;
}

static int controller_init(void) {
    g_nscratch = 0;
    int was = pci_power_on(g_pci_bus, g_pci_dev, g_pci_fn);
    if (was) {
        log_s("[USB] xHCI "); log_bdf(); log_s(": was in power state D"); log_u((uint32_t)was);
        log_s(", now D0\n");
        timer_poll_delay_ms(10);
    }
    uint32_t bar0 = pci_config_read32(g_pci_bus, g_pci_dev, g_pci_fn, 0x10);
    uint32_t size = pci_bar_size(g_pci_bus, g_pci_dev, g_pci_fn, 0);
    if (bar0 & 1) return fail("BAR0 is not a memory BAR");
    uint32_t bar_hi = ((bar0 >> 1) & 3) == 2
                    ? pci_config_read32(g_pci_bus, g_pci_dev, g_pci_fn, 0x14) : 0;
    g_base = bar0 & 0xFFFFFFF0u;
    if ((!bar_hi && g_base < 0x00800000u) || size < 0x1000u) return fail("bad BAR0");
    if (size > MMIO_MAX) size = MMIO_MAX;

    uint16_t pcmd = pci_config_read16(g_pci_bus, g_pci_dev, g_pci_fn, 0x04);
    pci_config_write16(g_pci_bus, g_pci_dev, g_pci_fn, 0x04,
                       (uint16_t)(pcmd | PCI_CMD_MEM_SPACE | PCI_CMD_BUS_MASTER));

    uintptr_t regs = (uintptr_t)vmm_map_mmio64(((uint64_t)bar_hi << 32) | g_base, size);
    if (!regs) return fail("cannot map the registers");
    g_regs = regs;

    uint32_t caplen = rd8(regs + CAP_CAPLENGTH);
    uint32_t hcs1 = rd(regs + CAP_HCSPARAMS1);
    uint32_t hcs2 = rd(regs + CAP_HCSPARAMS2);
    uint32_t hcc1 = rd(regs + CAP_HCCPARAMS1);
    g_op = regs + caplen;
    g_rt = regs + (rd(regs + CAP_RTSOFF) & ~0x1Fu);
    g_db = regs + (rd(regs + CAP_DBOFF) & ~0x3u);
    g_max_slots = hcs1 & 0xFF;
    g_max_ports = hcs1 >> 24;
    g_ctx_size = (hcc1 & (1u << 2)) ? 64 : 32;
    if (g_max_slots > MAX_SLOTS_EN) g_max_slots = MAX_SLOTS_EN;
    if (!(hcc1 & 1))
        log_s("[USB] xHCI: 32-bit addressing only (fine: everything is below 8 MB)\n");

    bios_handoff(hcc1);

    /* stop, then reset */
    wr(g_op + OP_USBCMD, rd(g_op + OP_USBCMD) & ~CMD_RS);
    if (!wait_bits(g_op + OP_USBSTS, STS_HCH, STS_HCH, 100)) return fail("controller does not halt");
    wr(g_op + OP_USBCMD, CMD_HCRST);
    /* Intel controllers may hang the machine if a register is read too
       soon after the reset starts (Linux waits 1 ms on every Intel host). */
    timer_poll_delay_ms(1);
    if (!wait_bits(g_op + OP_USBCMD, CMD_HCRST, 0, 1000)) return fail("reset does not finish");
    if (!wait_bits(g_op + OP_USBSTS, STS_CNR, 0, 1000)) return fail("controller not ready");
    if (!(rd(g_op + OP_PAGESIZE) & 1)) return fail("no 4 KB page size");

    wr(g_op + OP_CONFIG, g_max_slots);
    wr(g_op + OP_DNCTRL, 0);

    /* device context base address array, with scratchpad buffers if asked */
    zero((void *)g_dcbaa, sizeof g_dcbaa);
    uint32_t nscratch = ((hcs2 >> 27) & 0x1F) | (((hcs2 >> 21) & 0x1F) << 5);
    if (nscratch > MAX_SCRATCH) return fail("too many scratchpad buffers");
    for (uint32_t k = 0; k < nscratch; k++) {
        uint32_t pg = pmm_alloc_page_low();
        if (!pg || pg >= 0x00800000u) {
            if (pg) pmm_free_page(pg);
            return fail("no memory for scratchpad buffers");
        }
        zero((void *)(uintptr_t)pg, PAGE_SIZE);   /* low memory, mapped 1:1 */
        g_scratch_arr[k * 2] = pg;
        g_scratch_arr[k * 2 + 1] = 0;
        g_nscratch = k + 1;
    }
    if (nscratch) g_dcbaa[0] = phys(g_scratch_arr);
    wr(g_op + OP_DCBAAP_LO, phys(g_dcbaa));
    wr(g_op + OP_DCBAAP_HI, 0);

    ring_init(&g_cmd, g_cmd_trbs, CMD_RING_TRBS);
    wr(g_op + OP_CRCR_LO, phys(g_cmd_trbs) | 1u);
    wr(g_op + OP_CRCR_HI, 0);

    zero((void *)g_evt_trbs, sizeof g_evt_trbs);
    g_evt_deq = 0;
    g_evt_ccs = 1;
    g_erst[0] = phys(g_evt_trbs);
    g_erst[1] = 0;
    g_erst[2] = EVT_RING_TRBS;
    g_erst[3] = 0;
    wr(g_rt + IR0_IMAN, rd(g_rt + IR0_IMAN) & ~2u);              /* IE off: polling */
    wr(g_rt + IR0_ERSTSZ, 1);
    wr(g_rt + IR0_ERDP_LO, phys(g_evt_trbs));
    wr(g_rt + IR0_ERDP_HI, 0);
    wr(g_rt + IR0_ERSTBA_LO, phys(g_erst));
    wr(g_rt + IR0_ERSTBA_HI, 0);

    wr(g_op + OP_USBCMD, CMD_RS);
    if (!wait_bits(g_op + OP_USBSTS, STS_HCH, 0, 100)) return fail("controller does not start");
    g_ready = 1;

    log_s("[USB] xHCI ");
    log_x(pci_config_read16(g_pci_bus, g_pci_dev, g_pci_fn, 0x00), 4); log_s(":");
    log_x(pci_config_read16(g_pci_bus, g_pci_dev, g_pci_fn, 0x02), 4);
    log_s(" at 0x"); if (bar_hi) log_x(bar_hi, 8); log_x(g_base, 8);
    log_s(", "); log_u(g_max_ports); log_s(" ports, "); log_u(hcs1 & 0xFF);
    log_s(" slots, "); log_u(g_ctx_size); log_s("-byte contexts, ");
    log_u(nscratch); log_s(" scratchpad pages\n");
    return 1;
}

/* ── 26-B: port reset ──────────────────────────────────────────────── */

/* Returns the port speed after a successful reset, 0 if nothing usable.
   again: reset even a port that is already enabled. */
static uint32_t port_reset(uint32_t p, int again) {
    uint32_t a = g_op + OP_PORTSC(p);
    uint32_t v = rd(a);
    if (!(v & PORTSC_CCS)) return 0;
    if (again || !(v & PORTSC_PED)) {
        /* USB 2 port: the reset is what enables it. A USB 3 port is
           enabled by link training and arrives here already enabled. */
        wr(a, (v & PORTSC_KEEP_MASK) | PORTSC_PR);
        if (!wait_bits(a, PORTSC_PRC, PORTSC_PRC, 500)) {
            log_s("[USB] port "); log_u(p); log_s(": reset timed out\n");
            return 0;
        }
    }
    v = rd(a);
    wr(a, (v & PORTSC_KEEP_MASK) | (v & 0x00FE0000u));          /* clear the change bits */
    v = rd(a);
    if (!(v & PORTSC_PED)) {
        log_s("[USB] port "); log_u(p); log_s(": not enabled after reset\n");
        return 0;
    }
    /* Reset recovery: the device may ignore requests until then (USB 2.0,
       7.1.7.3 asks 10 ms; some need far more). */
    timer_poll_delay_ms(50);
    return (v >> 10) & 0xF;
}

/* Stops the controller that is up and gives back what controller_init()
   took, so the next controller can use the same rings and buffers. Only for
   a controller with no device in use: nothing is attached to usb_hid yet. */
static void controller_release(void) {
    wr(g_op + OP_USBCMD, rd(g_op + OP_USBCMD) & ~CMD_RS);
    (void)wait_bits(g_op + OP_USBSTS, STS_HCH, STS_HCH, 100);
    wr(g_op + OP_USBCMD, CMD_HCRST);          /* forget the rings' addresses */
    timer_poll_delay_ms(1);
    (void)wait_bits(g_op + OP_USBCMD, CMD_HCRST, 0, 1000);
    for (uint32_t k = 0; k < g_nscratch; k++) pmm_free_page(g_scratch_arr[k * 2]);
    g_nscratch = 0;
    zero((void *)g_dev, sizeof g_dev);
    g_ndev = 0;
    g_ready = 0;
}

static int active_devices(void) {
    int n = 0;
    for (int i = 0; i < g_ndev; i++) if (g_dev[i].active) n++;
    return n;
}

static void enumerate_ports(void);

/* A machine can have more than one xHCI: a laptop with Thunderbolt has the
   chipset's (where the USB-A ports usually are) and one next to the
   Thunderbolt controller, often first in bus order. Each is tried in turn;
   the first that ends up with a keyboard or a mouse in use is kept. One that
   comes up with none is stopped and released if there is another to try,
   so a mouse behind the second controller is found (0.34.0 took only the
   first). Only one controller runs at a time. */
int xhci_init(void) {
    uint8_t b, d, f;
    if (!pci_find_class_nth(0x0C, 0x03, 0x30, 0, &b, &d, &f)) {
        log_s("[USB] no xHCI controller\n");
        return 0;
    }
    for (int n = 0; pci_find_class_nth(0x0C, 0x03, 0x30, n, &b, &d, &f); n++) {
        g_pci_bus = b; g_pci_dev = d; g_pci_fn = f;
        if (!controller_init()) continue;
        enumerate_ports();
        int more = pci_find_class_nth(0x0C, 0x03, 0x30, n + 1, 0, 0, 0);
        if (active_devices() || !more) break;
        console_puts(msg(MSG_USB_TAG));
        console_puts(msg(MSG_USB_XHCI_AT));
        console_bdf();
        console_puts(msg(MSG_USB_XHCI_NONE_NEXT));
        controller_release();
    }
    if (!g_ready) {
        console_puts(msg(MSG_USB_TAG));
        console_puts(msg(MSG_USB_INIT_FAILED));
        return 0;
    }

    /* Start the interrupt transfers, then let the timer drain the ring. */
    for (int i = 0; i < g_ndev; i++)
        if (g_dev[i].active) queue_report(i);
    g_live = 1;

    console_puts(msg(MSG_USB_TAG));
    console_puts(msg(MSG_USB_XHCI_AT));
    console_bdf();
    console_puts(msg(MSG_USB_XHCI_SEP));
    console_puts(msg(MSG_USB_CONTROLLER));
    console_put_dec((uint32_t)g_ndev);
    console_puts(msg(MSG_USB_DEVICES));
    return 1;
}

static void enumerate_ports(void) {
    /* Power is already on after the reset (or the controller has no power
       switches); give a connected device a moment to show up. */
    for (uint32_t p = 1; p <= g_max_ports; p++) {
        uint32_t a = g_op + OP_PORTSC(p);
        if (!(rd(a) & PORTSC_PP)) wr(a, (rd(a) & PORTSC_KEEP_MASK) | PORTSC_PP);
    }
    timer_poll_delay_ms(50);

    for (uint32_t p = 1; p <= g_max_ports; p++) {
        uint32_t speed = port_reset(p, 0);
        if (!speed) continue;
        log_s("[USB] port "); log_u(p); log_s(": "); log_s(speed_name(speed));
        log_s("-speed device\n");
        int before = g_ndev;
        enumerate_port(p, speed);
        if (g_ndev > before) {
            xhci_device_t *d = &g_dev[g_ndev - 1];
            log_s("[USB] slot "); log_u(d->slot); log_s(" port "); log_u(p);
            log_s(": "); log_x(d->vendor, 4); log_s(":"); log_x(d->product, 4);
            log_s(d->kind == USB_KIND_KEYBOARD ? " HID keyboard" :
                  d->kind == USB_KIND_MOUSE ? " HID mouse" : " (no driver)");
            log_s(d->active ? ", active\n" : "\n");
        }
    }
}

/* ── runtime ───────────────────────────────────────────────────────── */

static void handle_transfer(const trb_t *e) {
    uint32_t slot = e->d3 >> 24, dci = (e->d3 >> 16) & 0x1F, cc = e->d2 >> 24;
    for (int i = 0; i < g_ndev; i++) {
        xhci_device_t *d = &g_dev[i];
        if (!d->active || d->slot != slot || d->dci != dci) continue;
        if (cc == CC_SUCCESS || cc == CC_SHORT_PACKET) {
            uint32_t want = d->ep_mps > sizeof g_devmem[i].report ? sizeof g_devmem[i].report : d->ep_mps;
            uint32_t residual = e->d2 & 0xFFFFFF;
            uint32_t got = residual <= want ? want - residual : 0;
            usb_hid_report(d, g_devmem[i].report, got);
            d->reports++;
            queue_report(i);
        } else {
            /* A stalled or broken endpoint stops reporting; the device is
               marked inactive so the rest keep working. */
            g_xfer_errors++;
            d->active = 0;
            usb_hid_detach(d->slot);
            log_s("[USB] slot "); log_u(slot); log_s(": transfer error, code ");
            log_u(cc); log_s(", device stopped\n");
        }
        return;
    }
}

void xhci_poll(void) {
    if (!g_live) return;
    trb_t e;
    while (evt_pop(&e)) {
        if (TRB_GET_TYPE(e.d3) == TRB_EV_TRANSFER) handle_transfer(&e);
        /* port status change: no hotplug yet (docs/usb.md) */
    }
    usb_hid_tick();
}

int xhci_ready(void) { return g_ready; }

int xhci_device_count(void) { return g_ndev; }

const xhci_device_t *xhci_device(int i) {
    return (i >= 0 && i < g_ndev) ? &g_dev[i] : 0;
}

uint32_t xhci_transfer_errors(void) { return g_xfer_errors; }

void xhci_print_list(void) {
    if (!g_ready) {
        console_puts(msg(MSG_USB_NO_CONTROLLER));
        return;
    }
    if (g_ndev == 0) console_puts(msg(MSG_USB_NO_DEVICES));
    for (int i = 0; i < g_ndev; i++) {
        const xhci_device_t *d = &g_dev[i];
        console_puts(msg(MSG_USB_LIST_SLOT)); console_put_dec(d->slot);
        console_puts(msg(MSG_USB_LIST_PORT)); console_put_dec(d->port);
        console_puts(" ");
        console_puts(speed_name(d->speed));
        console_puts(msg(MSG_USB_LIST_ID));
        console_put_hex(((uint32_t)d->vendor << 16) | d->product);
        console_puts(d->kind == USB_KIND_KEYBOARD ? msg(MSG_USB_KIND_KEYBOARD) :
                     d->kind == USB_KIND_MOUSE ? msg(MSG_USB_KIND_MOUSE) :
                     msg(MSG_USB_KIND_OTHER));
        console_puts("\n");
    }
}
