# TIM2 textures

Changelog
- 2026-12-02: swizzled pictures decoded (§6), confirmed against the game's upload code. All 3,010 come out right
  (disc test `swizzled_tim2_are_smoother_than_plain`). The upper half of the TEX1 field holds the picture's
  position in its texture buffer (§6.2).
- 2026-12-02: the picture-format byte marks swizzled pictures (§6).
- 2026-12-01: where TIM2s live: texture banks in entries 16/17, packs, other containers (§4).
- 2026-12-01: first version. Every TIM2 in BUILD.DAT decodes (disc test `every_tim2_decodes`: 4,701 files, 21,518
  pictures, 0 failures). Colours checked visually on loading screens, HUD parts and sponsor decals.

Implementation: `src/formats/tim2.cpp`. Export: `txrd2rtool tex <iso> <out-dir> [first [count]] [--list] [--opaque]`.
Tags: **[C]** confirmed, **[I]** inferred, **[?]** open.

TIM2 is Sony's standard PS2 texture container. The layout below is the public format; the notes say which parts
this game uses.

## 1. File header (16 bytes, little-endian)

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `TIM2` |
| 4 | 1 | version. Every file on the disc: 4 [C] |
| 5 | 1 | alignment. 0: the first picture follows at offset 16. 1: it starts at offset 128. The disc has 3,371 and 1,330 of each [C] |
| 6 | 2 | picture count. 1,016 files hold more than one picture [C] |
| 8 | 8 | reserved |

## 2. Picture header (at least 48 bytes)

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | total size = header size + image size + palette size. The decoder checks this |
| 4 | 4 | palette (CLUT) size in bytes |
| 8 | 4 | image size in bytes (all mip levels) |
| 12 | 2 | header size: 48 or 128 on this disc. The extra 80 bytes hold mip and user data [C] |
| 14 | 2 | palette colours. May exceed 16 / 256, meaning several palettes |
| 16 | 1 | picture format. High nibble 1 or 3: swizzled pixel data (§6) |
| 17 | 1 | mip levels: 1 almost everywhere, 2–3 in 24 pictures [C] |
| 18 | 1 | palette type: bits 0–5 colour format (1/2/3 = 16/24/32-bit), bit 7 set = CSM2 (linear) |
| 19 | 1 | image type (§3) |
| 20 | 2 | width |
| 22 | 2 | height |
| 24 | 8 | GS `TEX0` register value |
| 32 | 8 | GS `TEX1` register value. This game puts the picture's position in its texture buffer in bytes 36–39 (§6.2) |
| 40 | 4 | GS `TEXA`/`FBA`/`PABE` bits |
| 44 | 4 | GS `TEXCLUT` value |

The image data follows the header, then the palette data. The next picture starts after the palette.

## 3. Image types

| Type | Pixels | Seen on the disc (pictures) |
|---|---|---|
| 1 | 16-bit A1B5G5R5 | none |
| 2 | 24-bit RGB | none |
| 3 | 32-bit RGBA | 68 [C] |
| 4 | 4-bit index, low nibble = left pixel | ~14,200, all with 32-bit palettes [C] |
| 5 | 8-bit index | ~5,000; 32-bit palettes except 54 with 24-bit [C] |

Rows are `ceil(width × bits / 8)` bytes with no padding. Only the top mip level is decoded so far.

**Palette order (CSM1).** A 256-colour palette in CSM1 mode is stored in the GS's swizzled order: within every
block of 32 entries, entries 8–15 and 16–23 swap places. Index *i* reads stored slot
`(i & ~0x18) | ((i & 0x08) << 1) | ((i & 0x10) >> 1)`. With this mapping, the 8-bit loading screens come out with
natural colours. [C] 16-colour palettes are used as stored. [C]

## 4. Where TIM2s are

4,701 TIM2 files in all, always at 16-byte-aligned offsets: [C]

- **198 entries start with a TIM2.** 196 of them are exactly one TIM2 file.
- **Entries 16 and 17 are texture banks.** After their first TIM2 come thousands more, each starting on a
  2048-byte boundary with zero padding between them: 3,400 TIM2 files across the 198 entries (disc test
  `tim2_entries_are_back_to_back_files`).
  - Entry 16 holds 386 sets of 256/128/64/32-pixel squares.
  - Entry 17 holds 415 sets of 512×256 down to 64×32.

  Each set looks like a hand-made mip chain. [I] What they're for is open. [?]
- **682 sit inside pack entries**, always at an item start (pack.md).
- **619 sit inside entries that start with the word 12**, another container format not decoded yet. [?]
- Common sizes: 128×128, 32×32, 64×64, 256×64, 128×64, 256×256. 314 distinct sizes in all.
- Some full-screen images are split into narrower pieces. Entry 1 is a 320×448 left part of a 640×448 screen.
  [I]

## 5. Alpha

- PS2 alpha runs from 0 to 0x80, where 0x80 means opaque. The decoder scales it to 0–255. [C]
- Many textures don't use alpha as opacity. The loading-screen pictures (e.g. entry 3099) have alpha values mostly
  between 0 and 12, with the full image visible only when alpha is ignored. [C] What alpha means for them
  depends on how the game draws them (blend and alpha-test settings, `TEXA`). [?]
- Use `--opaque` to look at the colours alone.

## 6. Swizzled pictures

The picture header byte at +16 is 0 for most pictures. It is 0x10 on 2,255 4-bit pictures and 0x30 on 755 8-bit
pictures. [C] These pictures are stored in the order their pixels take in GS memory after the game uploads them
in a wider pixel format. Read row by row they come out as stripes and blocks. They are common in the menu screen
files (screen.md).

### 6.1 How the game uploads them [C]

The texture upload routine (around 0x151e9c, called from the screen and HUD texture loaders) picks the pixel
format of the transfer from the high nibble of byte +16. The low nibble is ignored.

| High nibble | Condition | Transfer format |
|---|---|---|
| 3 | width and height multiples of 16 | PSMCT32 |
| 1 | width a multiple of 32, height a multiple of 16 | PSMCT16 |
| anything else, or the condition fails | | the picture's own format (plain upload) |

When the transfer format differs from the texture's format (`TEX0.PSM`, PSMT8 or PSMT4 here), the routine halves
the transfer's width, height, x, y and buffer width. So an 8-bit w × h picture goes up as a (w/2) × (h/2)
32-bit image, and a 4-bit one as a (w/2) × (h/2) 16-bit image. Both cover exactly the same bytes as the texture.
The GS then samples them with `TEX0`, as PSMT8 or PSMT4.

On the disc every flagged picture meets its condition, and every 0x30 picture is 8-bit and every 0x10 picture
4-bit. [C]

### 6.2 Position in the texture buffer [C]

The 32-bit word at picture header +36 (the upper half of the TEX1 field) holds the picture's position inside its
texture buffer: x in bits 22–31 and y in bits 12–21. The upload routine uses them as the transfer's destination.
They matter for decoding because the GS order depends on where in a page a pixel sits. Most swizzled pictures
are at (0, 0); some sit lower in a shared buffer (for example at y = 80).

### 6.3 Decoding

`decode_tim2` reproduces the upload with the GS memory model (gs_memory.md): it writes the stored data as the
transfer format at the halved position with the halved buffer width (`TEX0.TBW / 2`), then reads every pixel
back in the texture's format at (x, y) with `TEX0.TBW`. The result is row-ordered palette indices, coloured as
usual (CSM1 palette order still applies to 8-bit pictures). `Tim2Picture::swizzled` records that this happened.

Verification [C]:
- Disc test `every_tim2_decodes`: 21,518 pictures, 3,010 of them swizzled, 0 failures.
- Disc test `swizzled_tim2_are_smoother_than_plain`: neighbouring pixels differ less after rearranging than when
  read row by row for 2,232 pictures. 778 are equal both ways (flat fills such as solid panels). None get
  rougher.
- Visual check: HUD dials, car silhouettes, "SET STAMP", "MAKER SELECT", "BBS LONG COURSE" and the other menu
  labels come out clean.
- Unit tests build swizzled pictures from known ones with the model and decode them back.

## 7. Open

- How the game picks which palette to use when a picture has several: for screen sprites, the sprite's +0x5C
  word (screen.md §2.3), clamped. [I] Other users are open. [?]
- Lower mip levels: decoding, and whether the game uses them. [?]
- The GS register fields (`TEX0`, `TEX1`, `TEXA`) aren't interpreted yet. The renderer (M3) will need them. [?]
