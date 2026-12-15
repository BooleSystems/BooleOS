# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
# booleos/user/Makefile

# The architecture libnos is built for: user/lib/arch/$(ARCH)/nos_arch.h holds
# all of its machine code (docs/compatibility.md). Only x86 runs today.
ARCH   = x86
CC     = i686-elf-gcc
LD     = i686-elf-ld
OBJCOPY = i686-elf-objcopy
BUILD  = ../build/user

# Floating point is allowed in programs: the kernel saves the x87/SSE
# registers of each one since 0.31 (docs/compatibility.md, R11). The kernel
# itself (tools/Makefile) still builds with -mno-sse -mno-mmx -mno-80387.
CFLAGS = -m32 \
          -std=c99 \
          -ffreestanding \
          -fno-stack-protector \
          -fno-builtin \
          -nostdlib \
          -O2 \
          -Wall \
          -Wextra \
          -I../kernel \
          -Ilib/arch/$(ARCH) \
          -Ilib/include \
          -MMD -MP

LIBNOS = $(BUILD)/lib/booleos.o
# libgcc (Phase 29): the compiler's own helpers for 64-bit division and
# shifts on a 32-bit CPU (__udivdi3 and the like). -nostdlib drops it, and a
# program that divides a uint64_t (nanoseconds from nos_clock, DOOM's fixed
# point) cannot link without it. It is integer code only and comes with the
# compiler, so a program that needs none of it gets none of it. Last on the
# line, after libnos, so the linker sees what the objects need first.
LDLIBS = -lgcc
# msg() table: linked only into the programs that print user-facing text
# through it (shell, edit, cat) — every program that links it carries the whole table.
LIBMSG = $(BUILD)/lib/messages.o
# printf family: linked only into the programs that use it (selftest, the SDK samples)
LIBSTDIO = $(BUILD)/lib/nosstdio.o

# The C library (Phase 34-A0, docs/sdk.md): <string.h>, <stdlib.h>,
# <stdio.h> and the rest under lib/include. An archive, so a program carries
# only the objects it uses.
LIBC = $(BUILD)/lib/libnosc.a
LIBC_OBJS = $(addprefix $(BUILD)/lib/,nosstring.o nosalloc.o nosstdlib.o nosfile.o)
AR = i686-elf-ar

.PHONY: all clean

all: $(BUILD)/init.bapp $(BUILD)/spintest.bapp $(BUILD)/shell.bapp $(BUILD)/edit.bapp $(BUILD)/forktest.bapp $(BUILD)/selftest.bapp $(BUILD)/cat.bapp $(BUILD)/inputmon.bapp $(BUILD)/raster.bapp $(BUILD)/bigmem.bapp $(BUILD)/bigprog.bapp $(BUILD)/abicheck.bapp $(BUILD)/install.bapp $(BUILD)/doom.bapp $(LIBSTDIO) $(LIBC)

$(LIBNOS): lib/booleos.c lib/booleos.h lib/arch/$(ARCH)/nos_arch.h ../kernel/abi_note.h
	@mkdir -p $(BUILD)/lib
	$(CC) $(CFLAGS) -c -o $@ lib/booleos.c

$(LIBSTDIO): lib/nosstdio.c lib/booleos.h
	@mkdir -p $(BUILD)/lib
	$(CC) $(CFLAGS) -c -o $@ lib/nosstdio.c

$(BUILD)/lib/nos%.o: lib/nos%.c lib/booleos.h
	@mkdir -p $(BUILD)/lib
	$(CC) $(CFLAGS) -c -o $@ $<

$(LIBC): $(LIBC_OBJS)
	rm -f $@
	$(AR) rcs $@ $(LIBC_OBJS)

# DOOM (Phase 34, user/doom/README.md): the doomgeneric engine, built as it
# comes (third-party code: its warnings are not this project's), and the
# BooleOS machine layer, built like every other program.
DOOM_SRCS = $(wildcard doom/engine/*.c)
DOOM_OBJS = $(patsubst doom/engine/%.c,$(BUILD)/doom/%.o,$(DOOM_SRCS))

$(BUILD)/doom/%.o: doom/engine/%.c lib/booleos.h
	@mkdir -p $(BUILD)/doom
	$(CC) $(filter-out -std=c99 -Wall -Wextra,$(CFLAGS)) -std=gnu99 -w -Ilib -c -o $@ $<

$(BUILD)/doom/dg_booleos.o: doom/dg_booleos.c lib/booleos.h ../kernel/drivers/font.h
	@mkdir -p $(BUILD)/doom
	$(CC) $(CFLAGS) -Ilib -Idoom/engine -c -o $@ $<

# The loading screen draws its text with the console font (font_data.o, as Raster does).
$(BUILD)/doom.bapp: $(DOOM_OBJS) $(BUILD)/doom/dg_booleos.o $(BUILD)/font_data.o link.ld $(LIBNOS) $(LIBSTDIO) $(LIBC)
	$(CC) $(CFLAGS) -T link.ld -o $@ $(DOOM_OBJS) $(BUILD)/doom/dg_booleos.o $(BUILD)/font_data.o $(LIBC) $(LIBNOS) $(LIBSTDIO) $(LDLIBS)

$(LIBMSG): lib/messages.c lib/messages.h
	@mkdir -p $(BUILD)/lib
	$(CC) $(CFLAGS) -c -o $@ lib/messages.c

$(BUILD)/init.bapp: init.c link.ld $(LIBNOS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ init.c $(LIBNOS) $(LDLIBS)

$(BUILD)/spintest.bapp: spintest.c link.ld $(LIBNOS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ spintest.c $(LIBNOS) $(LDLIBS)

$(BUILD)/shell.bapp: shell.c link.ld lib/messages.h ../kernel/version.h $(LIBNOS) $(LIBMSG)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ shell.c $(LIBNOS) $(LIBMSG) $(LDLIBS)

$(BUILD)/edit.bapp: edit.c link.ld lib/messages.h $(LIBNOS) $(LIBMSG)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ edit.c $(LIBNOS) $(LIBMSG) $(LDLIBS)

$(BUILD)/inputmon.bapp: inputmon.c link.ld lib/messages.h ../kernel/input_event.h $(LIBNOS) $(LIBMSG)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ inputmon.c $(LIBNOS) $(LIBMSG) $(LDLIBS)

# raster (Phase 28-B): the launcher. It draws text with the console font, so
# it is built with its own copy of kernel/drivers/font_data.c.
$(BUILD)/font_data.o: ../kernel/drivers/font_data.c ../kernel/drivers/font.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c -o $@ ../kernel/drivers/font_data.c

$(BUILD)/raster.bapp: raster.c link.ld lib/messages.h ../kernel/fb_info.h ../kernel/version.h $(BUILD)/font_data.o $(LIBNOS) $(LIBMSG)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ raster.c $(BUILD)/font_data.o $(LIBNOS) $(LIBMSG) $(LDLIBS)

# bigmem (Phase 27): helper of the selftest, a 12 MB .bss (see bigmem.c).
$(BUILD)/bigmem.bapp: bigmem.c link.ld $(LIBNOS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ bigmem.c $(LIBNOS) $(LDLIBS)

# abicheck (Phase 29): not in the ramfs; the compat case puts it on the test
# disk, and each release keeps its copy in tools/compat/<X.Y>/.
$(BUILD)/abicheck.bapp: abicheck.c link.ld ../kernel/abi_note.h $(LIBNOS) $(LIBSTDIO) $(LIBC)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ abicheck.c $(LIBC) $(LIBNOS) $(LIBSTDIO) $(LDLIBS)

# install (Phase 32-B): the installer, run from the install media.
$(BUILD)/install.bapp: install.c link.ld ../kernel/disk_api.h $(LIBNOS) $(LIBSTDIO)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ install.c $(LIBNOS) $(LIBSTDIO) $(LDLIBS)

$(BUILD)/forktest.bapp: forktest.c link.ld $(LIBNOS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ forktest.c $(LIBNOS) $(LDLIBS)

# bigprog (Phase 27): a large program for the bigprog test case, NOT put in
# the ramfs. Its 1 MB of initialized data comes from tools/gen_bigprog_data.py;
# objcopy names the symbols after the input file, so it runs inside $(BUILD).
$(BUILD)/bigprog_data.o: ../tools/gen_bigprog_data.py
	@mkdir -p $(BUILD)
	python3 ../tools/gen_bigprog_data.py $(BUILD)/bigprog_data.bin
	cd $(BUILD) && $(OBJCOPY) -I binary -O elf32-i386 -B i386 \
	    --rename-section .data=.data.bigprog,alloc,load,data,contents \
	    bigprog_data.bin bigprog_data.o

$(BUILD)/bigprog.bapp: bigprog.c link.ld $(BUILD)/bigprog_data.o $(LIBNOS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ bigprog.c $(BUILD)/bigprog_data.o $(LIBNOS) $(LDLIBS)

$(BUILD)/selftest.bapp: selftest.c selftest_libc.c link.ld $(LIBNOS) $(LIBSTDIO) $(LIBC)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ selftest.c selftest_libc.c $(LIBC) $(LIBNOS) $(LIBSTDIO) $(LDLIBS)

$(BUILD)/cat.bapp: cat.c link.ld lib/messages.h $(LIBNOS) $(LIBMSG)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ cat.c $(LIBNOS) $(LIBMSG) $(LDLIBS)

clean:
	@rm -rf $(BUILD)

# Header dependencies (0.32): -MMD in CFLAGS writes a .d file next to each
# object or program with the headers it included, so a changed header
# (kernel/abi_note.h, say) rebuilds what uses it.
-include $(wildcard $(BUILD)/*.d $(BUILD)/lib/*.d $(BUILD)/doom/*.d)
