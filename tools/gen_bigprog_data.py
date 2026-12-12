#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later WITH LicenseRef-BooleOS-syscall-exception
"""Writes the initialized data of user/bigprog.c: SIZE bytes from the same
LCG the program uses to check them (x = x * 1103515245 + 12345, byte = x >> 24,
seed SEED). Usage: gen_bigprog_data.py <out.bin>"""

import sys

SIZE = 1024 * 1024        # keep equal to BIGPROG_DATA_SIZE in user/bigprog.c
SEED = 0x0027A001         # keep equal to BIGPROG_SEED


def main():
    x = SEED
    out = bytearray(SIZE)
    for i in range(SIZE):
        x = (x * 1103515245 + 12345) & 0xFFFFFFFF
        out[i] = x >> 24
    with open(sys.argv[1], "wb") as f:
        f.write(out)


if __name__ == "__main__":
    main()
