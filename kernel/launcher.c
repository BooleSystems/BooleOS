// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/launcher.c - the Super key opens Raster from anywhere (Phase 28).
// See launcher.h and docs/input.md, "Super key".

#include "launcher.h"
#include "input.h"
#include "exec.h"
#include "serial.h"
#include "syscall.h"
#include "drivers/vga.h"
#include "arch/cpu.h"

static volatile uint32_t g_taps;      /* Super taps that asked for Raster (IRQ side) */
static uint32_t          g_taps_done; /* taps the idle loop has handled */
static uint32_t          g_group[LAUNCHER_DEPTH];   /* root pid of each open group, oldest first */
static uint32_t          g_depth;

static void slog(const char *s) { while (*s) serial_putchar(*s++); }

static void slog_dec(uint32_t v) {
    char b[11];
    int i = 10;
    b[i] = '\0';
    do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v);
    slog(b + i);
}

/* IRQ context. Decided here, not in the idle loop: a Raster that owns the
   screen right now handles this tap itself and may be gone by the time the
   idle loop looks, which must not open a new one then. */
static void on_super_tap(void) {
    if (vga_framebuffer_mode() && vga_fb_owner() == 0)
        g_taps++;
}

void launcher_init(void) {
    input_set_super_tap_hook(on_super_tap);
}

static int pid_alive(uint32_t pid) {
    for (uint32_t i = 0; i < PROCESS_MAX; i++) {
        process_t *p = process_at(i);
        if (p && p->pid == pid && p->state != PROCESS_UNUSED && p->state != PROCESS_ZOMBIE)
            return 1;
    }
    return 0;
}

/* Pops the groups whose Raster is gone. Each pop drops the queued input, so
   a key typed into that group never reaches the program underneath. A group
   lives as long as its Raster: a program it started that outlives it then
   waits like the programs underneath (its focus_group no longer matches). */
static void pop_dead(void) {
    while (g_depth && !pid_alive(g_group[g_depth - 1])) {
        g_depth--;
        input_flush_all();
        slog("launcher: raster closed, input back to the program underneath\n");
    }
}

int launcher_may_read(process_t *p) {
    uint32_t flags = irq_save();
    pop_dead();
    int ok = (g_depth == 0) || (p && p->focus_group == g_group[g_depth - 1]);
    /* A program that has the screen has the keyboard too: otherwise the
       shell that started it with `run` reads the keys typed into it. */
    int owner = vga_fb_owner();
    if (owner != 0 && (!p || (int)p->pid != owner)) ok = 0;
    irq_restore(flags);
    return ok;
}

void launcher_service(void) {
    if (g_taps == g_taps_done) return;
    g_taps_done = g_taps;
    pop_dead();
    if (vga_fb_owner() != 0) return;   /* a program took the screen since the tap */
    if (g_depth >= LAUNCHER_DEPTH) {
        slog("launcher: Super key ignored, ");
        slog_dec(LAUNCHER_DEPTH);
        slog(" Rasters already open\n");
        return;
    }
    syscall_set_boot_arg("");   /* Raster takes no argument */
    exec_quiet_next();
    process_t *p = exec("raster", 0, 1 /* start_blocked: set its group first */);
    if (!p) {
        slog("launcher: cannot start raster\n");
        return;
    }
    uint32_t pid = p->pid;
    p->focus_group = pid;
    g_group[g_depth++] = pid;
    process_make_ready(p);
    slog("launcher: Super key opened raster, pid ");
    slog_dec(pid);
    slog("\n");
}
