# Graphics: Cathode and Raster (Phase 28)

Up to 0.27.0 BooleOS drew only in VGA text mode (80x25 cells at 0xB8000).
Phase 28 moves the screen to a linear framebuffer that GRUB sets up, with
two parts:

- **Cathode** (28-A), the framebuffer driver in the kernel
  (`kernel/drivers/cathode.c`): finds the framebuffer, maps it, and draws
  pixels, rectangles and font glyphs. The console is drawn on it.
- **Raster** (28-B), the graphical launcher (`user/raster.c`): a program
  that takes the screen, draws a grid of tiles and starts programs from it
  with the keyboard or the mouse.

## Getting a framebuffer from GRUB

There is no graphics driver. The Multiboot2 header (`arch/x86/boot/boot.asm`)
carries a framebuffer tag that asks GRUB for 1024x768 at 32 bits per pixel,
marked optional. GRUB switches the mode before it jumps to the kernel and
passes the result in the boot information (tag 8). `boot_get_framebuffer()`
(`arch/x86/boot_info.c`) accepts it only when it is a direct-color (RGB)
framebuffer of 24 or 32 bits with a sane pitch; anything else counts as
"no framebuffer", and the kernel stays in text mode, as before.

A framebuffer above 4 GB is accepted when the CPU has PSE-36 (CPUID.1:EDX
bit 17): UEFI firmware on newer laptops can put the GOP framebuffer there,
and before 0.35.0 the kernel refused it and fell back to VGA text mode,
which under UEFI is a black screen. Such a framebuffer is not drawn before
paging (its address does not fit a 32-bit pointer); the console cells are
kept and drawn once `vmm_map_mmio64()` has mapped it with 4 MB pages whose
PDE carries physical address bits 32-39 (up to 1 TB). QEMU cannot give a
framebuffer above 4 GB, so that path is checked on real hardware only.

GRUB entries (`tools/grub.cfg.in`):

| Entry | Screen |
|---|---|
| `BooleOS vX.Y.Z` (default) | framebuffer when GRUB can set one; the shell opens Raster first |
| `BooleOS (GUI debug)` | nightly builds only: framebuffer, `debug` serial detail, the shell without Raster |
| `BooleOS (Safe Mode)` | VGA text mode (`gfxpayload=text`) on a BIOS; under UEFI the framebuffer |
| `BooleOS (text mode)` | VGA text mode on a BIOS, for a machine whose framebuffer does not work; under UEFI the framebuffer |
| `BooleOS vX.Y.Z (previous release)` | VGA text mode on a BIOS, like every version before 0.28.0; under UEFI the framebuffer |

Safe Mode stays in text mode on a BIOS on purpose: it must work when the
newest code does not, and the framebuffer console is new code. UEFI has no
VGA text mode at all: `gfxpayload=text` there gives the kernel no usable
screen, and 0.34.0 showed a black screen with GRUB's cursor on a real UEFI
laptop. Since 0.35.0 those entries set `gfxpayload=text` only when
`$grub_platform` is not `efi`; under UEFI they keep GRUB's framebuffer and
the kernel draws the same 80x25 text console on it. The `uefi_boot` test
case boots every entry under OVMF.

## Cathode

- Before paging, Cathode writes through the physical address GRUB gave.
  `main.c` suspends it just before `vmm_init()` and then maps the
  framebuffer with `vmm_map_mmio()` (the kernel's MMIO window, Phase 27-A);
  only after that does it draw again (`cathode_map()`, then `vga_repaint()`).
  If the mapping fails, the screen keeps what it showed and the console goes
  on on the serial port (`[FB] could not map the framebuffer...`).
- Colors are `0x00RRGGBB` everywhere. Cathode converts them to the
  framebuffer's own layout from the red, green and blue positions GRUB
  reported, so a BGR framebuffer works the same.
- Primitives: `cathode_put_pixel()`, `cathode_fill_rect()`,
  `cathode_draw_glyph()` (a font glyph at an integer scale) and
  `cathode_blit_row()` (one row of pixels, used by `SYS_FB_BLIT`). All clip
  to the screen.

The boot log says which screen was used:

```
[FB]   Framebuffer 1024x768x32 at 0xFD000000, 80x25 console, font scale 2
[FB]   VGA text mode, 80x25
```

## The console on the framebuffer

The console stays 80x25 cells. `kernel/drivers/vga.c` keeps the cells in
`console_screen` and, on the framebuffer, draws each cell that changed
with Cathode instead of writing 0xB8000:

- The font is BooleOS's own 5x8 bitmap font, `tools/font/booleos-5x8.txt`
  (drawn for the project, no third-party font). `tools/gen_font.py` turns it
  into `kernel/drivers/font_data.c`, which is committed; `make -C tools
  font` regenerates it, and the test case `source_rules` fails if the two
  differ.
- A cell is (5 + 1) x (8 + 2) pixels times the font scale: scale 2 when the
  screen has room for 80x25 cells of 12x20 pixels (1024x768 does), else 1.
  The 80x25 area is centered and the rest of the screen is black.
- The 16 colors are the usual VGA palette, so every color attribute the
  console already used looks the same.
- The cursor is a bar under the current cell, in the cell's text color.

`console_screen` starts with a magic (`"CELL"`) and an `on_framebuffer`
flag: the test harness reads the cells from there on the framebuffer, and
from 0xB8000 in text mode (`tools/test/qemu_driver.py`, `screen_raw()`).

## A program takes the screen

Three system calls (numbers 40 to 42, `docs/syscalls.md`, structures in
`kernel/fb_info.h`, libnos wrappers in `user/lib/booleos.h`):

- `SYS_FB_INFO` fills an `fb_info_t`: width, height, bits per pixel and the
  pid that has the screen (0 when the console has it). -1 in text mode.
- `SYS_FB_TAKE(1)` gives the screen to the calling process. The console
  keeps receiving text into its cells but stops drawing. `SYS_FB_TAKE(0)`
  gives it back and the console draws all its cells again. A process that
  exits with the screen gives it back too (`process_exit()`). Only one
  process has it at a time; a second one gets -1.
- `SYS_FB_BLIT(rect, pixels)` copies a block of `0x00RRGGBB` pixels to the
  screen, clipped, only while the caller has it. `rect.pitch` is the
  distance between rows of the source in pixels; pitch 0 repeats the first
  row, which fills a rectangle from one row of pixels. `rect.reserved` must
  be 0, so the structure can grow later ([compatibility.md](compatibility.md), R5).

There is no window system: one program has the whole screen, or the
console does.

What a program writes to the console (fd 1) while it has the screen goes to
the serial log only: the console is behind the picture, and the text would
otherwise show up in it when the console comes back (Phase 28).

When the kernel takes a CPU exception, the crash handler takes the screen
back before it prints (`console_reclaim_screen()`), so the crash text is
seen even over a program's picture (test case `framebuffer`, `crash fb`).
- The program that has the screen also has the keyboard (since 0.34): `read` on fd 0, `read_raw` and `input_event` of every other process wait, or return nothing for a non-blocking call, until the screen is given back. Before, a graphical program started with `run`, which the shell does not wait for, shared its keys with the shell.

## Raster

`raster` in the shell starts it in the foreground. It refuses to run in
text mode and on screens bigger than 1280x1024 (its back buffer is a
static array of that size).

- A title bar, the version on the right, and a grid of tiles. The tiles
  come from two lists, read when Raster starts: `raster.apps` in the ramfs
  (edit, inputmon, selftest, forktest, shell, DOOM) and then `/apps.txt` on the
  disk, if there is one. The exit tile is always the last one.
- A list has one entry per line, `program|label|description|arguments`, for
  example `edit|editor|change a text file`. The arguments are optional
  (since 1.0.0-rc.1) and go to the program as they are, except a `{.ext}`
  in them: Raster then lists the files of the disk's top directory whose
  names end in `.ext` (any case) as tiles, with `back` last, under the title
  `<label>: pick a file`, and puts the name of the one picked there. One
  file is taken without asking; none gives `raster: no file of this kind
  on the disk: .ext` on the console and a key brings Raster back. Serial
  gets `raster: files to pick: N .ext` and `raster: running <program>
  <arguments>`. The DOOM tile is `doom|DOOM|...|-iwad {.wad}`. The label and the description are
  optional (the label defaults to the program name), spaces around the
  fields are trimmed, labels are cut at 12 characters and descriptions at
  38, and blank lines and lines starting with `#` are skipped. Raster takes
  up to 64 tiles; past that it prints `raster: list full, ignored the rest
  of <file>` on serial.
- The grid fits the screen: as many 240x128 columns and rows as the screen
  holds between the title and the hint (3x3 at 1024x768, 2x2 at 640x480).
  When there are more tiles than that, they go on pages: `page N of M` and
  a `<` and a `>` button appear at the bottom, and serial gets `raster: page
  N of M` at each change. At start serial gets `raster: entries N, CxR per
  page, pages P`.
- Arrows move the selection and cross pages (Right on the last tile of a
  page, or Down from its last row, goes to the next page). PgUp and PgDn go
  to the first tile of the previous or next page, Home and End to the first
  and last tile. Enter runs the selected tile. The USB mouse moves a
  pointer; hovering a tile selects it, a left click runs it, and a click on
  `<` or `>` turns the page. Esc, the Super key, or the exit tile, leaves
  Raster. The Super key also opens Raster from anywhere, see
  [input.md](input.md), "Super key".
- A tile whose program is not there prints `raster: cannot run <name>` and
  waits for a key, like any program that ends.
- Running a tile gives the screen back to the console, runs the program
  with the console as its screen, waits for it, prints `raster: press a key
  to go back` and, after a key or a mouse button, takes the screen again.
- Raster draws into its back buffer and sends only what changed with
  `SYS_FB_BLIT`. The pointer is drawn over the screen, never into the back
  buffer, so hiding it is a blit of the buffer under it.

## Tests

- `framebuffer`: the `[FB]` line, the console's cells on the framebuffer,
  the screen's pixels compared with the cells drawn with the font and the
  palette, `crash fb` (the crash text is on the screen while a program had
  it), and the `BooleOS (text mode)` entry booting in VGA text mode.
- `raster`: keys and the USB mouse in Raster, checked on the screen's pixels
  and on serial, a program run from a tile and back, and no key left over
  in the shell afterwards. A second boot adds an `/apps.txt` with 21
  entries (28 tiles, four pages) and checks the paging with the keys and
  the `<` button, a tile from the file running its program and a missing
  program refused.
- `super_key`: the Super key opens Raster over the shell prompt, over a
  program started from the shell and over a program started from Raster,
  closes it again, and the program underneath gets none of the keys meant
  for Raster.
- `source_rules`: `font_data.c` matches the font file.

## Not done

- No window system, no second program on the screen at the same time, no
  Alt+Tab (ROADMAP, "After 1.0: windows").
- Modes other than 24 and 32 bits per pixel are refused (text mode).
- The framebuffer resolution is the one GRUB picks for 1024x768; there is
  no mode switch after boot.
