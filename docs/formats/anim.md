# Screen animations (entry 19,722)

Changelog
- 2026-12-06: §4: starting an animation on a given item replaces the keys' items (0x203160); it isn't an offset.
- 2026-12-02: first version, from the data and the game's animation code: start (0x203230), evaluator
  (0x202970), field lookup (0x203390), bank lookup (0x2069B0). All 873 animations parse exactly.

Implementation: `src/formats/anim.cpp`, player in `src/menu/screen_view.cpp`. Tags: **[C]** confirmed,
**[I]** inferred, **[?]** open.

## 1. Bank [C]

Entry 19,722 (stored uncompressed): a 32-bit count *n* (873), *n* 32-bit offsets, then the animations. Animation
*i* starts at `4 · (n + 1) + offset[i]`. The front end loads it once; code refers to animations by number.

## 2. Animation [C]

| Offset | Field |
|---|---|
| 0 | 0 in every animation |
| 4 | length in frames |
| 8 | key count *k* |
| 12 | *k* keys of 32 bytes |

Key:

| Offset | Type | Field |
|---|---|---|
| 0x00 | i32 | item: index into the screen's item table (B) |
| 0x04 | i32 | property (§3) |
| 0x08 | i32 | how the segment *ending* at this key is shaped: 0 linear, 1 curve, 2 hold. 17,478 / 204 / 60 keys on the disc |
| 0x0C | i32 | frame |
| 0x10 | f32 | value (for properties 60 and up, the bits of an unsigned value) |
| 0x14 | f32 | tangent into this key, radians |
| 0x18 | f32 | tangent out of this key, radians |
| 0x1C | i32 | 1, except on most last keys of a track [?] |

Keys of one item and property (a **track**) sit next to each other, in frame order.

## 3. Properties [C]

A property names a field of the item's record (screen.md §2):
- 0–17: the common header's 32-bit words (0 param, 1 param2, 2 x, 3 y, 4–7 clip left/top/right/bottom, 8 width,
  9 height, 10–11 origin, 12–13 scale, 14 rotation, 15 opacity, 16 layer, 17 flags). 2, 3, 10–15 are floats.
- sprites, 18–25: words 0x48–0x64 (23 = palette, 24 = blend, 25 = colour),
- polygons: 27 vertex count, 28–43 vertex x, 44–59 vertex y, 60–75 vertex colour; 76–91 and 92–107 map to
  60–75 again,
- text boxes: 26 = word 0x48.

Polygon properties 108 and up (683 keys on the disc) go through another path in the original that isn't decoded
yet; we ignore them. [?] Disc test `anim_bank_decodes`: 873 animations, 17,742 keys, 17,059 mapped.

Values for properties below 60 are floats in the key and are converted to the field's type when written.

## 4. Playing [C]

Each loaded screen has animation slots. Starting one doesn't evaluate it, and a slot only moves when its owner
advances it (0x2234E0: evaluate if playing, report whether it was), so menu code decides which animations run
when (specs/frontend.md §4.2). Starting an animation sets its time to 0
and a loop flag. Every frame, for each track: with *A* the last key at or before the time *t* and *B* the next
one,
- at *t* = A's frame, the field is set to A's value;
- between A and B, by B's shape: **hold** keeps A's value; **linear** interpolates; **curve** is a cubic Bézier
  from A to B with inner points `A + d · tan(−(out_A + e) / 2)` and `B + d · tan(in_B)`, where
  `d = (frame_B − frame_A) / 300` and `e = −atan2(field − value_A, 60 · (t − frame_A))` uses the field's value from
  the previous frame [C for the formula, I that the feedback is intended]. With small *d* this is an ease-in-out.
  Values closer than 1e-5 don't move.

A widget can start an animation on one item of its choice: 0x203160 (through 0x223580) copies the keys and writes
the given item into every key's item field, so a generic animation (the frame pulse 583, the slider blink 480)
runs on that item whatever item its keys name. [C]

The time then goes up by one. The frame equal to the length is evaluated too (keys on it apply); after that a
looping animation starts again from 0 and the others stop. Unit tests: `tests/test_screen_view.cpp`.
