# Format: PS2 memory card images (PCSX2 `.ps2`)

Changelog
- 2026-12-14: first version, for importing a player's saves (`txrd2rtool card-import`). Checked on the user's own
  PCSX2 card (8 MB, with spare bytes), which holds this game's system data.

Sony's memory card filesystem, as PCSX2 stores a card in one file. This is the console's format, not the game's;
our reader (`src/save/ps2_card_image.cpp`) only reads it. Tags: **[C]** confirmed on a real card, **[I]** inferred.

## 1. Pages and clusters [C]

The image is the card's pages in order. A page is 512 bytes, followed in PCSX2's 8 MB images by 16 spare (ECC)
bytes (8,650,752 = 16,384 × 528); images without the spare bytes are 512 bytes per page. Two pages make a cluster
(1,024 bytes).

## 2. Superblock (cluster 0) [C]

| Offset | Field |
|---|---|
| 0x00 | "Sony PS2 Memory Card Format " (28 bytes), then the version "1.2.0.0" |
| 0x28 | u16 page size (512) |
| 0x2A | u16 pages per cluster (2) |
| 0x2C | u16 pages per erase block (16) |
| 0x30 | u32 clusters on the card (8,192) |
| 0x34 | u32 first cluster of the allocation area (41); file clusters are counted from here |
| 0x38 | u32 end of the allocation area |
| 0x3C | u32 root directory's first cluster (relative to the allocation area) |
| 0x40, 0x44 | backup blocks |
| 0x50 | u32 × 32: the indirect FAT clusters |
| 0x150 | u8 card type (2), 0x151 flags |

## 3. FAT [C]

Each cluster holds 256 32-bit entries. Entry n of the FAT (n = a relative cluster) is found through the indirect
list: indirect cluster = list[(n / 256) / 256], FAT cluster = its entry (n / 256) mod 256, then entry n mod 256.
Bit 31 = in use; the rest is the next cluster, 0x7FFFFFFF ending the chain (0xFFFFFFFF in all).

## 4. Directory entries [C]

512 bytes each, two per cluster, read along the directory's cluster chain:

| Offset | Field |
|---|---|
| 0x00 | u16 mode: 0x8000 exists, 0x0020 directory, 0x0010 file (0x8427 / 0x8497 seen) |
| 0x04 | u32 length: bytes for a file, entries for a directory |
| 0x08 | creation time (8 bytes) |
| 0x10 | u32 first cluster (relative) |
| 0x14 | u32 entry index in the parent [I] |
| 0x18 | modification time (8 bytes) |
| 0x20 | u32 attributes |
| 0x40 | name, 32 bytes, NUL-padded |

Every directory starts with "." and ".."; the root's "." holds the number of root entries.

## 5. This game on a real card [C]

The user's card holds `BASLUS-21394-SYS.00/` with `BASLUS-21394-SYS.00` (138,808 bytes: the data file of
memcard.md §2), `icon.00` (27,806) and `icon.sys` (964). `card-import` copies each `BASLUS-21394*` folder into a card
folder (memcard.hpp `CardFolder`); our build loads it at boot like the PS2 (checksum and size checks pass).
