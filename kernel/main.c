// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/main.c
// kmain() - Phase 5: ramfs + ELF loader + exec()

#include "launcher.h"
#include <stdint.h>
#include "version.h"
#include "drivers/vga.h"
#include "drivers/cathode.h"
#include "messages.h"
#include "hal.h"
#include "bootcfg.h"
#include "safemode.h"
#include "crashdump.h"
#include "serial.h"
#include "arch/cpu.h"
#include "arch/interrupts.h"
#include "arch/fpu.h"
#include "timer.h"
#include "keyboard.h"
#include "drivers/ps2_mouse.h"
#include "memory/pmm.h"
#include "memory/vmm.h"
#include "memory/heap.h"
#include "scheduler.h"
#include "ramfs.h"
#include "exec.h"
#include "syscall.h"
#include "drivers/ata.h"
#include "fs/fat16.h"
#include "drivers/pci.h"
#include "drivers/e1000.h"
#include "drivers/xhci.h"
#include "net/net.h"

// ── serial-only boot detail (the "debug" boot argument, g_debug_boot) ──────
// These write straight to the serial port, never through console_*(): the
// screen stays exactly as in a normal boot, and nothing gets mirrored twice.
// Set when Safe Mode asked for one GUI debug boot: debug output on, no Raster.
static int g_gui_debug_once = 0;

static void dbg_s(const char *s) { while (*s) serial_putchar(*s++); }

// 8 hex digits, no prefix.
static void dbg_hex_digits(uint32_t v) {
    static const char digits[] = "0123456789abcdef";
    for (int shift = 28; shift >= 0; shift -= 4)
        serial_putchar(digits[(v >> shift) & 0xF]);
}

// "0x" + 16 hex digits: ONE prefix for the whole 64-bit value (calling a
// prefixed 32-bit helper once per half printed "0x" twice).
static void dbg_hex64(uint64_t v) {
    dbg_s("0x");
    dbg_hex_digits((uint32_t)(v >> 32));
    dbg_hex_digits((uint32_t)v);
}

static void dbg_dec(uint32_t v) {
    char buf[11];
    int n = 0;
    do { buf[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) serial_putchar(buf[--n]);
}

// "[DEBUG] <step> ticks=<PIT ticks since the timer started>"
static void debug_step(const char *step) {
    if (!g_debug_boot) return;
    dbg_s("[DEBUG] "); dbg_s(step);
    dbg_s(" ticks="); dbg_dec(timer_get_ticks());
    dbg_s("\n");
}

// The bootloader's memory map and command line, region by region.
static void debug_boot_info(void) {
    if (!g_debug_boot) return;

    char cmd[128];
    int len = boot_get_cmdline(cmd, (int)sizeof(cmd));
    dbg_s("[DEBUG] debug boot enabled, command line: \"");
    if (len > 0) dbg_s(cmd);
    dbg_s("\"\n");

    boot_mem_region_t regions[64];
    int n = boot_get_memory_map(regions, 64);
    dbg_s("[DEBUG] memory map: ");
    if (n < 0) { dbg_s("none from the bootloader\n"); return; }
    dbg_dec((uint32_t)n); dbg_s(" region(s)\n");
    for (int i = 0; i < n; i++) {
        dbg_s("[DEBUG]   base=");   dbg_hex64(regions[i].base);
        dbg_s(" length=");          dbg_hex64(regions[i].length);
        dbg_s(" type=");            dbg_dec(regions[i].type);
        dbg_s("\n");
    }
}


static void print_ok(void) {
    console_set_color(CONSOLE_LIGHT_GREEN, CONSOLE_BLACK);
    console_puts(msg(MSG_BOOT_OK));
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
}

static void print_tag(const char *tag) {
    console_set_color(CONSOLE_WHITE, CONSOLE_BLACK);
    console_puts(tag);
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
}

static void print_separator(void) {
    console_set_color(CONSOLE_DARK_GREY, CONSOLE_BLACK);
    for (int i = 0; i < 60; i++) console_putc('-');
    console_puts("\n");
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
}


void kmain(uint32_t boot_magic, uint32_t boot_info) {
    serial_init();
    // The boot information first: it says whether GRUB left a framebuffer,
    // and the console draws on it from the first line (Phase 28-A).
    int boot_ok = hal_boot_init(boot_magic, boot_info);
    if (boot_ok == 0) cathode_init();
    vga_init();

    // Banner
    console_set_color(CONSOLE_CYAN, CONSOLE_BLACK);
    console_puts(msg(MSG_BOOT_LOGO_1));
    console_puts(msg(MSG_BOOT_LOGO_2));
    console_puts(msg(MSG_BOOT_LOGO_3));
    console_puts(msg(MSG_BOOT_LOGO_4));
    console_puts(msg(MSG_BOOT_LOGO_5));
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
    console_puts(" " BOOLEOS_BANNER "\n\n");

    print_separator();

    // Multiboot
    print_tag(msg(MSG_TAG_BOOT));
    if (boot_ok < 0) {
        console_set_color(CONSOLE_LIGHT_RED, CONSOLE_BLACK);
        console_puts(msg(MSG_BOOT_INVALID_MULTIBOOT2_MAGIC));
        goto hang;
    }
    console_puts(msg(MSG_BOOT_MULTIBOOT2_OK_PREFIX)); print_ok();
    debug_boot_info();

    // Screen (Phase 28-A)
    print_tag(msg(MSG_TAG_FB));
    if (cathode_present()) {
        const cathode_info_t *fi = cathode_info();
        console_puts(msg(MSG_FB_FRAMEBUFFER));
        console_put_dec(fi->width);  console_puts(msg(MSG_FB_X));
        console_put_dec(fi->height); console_puts(msg(MSG_FB_X));
        console_put_dec(fi->bpp);    console_puts(msg(MSG_FB_AT));
        if (fi->phys >> 32) {   /* above 4 GB (UEFI GOP on recent Intel laptops) */
            console_put_hex((uint32_t)(fi->phys >> 32));
            console_puts(":");
        }
        console_put_hex((uint32_t)fi->phys);
        console_puts(msg(MSG_FB_SCALE));
        console_put_dec(vga_font_scale());
        console_puts("\n");
    } else {
        console_puts(msg(MSG_FB_TEXT_MODE));
    }

    // ramfs module (optional)
    uint32_t mod_start = 0, mod_end = 0;
    int has_module = boot_get_module(&mod_start, &mod_end);
    {
        print_tag(msg(MSG_TAG_BOOT));
        if (has_module) {
            console_puts(msg(MSG_BOOT_RAMFS_MODULE_0X));
            console_put_hex(mod_start);
            console_puts(msg(MSG_BOOT_RAMFS_RANGE_SEP));
            console_put_hex(mod_end);
            console_puts(msg(MSG_BOOT_RAMFS_SIZE_OPEN));
            console_put_dec(mod_end - mod_start);
            console_puts(msg(MSG_BOOT_RAMFS_SIZE_CLOSE));
        } else {
            console_puts(msg(MSG_BOOT_NO_RAMFS_MODULE));
        }
    }

    // GDT
    print_tag(msg(MSG_TAG_GDT));
    console_puts(msg(MSG_BOOT_GDT_INITIALIZING));
    arch_cpu_tables_init();
    arch_fpu_init();   /* before any process exists: each starts from its state */
    print_ok();

    // PIC
    print_tag(msg(MSG_TAG_PIC));
    console_puts(msg(MSG_BOOT_REMAPPING_IRQS));
    arch_irq_controller_init();
    print_ok();

    // IDT
    print_tag(msg(MSG_TAG_IDT));
    console_puts(msg(MSG_BOOT_INSTALLING_VECTORS));
    arch_interrupts_init();
    print_tag("       ");
    print_ok();

    // Timer
    print_tag(msg(MSG_TAG_TIMER));
    console_puts(msg(MSG_BOOT_TIMER_INIT));
    timer_init(100);
    print_ok();

    // Keyboard
    print_tag(msg(MSG_TAG_KB));
    console_puts(msg(MSG_BOOT_KEYBOARD_INIT));
    keyboard_init();
    launcher_init();   /* the Super key opens Raster (kernel/launcher.h) */
    print_ok();
    if (keyboard_dropped_at_init() > 0) {
        print_tag(msg(MSG_TAG_KB));
        console_put_dec((uint32_t)keyboard_dropped_at_init());
        console_puts(msg(MSG_KB_DROPPED));
    }

    // PS/2 mouse (0.31): the second port of the same controller, IRQ 12.
    // No mouse is fine: USB mice still work, and the line says "none".
    print_tag(msg(MSG_TAG_MOUSE));
    console_puts(msg(MSG_BOOT_MOUSE_INIT));
    if (ps2_mouse_init() == 0) print_ok();
    else console_puts(msg(MSG_BOOT_MOUSE_NONE));

    cpu_irq_enable();

    /* Everything after this waits by counting ticks: with no timer interrupt
       the boot would stop without a word at the first wait. */
    if (!timer_ticking()) {
        print_tag(msg(MSG_TAG_TIMER));
        console_puts(msg(MSG_BOOT_NO_TICK));
        cpu_halt_forever();
    }

    // ATA + boot failure counter (Phase 18-B). The disk comes up right after the
    // interrupts are on and BEFORE the PMM/VMM/heap/scheduler, so the counter can
    // be incremented before anything that could fail, and Safe Mode can be
    // entered without depending on those subsystems. Before the scheduler runs
    // process_current() is NULL, so ata_read/write_sector() use their polling
    // path (no IRQ wait, no process to block).
    print_tag(msg(MSG_TAG_ATA));
    console_puts(msg(MSG_BOOT_DETECTING_DISK));
    int disk_ok = block_init();
    if (disk_ok) {
        print_ok();
    } else {
        console_set_color(CONSOLE_DARK_GREY, CONSOLE_BLACK);
        console_puts(msg(MSG_BOOT_NO_DISK));
        console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
    }
    debug_step(disk_ok ? "ATA disk found" : "ATA: no disk");

    {
        int enter_safemode = 0;
        safemode_reason_t reason = SAFEMODE_REASON_FAIL_COUNT;

        // No config sector (no disk, or a disk without the reserved layout):
        // there is nowhere to record failures, so boot as usual.
        if (disk_ok) bootcfg_read();
        if (bootcfg_is_available()) {
            // Safe Mode asked for one GUI debug boot (Reboot submenu, option 3).
            char next[16];
            if (bootcfg_get(BOOTCFG_KEY_NEXT_BOOT, next, sizeof(next)) > 0) {
                const char *want = BOOTCFG_NEXT_BOOT_GUIDEBUG;
                int i = 0;
                while (want[i] && next[i] == want[i]) i++;
                if (want[i] == '\0' && next[i] == '\0') {
                    g_debug_boot = 1;
                    g_gui_debug_once = 1;
                    console_puts(msg(MSG_BOOT_GUIDEBUG_ONCE));
                }
                bootcfg_remove(BOOTCFG_KEY_NEXT_BOOT);
                bootcfg_write();
            }
        }
        if (bootcfg_is_available()) {
            uint32_t fails = bootcfg_get_u32(BOOTCFG_KEY_FAIL_COUNT, 0);
            int requested = boot_has_flag("safemode");
            // The previous run crashed and Safe Mode has not acknowledged it yet
            // (crash_pending == 1): go straight there, whatever the counter says.
            int crashed = (crash_record_load(0) == 1);

            if (g_debug_boot) {
                dbg_s("[DEBUG] boot config: fail_count="); dbg_dec(fails);
                dbg_s(" threshold="); dbg_dec(BOOTCFG_FAIL_THRESHOLD);
                dbg_s(" safemode_flag="); dbg_dec((uint32_t)requested);
                dbg_s(" crash_pending="); dbg_dec((uint32_t)crashed);
                dbg_s("\n");
            }

            if (crashed || fails >= BOOTCFG_FAIL_THRESHOLD || requested) {
                // Enter Safe Mode WITHOUT touching the counter.
                enter_safemode = 1;
                reason = crashed ? SAFEMODE_REASON_CRASH
                       : requested ? SAFEMODE_REASON_REQUESTED : SAFEMODE_REASON_FAIL_COUNT;
            } else {
                // A failed write only means this boot is not counted.
                bootcfg_set_u32(BOOTCFG_KEY_FAIL_COUNT, fails + 1);
                bootcfg_write();
            }
        }

        if (g_debug_boot && !bootcfg_is_available())
            dbg_s("[DEBUG] boot config: not available (no disk, or no reserved layout)\n");
        debug_step(enter_safemode ? "entering Safe Mode" : "boot config done");
        if (enter_safemode)
            safemode_enter(reason, bootcfg_get_u32(BOOTCFG_KEY_FAIL_COUNT, 0));
    }

    print_separator();

    // PMM
    print_tag(msg(MSG_TAG_PMM));
    console_puts(msg(MSG_BOOT_PMM_INITIALIZING));
    {
        // The bootloader's real memory map, region by region (see docs/memory.md).
        boot_mem_region_t regions[64];
        int nregions = boot_get_memory_map(regions, 64);
        pmm_init(regions, nregions);

        // Keep the PMM from ever handing out the memory the bootloader put the
        // ramfs module and the Multiboot2 info structure in — by their real
        // addresses, not because they happen to sit inside the 1-4MB reservation.
        if (has_module)
            pmm_mark_used(mod_start, mod_end - mod_start);
        uint32_t info_addr = 0, info_size = 0;
        if (boot_get_info_region(&info_addr, &info_size))
            pmm_mark_used(info_addr, info_size);

        // GRUB puts the module right after the kernel, at about 4 MB. A
        // large one (with the shipped game file it is near 7 MB) then fills
        // the identity-mapped low 8 MB that the network and USB drivers take
        // their DMA buffers from, and they fail with "out of memory". Move
        // it to the first free run above 8 MB and give the low frames back.
        // Paging is still off, so physical addresses are plain pointers.
        if (has_module && mod_start < 0x800000u) {
            uint32_t len = mod_end - mod_start;
            uint32_t npages = (len + PAGE_SIZE - 1) / PAGE_SIZE;
            uint32_t dst = pmm_alloc_run(npages);
            print_tag(msg(MSG_TAG_BOOT));
            if (dst) {
                const uint32_t *from = (const uint32_t *)(uintptr_t)mod_start;
                uint32_t *to = (uint32_t *)(uintptr_t)dst;
                uint32_t words = (len + 3) / 4;
                for (uint32_t w = 0; w < words; w++) to[w] = from[w];
                // Free only whole pages of the old copy, never under 4 MB
                // (kernel, IDT, bitmap) and never a page shared with the
                // boot information, which is marked used again below.
                uint32_t lo = (mod_start + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
                uint32_t hi = mod_end & ~(PAGE_SIZE - 1);
                if (lo < 0x400000u) lo = 0x400000u;
                if (hi > lo) pmm_mark_free(lo, hi - lo);
                if (info_size) pmm_mark_used(info_addr, info_size);
                mod_start = dst;
                mod_end = dst + len;
                console_puts(msg(MSG_BOOT_RAMFS_MOVED));
                console_put_hex(mod_start);
                console_puts("\n");
            } else {
                console_puts(msg(MSG_BOOT_RAMFS_STAYS_LOW));
            }
        }
    }
    print_tag("       ");
    print_ok();
    pmm_dump();
    debug_step("PMM ready");

    // VMM
    print_tag(msg(MSG_TAG_VMM));
    console_puts(msg(MSG_BOOT_ENABLING_PAGING));
    cathode_suspend();      // the framebuffer's physical address stops working when paging starts
    vmm_init();
    block_vmm_ready();
    if (cathode_present()) {
        if (cathode_map()) vga_repaint();
        else console_puts(msg(MSG_FB_MAP_FAILED));
    }
    print_tag("       ");
    print_ok();
    vmm_dump();
    debug_step("paging enabled");

    // Heap
    print_tag(msg(MSG_TAG_HEAP));
    console_puts(msg(MSG_BOOT_INITIALIZING_KMALLOC));
    heap_init();
    print_tag("       ");
    print_ok();
    debug_step("kernel heap ready");

    print_separator();

    // Scheduler + kernel tasks
    print_tag(msg(MSG_TAG_SCHED));
    console_puts(msg(MSG_BOOT_SCHED_INITIALIZING));
    scheduler_init();
    print_ok();
    debug_step("scheduler ready");

    // FAT16 or FAT32 (Phase 32): mounted first, then reported, so the tag
    // can name the type the volume turned out to be.
    int fat_ok = fat16_init();
    print_tag(msg(fat16_type() == 32 ? MSG_TAG_FAT32 : MSG_TAG_FAT16));
    console_puts(msg(MSG_BOOT_FAT16_INITIALIZING));
    if (fat_ok) {
        print_ok();
    } else {
        console_set_color(CONSOLE_DARK_GREY, CONSOLE_BLACK);
        if (fat16_init_error() >= 0) console_puts(msg((msg_id_t)fat16_init_error()));
        console_puts(msg(MSG_BOOT_NO_FAT16_DISK));
        console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
    }
    debug_step(fat_ok ? "FAT mounted" : "FAT: not mounted");

    // PCI (after ATA/FAT16: bus enumeration is independent hardware
    // discovery for future drivers, not on the disk-mount critical path)
    print_tag(msg(MSG_TAG_PCI));
    console_puts(msg(MSG_BOOT_SCANNING_BUS));
    pci_scan_bus();
    print_ok();
    debug_step("PCI scan done");
    pci_print_list();

    // Network card (Phase 24-A). After PCI (it looks the card up in the scan
    // table) and before the first exec(): its registers are mapped into the
    // kernel directory, and only PDEs present when a process directory is
    // created get copied into it. Never fails the boot.
    if (e1000_init())
        net_init();   /* the stack runs from the idle loop below (net_service()) */
    debug_step("network init done");

    // USB keyboard and mouse (Phase 26). Same reason as the network card:
    // its registers must be mapped before the first exec(). Enumerates the
    // devices plugged in now; after this the timer IRQ drains the event
    // ring. Never fails the boot: PS/2 keeps working without it.
    xhci_init();
    debug_step("USB init done");

    print_separator();

    // ramfs + exec("init") — only if GRUB passed a module
    if (has_module) {
        print_tag(msg(MSG_TAG_RAMFS));
        console_puts(msg(MSG_BOOT_MOUNTING_IMAGE));
        /* GRUB may put the module anywhere in RAM: under UEFI a large one
           landed above the 0-8 MB identity map (a 30 MB ramfs at 23 MB
           under OVMF, a page fault here). Read it through the direct map,
           which covers all the RAM the PMM manages; past that, through the
           device window (uncached, but a normal ramfs is small). */
        void *ramfs_at = 0;
        if (mod_end <= pmm_total_pages() * PAGE_SIZE)
            ramfs_at = phys_to_virt(mod_start);
        else
            ramfs_at = vmm_map_mmio(mod_start, mod_end - mod_start);
        if (!ramfs_at) console_puts(msg(MSG_BOOT_RAMFS_UNREACHABLE));
        ramfs_init(ramfs_at, mod_end - mod_start);
        print_tag("       ");
        print_ok();

        debug_step("ramfs mounted, starting the shell");
        print_tag(msg(MSG_TAG_EXEC));
        console_puts(msg(MSG_BOOT_LOADING_SHELL));
        // Default GRUB entry ("gui" flag): the shell opens Raster first. Not on
        // a GUI debug boot, and not without a framebuffer (text mode).
        const char *shell_arg = (boot_has_flag("gui") && !g_gui_debug_once && vga_framebuffer_mode()) ? "gui" : "";
        process_t *shell = exec("shell", 0, 0, shell_arg);   /* no launcher process at boot — starts at the root */
        if (shell) {
            process_set_system_shell(shell->pid);
        } else {
            console_set_color(CONSOLE_LIGHT_RED, CONSOLE_BLACK);
            console_puts(msg(MSG_BOOT_ERROR_LOADING_SHELL));
            console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
        }
    }

    scheduler_dump();

    /* Boot time (Phase 31, docs/testing.md): ticks since timer_init, so it
       leaves out GRUB and the few steps before the PIT runs. boot_ok reads
       this line and reports it next to the host's own wall time. */
    print_tag(msg(MSG_TAG_BOOT));
    console_puts(msg(MSG_BOOT_READY_IN));
    console_put_dec((uint32_t)timer_get_ticks64() * 1000u / timer_freq());  /* 32-bit math: no libgcc division in the kernel; fine for hours of uptime */
    console_puts(msg(MSG_BOOT_READY_MS));
    print_separator();

    console_set_color(CONSOLE_YELLOW, CONSOLE_BLACK);
    console_puts(msg(MSG_BOOT_SHELL_STARTED));
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);

    /* Idle loop. Halt only when nothing is READY, and decide that with
       interrupts OFF: an IRQ that wakes a process (the ATA completion, the
       keyboard, a timer sleeper) can land at any point while interrupts are
       on, including right after a process blocked and switched back here.
       Checked with interrupts on, such a wakeup was missed and the CPU sat
       in hlt until the next PIT tick (10 ms per disk wait, ~120 s per
       headless selftest; docs/scheduler.md, "Idle loop"). Enabling interrupts
       and halting must be one step (cpu_irq_enable_and_wait(); on x86 one
       "sti; hlt" statement: sti only lets interrupts in after the NEXT
       instruction), so an IRQ pending from the check on is taken by the
       halt itself and wakes it, never lost. */
    for (;;) {
        scheduler_run_once();
        /* Network step (Phase 24-C): receive, answer, move the pending ping
           along. Here, with no current process, it can never be preempted
           into a process; that is what keeps the stack unlocked
           (docs/network.md, "Concurrency"). It wakes no process itself: a
           process in SYS_ICMP_ECHO sleeps one tick at a time and reads the
           result when the timer wakes it. With nothing READY the hlt below
           lasts until the next IRQ, so a frame waits at most one tick. */
        net_service();
        /* A Super tap asked for Raster: started here, with no current
           process, like the shell above (kernel/launcher.h). */
        launcher_service();
        cpu_irq_disable();
        if (scheduler_has_ready())
            cpu_irq_enable();
        else
            cpu_irq_enable_and_wait();
    }

hang:
    cpu_halt_forever();
}
