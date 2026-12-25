# BUILD.TOC / BUILD.DAT: main asset archive

Changelog
- 2026-12-01: first version. Layout confirmed on the NTSC-U disc by the disc tests in `tests/test_disc.cpp`.
- 2026-12-01: studied the game's own archive code (M1 tools). Added the header stamp check (§2.1), the tag field
  layout and meaning (§2.3), how external entries really get their sectors (§2.4), and how the game uses the
  archive (§3).

Implementation: `src/disc/build_archive.cpp`. Tags: **[C]** confirmed, **[I]** inferred, **[?]** open.
Addresses are NTSC-U (`SLUS_213.94`) virtual addresses. Our names for the original's functions are in
`tools/re/labels_us.tsv`.

## 1. Files

| Disc file | Size (NTSC-U) | Role |
|---|---|---|
| `BUILD.TOC` | 317,920 bytes | index: header plus fixed-size records |
| `BUILD.DAT` | 1,789,513,728 bytes | entry data, sector-aligned |

The executable names both files as `\BUILD.TOC;1` and `\BUILD.DAT;1`, at 0x3D6698 and 0x3D66A8. [C]
Entries have no names. The game refers to them by index (§3). [C]

## 2. BUILD.TOC

All fields are little-endian 32-bit. [C]

### 2.1 Header (16 bytes)

| Offset | Field |
|---|---|
| 0 | entry count. NTSC-U: 19,869. The file size is exactly 16 + 16 × count [C] |
| 4, 8, 12 | build stamp [C] |

The executable carries its own copy of the whole 16-byte header, at 0x3B3200. When it opens the archive
(`archive_open`, 0x1A1400), it:
- checks that BUILD.TOC is exactly 16 + 16 × count bytes, using the count from that copy, and
- compares the first 16 bytes of the TOC it reads with the copy.

If either check fails, the archive is treated as unavailable. [C] So the three stamp words tie a TOC to one build
of the executable. Their values aren't written here because they would trip the code guard; `txrd2rtool info`
prints them.

### 2.2 Entry (16 bytes, one per index)

| Offset | Field |
|---|---|
| 0 | first sector, counted in 2048-byte sectors from the start of BUILD.DAT. The game adds it to BUILD.DAT's sector on the disc [C] |
| 4 | stored size in bytes: what occupies BUILD.DAT [C] |
| 8 | unpacked size. Non-zero means the stored bytes are one UCL container (ucl_nrv2b.md) that unpacks to exactly this many bytes. 0 means stored as-is. The game's read requests set a "compressed" flag exactly when this is non-zero [C] |
| 12 | tag (§2.3) [C] |

Every entry except the externals (§2.4) follows the same rules: [C]
- Entries appear in sector order with no gaps. Each starts at the sector right after the previous one ends.
- Every compressed entry is exactly one UCL container, with its end marker as the last stored byte.

NTSC-U counts: 19,603 compressed, 195 raw, 71 external.

### 2.3 Tag (offset 12)

The tag is three packed fields. [C] (from `archive_find_slot`, 0x188830)

| Bits | Field | Meaning |
|---|---|---|
| 0–15 | slot | position of the entry within its group |
| 16–23 | condition bit | which bit of a flag word decides the variant |
| 24–31 | mode | 0: always used. 1: used when that bit is **clear**. 2: used when it is **set** |

The game works with groups of consecutive entries, given as a first and last index:
- To find a slot, it scans the group for an entry with that slot number whose mode and condition accept the
  current flag word. [C]
- To size a group, it takes the highest slot + 1 over the whole range. [C]

So one slot can have two alternative files, picked at run time by a flag bit. That explains the pairs seen on the
disc (`0x0101nnnn` / `0x0201nnnn`: slot n, bit 1, clear or set). [C]

- For the courses' scenery the flag word is the word at +8 of the race's settings (course.md §1.1). [C] What its
  bits mean is still open. [?]
- 6,468 entries have tag 0, including all of indices 0–3236. They don't belong to such groups, or they are slot 0
  with mode 0. [I]

### 2.4 External entries

Indices 3028–3098 (71 entries) have sector 0 and unpacked size 0 on the disc. [C] They stand for the movie
files under `MOV/`. At start-up, `archive_open` walks a table at 0x3B3210 of (entry index, path) pairs, ended by a
null path. It looks up each path on the disc and **overwrites that entry's sector field with the file's disc
sector**. From then on, a movie is read like any other entry. [C]

The path strings are at 0x3D5DC0 onward. Their order is not the directory order: `MV0\CRAVE.PSS` comes last. [C]

Our implementation reaches the same pairing without depending on that table's address, which differs per
release. It takes the `\MOV\...PSS;1` paths in the order they appear in the player's executable and checks every
pairing against the TOC's stored size. All 71 agree on NTSC-U (disc test `external_entries_match_movie_files`).
[C] If a future release breaks this, switch to reading the (index, path) table.

Index 0 also has sector 0, but it is a normal entry (BUILD.DAT starts with it). "External" means sector 0 at an
index above 0. [C]

## 3. How the game uses the archive

### 3.1 Opening (`archive_open`, 0x1A1400)
1. Allocate a 64-byte-aligned buffer for the TOC: its file size (16 + 16 × count) rounded up to a whole 2048-byte
   sector. [C]
2. Patch in the external entries (§2.4).
3. Look up BUILD.TOC and check its size (§2.1).
4. Look up BUILD.DAT and remember its disc sector.
5. Read the TOC and compare its header (§2.1).

The whole TOC, header included, stays in memory. Entry *i* is at buffer + 16 + 16 × *i*. [C]

### 3.2 Reading
Every read helper first passes the requested index through `archive_remap_index` (§3.3). It then builds a read
request with:
- disc sector = BUILD.DAT's sector + the entry's sector field,
- the stored size,
- the unpacked size and a "compressed" flag when field 8 is non-zero,

and hands it to the file system layer. [C]

`archive_max_size` (0x1A12F0) returns the largest buffer needed over a range of entries: the unpacked size
rounded up to 64 bytes, or the stored size rounded up to 2048 bytes when uncompressed. [C]

### 3.3 Index remapping (`archive_remap_index`, 0x131D20)
Before use, three index ranges are shifted by a multiple of a global value *v* (at 0x3EEE00): [C]

| Requested index | Becomes |
|---|---|
| 19,067–19,076 | index + 10 · *v* |
| 19,077–19,296 | index + 220 · *v* |
| 19,297–19,726 | index + 430 · *v* |

Each range length equals its step, so *v* picks one of several consecutive copies of a block of entries. [C]
On NTSC-U, the TOC ends at index 19,868. With *v* = 1, the last range would point past the end, so *v* must stay
0 there. The copies probably exist in other releases (PAL has several languages). [I] What sets *v* is open. [?]

## 4. Contents

First-four-byte census of all unpacked entries, NTSC-U. These are leads for the M2 format work, not conclusions.

| Count | First bytes | Guess |
|---|---|---|
| 17,264 | no printable magic | headerless data, including models, courses and tables [?] |
| 1,616 | `0IVX` | read as LE: `XVI0`. Possibly XVI sound library data, since the disc has `IRX/XVI/XVI_SND.IRX` [I] |
| 198 | `TIM2` | Sony TIM2 textures (194 compressed, 4 raw) [I] |
| 79 | `IECS` (raw) | Sony sound bank headers (`SCEI` stored reversed) [I] |
| 38 | `AI` | ? [?] |
| 1 | `ZIG0` | ? [?] |

Entry 3027 is one raw entry of 1,102,381,056 bytes, 62% of BUILD.DAT. Its start looks like 16-byte SPU ADPCM
frames, so it is probably streamed audio. [I]
