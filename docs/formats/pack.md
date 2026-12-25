# Pack: multi-item container

Changelog
- 2026-12-01: first version, from the data alone (the game's loaders for it aren't studied yet). Layout confirmed by
  the disc test `pack_items_line_up_with_embedded_tim2`.

Implementation: `src/formats/pack.cpp`. Listing: `txrd2rtool pack <iso> <index>`.
Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. "Pack" is our name; the game's name for it is unknown.

## 1. Layout

All fields are little-endian 32-bit. [C]

| Offset | Field |
|---|---|
| 0 | item count *n* (1 or more) |
| 4 | *n* item offsets, from the start of the pack, ascending, each a multiple of 16 |
| then | zero bytes up to the first item |

The first item always starts at `round_up(4 + 4n + 4, 16) + 16`. So after the table there's at least one zero
word, padding to 16 bytes, and 16 more zero bytes. All 3,270 packs on the disc follow this exactly. [C]

An item runs from its offset to the next item's offset; the last one runs to the end of the pack. Items can be
empty-sized only in principle; none are on the disc. [C]

## 2. Recognising a pack

Packs carry no magic number. The game knows from context which entries are packs. We recognise one by its exact
shape: count, first-item position, zero padding, aligned ascending offsets inside the data.

Why we trust this:
- 3,270 archive entries have that shape. [C]
- Every TIM2 embedded in them (682) starts exactly at an item or at an item of a nested pack. None fall
  elsewhere. [C] Random data passing the shape check couldn't line up like that.

## 3. Items seen

| Kind | Items | Notes |
|---|---|---|
| XVI0 model data (`0IVX` magic) | 3,112 | format not decoded yet [?] |
| TIM2 texture | 679 + 3 in nested packs | |
| nested pack | 441 | e.g. a pack of 32 XVI0 items of 1,040 bytes each |
| `EDIH` | 69 | unknown [?] |
| other data | 3,602 | unknown [?] |

Most common item patterns (one letter per item: X = XVI0, T = TIM2, P = pack, b = other):

| Pattern | Entries |
|---|---|
| `Xb` | 2,535 |
| `XT` | 285 |
| `bTPb` | 130 |
| `XTbPbbb` | 85 |
| `XTb` | 40 |

## 4. Where packs are

- Indices 42–2,866 are almost all packs (2,825 entries). Mostly `Xb`: an XVI0 item and a data item. [C]
  Probably car models and parts. [I]
- Indices 18,735–18,860 (126) and 18,961–19,000 (40) are packs. [C]
- A few others are scattered. See [../CONTENT_MAP.md](../CONTENT_MAP.md).
