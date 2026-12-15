# The Try It demo

The site's "Try It" page runs BooleOS in the browser with [v86](https://github.com/copy/v86).
Since 1.0.0-rc.1 it runs a demo build, not the release ISO: a BooleOS ISO plus a
second disk with the whole Freedoom, Phase 1 and Phase 2, censored the same way
as the file the release ships (tools/freedoom/README.md).

## Making it

```sh
tools/make_demo.sh <freedoom-0.13.0 dir> <out dir>
```

The Freedoom dir is the unpacked `freedoom-0.13.0.zip` from the Freedoom site
(the sha256 is in tools/freedoom/README.md). The script writes:

| File | What it is |
|---|---|
| `booleos-demo.iso` | BooleOS built with `NO_FREEDOOM=1`: the boot image has no `freedoom1.wad`, so the disk's whole game is the one DOOM finds under that name (the boot image's files come first) |
| `freedoom-disk.img` | 80 MB FAT32 with `freedoom1.wad`, `freedoom2.wad` (both censored) and `freedoom-license.txt`, which says the files are modified and carries Freedoom's licence |
| `parts/` | the disk in 1 MB files, each compressed with zstd: `freedoom-disk-0-1048576.img.zst`, `freedoom-disk-1048576-2097152.img.zst`, ... |
| `booleos-demo-X.Y.Z.zip` | the ISO and `parts/`, attached to the GitHub Release beside the release zip |
| `SHA256SUMS` | of the ISO, the disk and the demo zip |

Build it from the tag's tree. The site's build takes the newest release that
has a demo zip, a release candidate included.

The release ISO stays as it is: one level of Phase 1, cut down, so the game
file is never most of the ISO.

## On the page

v86 boots the ISO as a CD and gives the disk as the first hard disk. With
`use_parts` it downloads only the 1 MB parts BooleOS reads, so the page starts
fast and the game loads when DOOM opens it; v86 unpacks the zstd parts in a
Web Worker.

```js
new V86({
    wasm_path: "v86.wasm",
    bios: { url: "seabios.bin" },
    vga_bios: { url: "vgabios.bin" },
    memory_size: 256 * 1024 * 1024,
    vga_memory_size: 16 * 1024 * 1024,
    cdrom: { url: "booleos-demo.iso" },
    hda: {
        url: "v1.0.0-rc.1/freedoom-disk.img.zst",   // the parts sit next to it
        size: 80 * 1024 * 1024,
        async: true,
        use_parts: true,
        fixed_chunk_size: 1024 * 1024,
    },
    boot_order: 0x123,                  // CD first: v86 boots the hard disk first when there is one
    autostart: true,
});
```

The parts are named from the `url`: v86 drops the extension, adds
`-<start>-<end>` and puts the extension back. No `?v=` can go on that URL (it
would become part of the extension), so the folder carries the version.

In BooleOS the DOOM tile in Raster lists both WADs; Phase 2 is the Doom II
game (32 levels). A WAD the user brings on a disk of their own is not touched.

## Testing it

The `doom` case plays Phase 1 and Phase 2 under QEMU when `DOOM_WAD` names
them (docs/testing.md). The demo itself is checked by hand:

- under QEMU, the demo ISO with `freedoom-disk.img` as its disk boots and
  `doom -iwad freedoom1.wad` and `freedoom2.wad` reach the game;
- in v86 under Chrome, on the site's own page, with the disk in parts: the
  DOOM tile in Raster, both phases, a new game reaches the first level.

The default GRUB entry boots into Raster, not to a shell prompt, so a script
that types a command waits forever; drive Raster instead. A first test under
Node failed that way. Node also cannot run the zstd parts (no `Worker`).
There is no CI case for v86.
