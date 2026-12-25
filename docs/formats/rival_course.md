# What rivals know about a course (`AI` files)

Changelog
- 2026-12-23: first version, from the loader and the rival's driving (specs/rival_driver.md); all 40 files looked at.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). Code:
`src/formats/rival_course.*`.

## 1. Which file [C]

The words at 0x3B3970, eight bytes for each row of the course table: the archive entry for direction 0 (B), then for
direction 1 (A); −1 for none (0x1BCCF0). The files are the entries 19,728 to 19,769. Row 8 has none.

The loader (0x1BC780) takes only files that start with `AI` and version 5. Those of row 7 (19,736 and 19,757) have version 3
and another layout, so on rows 7 and 8 a rival only follows the road. Two entries in between, 19,731 and 19,752, aren't named
by the table and aren't of this format.

## 2. Header, 0x18 bytes

| Offset | Content | |
|---|---|---|
| 0x00 | `A`, `I` | [C] |
| 0x02 | u16 version, 5 | [C] |
| 0x04 | u32 number of points | [C] |
| 0x08 | u32 number of sections | [C] |
| 0x0C | f32 how steady the car was that the speeds were made for, 3.7 to 4.8 (specs/rival_driver.md §4) | [I] |
| 0x10 | not read by the game's driving | [?] |

## 3. Points [C]

After the header, a word for every two segments of the driving line, in its order:

| Bits | Content |
|---|---|
| 0–9 | speed, km/h; 0 to 196 on the disc |
| 10–19 | place across the road from edge a, in thousandths of its width; 25 to 977 |
| 20–31 | what the grip of the car is divided by, in thousandths; 500 to 1,042 |

## 4. Sections [C]

After the points, 0x20 bytes for each bend and each straight, in the line's order. A section begins at the segment at which the
one before it ends. Bytes that aren't used are 0x55.

| Offset | Content |
|---|---|
| 0x00 | u8 1 or 2: a bend one way or the other, seen going up the line; 3: a straight |
| 0x04 | u32 first segment, counted through all areas |
| 0x08 | u32 last segment |
| 0x10 | bend: f32 radius in metres. The driving takes it without its sign; 194 of the 1,720 bends have another sign than the rest of their kind [?]. Straight: f32 ×3, its direction |
| 0x14 | bend: u32 the segment in its middle, at most 8 beside it |

## 5. Beyond the list [C]

The driving looks at the section before or after the car's without asking whether there is one. Before the first it reads the
last points as if they were a section; the port does so too. After the last it reads whatever follows the file in memory; the
port gives a section of kind 0 there.
