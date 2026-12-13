# Architecture split: `arch/x86` and `include/arch` (Phase 27-B)

BooleOS runs on 32-bit x86 only, but the plan after 1.0 is to port it to x86-64,
ARM, LoongArch and RISC-V. Until Phase 27 the x86 code was spread through
`kernel/`: inline `cli`/`sti`/`hlt`, port I/O helpers copied into several
drivers, the GDT/IDT/PIC/TSS code next to the scheduler, and a hand-built x86
stack frame inside `process.c`. Phase 27-B moves all of it under `arch/x86/` and
puts small neutral interfaces in `include/arch/`. Nothing changes at run time:
same boot messages, same behavior, same tests.

## Layout

```
include/arch/            the interfaces the rest of the kernel uses
  cpu.h                  interrupts on/off, wait, halt, stack pointer, barrier, forced reset
  io.h                   port I/O: inb/outb/inw/outw/inl/outl
  interrupts.h           descriptor tables, interrupt controller, handler install
  timer.h                the periodic tick and a polled delay
  context.h              context switch, kernel stack, entering user mode, initial stacks
arch/x86/                everything specific to 32-bit x86
  include/arch_cpu.h     inline asm behind cpu.h
  include/arch_io.h      inline asm behind io.h
  include/arch_context.h layout of the saved system call frame
  boot/boot.asm          Multiboot2 header and entry point
  boot/linker.ld         kernel link script
  boot_info.c            Multiboot2 parsing (hal_boot_init, boot_get_*)
  multiboot2.h           Multiboot2 tag definitions
  gdt.c/h, gdt_flush.asm GDT
  idt.c/h, isr.asm       IDT, exception and IRQ stubs, exception handler
  pic.c/h                8259 PIC
  tss.c/h                TSS (kernel stack for ring 3 -> ring 0)
  interrupts.c           arch_cpu_tables_init, arch_irq_controller_init, arch_irq_install
  pit.c                  8253/8254 PIT: the tick and arch_timer_poll_delay_ms
  context.c              initial stack frames, arch_set_kernel_stack, arch_enter_user
  context_switch.asm     context_switch
  usermode.asm/h         the iret into ring 3
  cpu.c                  cpu_force_reset
  vmm.c                  paging (two-level 32-bit page tables)
```

`tools/Makefile` builds with `-I kernel -I include -I arch/x86/include`. Each
header in `include/arch/` includes its `arch_*.h` partner by name, and the
`-I arch/x86/include` path decides which architecture that is.

## The interfaces

### `arch/cpu.h`

| Function | Meaning |
|---|---|
| `uint32_t irq_save(void)` | interrupts off, returns the previous state |
| `void irq_restore(uint32_t)` | puts back what `irq_save()` returned; nestable |
| `cpu_irq_disable()`, `cpu_irq_enable()` | interrupts off / on |
| `cpu_irq_enable_and_wait()` | interrupts on and wait for the next one as one step (x86: `sti; hlt`), so an interrupt that arrives in between still ends the wait. The idle loop and `timer_sleep()` rely on this |
| `cpu_wait()` | wait for the next interrupt without changing the interrupt state |
| `cpu_halt_forever()` | interrupts off and stop |
| `cpu_stack_pointer()` | current stack pointer |
| `cpu_compiler_barrier()` | the compiler may not move memory accesses across it |
| `cpu_force_reset()` | fault the CPU into a reset (crash path); not inline |

### `arch/io.h`

`inb`, `outb`, `inw`, `outw`, `inl`, `outl`. A port without port I/O (ARM,
RISC-V) has no use for the PC drivers that call these and would not build them.

### `arch/interrupts.h`

| Function | Meaning |
|---|---|
| `arch_cpu_tables_init()` | the CPU's own tables (x86: GDT and TSS) |
| `arch_irq_controller_init()` | interrupt controller set up with every line masked (x86: 8259 PIC remapped to vectors 32-47) |
| `arch_interrupts_init()` | exception and interrupt entry points (x86: IDT) |
| `arch_irq_install(line, handler)` | route hardware line `line` to `handler` and unmask it (x86: vector 32+line; a line on the slave PIC also unmasks the cascade) |
| `exception_name(vector)` | text name of a CPU exception, for the crash screen |

`irq_handler_t` is `void (*)(uint32_t vector)`.

#### Spurious interrupts (0.33)

The 8259 PIC raises its lowest-priority line, IRQ 7 on the master or IRQ 15
on the slave, when a request goes away before the CPU acknowledges it (a
glitch on the line, or a device that drops its request). That interrupt is
spurious: the PIC's in-service register has no bit set for it. Before 0.33
the IDT had gates only for the lines with a driver (0, 1, 12, 14, 15), so a
spurious IRQ 7 hit an empty IDT entry and the kernel died with #GP. Bochs
raised one right after the PS/2 mouse came up (docs/testing.md, "Test
drivers").

Now `arch/x86/isr.asm` has an entry stub for all 16 lines (a macro) and
`idt_init()` installs gates 32 to 47. `irq_handler()` reads the in-service
register (OCW3 0x0B) for vectors 39 and 47: a spurious IRQ 7 is counted in
`g_spurious_irqs` and gets no EOI; a spurious IRQ 15 is counted and gets the
EOI on the master only (the master did take the cascade line). A line with
no handler gets its EOI and nothing else. The `spurious_irq` case checks it.

### `arch/timer.h`

`arch_timer_init(hz, handler)` starts the periodic tick and calls `handler` on
each one; `kernel/timer.c` keeps the tick count, sleeping and the scheduler
call. `arch_timer_poll_delay_ms(ms)` is a delay that works with interrupts off
(used before the tick runs and on the crash path).

### `arch/context.h`

| Function | Meaning |
|---|---|
| `context_switch(&old_sp, new_sp, new_dir)` | save the current kernel stack, switch address space and stack |
| `arch_set_kernel_stack(top)` | stack the CPU uses when user code enters the kernel |
| `arch_enter_user(entry, user_sp)` | first jump into user mode; does not return |
| `arch_stack_for_new(stack_top, entry)` | builds the first frame on a new process's kernel stack so `context_switch` lands in `entry`; returns the saved stack pointer |
| `arch_stack_for_fork(stack_top, frame)` | builds the child's kernel stack from the parent's saved system call frame, so the child returns from `fork()` with 0 |

`ARCH_SYSCALL_FRAME_WORDS` and `ARCH_SYSCALL_FRAME_RETVAL` (from
`arch_context.h`) describe the frame the system call entry saves; `syscall.c`
uses them instead of x86 register offsets.

## Paging

`arch/x86/vmm.c` implements `kernel/memory/vmm.h`. The interface is plain C,
but the `VMM_*` flag values are the x86 page table bits, so a port maps them to
its own format inside its `vmm.c`. The copy-on-write walk that `fork()` used to
do by hand in `process.c` is now `vmm_share_user_cow(parent_dir, child_dir)` in
`vmm.c`. The address space layout (direct map at `0xC0000000`, heap at
`0xE0000000`, MMIO at `0xE4000000`) is in [memory.md](memory.md) and is shared by
every port that keeps 32-bit addresses.

## What stays in `kernel/`

The PC drivers (VGA text, PS/2 keyboard, serial, IDE/ATA, PCI, reboot and power-off) stay
in `kernel/` and `kernel/drivers/`. They are drivers for PC hardware, not for
the CPU, and they reach the hardware only through `arch/io.h` and
`arch/interrupts.h`. A non-PC port leaves them out of its build and provides
its own console and block backends behind the HAL ([hal.md](hal.md)).

## The rule, and how it is checked

Code outside `arch/` depends only on `include/arch/*.h`. The `source_rules` test
case (`tools/test/cases/source_rules.py`, no QEMU) fails when:

- a `.asm`, `.s` or `.S` file exists under `kernel/`, `include/` or `boot/`;
- a C file in `kernel/` or `include/` uses inline assembly (`asm`, `__asm`,
  `__asm__` outside comments and strings);
- a file outside `arch/` includes a header whose name exists under `arch/`
  (only `include/arch/*.h` may include its `arch_*.h` partner).

## Adding a port

1. Create `arch/<name>/include/` with `arch_cpu.h`, `arch_io.h` (if the CPU has
   port I/O) and `arch_context.h`.
2. Implement every function above in `arch/<name>/`, plus the boot entry, the
   link script, `boot_info.c` for that platform's boot protocol and `vmm.c`.
3. Point the build at `-I arch/<name>/include` and the `arch/<name>/` sources.
4. `make test` must pass with `source_rules` green.
