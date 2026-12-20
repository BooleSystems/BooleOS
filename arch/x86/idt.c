// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/arch/x86/idt.c
#include "idt.h"
#include "hal.h"
#include "messages.h"
#include "crashdump.h"
#include "syscall.h"
#include "timer.h"
#include "memory/vmm.h"
#include <stdint.h>

typedef struct {
    uint16_t base_low;
    uint16_t selector;
    uint8_t  zero;
    uint8_t  flags;
    uint16_t base_high;
} __attribute__((packed)) idt_entry_t;

typedef struct {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed)) idt_ptr_t;

#define IDT_ADDRESS 0x200000
#define IDT_SIZE    256

static idt_ptr_t     idtp;
static isr_handler_t handlers[IDT_SIZE];

/* IRQ stubs (hardware interrupts) */
extern void irq0(void),  irq1(void),  irq2(void),  irq3(void);
extern void irq4(void),  irq5(void),  irq6(void),  irq7(void);
extern void irq8(void),  irq9(void),  irq10(void), irq11(void);
extern void irq12(void), irq13(void), irq14(void), irq15(void);

/* Spurious IRQ 7 and 15 taken and ignored since boot (0.33). Read by the
   spurious_irq test case through the gdb stub; nothing else uses it. */
volatile uint32_t g_spurious_irqs;

/* Syscall gate */
extern void isr128(void);

/* CPU exception stubs */
extern void isr0(void);
extern void isr1(void);
extern void isr2(void);
extern void isr3(void);
extern void isr4(void);
extern void isr5(void);
extern void isr6(void);
extern void isr7(void);
extern void isr8(void);
extern void isr9(void);
extern void isr10(void);
extern void isr11(void);
extern void isr12(void);
extern void isr13(void);
extern void isr14(void);
extern void isr15(void);
extern void isr16(void);
extern void isr17(void);
extern void isr18(void);
extern void isr19(void);
extern void isr20(void);
extern void isr21(void);
extern void isr22(void);
extern void isr23(void);
extern void isr24(void);
extern void isr25(void);
extern void isr26(void);
extern void isr27(void);
extern void isr28(void);
extern void isr29(void);
extern void isr30(void);
extern void isr31(void);

extern void idt_flush(uint32_t);

static const msg_id_t exception_msgs[32] = {
    MSG_EXC_DE, MSG_EXC_DB,
    MSG_EXC_NMI, MSG_EXC_BP,
    MSG_EXC_OF, MSG_EXC_BR,
    MSG_EXC_UD, MSG_EXC_NM,
    MSG_EXC_DF, MSG_EXC_COPROC_OVERRUN,
    MSG_EXC_TS, MSG_EXC_NP,
    MSG_EXC_SS, MSG_EXC_GP,
    MSG_EXC_PF, MSG_EXC_RESERVED,
    MSG_EXC_MF, MSG_EXC_AC,
    MSG_EXC_MC, MSG_EXC_XM,
    MSG_EXC_VE, MSG_EXC_RESERVED,
    MSG_EXC_RESERVED, MSG_EXC_RESERVED,
    MSG_EXC_RESERVED, MSG_EXC_RESERVED,
    MSG_EXC_RESERVED, MSG_EXC_RESERVED,
    MSG_EXC_RESERVED, MSG_EXC_RESERVED,
    MSG_EXC_RESERVED, MSG_EXC_RESERVED,
};

const char *exception_name(uint32_t int_no) {
    return msg(int_no < 32 ? exception_msgs[int_no] : MSG_IDT_UNKNOWN);
}

// A fault in a program (CS in ring 3) ends that program only (Phase 30,
// syscall_fault_exit()); the boot shell is the exception, since nothing would
// restart it. Any other exception is fatal.
// It used to end in a `hlt` loop. Now the record is SAVED first — while as little
// as possible has run — then shown, then the machine is reset and the next boot
// lands in Safe Mode (see crashdump.h). Everything here runs with interrupts off
// and on the kernel stack, and must not depend on the heap, the scheduler or any
// lock.
void exception_handler(uint32_t int_no, uint32_t err_code, uint32_t eip, uint32_t cs) {
    __asm__ volatile ("cli");

    // A write to a present page (error code bits 0 and 1) may be a write to a
    // copy-on-write page shared after fork(): resolve it and return, and the
    // CPU retries the write. Anything else, or a copy-on-write fault with no
    // memory left for the copy, is a genuine fault and takes the path below.
    if (int_no == 14 && (err_code & 3) == 3) {
        uint32_t fault_addr, cur_cr3;
        __asm__ volatile ("mov %%cr2, %0" : "=r"(fault_addr));
        __asm__ volatile ("mov %%cr3, %0" : "=r"(cur_cr3));
        if (vmm_cow_break(cur_cr3, fault_addr) == 1)
            return;
    }

    // A fault in ring 3 ends that program. #NMI (2) and #MC (18) are not the
    // program's doing, and a double fault (8) is never taken from ring 3.
    if ((cs & 3) == 3 && int_no != 2 && int_no != 8 && int_no != 18) {
        uint32_t fault_addr;
        __asm__ volatile ("mov %%cr2, %0" : "=r"(fault_addr));
        syscall_fault_exit(exception_name(int_no), eip, int_no == 14, fault_addr);
        // Returned: the boot shell, or no process. Take the crash path.
    }

    // A second exception while this one is being handled (a fault while saving
    // or printing): skip the dump and reset at once — no crash-in-the-crash loop.
    if (!crash_begin())
        crash_reset();

    uint32_t cr2;
    __asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));

    crash_info_t info = { int_no, eip, err_code, cr2, timer_get_ticks() };
    int saved = crash_save(&info);          // first: nothing else has run yet

    console_reclaim_screen();               // a program may have the framebuffer
    console_set_color(CONSOLE_WHITE, CONSOLE_RED);
    console_puts(msg(MSG_IDT_KERNEL_EXCEPTION));

    console_set_color(CONSOLE_LIGHT_RED, CONSOLE_BLACK);
    console_puts(msg(MSG_IDT_EXCEPTION));
    console_puts(exception_name(int_no));
    console_puts("\n");

    console_puts(msg(MSG_IDT_EIP)); console_put_hex(eip);      console_puts("\n");
    console_puts(msg(MSG_IDT_ERR_CODE)); console_put_hex(err_code); console_puts("\n");

    if (int_no == 14) {
        console_puts(msg(MSG_IDT_CR2_ADDR)); console_put_hex(cr2); console_puts("\n");
        console_puts(msg(MSG_IDT_PF_FLAGS));
        console_puts((err_code & 1) ? msg(MSG_IDT_PROTECTION) : msg(MSG_IDT_NOT_PRESENT));
        console_puts((err_code & 2) ? msg(MSG_IDT_WRITE)      : msg(MSG_IDT_READ));
        console_puts((err_code & 4) ? msg(MSG_IDT_USER)        : msg(MSG_IDT_KERNEL));
        console_puts("\n");
    }

    console_puts("\n");
    console_puts(msg(saved ? MSG_CRASH_SAVED : MSG_CRASH_NOT_SAVED));

    if (!saved) {
        // Nothing was recorded (a crash before the disk came up, or a disk without
        // the config sector): resetting would throw the only copy of the error
        // away, and a crash during boot would become a silent reboot loop. Halt
        // with the screen readable, as before.
        console_puts(msg(MSG_CRASH_HALTED));
        console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);
        for (;;) __asm__ volatile ("hlt");
    }

    console_puts(msg(MSG_CRASH_RESTARTING));
    console_set_color(CONSOLE_LIGHT_GREY, CONSOLE_BLACK);

    crash_pause_ms(3000);                   // leave the screen readable
    crash_reset();
}

/* In-service register of the 8259 at cmd (0x20 or 0xA0): OCW3 0x0B selects
   it for the next read of the command port. */
static uint8_t pic_isr(uint16_t cmd) {
    uint8_t v;
    __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)0x0B), "Nd"(cmd));
    __asm__ volatile ("inb %1, %0" : "=a"(v) : "Nd"(cmd));
    return v;
}

void irq_handler(uint32_t int_no) {
    /* A spurious interrupt: the 8259 reports its lowest line (7 on the
       master, 15 on the slave) when a request goes away before the CPU
       acknowledges it. Its bit is then not set in the in-service register,
       and it must get no EOI, or the EOI would end some other interrupt
       still in service. A spurious 15 did go through the master's cascade
       line, so the master still gets its EOI. */
    if (int_no == 39 && !(pic_isr(0x20) & 0x80)) {
        g_spurious_irqs++;
        return;
    }
    if (int_no == 47 && !(pic_isr(0xA0) & 0x80)) {
        g_spurious_irqs++;
        __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)0x20), "Nd"((uint16_t)0x20));
        return;
    }
    if (int_no >= 40)
        __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)0x20), "Nd"((uint16_t)0xA0));
    __asm__ volatile ("outb %0, %1" : : "a"((uint8_t)0x20), "Nd"((uint16_t)0x20));
    if (int_no < IDT_SIZE && handlers[int_no])
        handlers[int_no](int_no);
}

void idt_register_handler(uint8_t irq, isr_handler_t handler) {
    handlers[irq] = handler;
}

static void idt_set_gate(uint8_t num, void (*base)(void), uint16_t sel, uint8_t flags) {
    idt_entry_t *idt = (idt_entry_t *)IDT_ADDRESS;
    uint32_t addr = (uint32_t)base;
    idt[num].base_low  = (uint16_t)(addr & 0xFFFF);
    idt[num].base_high = (uint16_t)((addr >> 16) & 0xFFFF);
    idt[num].selector  = sel;
    idt[num].zero      = 0;
    idt[num].flags     = flags;
}

/* Lookup table to keep idt_init concise */
static void (*isr_table[32])(void) = {
    isr0,  isr1,  isr2,  isr3,  isr4,  isr5,  isr6,  isr7,
    isr8,  isr9,  isr10, isr11, isr12, isr13, isr14, isr15,
    isr16, isr17, isr18, isr19, isr20, isr21, isr22, isr23,
    isr24, isr25, isr26, isr27, isr28, isr29, isr30, isr31,
};

static void (*irq_table[16])(void) = {
    irq0,  irq1,  irq2,  irq3,  irq4,  irq5,  irq6,  irq7,
    irq8,  irq9,  irq10, irq11, irq12, irq13, irq14, irq15,
};

void idt_init(void) {
    int i;
    idt_entry_t *idt = (idt_entry_t *)IDT_ADDRESS;

    console_puts(msg(MSG_IDT_1_ZEROING_IDT_AT_0X200000));
    for (i = 0; i < IDT_SIZE; i++) {
        idt[i].base_low  = 0;
        idt[i].selector  = 0;
        idt[i].zero      = 0;
        idt[i].flags     = 0;
        idt[i].base_high = 0;
        handlers[i]      = 0;
    }

    console_puts(msg(MSG_IDT_2_EXCEPTION_GATES_0_31));
    for (i = 0; i < 32; i++)
        idt_set_gate((uint8_t)i, isr_table[i], 0x08, 0x8E);

    console_puts(msg(MSG_IDT_3_IRQ_GATES_32_47));
    /* Every PIC line has a gate, also the ones without a driver: a line
       with no handler only gets its EOI (irq_handler). */
    for (i = 0; i < 16; i++)
        idt_set_gate((uint8_t)(32 + i), irq_table[i], 0x08, 0x8E);

    /* 0xEF = present | DPL=3 | 32-bit trap gate — preserves IF (no implicit cli) */
    console_puts(msg(MSG_IDT_4_SYSCALL_GATE_0X80_DPL));
    idt_set_gate(128, isr128, 0x08, 0xEF);

    console_puts(msg(MSG_IDT_5_FLUSH));
    idtp.limit = (uint16_t)(sizeof(idt_entry_t) * IDT_SIZE - 1);
    idtp.base  = IDT_ADDRESS;
    idt_flush((uint32_t)&idtp);

    console_puts(msg(MSG_IDT_6_OK));
}
