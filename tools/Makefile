# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
# booleos/tools/Makefile - Phase 5

CC  = i686-elf-gcc
LD  = i686-elf-ld
ASM = nasm

ROOT    = ..
BUILD   = $(ROOT)/build
ISO_DIR = $(BUILD)/iso

# -mno-sse -mno-mmx -mno-80387: the kernel never uses the x87/SSE registers.
# They hold the interrupted program's values until the scheduler saves them
# (arch/x86/fpu.c), so a float in the kernel would corrupt a program's state.
CFLAGS  = -m32 \
           -std=c99 \
           -ffreestanding \
           -fno-stack-protector \
           -fno-builtin \
           -mno-sse -mno-mmx -mno-80387 \
           -nostdlib \
           -O2 \
           -Wall \
           -Wextra \
           -I$(ROOT)/kernel \
           -I$(ROOT)/include \
           -I$(ROOT)/arch/x86/include \
           -I$(ROOT)

ASMFLAGS = -f elf32

LDFLAGS  = -m elf_i386 \
            -T $(ROOT)/arch/x86/boot/linker.ld \
            --no-undefined

ASM_SRCS = $(ROOT)/arch/x86/boot/boot.asm \
            $(ROOT)/arch/x86/gdt_flush.asm \
            $(ROOT)/arch/x86/isr.asm \
            $(ROOT)/arch/x86/context_switch.asm \
            $(ROOT)/arch/x86/usermode.asm

C_SRCS   = $(ROOT)/kernel/main.c \
            $(ROOT)/kernel/serial.c \
            $(ROOT)/kernel/syscall.c \
            $(ROOT)/kernel/ramfs.c \
            $(ROOT)/kernel/elf.c \
            $(ROOT)/kernel/exec.c \
            $(ROOT)/arch/x86/gdt.c \
            $(ROOT)/arch/x86/idt.c \
            $(ROOT)/arch/x86/pic.c \
            $(ROOT)/kernel/timer.c \
            $(ROOT)/kernel/keyboard.c \
            $(ROOT)/arch/x86/tss.c \
            $(ROOT)/arch/x86/interrupts.c \
            $(ROOT)/arch/x86/context.c \
            $(ROOT)/arch/x86/pit.c \
            $(ROOT)/arch/x86/boot_info.c \
            $(ROOT)/arch/x86/cpu.c \
            $(ROOT)/arch/x86/fpu.c \
            $(ROOT)/kernel/process.c \
            $(ROOT)/kernel/scheduler.c \
            $(ROOT)/kernel/pipe.c \
            $(ROOT)/kernel/power.c \
            $(ROOT)/kernel/hal.c \
            $(ROOT)/kernel/bootcfg.c \
            $(ROOT)/kernel/safemode.c \
            $(ROOT)/kernel/crashdump.c \
            $(ROOT)/kernel/safeshell.c \
            $(ROOT)/kernel/messages.c \
            $(ROOT)/kernel/memory/pmm.c \
            $(ROOT)/arch/x86/vmm.c \
            $(ROOT)/kernel/memory/heap.c \
            $(ROOT)/kernel/drivers/vga.c \
            $(ROOT)/kernel/drivers/cathode.c \
            $(ROOT)/kernel/drivers/font_data.c \
            $(ROOT)/kernel/drivers/ata.c \
            $(ROOT)/kernel/drivers/ahci.c \
            $(ROOT)/kernel/drivers/pci.c \
            $(ROOT)/kernel/drivers/e1000.c \
            $(ROOT)/kernel/drivers/xhci.c \
            $(ROOT)/kernel/drivers/usb_hid.c \
            $(ROOT)/kernel/drivers/ps2_mouse.c \
            $(ROOT)/kernel/input.c \
            $(ROOT)/kernel/launcher.c \
            $(ROOT)/kernel/net/net.c \
            $(ROOT)/kernel/net/ip.c \
            $(ROOT)/kernel/net/icmp.c \
            $(ROOT)/kernel/net/arp.c \
            $(ROOT)/kernel/fs/fat16.c \
            $(ROOT)/kernel/fs/volume.c \
            $(ROOT)/kernel/fs/fat_format.c \
            $(ROOT)/kernel/fs/vfs.c

ASM_OBJS = $(patsubst $(ROOT)/%.asm, $(BUILD)/%.o, $(ASM_SRCS))
C_OBJS   = $(patsubst $(ROOT)/%.c,   $(BUILD)/%.o, $(C_SRCS))
ALL_OBJS = $(ASM_OBJS) $(C_OBJS)

KERNEL_ELF = $(BUILD)/booleos.elf
KERNEL_ISO = $(BUILD)/booleos.iso
INIT_ELF     = $(BUILD)/user/init.bapp
SPINTEST_ELF = $(BUILD)/user/spintest.bapp
SHELL_ELF    = $(BUILD)/user/shell.bapp
EDIT_ELF     = $(BUILD)/user/edit.bapp
FORKTEST_ELF = $(BUILD)/user/forktest.bapp
SELFTEST_ELF = $(BUILD)/user/selftest.bapp
CAT_ELF      = $(BUILD)/user/cat.bapp
INPUTMON_ELF = $(BUILD)/user/inputmon.bapp
RASTER_ELF = $(BUILD)/user/raster.bapp
BIGMEM_ELF   = $(BUILD)/user/bigmem.bapp
INSTALL_ELF  = $(BUILD)/user/install.bapp
DOOM_ELF     = $(BUILD)/user/doom.bapp
RAMFS_IMG    = $(BUILD)/ramfs.img
# The game file DOOM starts with: Freedoom Phase 1, censored and cut down to
# one level (tools/freedoom/README.md), with Freedoom's licence beside it.
# NO_FREEDOOM=1 leaves it out: the Try It demo (tools/make_demo.sh) brings the
# whole game on a disk of its own, under the same file name.
ifeq ($(NO_FREEDOOM),1)
FREEDOOM_DEPS =
FREEDOOM_ARGS =
else
FREEDOOM_WAD = $(ROOT)/tools/freedoom/freedoom1.wad
FREEDOOM_TXT = $(ROOT)/tools/freedoom/freedoom-license.txt
FREEDOOM_DEPS = $(FREEDOOM_WAD) $(FREEDOOM_TXT)
FREEDOOM_ARGS = freedoom1.wad=$(FREEDOOM_WAD) freedoom-license.txt=$(FREEDOOM_TXT)
endif
DISK_IMG     = $(BUILD)/disk.img
GRUB_CFG_IN  = $(ROOT)/tools/grub.cfg.in

# Previous-release kernel kept in the repo for the permanent "previous
# release" GRUB entry (see docs/safemode.md). It is the kernel AND the ramfs
# of that release: the old kernel needs its own userland (syscall ABI).
PREV_DIR          = $(ROOT)/tools/prev
PREV_ELF          = $(PREV_DIR)/booleos.elf
PREV_RAMFS        = $(PREV_DIR)/ramfs.img
PREV_VERSION_FILE = $(PREV_DIR)/VERSION
VERSION_STR       = $(shell sed -n 's/^\#define BOOLEOS_VERSION *"\(.*\)"/\1/p' $(VERSION_H))
GRUB_CFG     = $(BUILD)/grub.cfg

# The installer's payload (Phase 32-B, docs/install.md), put in the ramfs:
# GRUB's MBR boot code, GRUB's core image for a disk whose first partition
# is FAT (prefix (hd0,msdos1)/boot/grub, with every module the menu needs
# built in, since the disk has no module directory), and the disk's menu,
# which is the ISO's without the previous-release entry (the snapshot is
# not installed). Fedora names the tool grub2-mkimage, Debian grub-mkimage.
GRUB_MKIMAGE      ?= $(shell command -v grub2-mkimage 2>/dev/null || command -v grub-mkimage 2>/dev/null)
GRUB_PC_DIR       ?= $(firstword $(wildcard /usr/lib/grub/i386-pc /usr/lib/grub2/i386-pc /usr/share/grub2/i386-pc))
GRUB_CORE_MODULES  = biosdisk part_msdos fat normal multiboot2 vbe video_bochs video_cirrus boot
INSTALL_BOOT_IMG   = $(BUILD)/install-boot.img
INSTALL_CORE_IMG   = $(BUILD)/install-core.img
INSTALL_GRUB_CFG   = $(BUILD)/install-grub.cfg
VERSION_H    = $(ROOT)/kernel/version.h

QEMU_FLAGS = -boot d \
              -cdrom $(KERNEL_ISO) \
              -drive file=$(DISK_IMG),format=raw,if=ide \
              -m 256M \
              -serial stdio \
              -no-shutdown \
              -display sdl

# `run` keeps -no-reboot on purpose (post-mortem state on a triple fault:
# QEMU exits instead of silently rebooting). That flag turns a guest reset
# into a shutdown too, so `reboot` looks like `shutdown` there. Use
# `run-reboot-test` to test a real reboot.
QEMU_FLAGS_RUN = $(QEMU_FLAGS) -no-reboot

.PHONY: all clean run run-net run-reboot-test debug dirs user disk inject snapshot test-elf test-input test test-fast test-stable test-bochs

all: dirs user $(KERNEL_ISO) $(DISK_IMG)
	@echo ""
	@echo "  Build OK: $(KERNEL_ISO)"
	@echo "  'make run' to test it"
	@echo ""

dirs:
	@mkdir -p $(BUILD)/arch/x86/boot
	@mkdir -p $(BUILD)/kernel/drivers
	@mkdir -p $(BUILD)/kernel/memory
	@mkdir -p $(BUILD)/kernel/fs
	@mkdir -p $(BUILD)/kernel/net
	@mkdir -p $(BUILD)/user

user:
	@echo "  USER user/init.c"
	$(MAKE) -C $(ROOT)/user BUILD=$(abspath $(BUILD))/user

$(BUILD)/%.o: $(ROOT)/%.asm
	@echo "  ASM  $<"
	@mkdir -p $(dir $@)
	$(ASM) $(ASMFLAGS) $< -o $@

$(BUILD)/%.o: $(ROOT)/%.c
	@echo "  CC   $<"
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

# Header dependencies (0.32): -MMD writes a .d file next to each object with
# the headers it included, so changing a header (kernel/abi_note.h, say)
# rebuilds every object that uses it instead of leaving a stale one behind.
-include $(C_OBJS:.o=.d)

$(KERNEL_ELF): $(ALL_OBJS)
	@echo "  LD   $@"
	$(LD) $(LDFLAGS) -o $@ $(ALL_OBJS)

# The user programs are built by the `user` target (a recursive make in user/).
# Without a rule for the .bapp files, a target that needs them but is not
# preceded by `user` in the command line (`make clean && make run`) fails with
# "No rule to make target ../build/user/init.bapp". `user` is an ORDER-ONLY
# prerequisite (after the |) on purpose: it always runs first, but being phony it
# does not make the .bapp files look "changed" — what triggers a ramfs/ISO rebuild
# is still an .bapp that user/ actually rewrote.
USER_ELFS = $(INIT_ELF) $(SPINTEST_ELF) $(SHELL_ELF) $(EDIT_ELF) $(FORKTEST_ELF) $(SELFTEST_ELF) $(CAT_ELF) $(INPUTMON_ELF) $(RASTER_ELF) $(BIGMEM_ELF) $(INSTALL_ELF) $(DOOM_ELF)
$(USER_ELFS): | user
	@true

$(RAMFS_IMG): $(INIT_ELF) $(SPINTEST_ELF) $(SHELL_ELF) $(EDIT_ELF) $(FORKTEST_ELF) $(SELFTEST_ELF) $(CAT_ELF) $(INPUTMON_ELF) $(RASTER_ELF) $(BIGMEM_ELF) $(INSTALL_ELF) $(DOOM_ELF) $(KERNEL_ELF) $(INSTALL_BOOT_IMG) $(INSTALL_CORE_IMG) $(INSTALL_GRUB_CFG) $(ROOT)/user/raster.apps $(FREEDOOM_DEPS)
	@echo "  RAMFS $@"
	python3 $(ROOT)/tools/make_ramfs.py $@ init=$(INIT_ELF) spintest=$(SPINTEST_ELF) shell=$(SHELL_ELF) edit=$(EDIT_ELF) forktest=$(FORKTEST_ELF) selftest=$(SELFTEST_ELF) cat=$(CAT_ELF) inputmon=$(INPUTMON_ELF) raster=$(RASTER_ELF) bigmem=$(BIGMEM_ELF) raster.apps=$(ROOT)/user/raster.apps install=$(INSTALL_ELF) doom=$(DOOM_ELF) install-kernel=$(KERNEL_ELF) install-boot.img=$(INSTALL_BOOT_IMG) install-core.img=$(INSTALL_CORE_IMG) install-grub.cfg=$(INSTALL_GRUB_CFG) $(FREEDOOM_ARGS)

$(INSTALL_BOOT_IMG):
	@echo "  GRUB $@"
	@mkdir -p $(BUILD)
	@if [ ! -f "$(GRUB_PC_DIR)/boot.img" ]; then echo "GRUB's i386-pc boot.img not found (GRUB_PC_DIR=$(GRUB_PC_DIR))" >&2; exit 1; fi
	cp $(GRUB_PC_DIR)/boot.img $@

$(INSTALL_CORE_IMG):
	@echo "  GRUB $@"
	@mkdir -p $(BUILD)
	@if [ -z "$(GRUB_MKIMAGE)" ]; then echo "grub-mkimage (grub2-mkimage) not found" >&2; exit 1; fi
	$(GRUB_MKIMAGE) -O i386-pc -d $(GRUB_PC_DIR) -p '(hd0,msdos1)/boot/grub' -o $@ $(GRUB_CORE_MODULES)

$(INSTALL_GRUB_CFG): $(GRUB_CFG)
	@echo "  GEN  $@"
	@sed -e '/^menuentry .*(previous release)/,/^}/d' $(GRUB_CFG) > $@

# Generates the GRUB menu config from the template, substituting the
# version straight out of kernel/version.h — the single source of
# truth for the version string (see CLAUDE.md). Never hand-edit the
# generated file; edit grub.cfg.in (wording) or version.h (version).
#
# The "previous release" entry sits between the PREV-BEGIN/PREV-END marker
# lines of the template. It is kept (with @PREV_VERSION@ filled from
# tools/prev/VERSION) only when tools/prev/ holds a complete snapshot, and
# deleted from the generated file otherwise. The "GUI debug" entry between
# GUIDEBUG-BEGIN/GUIDEBUG-END is kept only in a nightly build (a version with
# "-nightly"), as CLAUDE.md's Safe Mode section asks: decided here, at build
# time, never at run time.
$(GRUB_CFG): $(GRUB_CFG_IN) $(VERSION_H) $(wildcard $(PREV_DIR)/*)
	@echo "  GEN  $@"
	@mkdir -p $(BUILD)
	@V="$(VERSION_STR)"; \
	case "$$V" in *-nightly*) GD='/^## GUIDEBUG-\(BEGIN\|END\)/d' ;; *) GD='/^## GUIDEBUG-BEGIN/,/^## GUIDEBUG-END/d' ;; esac; \
	if [ -f "$(PREV_ELF)" ] && [ -f "$(PREV_RAMFS)" ] && [ -f "$(PREV_VERSION_FILE)" ]; then \
	    PV=$$(head -n 1 "$(PREV_VERSION_FILE)" | tr -d '\r\n'); \
	    sed -e "s/@BOOLEOS_VERSION@/$$V/" -e "s/@PREV_VERSION@/$$PV/" -e '/^## PREV-\(BEGIN\|END\)/d' -e "$$GD" $(GRUB_CFG_IN) > $@; \
	else \
	    sed -e "s/@BOOLEOS_VERSION@/$$V/" -e '/^## PREV-BEGIN/,/^## PREV-END/d' -e "$$GD" $(GRUB_CFG_IN) > $@; \
	fi

$(KERNEL_ISO): $(KERNEL_ELF) $(RAMFS_IMG) $(GRUB_CFG) $(wildcard $(PREV_DIR)/*)
	@echo "  ISO  $@"
	@mkdir -p $(ISO_DIR)/boot/grub
	@cp $(KERNEL_ELF) $(ISO_DIR)/boot/booleos.elf
	@cp $(RAMFS_IMG)  $(ISO_DIR)/boot/ramfs.img
	@cp $(GRUB_CFG)   $(ISO_DIR)/boot/grub/grub.cfg
	@rm -f $(ISO_DIR)/boot/prev-booleos.elf $(ISO_DIR)/boot/prev-ramfs.img
	@if [ -f "$(PREV_ELF)" ] && [ -f "$(PREV_RAMFS)" ]; then \
	    cp "$(PREV_ELF)"   $(ISO_DIR)/boot/prev-booleos.elf; \
	    cp "$(PREV_RAMFS)" $(ISO_DIR)/boot/prev-ramfs.img; \
	fi
	grub2-mkrescue -o $@ $(ISO_DIR)
	@echo "  OK"

$(DISK_IMG):
	@echo "  DISK $@"
	bash $(ROOT)/tools/make_disk.sh $@

disk: $(DISK_IMG)

# make test-elf
# Host-side test of the kernel's ELF loader: builds the real kernel/elf.c
# against stand-in page allocator/mapper functions (tools/test_elf_load.c) and
# runs it on every built user program, plus truncation, header fuzzing and
# crafted hostile headers. Needs the host gcc (Linux). Run it after changing
# elf.c, the linker script or the size of a user program.
test-elf: user
	gcc -std=gnu99 -O1 -Wall -Wextra -Wno-int-to-pointer-cast -DVMM_HOST_TEST -I$(ROOT)/kernel \
	    -I$(ROOT)/include -I$(ROOT)/arch/x86/include \
	    -o $(BUILD)/test_elf_load $(ROOT)/tools/test_elf_load.c $(ROOT)/kernel/elf.c
	$(BUILD)/test_elf_load $(wildcard $(BUILD)/user/*.bapp)

# make test-input
# Host-side test of Deflection, the kernel's input queue: builds the real
# kernel/input.c with the host gcc (tools/test_input_queue.c) and feeds it fake
# key, button and mouse events. No QEMU, no USB device.
test-input:
	@mkdir -p $(BUILD)
	gcc -std=gnu99 -O1 -Wall -Wextra -I$(ROOT)/kernel -I$(ROOT)/tools/hoststub \
	    -o $(BUILD)/test_input_queue $(ROOT)/tools/test_input_queue.c $(ROOT)/kernel/input.c
	$(BUILD)/test_input_queue

# make test [CASE=name] [RUNS=n] [SHARD=k/n]
# Headless QEMU test harness (docs/testing.md): runs every
# tools/test/cases/*.py (or only CASE) in its own VM, one PASS/FAIL/XFAIL/
# XPASS line per case, non-zero exit on FAIL or XPASS. RUNS sets the repetition
# count of the cases that repeat (boot_flake boots, pmm_leak exec cycles).
#
# It NEVER touches the developer's build/ (no `make clean` there, no writes):
# it wipes and rebuilds its own tree, $(TEST_BUILD), with a recursive
# `make BUILD=...`, and keeps its artifacts in $(TEST_BUILD)/test/<case>/.
# Faithful by default (plain TCG, the `make run` machine with -display none).
#
# make test-fast: same, with -icount shift=auto,sleep=off. Fast but NOT
# faithful: guest time jumps over every idle wait, which hides timing bugs
# (it hides the ATA lost-wakeup stall of docs/TODO.md completely). For quick
# iteration only, never as the "done" check.
TEST_BUILD = $(abspath $(ROOT)/build-test)

test:
	rm -rf $(TEST_BUILD)
	$(MAKE) BUILD=$(TEST_BUILD) all
	BOOLEOS_TEST_BUILD=$(TEST_BUILD) python3 $(ROOT)/tools/test/run.py $(CASE) $(if $(RUNS),--runs $(RUNS)) $(if $(SHARD),--shard $(SHARD)) $(if $(DRIVER),--driver $(DRIVER))

test-fast:
	rm -rf $(TEST_BUILD)
	$(MAKE) BUILD=$(TEST_BUILD) all
	BOOLEOS_TEST_BUILD=$(TEST_BUILD) BOOLEOS_TEST_FAST=1 QEMU_EXTRA="-icount shift=auto,sleep=off $(QEMU_EXTRA)" \
	    python3 $(ROOT)/tools/test/run.py $(CASE) $(if $(RUNS),--runs $(RUNS)) $(if $(SHARD),--shard $(SHARD)) $(if $(DRIVER),--driver $(DRIVER))

# make test-bochs [CASE=name] (Phase 33)
# `make test` on Bochs instead of QEMU (DRIVER=bochs works on test and
# test-stable too). Bochs' IDE, timer and VGA are not QEMU's, so a bug that
# QEMU forgives can show here. Cases that need something only QEMU has
# (AHCI, the USB devices, QMP, the gdb stub) report SKIP. docs/testing.md,
# "Test drivers".
test-bochs:
	$(MAKE) test DRIVER=bochs

# make test-stable
# The release gate (docs/testing.md, "Release gate"): everything `make test`
# runs, plus the cases marked STAGE = "stable", all of them against the
# release zip itself. It builds its own tree ($(TEST_BUILD)), packs the zip
# with tools/make_release.sh, unpacks it and points the harness at the zip's
# ISO and clean disk (BOOLEOS_TEST_ISO, TEST_DISK), so Safe Mode, the
# previous-release entry, the selftest and the network cases boot the
# artifact that gets published. The zip stays in $(TEST_BUILD)/release/ and
# is the one `gh release create` uploads. Needs a version without -nightly.
test-stable:
	rm -rf $(TEST_BUILD)
	$(MAKE) BUILD=$(TEST_BUILD) all
	bash $(ROOT)/tools/make_release.sh $(TEST_BUILD) $(TEST_BUILD)/release
	mkdir -p $(TEST_BUILD)/unzipped
	unzip -q -o $(TEST_BUILD)/release/booleos-*.zip -d $(TEST_BUILD)/unzipped
	BOOLEOS_TEST_BUILD=$(TEST_BUILD) BOOLEOS_TEST_STAGE=stable \
	    BOOLEOS_TEST_ZIP=$$(ls $(TEST_BUILD)/release/booleos-*.zip) \
	    BOOLEOS_TEST_ISO=$(TEST_BUILD)/unzipped/booleos.iso \
	    TEST_DISK=$(TEST_BUILD)/unzipped/disk.img \
	    python3 $(ROOT)/tools/test/run.py $(CASE) $(if $(RUNS),--runs $(RUNS)) $(if $(SHARD),--shard $(SHARD)) $(if $(DRIVER),--driver $(DRIVER))

# make snapshot
# Records the CURRENT build as the "previous release" for the GRUB menu:
# copies build/booleos.elf and build/ramfs.img to tools/prev/ and writes the
# version to tools/prev/VERSION. The three files are tracked in git on
# purpose. Run it by hand, once, right after a release is tagged (on the
# tagged tree, after `make clean && make`), and commit tools/prev/ — the NEXT
# release's ISO then offers this release as its "previous release" entry. It
# is never run by `all`, `run` or any other target. (The kernel and the ramfs
# are saved together: the old kernel needs its own userland, the syscall ABI
# must match.)
snapshot: $(KERNEL_ELF) $(RAMFS_IMG)
	@mkdir -p $(PREV_DIR)
	@cp $(KERNEL_ELF) $(PREV_ELF)
	@cp $(RAMFS_IMG)  $(PREV_RAMFS)
	@echo "$(VERSION_STR)" > $(PREV_VERSION_FILE)
	@echo "  SNAPSHOT $(VERSION_STR) -> $(PREV_DIR)"

# make inject FILE=path/to/algo.bapp [NAME=algo.bapp]
# Copies an arbitrary file into the root of build/disk.img with mcopy
# (mtools, the same host tool make_disk.sh uses), without rebuilding the
# ISO. HOST-SIDE INFRASTRUCTURE ONLY: it does NOT mean the kernel can
# exec() programs from FAT16 (that arrives with Phase 19; today exec()
# only loads from the ramfs). Its use for now is faster disk-related
# testing, e.g. dropping a test file on the disk without touch/edit inside
# QEMU. Notes: FILE is resolved from tools/ (where make runs) unless
# absolute; the kernel only understands 8.3 names, so keep NAME short
# (8 chars + 3-char extension); do not inject while QEMU has the image open.
inject: $(DISK_IMG)
	@test -n "$(FILE)" || { echo "usage: make inject FILE=path/to/file [NAME=name.ext]"; exit 1; }
	@test -f "$(FILE)" || { echo "inject: no such file: $(FILE)"; exit 1; }
	mcopy -o -i $(DISK_IMG) "$(FILE)" "::/$(if $(NAME),$(NAME),$(notdir $(FILE)))"
	@echo "  INJECT $(FILE) -> $(DISK_IMG)::/$(if $(NAME),$(NAME),$(notdir $(FILE)))"

run: $(KERNEL_ISO) $(DISK_IMG)
	qemu-system-x86_64 $(QEMU_FLAGS_RUN)

# Same as `run`, with the e1000 NIC and its user-mode (slirp) backend given
# explicitly, and every frame dumped to build/net.pcap (read it with
# `tcpdump -nn -e -r ../build/net.pcap`). A -netdev option turns QEMU's
# default NIC off, so there is still exactly one e1000, at 00:03.0.
run-net: $(KERNEL_ISO) $(DISK_IMG)
	qemu-system-x86_64 $(QEMU_FLAGS_RUN) \
	    -netdev user,id=n0 -device e1000,netdev=n0 \
	    -object filter-dump,id=f0,netdev=n0,file=$(BUILD)/net.pcap

run-reboot-test: $(KERNEL_ISO) $(DISK_IMG)
	qemu-system-x86_64 $(QEMU_FLAGS)

# GDB debugging, two terminals:
#   terminal 1: make debug        (QEMU starts paused, GDB stub on :1234)
#   terminal 2: gdb $(KERNEL_ELF)
#               (gdb) target remote :1234
#               (gdb) continue / step / break kmain / etc.
# Uses qemu-system-i386, not qemu-system-x86_64, as the root fix: the
# x86_64 binary's gdbstub always reports the 64-bit register set over
# the wire regardless of -cpu, which GDB rejects with "g packet reply
# is too long" — that's a property of the binary, not the emulated
# CPU, so -cpu alone (previously -cpu qemu32) can't fix it. The i386
# binary reports plain i386 as expected. -cpu qemu32 is kept anyway
# for a plain 32-bit CPU with no long-mode extensions. Debug-only:
# `run` keeps using qemu-system-x86_64 as always.
debug: $(KERNEL_ISO) $(DISK_IMG)
	qemu-system-i386 $(QEMU_FLAGS_RUN) -cpu qemu32 -s -S

clean:
	@rm -rf $(BUILD)
