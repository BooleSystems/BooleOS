# SPDX-License-Identifier: MIT
# booleos/sdk/Makefile — builds BooleOS programs from outside the kernel tree.
#
#   make                  build every *.c in this directory to build/<name>.bapp
#   make hello.bapp       build just one
#   make inject PROG=hello   copy build/hello.bapp into the BooleOS disk image
#                         (build/disk.img at the repo root) without rebuilding
#                         the ISO; then in BooleOS:  run hello.bapp
#   make clean
#
# It reuses the SAME compiler flags, linker script (user/link.ld) and library
# sources (user/lib/) as the programs shipped with the system, so a program built
# here has exactly the format the kernel's loader expects: a 32-bit little-endian
# ELF32 executable linked at 0x01000000 with entry point `_start`. Nothing here
# is duplicated on purpose — if the format ever changes, only user/ changes.
#
# (-I$(ROOT)/kernel is only for kernel/syscall.h: libnos takes the syscall
# numbers from there. user/lib/arch/$(ARCH) holds the only machine code of
# libnos, see docs/compatibility.md.) Needs the i686-elf-gcc cross-compiler (docs/setup.md).

ROOT  ?= ..
USER   = $(ROOT)/user
BUILD  = build

ARCH   = x86
CC     = i686-elf-gcc
# Floating point is allowed: the kernel saves the x87/SSE registers of every
# program since 0.31 (docs/compatibility.md, R11). The default target is
# i686, so float math is x87; ask for SSE with -msse2 -mfpmath=sse.
CFLAGS = -m32 -std=c99 -ffreestanding -fno-stack-protector -fno-builtin \
         -nostdlib -O2 -Wall -Wextra -I$(USER)/lib -I$(ROOT)/kernel \
         -I$(USER)/lib/include \
         -I$(USER)/lib/arch/$(ARCH)

LINK   = $(USER)/link.ld
# libnos: the syscall wrappers + string helpers (always linked); the printf
# family (linked here because the samples use it — drop it if you don't).
LIBNOS   = $(BUILD)/lib/booleos.o
LIBSTDIO = $(BUILD)/lib/nosstdio.o

# The C library (<stdio.h>, <stdlib.h>, <string.h>, docs/sdk.md): an
# archive, so a program carries only what it uses.
LIBC      = $(BUILD)/lib/libnosc.a
LIBC_OBJS = $(addprefix $(BUILD)/lib/,nosstring.o nosalloc.o nosstdlib.o nosfile.o)
AR        = i686-elf-ar

SRCS  = $(wildcard *.c)
ELFS  = $(patsubst %.c,$(BUILD)/%.bapp,$(SRCS))

.PHONY: all clean inject
all: $(ELFS)

$(LIBNOS): $(USER)/lib/booleos.c $(USER)/lib/booleos.h $(USER)/lib/arch/$(ARCH)/nos_arch.h $(ROOT)/kernel/abi_note.h
	@mkdir -p $(BUILD)/lib
	$(CC) $(CFLAGS) -c -o $@ $<

$(LIBSTDIO): $(USER)/lib/nosstdio.c $(USER)/lib/booleos.h
	@mkdir -p $(BUILD)/lib
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/lib/nos%.o: $(USER)/lib/nos%.c $(USER)/lib/booleos.h
	@mkdir -p $(BUILD)/lib
	$(CC) $(CFLAGS) -c -o $@ $<

$(LIBC): $(LIBC_OBJS)
	rm -f $@
	$(AR) rcs $@ $(LIBC_OBJS)

$(BUILD)/%.bapp: %.c $(LINK) $(LIBNOS) $(LIBSTDIO) $(LIBC)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -T $(LINK) -o $@ $< $(LIBC) $(LIBNOS) $(LIBSTDIO) -lgcc

# `make hello.bapp` as a shortcut for `make build/hello.bapp`
%.bapp: $(BUILD)/%.bapp
	@true

# Copies build/$(PROG).bapp into the root of the BooleOS disk image with mcopy
# (the tools/ `inject` target). Host-side only; do not run while QEMU has the
# image open. Long names work since 0.35 (hello -> hello.bapp).
inject: $(if $(PROG),$(BUILD)/$(PROG).bapp)
	@test -n "$(PROG)" || { echo "usage: make inject PROG=<name>   (builds build/<name>.bapp first)"; exit 1; }
	$(MAKE) -C $(ROOT)/tools inject FILE=$(CURDIR)/$(BUILD)/$(PROG).bapp NAME=$(PROG).bapp

clean:
	rm -rf $(BUILD)
