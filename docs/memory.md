# Memory management

## Address space (Phase 27)

Every page directory has the same kernel half. Only the user range differs
between processes.

| Virtual range | What | How it is mapped |
|---|---|---|
| `0x00000000`–`0x00800000` | Identity map of the first 8 MB: kernel image, static tables, PMM bitmap and refcounts, driver DMA buffers | Two page tables made in `vmm_init()` |
| `0x00800000`–`0xC0000000` | User space. Programs are linked at 16 MB (`user/link.ld`), the stack sits at 32 MB (`ELF_USER_LIMIT`) | Per process, `VMM_USER` page tables |
| `0xC0000000`–`0xE0000000` | Direct map of physical RAM 0–512 MB (`VMM_DMAP_BASE`, `phys_to_virt()`) | 4 MB pages (`CR4.PSE`), only as far as the RAM the PMM manages |
| `0xE0000000`–`0xE4000000` | Kernel heap, 64 MB at most (`VMM_HEAP_BASE`) | Page tables made in `vmm_init()`, PTEs filled by `heap_expand()` |
| `0xE4000000`–`0xE8000000` | Device registers (`vmm_map_mmio()`: e1000, AHCI, xHCI) | Same, uncached (`PCD`/`PWT`) |

- **Why a direct map.** The kernel has to read and write any frame it hands
  out: it zeroes and fills user pages (`elf.c`, `exec.c`), copies them on a
  copy-on-write fault, and edits page directories and page tables. Up to 0.26
  it did that through the frame's *physical* address, which only worked for
  the identity-mapped 0–8 MB, so the PMM was capped at 8 MB. Now every frame
  is reached at `phys_to_virt(phys)`, and the PMM manages all RAM up to 512 MB.
- **Why the kernel PDEs are all made at boot.** `vmm_create_directory()`
  copies the kernel PDEs into each new directory, and they point at the same
  page tables, so a PTE added later (a heap page, a device mapping) is seen in
  every address space. A kernel PDE added after a directory exists would not
  be. So `vmm_init()` creates the direct-map PDEs and every page table for the
  heap and the device window before the first process, from the static pool
  at `0x301000`–`0x341000`. None of these PDEs has `VMM_USER`:
  `process_fork()` skips them, `vmm_destroy_directory()` never frees them, and
  `vmm_map_user_page_flags()` refuses an address outside
  `[0x00800000, VMM_USER_TOP)`.
- **The 512 MB limit.** The direct map is 512 MB of virtual space. RAM above
  that is ignored by the PMM. A machine with more RAM boots and uses the first
  512 MB. Going past that needs a temporary-mapping mechanism (map a frame on
  demand), which is not worth it on 32-bit while the 64-bit port is planned.

## The program's memory block

A program that needs more than its static data asks once for a block with `SYS_MEM_RESERVE` (docs/syscalls.md, `kernel/mem_reserve.h`), and divides it itself. The block starts at `0x10000000` in the program's address space, far above the image and the stack, and is at most 64 MB. Every page is taken and zeroed at the call, so a program that got the block cannot run out of memory later while touching it; the kernel keeps 4 MB of physical memory free. It is freed with the rest of the address space when the program ends, and `fork()` shares it copy-on-write. There is no call to grow or free it: one reservation is what a `malloc()` needs, and it keeps the kernel free of a region list.

## Where GRUB puts the ramfs

The image claims the memory from 1 MB to 4 MB (an empty section at the end of `arch/x86/boot/linker.ld`), so GRUB loads the ramfs module and the Multiboot2 information above 4 MB. Until 0.34 they were loaded right after the kernel, below the IDT at 2 MB; a ramfs that grew past it was overwritten during boot.

GRUB is free to load the module anywhere above that. Under UEFI the low memory is mostly the firmware's, and a large ramfs (30 MB, a test build with a WAD inside) landed at 23 MB under OVMF, outside the 0-8 MB identity map, so mounting it page-faulted. Since 0.35.0 `kmain` reads the module through the direct map (`phys_to_virt()`, all the RAM the PMM manages) and, if it lies past that, maps it in the device window (`vmm_map_mmio()`); if neither works the boot says so and goes on without a ramfs.

Under BIOS GRUB still puts the module right after the kernel, at about 4 MB. Since 1.0.0-rc.1 the ramfs carries a game file for DOOM and is near 7 MB, so it filled the low 8 MB that `pmm_alloc_page_low()` hands to the drivers, and the e1000 failed with "out of memory for the descriptor rings" (the xHCI driver takes the same frames). Now `kmain`, right after the PMM starts and before paging, copies a module that starts below 8 MB into the first free run of frames above 8 MB (`pmm_alloc_run()`), frees the whole pages it left from 4 MB up and prints `ramfs module moved above 8 MB, to 0x...`. If there is no such run (a machine with very little RAM), the module stays where it is and the boot says the drivers may lack DMA memory. `boot_ok` checks the move and the e1000 line.

GRUB also leaves its information block (command line, memory map, module list) wherever there is room, and after a large module that can be above 8 MB. The command line is read after paging is on, so `hal_boot_init()` copies the whole block into a static buffer first (`arch/x86/boot_info.c`); the PMM still reserves the original.

## Physical memory (PMM)

- Bitmap of 4 KB frames at `0x202000` (16 KB, enough for 512 MB) and a
  `uint16_t` reference count per frame at `0x210000` (256 KB). Both are fixed
  addresses inside the identity map, checked at compile time against the
  layout above; `pmm_init()` zeroes the counts.
- **Where the map comes from:** `kmain` calls `boot_get_memory_map()` (HAL,
  `docs/hal.md`; the Multiboot2 memory-map tag) and passes the regions to
  `pmm_init(map, nregions)`. Only `BOOT_MEM_USABLE` regions are freed, rounded
  inward to whole pages, clamped to 512 MB (`VMM_DMAP_MAX`). With no map
  (`nregions <= 0`) it falls back to assuming 1–8 MB usable, with a warning.
- **Always reserved** (marked used after the map is applied): the first 1 MB
  (real-mode area, BIOS, VGA), 1–4 MB (kernel image, IDT, bitmap, refcounts,
  page directory and tables), and, by their real addresses, the ramfs module
  and the Multiboot2 info structure.
- **Which frame comes out.** `pmm_alloc_page()` takes the highest free frame,
  so ordinary allocations (user pages, page tables, heap pages) stay above
  8 MB and leave the low frames free. `pmm_alloc_page_low()` returns a frame
  below 8 MB; drivers use it for DMA rings and buffers, which they also reach
  through the identity map. Both fall back to the other range when theirs is
  empty (`pmm_alloc_page()`), or fail (`pmm_alloc_page_low()`).
- Page counting: every page starts used and regions are released, so
  `pmm_free_pages()` is the real free count. `[PMM] Total` in the boot log is
  the managed range, not the RAM size.
- Every page also has a reference count, see "Copy-on-write fork()" below.
  `pmm_free_page()` drops one reference and only returns the page to the pool
  when the count reaches 0.

## Virtual memory (VMM)

- 32-bit paging, per-process directories, the kernel half shared as above.
- `VMM_PWT` (0x08) and `VMM_PCD` (0x10) are used for device mappings,
  `VMM_PS` (0x80) for the 4 MB direct-map PDEs. `vmm_unmap_page()` and
  `vmm_get_phys_from_dir()` understand a 4 MB PDE; the user-pointer helpers
  (`vmm_get_user_phys_from_dir()`, `get_user_pte()`) refuse one, since no
  user mapping is ever a 4 MB page.
- `vmm_map_page()` / `vmm_map_user_page()` return `int`: 0 on success,
  `VMM_ERR_RANGE` (-1) or `VMM_ERR_NOMEM` (-2) on failure. Every caller checks
  the result and frees the frame it just allocated when the map fails.
- `vmm_map_mmio(phys, size)` maps device registers into the device window and
  returns the virtual address. Drivers keep the physical address only for
  their log line.

## Kernel heap

- `kmalloc`/`kfree`, first-fit, at `VMM_HEAP_BASE`. It starts with 256 KB and
  `heap_expand()` grows it a page at a time with any free frame, up to 64 MB.
  It never shrinks: a page it grew into stays in the heap, which is why the
  leak checks (`pmm_leak`, `bigprog`) take their baseline after a warm-up.
- Before 0.27 the heap lived at 4–8 MB with virtual = physical addresses,
  took exactly the frame at `heap_end`, and could not grow once processes had
  taken the frames after it. That is what capped a program read from disk at
  192 KB. `exec()` now accepts a file up to 16 MB (`EXEC_MAX_FILE_SIZE`).

`pmm_free_page()` on a page that is not allocated (already free, or outside the managed range) changes nothing and prints `pmm: ERROR free of a page that is not allocated (double free?): 0x...` on the serial port only. Before, it returned silently.

### Tests

`selftest` tests 22 to 24 (see [testing.md](testing.md)) check that writes stay private in both orders with the count at 2 and then 1, that the count follows three generations of live holders, and that four children rewriting four shared pages under preemption leave every page at a count of 1 in the parent. Tests 33 and 34 check that 30 `fork()`+exit and 20 `exec()`+exit cycles leave the free PMM page count exactly where it was.

For the Phase 14 hardening of userland-pointer resolution built on top of the
VMM (`vmm_get_user_phys_from_dir()`, `user_ptr_valid()`, `copy_from_user()`/
`copy_to_user()`), see [security.md](security.md).

## Relevant files

```
kernel/memory/
  pmm.c             Physical Memory Manager, per-page reference count
  vmm.h             Virtual Memory Manager interface
  heap.c            kmalloc/kfree
arch/x86/vmm.c      Virtual Memory Manager (x86 paging), vmm_cow_break(), vmm_share_user_cow()
include/arch/cpu.h  irq_save()/irq_restore()
```
