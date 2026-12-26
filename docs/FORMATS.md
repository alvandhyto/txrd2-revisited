# Disc formats

Overview of the reference disc (NTSC-U, `SLUS_213.94`). Each format has its own page under `formats/`.
Tags: **[C]** confirmed, **[I]** inferred, **[?]** open.

## 1. Disc image

- Single-layer DVD, ISO9660, 2048-byte sectors. The volume label is blank. [C]
- No Joliet or Rock Ridge extensions are needed. [C]
- Reader: `src/disc/iso9660.cpp`.

Top level:

| Path | What |
|---|---|
| `SYSTEM.CNF` | boot configuration (§2) |
| `SLUS_213.94` | main executable (§3) |
| `IRX/` | IOP modules: CD/DVD streaming, sound (`LIBSD`, `MODHSYN`, `MODMIDI`, `XVI/`), memory card, pad (`PAD2/DS2O`), Logitech wheel (`LGD/LGDEV`), USB |
| `BUILD.TOC`, `BUILD.DAT` | main asset archive, see [formats/build_archive.md](formats/build_archive.md) |
| `MOV/MV0`, `MV1`, `MV2` | 71 `.PSS` movies (MPEG-2 video with audio). Indexed as BUILD.TOC external entries |

## 2. SYSTEM.CNF and disc identification

`KEY = VALUE` lines with CRLF line endings. NTSC-U: `BOOT2 = cdrom0:\SLUS_213.94;1`, `VER = 1.01`,
`VMODE = NTSC`. [C]

We identify a release by its boot executable's file name **plus** the SHA-1 of the executable
(`src/disc/disc_id.cpp`). Known releases:

| id | Region | Executable | SHA-1 | VER |
|---|---|---|---|---|
| `us` (primary) | NTSC-U | `SLUS_213.94` | `cc3e10615987319a4e2659e9980ea32f7d475a5a` | 1.01 |

PAL (Kaido Racer 2) and NTSC-J (Kaido Battle 2: Chain Reaction) will be added once their discs are read.

## 3. Main executable (`SLUS_213.94`)

ELF32, little-endian, MIPS (machine 8), 3,035,440 bytes. [C]

| | |
|---|---|
| entry point | 0x00100008 |
| loadable segment 1 | file offset 0x80 → 0x00100000, 0x2E4F00 bytes in the file, 0x404E80 in memory (the rest is BSS), rwx |
| loadable segment 2 | 0x00504E80, empty |
| sections | `.shstrtab`, `.strtab`, `.symtab`, `.comment`, `.reginfo`. The symbol and string tables are **empty**, so there are no function names [C] |

The executable is not packed: the entry point is inside the loaded code. [C]

## 4. Format index

What lives where in BUILD.DAT: [CONTENT_MAP.md](CONTENT_MAP.md).

| Format | Page | Status |
|---|---|---|
| BUILD.TOC / BUILD.DAT | [formats/build_archive.md](formats/build_archive.md) | layout, tag field and game-side use confirmed; flag-word source open |
| UCL / NRV2B compression | [formats/ucl_nrv2b.md](formats/ucl_nrv2b.md) | confirmed on every entry |
| Memory-card saves | [formats/memcard.md](formats/memcard.md) | SYS save read from a real card |
| PCSX2 card images (.ps2) | [formats/ps2_card_image.md](formats/ps2_card_image.md) | import only; checked on a real card |
| TIM2 textures | [formats/tim2.md](formats/tim2.md) | all 21,518 pictures decode, swizzled ones included; alpha meaning and GS fields open |
| GS memory layout (hardware) | [formats/gs_memory.md](formats/gs_memory.md) | PSMCT32/16, PSMT8/4 layouts; used for swizzled textures |
| Fonts and glyph widths | [formats/font.md](formats/font.md) | slots, bitmap fonts, TIM2 fonts, palettes, width table |
| Text banks | [formats/text.md](formats/text.md) | string ids, separators; control codes partly open |
| Screen animations | [formats/anim.md](formats/anim.md) | bank, keys, properties, curves; all 873 parse |
| Courses | [formats/course.md](formats/course.md) | tables, road, driving line, scenery and materials read on every course; fog, light and second layer open |
| Medals, shields and trophies in 3D | [formats/prize_model.md](formats/prize_model.md) | read and drawn |
| Parking lots in 3D | [formats/parking_lot.md](formats/parking_lot.md) | read and drawn, but for rain and the animations |
| Posts of the lots and the ways through them | [formats/post_course.md](formats/post_course.md) | read; which run a race asks for is open |
| Races, trials, sponsors, drivers | [formats/race_table.md](formats/race_table.md) | what a race pays is read; dates and some fields open |
| What rivals know about a course (`AI`) | [formats/rival_course.md](formats/rival_course.md) | points and sections read on every course but row 7, whose files have an older layout the game passes over |
| Pack (multi-item container) | [formats/pack.md](formats/pack.md) | layout confirmed (3,270 entries); item meanings open |
| XVI0 models (`0IVX`) | - | next (M2) |
| Screen files (menus, HUD) | [formats/screen.md](formats/screen.md) | container, layout, picture slots (table A) decoded (622 entries) |
| Music stream (entries 3,026, 3,027) | [formats/music.md](formats/music.md) | index and stream decoded, checked against movie PCM; track choice per page open |
| Sound banks (`IECS` HD + BD) | [formats/sound_bank.md](formats/sound_bank.md) | all 71 banks decode; ADPCM sounds play; envelopes and volume rules open |
| Sequences (`IECS` SQ) | [formats/sequence.md](formats/sequence.md) | the front end's four songs decode and play |
| `.PSS` movies | [formats/pss.md](formats/pss.md) | video decodes (own MPEG-2 decoder); audio is 48 kHz stereo PCM |
