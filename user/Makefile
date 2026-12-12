# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
# booleos/user/Makefile

CC     = i686-elf-gcc
LD     = i686-elf-ld
OBJCOPY = i686-elf-objcopy
BUILD  = ../build/user

CFLAGS = -m32 \
          -std=c99 \
          -ffreestanding \
          -fno-stack-protector \
          -fno-builtin \
          -nostdlib \
          -O2 \
          -Wall \
          -Wextra \
          -I../kernel

LIBNOS = $(BUILD)/lib/booleos.o
# msg() table: linked only into the programs that print user-facing text
# through it (shell, edit, cat) — every program that links it carries the whole table.
LIBMSG = $(BUILD)/lib/messages.o
# printf family: linked only into the programs that use it (selftest, the SDK samples)
LIBSTDIO = $(BUILD)/lib/nosstdio.o

.PHONY: all clean

all: $(BUILD)/init.elf $(BUILD)/spintest.elf $(BUILD)/shell.elf $(BUILD)/edit.elf $(BUILD)/forktest.elf $(BUILD)/selftest.elf $(BUILD)/cat.elf $(BUILD)/inputmon.elf $(BUILD)/bigmem.elf $(BUILD)/bigprog.elf $(LIBSTDIO)

$(LIBNOS): lib/booleos.c lib/booleos.h
	@mkdir -p $(BUILD)/lib
	$(CC) $(CFLAGS) -c -o $@ lib/booleos.c

$(LIBSTDIO): lib/nosstdio.c lib/booleos.h
	@mkdir -p $(BUILD)/lib
	$(CC) $(CFLAGS) -c -o $@ lib/nosstdio.c

$(LIBMSG): lib/messages.c lib/messages.h
	@mkdir -p $(BUILD)/lib
	$(CC) $(CFLAGS) -c -o $@ lib/messages.c

$(BUILD)/init.elf: init.c link.ld $(LIBNOS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ init.c $(LIBNOS)

$(BUILD)/spintest.elf: spintest.c link.ld $(LIBNOS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ spintest.c $(LIBNOS)

$(BUILD)/shell.elf: shell.c link.ld lib/messages.h ../kernel/version.h $(LIBNOS) $(LIBMSG)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ shell.c $(LIBNOS) $(LIBMSG)

$(BUILD)/edit.elf: edit.c link.ld lib/messages.h $(LIBNOS) $(LIBMSG)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ edit.c $(LIBNOS) $(LIBMSG)

$(BUILD)/inputmon.elf: inputmon.c link.ld lib/messages.h ../kernel/input_event.h $(LIBNOS) $(LIBMSG)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ inputmon.c $(LIBNOS) $(LIBMSG)

# bigmem (Phase 27): helper of the selftest, a 12 MB .bss (see bigmem.c).
$(BUILD)/bigmem.elf: bigmem.c link.ld $(LIBNOS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ bigmem.c $(LIBNOS)

$(BUILD)/forktest.elf: forktest.c link.ld $(LIBNOS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ forktest.c $(LIBNOS)

# bigprog (Phase 27): a large program for the bigprog test case, NOT put in
# the ramfs. Its 1 MB of initialized data comes from tools/gen_bigprog_data.py;
# objcopy names the symbols after the input file, so it runs inside $(BUILD).
$(BUILD)/bigprog_data.o: ../tools/gen_bigprog_data.py
	@mkdir -p $(BUILD)
	python3 ../tools/gen_bigprog_data.py $(BUILD)/bigprog_data.bin
	cd $(BUILD) && $(OBJCOPY) -I binary -O elf32-i386 -B i386 \
	    --rename-section .data=.data.bigprog,alloc,load,data,contents \
	    bigprog_data.bin bigprog_data.o

$(BUILD)/bigprog.elf: bigprog.c link.ld $(BUILD)/bigprog_data.o $(LIBNOS)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ bigprog.c $(BUILD)/bigprog_data.o $(LIBNOS)

$(BUILD)/selftest.elf: selftest.c link.ld $(LIBNOS) $(LIBSTDIO)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ selftest.c $(LIBNOS) $(LIBSTDIO)

$(BUILD)/cat.elf: cat.c link.ld lib/messages.h $(LIBNOS) $(LIBMSG)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T link.ld -o $@ cat.c $(LIBNOS) $(LIBMSG)

clean:
	@rm -rf $(BUILD)
