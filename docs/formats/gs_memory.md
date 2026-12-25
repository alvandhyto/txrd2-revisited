# GS local memory layout

Changelog
- 2026-12-02: first version: page, block and column layouts for PSMCT32, PSMCT16, PSMT8 and PSMT4; used to decode
  swizzled TIM2 pictures (tim2.md §6).

Implementation: `src/formats/gs_memory.cpp` (`gs_pixel_address`, `GsMemory`). Tests: `tests/test_gs_memory.cpp`.
Tags: **[C]** confirmed, **[I]** inferred, **[?]** open.

This is hardware, not game data: how the PS2's Graphics Synthesizer arranges pixels in its 4 MiB of local memory.
We need it because the game stores some textures in the order they land in GS memory after an upload in a
different pixel format (tim2.md §6).

## 1. Units

- Memory is split into **pages** of 8 KiB. A page is 32 **blocks** of 256 bytes. A block is 4 **columns** of
  64 bytes.
- A buffer is given by a base address in blocks (`TBP`/`DBP`) and a width `BW` in units of 64 pixels.
- Pages of a buffer are laid out row by row, `BW` pages across for 32- and 16-bit formats and `BW / 2` across
  for 8- and 4-bit formats (their pages are 128 pixels wide).

| Format | Page (pixels) | Block (pixels) | Blocks across × down | Column (pixels) |
|---|---|---|---|---|
| PSMCT32 | 64 × 32 | 8 × 8 | 8 × 4 | 8 × 2 |
| PSMCT16 | 64 × 64 | 16 × 8 | 4 × 8 | 16 × 2 |
| PSMT8 | 128 × 64 | 16 × 16 | 8 × 4 | 16 × 4 |
| PSMT4 | 128 × 128 | 32 × 16 | 4 × 8 | 32 × 4 |

All four fill a page completely, so the same 8 KiB hold 2,048 PSMCT32 pixels, 4,096 PSMCT16 pixels, 8,192 PSMT8
pixels or 16,384 PSMT4 pixels. Because each format orders its pixels differently, data written in one format
and read in another comes out rearranged.

## 2. Blocks inside a page

Block numbers, by block row (top to bottom) and block column (left to right):

PSMCT32 and PSMT8 (8 × 4 blocks):

```
 0  1  4  5 16 17 20 21
 2  3  6  7 18 19 22 23
 8  9 12 13 24 25 28 29
10 11 14 15 26 27 30 31
```

PSMCT16 and PSMT4 (4 × 8 blocks):

```
 0  2  8 10
 1  3  9 11
 4  6 12 14
 5  7 13 15
16 18 24 26
17 19 25 27
20 22 28 30
21 23 29 31
```

## 3. Pixels inside a block

Columns are stacked top to bottom in a block. Inside a column, for a pixel at (x, y) relative to the block:

- **PSMCT32** (unit: 32-bit word): column `c = y / 2`, row `r = y % 2`, `i = x`. Word
  `16c + 4·(i / 2) + (i % 2) + 2r`. So the first row of a column holds words 0 1 4 5 8 9 12 13.
- **PSMCT16** (unit: 16-bit halfword): the PSMCT32 word for `i = x % 8`, doubled, plus 1 for the right half of
  the column (`x ≥ 8`). Column base `32c`.
- **PSMT8** (unit: byte): column `c = y / 4`, row `r = y % 4`, group `g = x / 8`, and
  `j = (x % 8 + 4·((r / 2) xor (c % 2))) % 8`. Byte
  `64c + (r / 2) + 8·(r % 2) + 2g + 16·(j / 2) + 4·(j % 2)`.
  In words: the two lower rows of a column start half a group later than the two upper rows, and which half is
  shifted alternates from column to column.
- **PSMT4** (unit: 4-bit nibble, low nibble first): same shape with `g = x / 8` from 0 to 3. Nibble
  `128c + (r / 2) + 16·(r % 2) + 2g + 32·(j / 2) + 8·(j % 2)`.

Checks [C]: each layout is a permutation of its page (unit test `gs_pages_are_permutations`). The PSMT8
layout agrees, on 128 × 64 and 128 × 128 test pictures, with an independently written formula for 8-bit
unswizzling. The PSMCT16 and PSMT4 layouts are confirmed by the game's data: all 2,255 4-bit swizzled pictures
come out clean through them (tim2.md §6).
