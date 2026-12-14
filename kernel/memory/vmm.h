// SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
// booleos/kernel/memory/vmm.h
// Virtual Memory Manager — public interface. The kernel calls these; the
// implementation is the architecture's (arch/x86/vmm.c since Phase 27-B).
// The VMM_* flag values below are the x86 PTE bits, so the x86 code uses them
// as they are; another architecture translates them in its own vmm.c.

#ifndef VMM_H
#define VMM_H

#include <stdint.h>

// Page flags
#define VMM_PRESENT    0x01  // Page present
#define VMM_WRITABLE   0x02  // Read/write
#define VMM_USER       0x04  // Accessible from userland
#define VMM_KERNEL     (VMM_PRESENT | VMM_WRITABLE)
#define VMM_PWT        0x08  // Write-through
#define VMM_PCD        0x10  // Cache disabled (device registers, MMIO)
// Bit 9, one of the three PTE bits the CPU leaves to the OS: a user page
// shared copy-on-write after fork(). Always paired with WRITABLE clear. A
// read-only page WITHOUT this bit is read-only for its own reasons, and a
// write to it is a genuine fault.
#define VMM_COW        0x200

#define VMM_PS         0x80  // PDE only: maps a 4 MB page directly (needs CR4.PSE)

// Kernel virtual layout (Phase 27-A, docs/memory.md "Address space"):
//   0x00000000-0x00800000  identity map of physical 0-8 MB (kernel image,
//                          static tables, DMA buffers)
//   0x00800000-0xC0000000  user space (programs are linked at 16 MB)
//   0xC0000000-0xE0000000  direct map of physical RAM 0-512 MB, 4 MB pages
//   0xE0000000-0xE4000000  kernel heap (kmalloc), 64 MB
//   0xE4000000-0xE8000000  device registers (vmm_map_mmio()), 64 MB
// The page tables of the heap and of the device window are made in
// vmm_init(), so every page directory created later shares them and a page
// mapped there after boot is seen by every process.
#define VMM_DMAP_BASE   0xC0000000u
#define VMM_DMAP_MAX    0x20000000u   // 512 MB of physical RAM at most
#define VMM_HEAP_BASE   0xE0000000u
#define VMM_HEAP_SIZE   0x04000000u
#define VMM_MMIO_BASE   0xE4000000u
#define VMM_MMIO_SIZE   0x04000000u
#define VMM_USER_TOP    VMM_DMAP_BASE // user mappings must stay below this

// Kernel pointer to a physical address of RAM, through the direct map. Valid
// after vmm_init() for any address below the end of RAM the PMM manages
// (pmm_total_pages() * PAGE_SIZE). Every frame the PMM hands out is reached
// this way: page directories, page tables, user pages.
// The host test of the ELF loader (tools/test_elf_load.c) builds with
// VMM_HOST_TEST and supplies its own phys_to_virt().
#ifndef VMM_HOST_TEST
static inline void *phys_to_virt(uint32_t phys) {
    return (void *)(uintptr_t)(VMM_DMAP_BASE + phys);
}
#else
void *phys_to_virt(uint32_t phys);
#endif

// Error codes returned (negated) by the mapping functions
#define VMM_ERR_RANGE  (-1)  // virt is inside the kernel's first 8MB (user mappings)
#define VMM_ERR_NOMEM  (-2)  // no memory for a new page table

// Initializes paging and enables the CR0.PG bit
void vmm_init(void);

// Maps a virtual address -> physical in the kernel directory.
// Returns 0 on success, VMM_ERR_NOMEM if the page-table pool is exhausted.
int vmm_map_page(uint32_t virt, uint32_t phys, uint32_t flags);

// Unmaps a virtual address
void vmm_unmap_page(uint32_t virt);

// Returns the physical address mapped to a virtual one (or 0 if unmapped)
uint32_t vmm_get_phys(uint32_t virt);

// Returns the kernel's page directory (physical)
uint32_t vmm_get_kernel_directory(void);

// Creates a new page directory cloning every kernel PDE (identity map, direct
// map, heap and device window: all made in vmm_init())
uint32_t vmm_create_directory(void);

// Frees a process's whole address space: drops its reference to every user
// page (a page shared copy-on-write stays allocated until its last sharer
// lets go), frees each per-process page table (PDE >= 2 with VMM_USER), then
// frees the directory page itself. The shared kernel page tables behind PDE
// 0/1 are never touched. If pd_phys is the directory currently loaded in CR3,
// CR3 is switched to the kernel directory first (it maps the same 0-8MB, so
// the caller's kernel code, stack and data stay reachable). One
// interrupt-off section from start to end. Does nothing for 0 or for the
// kernel directory. The caller must drop every stored copy of pd_phys.
void vmm_destroy_directory(uint32_t pd_phys);

// Switches the current page directory
void vmm_switch_directory(uint32_t cr3);

// Maps virt->phys in page directory pd_phys with user flags (RW + USER).
// virt must be in [8 MB, VMM_USER_TOP).
// Returns 0 on success, or a negative VMM_ERR_* code on failure (nothing
// was mapped). The caller still owns `phys` on failure and must free it.
int vmm_map_user_page(uint32_t pd_phys, uint32_t virt, uint32_t phys);

// Unmaps a user page and frees its frame (one reference of it). Does nothing
// if virt is not mapped as user memory.
void vmm_unmap_user_page(uint32_t pd_phys, uint32_t virt);

// Same as vmm_map_user_page(), with the PTE's low flag bits given explicitly
// (VMM_PRESENT and VMM_USER are always added). fork() uses it to map a shared
// page read-only + VMM_COW into the child.
int vmm_map_user_page_flags(uint32_t pd_phys, uint32_t virt, uint32_t phys, uint32_t flags);

// Pointer to the PTE mapping virt in pd_phys, or 0 unless the PDE and the PTE
// are both present and VMM_USER. The pointer goes through the direct map.
uint32_t *vmm_get_user_pte(uint32_t pd_phys, uint32_t virt);

// Makes the page at virt privately writable if it is a copy-on-write page:
// the last owner gets the page back writable in place, any other owner gets
// a fresh copy and drops its reference to the shared one. Runs with
// interrupts off. Used by the page-fault handler and by every kernel write
// into user memory (the kernel writes through physical addresses, so the
// read-only PTE alone would not stop it from writing into the shared page).
// Returns 1 if a copy-on-write page was resolved, 0 if virt is not one (not
// mapped, or not VMM_COW), -1 if out of memory for the copy.
int vmm_cow_break(uint32_t pd_phys, uint32_t virt);

// fork(): maps every present user page of parent_dir into child_dir at the
// same frame, with one more reference on each frame; a writable page becomes
// read-only + VMM_COW in both. A page already read-only stays so, one already
// VMM_COW just gains a sharer. Call with interrupts off. Returns 0, or -1 if
// a reference or a page table could not be had; the caller then destroys
// child_dir (pages the parent already turned VMM_COW come back writable on
// its next write, vmm_cow_break()).
int vmm_share_user_cow(uint32_t parent_dir, uint32_t child_dir);

// Resolves virt->phys in an arbitrary page directory (4 MB pages included)
uint32_t vmm_get_phys_from_dir(uint32_t pd_phys, uint32_t virt);

// Same as above, but returns 0 unless the mapping also carries VMM_USER
// (on both the PDE and the PTE) — i.e. only resolves addresses actually
// meant to be reachable from ring 3. Use this, not vmm_get_phys_from_dir(),
// to validate a userland-supplied pointer before a syscall reads/writes
// through it: vmm_get_phys_from_dir() would also happily resolve the
// shared kernel identity map (0-8MB) that every process's directory
// clones, since that mapping IS present — just not meant for userland.
uint32_t vmm_get_user_phys_from_dir(uint32_t pd_phys, uint32_t virt);

// Maps `size` bytes of device registers at physical `phys` (any alignment)
// into the device window, uncached (PCD|PWT), kernel only. Returns the
// kernel virtual address of `phys`, or 0 if the window is full. Mappings
// are never taken back; a driver that gives up keeps its window slot.
void *vmm_map_mmio(uint32_t phys, uint32_t size);

// The same for a region that may lie above 4 GB (a UEFI framebuffer on recent
// Intel laptops). Below 4 GB it is vmm_map_mmio(). Above, it maps 4 MB pages
// with PSE-36 (physical address bits 32-39 in PDE bits 13-20), so it needs
// a CPU with PSE-36 and an end below 2^40, and it must run before the first
// process directory clones the kernel's (it replaces window PDEs). Returns 0
// if it cannot.
void *vmm_map_mmio64(uint64_t phys, uint32_t size);

// Debug
void vmm_dump(void);

#endif // VMM_H
