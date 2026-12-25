# Screen files (2D menu and HUD layouts)

Changelog
- 2026-12-23: §2.3: the clamp of the palette is confirmed, and counts by the picture's number of colours.
- 2026-12-23: §2.5a: a group's clip rectangle cuts what is in it, and texts too.
- 2026-12-23: +0x40 is the depth (§2).
- 2026-12-20: polygons are drawn without their origin (§2.4); with it, 35 polygons sat off by their origin
  (the STATE CAR sheets' full-screen panel covered only the top-left quarter: the "dark box").
- 2026-12-02: layout part decoded (§2) from the game's loader (0x205fb0) and drawing code (0x204fc0, 0x205dc0).
  The parse holds on all 533 screen files in the front-end ranges. Sprites, groups and polygons draw correctly
  (our renderer, checked by eye on the help bar, status bar and main menu). Text boxes and the first table are
  open.
- 2026-12-02: swizzled textures now decode (tim2.md §6), so every screen file's atlas can be viewed.
- 2026-12-02: first version, from the data alone. Container rule confirmed on 622 entries; the layout part is not
  decoded yet.

Implementation: `src/formats/screen.cpp` (decoder), `src/menu/screen_view.cpp` (drawing). Tests:
`tests/test_screen.cpp`; disc test `every_screen_file_decodes` (622 files, 15,832 items, every item reachable from
the root exactly once).

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. "Screen file" is our name.

## 1. Container

Little-endian 32-bit words: [C]

| Offset | Field |
|---|---|
| 0 | 12: offset of the layout header (§2.1). The loader adds it to the file start [C] |
| 4 | size of the layout part, in bytes, from the start of the file. Always 4 mod 16, and up to 12 bytes short of where the tables really## 2. Layout part

### 2.1 Header and tables [C]

At offset 12, five 32-bit counts: `n0` (first table), `n1` sprites, `n2` groups, `n3` polygons, `n4` text boxes.
The tables follow back to back, starting at offset 32:

| Table | Records | Size | What |
|---|---|---|---|
| A | `n0` | 20 | **picture slots**: (TIM2 picture, u0, v0, u1, v1), see §2.1a |
| B | `n1 + n2 + n3 + n4` | 12 | **items**: (id, type, index into the type's table) |
| C | `n1` | 104 | sprites |
| D | `n2` | 72 | groups |
| E | `n3` | 268 | polygons |
| F | `n4` | 76 | text boxes |
| G | `n2 + 1` | 20 | **child lists**: (parent, first item, item count, width, height). The last one is the root |

The tables end between 0 and 12 bytes after the layout size field, always before the 16-byte-rounded texture
start. The loader doesn't use the size field for the tables; it computes their positions from the counts. [C]

Item types (B +4): 0 sprite (table C), 1 group (D), 2 polygon (E), 3 text box (F). [C]

### 2.1a Picture slots (table A) [C]

A sprite's picture number (+0x00) is an index into table A, not into the TIM2 directly. The sprite draw code
(0x2044C0) looks the slot up through the screen's run-time copy (+0x9C, 20 bytes per slot) and samples the slot's
TIM2 picture from (u0 × texture width, v0 × texture height) to (u1 × region width, v1 × region height), using the
sprite's +0x4C/+0x50 and +0x54/+0x58. Slots are `i32 picture, f32 u0, v0, u1, v1`.

Most slots are (n, 0, 0, 1, 1): picture n, unchanged. Page 15's list (19,644) has six slots for five pictures:
slot 5 is (4, 1, 0, 0, 1), picture 4 mirrored left to right, which draws the left end of the gold highlight bar.

The draw code skips the slot's u/v and samples (0, 0)–(region) when a flag passed by its caller is 1. Which
callers pass it is not traced. [?]

### 2.2 Common header of sprites, groups, polygons, text boxes (72 bytes) [C for layout, meanings as tagged]

| Offset | Type | Field |
|---|---|---|
| 0x00 | i32 | type-specific: sprite = picture number in the texture; group = its child list (G); polygon = vertex count; text box = font slot 0–3 (font.md §1) [C] |
| 0x04 | i32 | text box: alignment flags (§2.5) [C]. 0 elsewhere |
| 0x08, 0x0C | f32 | x, y, in the parent's space [C] |
| 0x10–0x1C | i32 ×4 | clip rectangle in screen space: left, top, right, bottom. All 0 = none; a 0 right or bottom means 640 or 448 [C from the text code] |
| 0x20, 0x24 | i32 | width, height [C] |
| 0x28, 0x2C | f32 | origin: where the top-left corner sits relative to (x, y) before scaling and rotation, e.g. −w/2 to centre [C] |
| 0x30, 0x34 | f32 | scale x, y [C] |
| 0x38 | f32 | rotation in degrees (0, ±90, 180, 270 on the disc) [I] |
| 0x3C | f32 | opacity, 0–1, multiplied down the tree [C] |
| 0x40 | i32 | 0–15. The draw loop compares it between consecutive items and resets texture state when it changes. The depth, 0 in front and 15 at the back [I: 15 in every backdrop, 9 the price panel, 4 the spec row, 3 the car logos, 0 the windows over them; C for the race, whose dials lie between layers 9 and 7, specs/race_hud.md §1]. Ours: the pages draw their screens in this order |
| 0x44 | i32 | flags, 0 in every file. Bit 3 set at run time hides the item and, for a group, everything under it [C] |

An item's transform is: translate (x, y) · rotate · scale, applied to its local corner points from
(origin x, origin y) to (origin + width, origin + height), then the parent group's transform. [C for translation
and scale, I for rotation order]

### 2.3 Sprites (104 bytes) [C]

The common header, then:

| Offset | Field |
|---|---|
| 0x48 | texture source mode: 1 (every sprite) samples (0, 0)–(+0x54, +0x58) of the picture [C] |
| 0x4C, 0x50 | texture width and height, in texels [C] |
| 0x54, 0x58 | the region sampled in mode 1 [C] |
| 0x5C | **palette** of the picture, clamped to the ones it has by the picture's number of colours (0x20476C) [C]. A stored palette may be longer than its colours |
| 0x60 | blend: 0 opaque, 1 additive, 2 alpha (every sprite), 3 subtractive [C, GS ALPHA values 0x0A/0x48/0x44/0x42] |
| 0x64 | colour 0x00RRGGBB, 0x80 = 1.0; alpha is opacity × 0x80 [C] |

### 2.4 Polygons (268 bytes) [C]

The common header, then at 0x48 the vertex count (4 or 6), and 16 vertex slots of 12 bytes from 0x4C: x, y
(f32, local) and a colour word `0xAARRGGBB` with alpha 0–255 [I for the alpha scale]. The vertices form a
triangle strip: (640, 2), (640, 0), (0, 2), (0, 0) is a rectangle. [C] The vertices are relative to the item's
(x, y) **without** the origin: the polygon draw (0x2048F0) translates the item's matrix by −origin (times the
screen's scale, 1), undoing the +origin the matrix builder (0x203B90) gives every item. The 35 polygons with an
origin on the disc have it at their vertices' top-left corner (e.g. 19,709's full-screen panel at (320, 224),
origin (−320, −224), vertices ±320 × ±224). [C: the code; the real game's STATE CAR sheets, where the panel covers
the screen evenly]

### 2.5 Groups (72 bytes) and text boxes (76 bytes)

A group is the common header alone (72 bytes). Its children are its child list in G (common header +0x00). [C]

A text box is the common header plus a word at 0x48 that is −1 in every file. The screen drawing code doesn't
draw text boxes. Menu code draws a string into one by id (0x222FB0 → 0x202780 → 0x20A080, text.md): it takes the
box's position in screen space, rounded, the box as width × height, the font slot from +0x00, the alignment flags
from +0x04 and the opacity. [C]

Alignment flags (+0x04): horizontal 0x01 left, 0x02 centre, 0x04 right, 0x08 spread; vertical 0x10 top,
0x20 middle, 0x40 bottom, 0x80 spread. Lines are the font's cell height apart. Values on the disc: 0x11, 0x12,
0x14, 0x18, 0x21, 0x22, 0x24. [C] The text colour is palette 0 (black) unless the string switches it (text.md §3).
[C for the default, I for the switch]

### 2.5a Clip rectangles (0x204BD0) [C]

Almost every clip rectangle on the disc is a group's. It cuts everything in the group; an item inside with a rectangle of its own uses that
instead. Texts are drawn apart from the tree: a text box in the root list uses its own rectangle, any other the one of the first group in
the root list that has the text's depth (+0x40). The lists that slide or scroll are cut to their window this way.

### 2.6 Drawing [C]

The game draws a screen from the root child list. Within a child list, items are drawn **from last to first**,
so the first item ends up on top. A group draws its own child list in place. Screens drawn later in a page cover
earlier ones.

is rule exactly; 3 of them have no texture part. [C]

465 other entries also start with the word 12 but don't follow the rule. They sit inside the course blocks and are
a different format. [C]

## 2. Layout part — open

After the three header words come several small counts (for example 3, 2, 1, 0, 2), then records containing
floats such as 1.0. These probably list sprites (texture rectangles), their placement on the 640×448 screen,
and animation. [?] Decoding this is the next step for the menus.

## 3. What they hold

The textures show which screens these are. Examples: [C]

| Entry | Content |
|---|---|
| 19077 | in-race HUD parts (speedometer dials, "mph") |
| 19306 | "L1 SHEET CATEGORY R1" (a sticker or paint menu) |
| 19311 | "SET STAMP" |
| 19320, 19322 | "BBS LONG COURSE / SHORT COURSE" (course select) |
| 19324, 19325 | course names (Hakone, Hiroshima) |
| 19326 | "MAKER SELECT" (car shop) |

Many of their textures use the "swizzled" storage flag (tim2.md §6). They decode correctly since 2026-12-02.

## 4. Related entries

| Entries | What | Tag |
|---|---|---|
| 19042–19060 | short tables: a count, then fixed-size records | [?] |
| 19061–19066 | packs of 6 items | [?] |
| 19068–19071 | glyph data: a header (4, 3, then sizes 22/16/32), then large bodies. Probably fonts at two sizes | [I] |
| 19073 | per-glyph widths (pairs of small 16-bit numbers) | [I] |
| 19074–19076 | text as 16-bit glyph numbers with 0xFFFF separators. 19075 is 1 MB of text | [I] |
