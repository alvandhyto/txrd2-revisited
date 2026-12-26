# Format: sound banks (HD header + BD body)

Changelog
- 2026-12-26: §1, four more banks; §4, how a held note falls.
- 2026-12-23: §2, a sample's byte +0x29: where its voice goes.
- 2026-12-23: §4 read in the synthesizer itself: level, pan, pitch, how a note ends; the loops of §3; the bend ranges of a split.
- 2026-12-06: §4: the SE volume byte is the option of GAME OPTION's SOUND CONFIG (specs/frontend.md §6.2, §6.6).
- 2026-12-06: first version: chunks, VAG info, samples, sample sets, programs, the ADPCM frames; which bank holds
  the menu sounds.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`).

## 1. Where they are [C]

71 header entries (2,872–2,942, starting with `IECSsreV`) pair with 71 body entries (2,943–3,013): header
2,872 + *k* goes with body 2,943 + *k*. The sound start-up code (0x1D4160 region, 0x1AC1F0) loads them into bank
slots by archive entry: slot 0 = 2,872 / 2,943, slot 6 = 2,873 / 2,944, slot 5 = 2,882 / 2,953, and so on.

Four more belong to the songs of the front end: 3,014 to 3,017 and 3,018 to 3,021 (sequence.md).

## 2. Header (HD) [C for the layout, I for field meanings as tagged]

A sequence of chunks. Each starts with a 12-byte tag (`IECS` + a reversed four-letter name), then a u32 chunk size.
All values little-endian.

| Chunk | Tag | Content |
|---|---|---|
| Version | `IECSsreV` | size 16 |
| Header | `IECSdaeH` | +0x0C header size, +0x10 body (BD) size, then chunk offsets (Vagi, Smpl, Sset, Prog), −1 padded |
| VAG info | `IECSigaV` | +0x0C highest index *n*, then *n*+1 u32 offsets (from the chunk start) to 8-byte entries |
| Samples | `IECSlpmS` | +0x0C highest index, offsets (−1 = none), 42-byte entries |
| Sample sets | `IECStesS` | +0x0C highest index, offsets, entries of 4 + 2·*count* bytes |
| Programs | `IECSgorP` | +0x0C highest index, offsets (−1 = none), program entries |

**VAG info entry** (8 bytes): u32 offset of the sound in the body, u16 sample rate (44,100 or 22,050), u8 loop flag,
u8 0xFF. A sound runs to the next sound's offset (the last one to the body's end). [C]

**Sample** (42 bytes): +0x00 u16 VAG index [C]; +0x0B base note (0x3C = 60 in almost all); +0x0C detune; +0x0D pan, 0x40 =
centre; +0x10 volume; +0x12, +0x14 the sound chip's two envelope words (0x80FF, 0x5FDE);
+0x29 where the voice goes: bits 0 and 1 to the output, left and right [I], bits 2 and 3 to the effect, left and right (MODHSYN.IRX, 0x4800). [C] The
other bytes are constant in bank 2,872 and not decoded. [?]

**Sample set** : +0x00 velocity curve [C], +0x01 velocity low, +0x02 velocity high (0x7F) [I], +0x03 count *k* [I], then *k* u16 sample
indices [C for *k* = 1].

**Program**: a 0x24-byte header, then the splits.
- header: +0x00 u32 offset of the splits from the program (0x24) [C], +0x04 split count [C], +0x05 split size
  (0x14) [C], +0x06 volume, +0x07 pan (0x40 centre), +0x08 transpose, +0x09 detune [C]. The rest isn't decoded. [?]
- split (0x14 bytes): +0x00 u16 sample-set index, +0x02 lowest note, +0x03 where its crossfade starts, +0x04 highest note, +0x05
  number, +0x06 and +0x08 u16 how far a bend goes down and up in 1/128 of a semitone, +0x0A and +0x0B pitch by key and its centre, +0x0C and
  +0x0D the same for the volume, +0x0E for the pan, +0x10 volume, +0x11 pan, +0x12 transpose, +0x13 detune. [C]

## 3. Body (BD) [C]

The sounds back to back, in Sony's 4-bit ADPCM ("VAG"): 16-byte frames of 28 samples. Byte 0: high nibble =
filter (0–4), low nibble = shift. Byte 1: flags (bit 0 end, bit 1 repeat, bit 2 loop start). Bytes 2–15: the
samples, low nibble first. Each sample is `(nibble as signed 4-bit) << 12 >> shift`, plus
`s1 · f0 + s2 · f1` with the filter pairs (0, 0), (60/64, 0), (115/64, −52/64), (98/64, −55/64),
(122/64, −60/64), where s1, s2 are the previous two outputs. (This is the PlayStation's standard ADPCM; it was
decoded here from the frames themselves.)

The first frame of a sound is often all zeros.

A sound that goes on has bit 2 on the frame its loop starts at, and bits 0 and 1 together on its last frame. The loop's frames go on
from the samples before them, so its first time round differs a little from the others.

## 4. Playing a sound [C unless tagged]

The banks are played by Sony's hardware synthesizer on the disc (`MODHSYN.IRX`), driven by the game's sound server
(`XVI_SND.IRX`). Everything is whole numbers.

**Level.** Volumes that come in as 0 to 127 are first made 0 to 128 (× 128 / 127).
- When the note starts: *start* = program × split × sample volume × velocity >> 14. (The velocity goes through the curve that the
  sample set's first byte names; 0 is the straight one, and the engines and the menu sounds have it.)
- *level* = MIDI channel's volume × note's volume × *start* >> 14.
- *loud* = the port's level × *level* >> 8. The port's level is that of the game's sound channel, 0x180 × SFX VOLUME / 15.
- Each side: *loud* × its pan (0 to 128) >> 7, at most 0x3FFF, which is a voice at its full.

**Pan.** The distances from the middle (0x40) of program, split, sample and note are added and kept within ±63. The side it goes away
from gets 128 × (63 − distance) / 63, the other 128.

**Pitch.** The sample's own rate × 2^(*n* / 1,536), with *n* = 128 × (note − base note) + the transposing and detuning of
program, split and sample (0 in all the engines) + bend. The bend is (value − 8,192) × the split's range on that side / 8,192. At most
four times 48,000 Hz.

**When a note ends** the voice falls as the sound chip does by the sample's second envelope word: bits 0 to 4 are the rate *r*, bit 5 the curved
way. The straight way from full takes 4,096 × 2^(*r* − 11) samples of 48,000 a second: 85 ms for the engines (*r* = 11).

**While a note is held** the same word says how it goes on: bit 15 the curved way, bit 14 downwards, bits 8 to 12 a rate *r*, bits 6 and 7 *s*. Curved and downwards the voice
loses (8 − *s*) / 32,768 of itself every 2^(*r* − 11) samples, which is how the sound chip works by public documentation of it [I]: 3.1 s to 1/e in three samples of the
songs' banks, 2.2 s in two. In all other banks looked at it is so slow that the voice keeps its level.

A **menu sound** (0x1D80E0, specs/frontend.md §4.6) is program *id* of the bank in slot 0 at note 0x3C, with a velocity of 0x60 ×
SFX VOLUME / 15, rounded down; the port's level goes by SFX VOLUME as well, so the option works twice. Bank 2,872 has programs
0 to 22 (19, 20 empty), so the menu sounds 4–8, 15, 18, 21 all exist.

Not used by ours: how a note begins (at once in all banks looked at) and, in a race, how it goes on, vibrato, crossfades between splits, priorities
and the limit of 48 voices.
