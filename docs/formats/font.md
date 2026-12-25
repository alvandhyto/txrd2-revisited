# Fonts and glyph widths

Changelog
- 2026-12-02: first version, from the data and the game's font loader (0x20A6D0, 0x208E40), width table callback
  (0x208CA0) and line-width code (0x20AAC0).

Implementation: `src/formats/font.cpp`, drawing in `src/menu/text_draw.cpp`. Tests: `tests/test_font_text.cpp`
(disc test `font_slots_load`: all four slots load with their widths). Tags: **[C]** confirmed, **[I]** inferred, **[?]** open.

## 1. Font slots [C]

The front end loads fonts into numbered slots. Slots 0–3 come from a table of entries at 0x3C5210, slots 5 and 6
are fixed:

| Slot | Entry | Kind | Cell |
|---|---|---|---|
| 0 | 19,072 | TIM2 picture font, 512 × 208, 4-bit, 7 palettes | 32 × 16 |
| 1 | 19,067 | TIM2 picture font, 256 × 320, 4-bit, 6 palettes | 24 × 16 |
| 2 | 19,069 | bitmap font (§3), 2,080 glyphs | 16 × 16 |
| 3 | 19,068 | bitmap font (§3), 2,070 glyphs | 22 × 22 (stored 32 × 22) |
| 5 | 19,071 | bitmap font, 736 glyphs | 16 × 16 |
| 6 | 19,070 | bitmap font, 460 glyphs | 22 × 22 |

The cell sizes of slots 0 and 1 are the integers at 0x3C5220 (32, 16, 24, 16). [C] A text box's common header
+0x00 picks the slot (screen.md §2.5). [C]

## 2. Glyph numbers [C]

Text is a list of 16-bit glyph numbers (text.md). A glyph number is a cell index in every font: cell 0 is a space,
1–10 the digits, 11–36 punctuation, 37–62 `A`–`Z`, 63–88 `a`–`z`, then symbols and accented letters. In a TIM2
font the cells run left to right, top to bottom, `width / cell width` per row.

## 3. Bitmap fonts (19,068–19,071) [C]

| Offset | Field |
|---|---|
| 0x00 | 4: bits per pixel |
| 0x04 | 3 [?] |
| 0x08, 0x0C | glyph width and height |
| 0x10, 0x14 | stored cell width and height (row stride = stored width / 2 bytes) |
| 0x20 | offset of the first glyph cell |
| 0x24 | offset of the palettes |
| 0x28 | bytes per glyph cell |
| 0x2C | bytes per palette (64: 16 colours × RGBA) |

Six palettes sit between the palette offset and the first cell. Glyph cells follow back to back, 4-bit, low
nibble = left pixel. [C]

## 4. Palettes [C]

Every palette, in both kinds of font, is the same scheme: the two low bits of a pixel are the coverage of a black
drop shadow, the two high bits the coverage of the text colour, with alpha rising with coverage (PS2 alpha, 0x80 =
opaque). The palettes differ only in the text colour. In slot 0: 0 black, 1 light grey, 2 gold, 3 red, 4 navy,
5 dark grey, 6 sky blue.

## 5. Glyph widths (19,073) [C]

A 16-bit count *n* (198), then four lists of *n* + 1 signed 16-bit advances, for slots 0, 1, 2 and 3 in that
order. A glyph past the end of its slot's list advances by the font's cell width.
