# Format: sequences (entries 3,014 to 3,025)

Changelog
- 2026-12-26: first version: the four songs of the front end, their notes, and how they are played.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`).

Ours: `src/formats/sequence.*`, `src/audio/sequencer.*`.

## 1. Where they are [C]

Four songs that aren't sound streams but notes for a sound bank of their own. The table at 0x3C0110 has three archive entries for each, by the
track's number (music.md §3):

| Track | Bank header | Bank body | Notes | Where it plays |
|---|---|---|---|---|
| 71 | 3,014 | 3,018 | 3,022 | GO PASS and race entry, by day |
| 72 | 3,015 | 3,019 | 3,023 | the same by night |
| 73 | 3,016 | 3,020 | 3,024 | the parking areas by day |
| 74 | 3,017 | 3,021 | 3,025 | the same by night |

The banks are as in sound_bank.md. They have no names.

## 2. The notes [C unless tagged]

Three chunks with tags as in a bank's header: `IECSsreV` (16 bytes), `IECSuqeS` (offsets; the one at +0x14 is where the next chunk is), `IECSidiM`:
+0x0C the highest song's number (0 in all), +0x10 the songs' offsets from this chunk. A song: u32 offset of its events from here, u16 ticks of a
quarter note (480 in all). Then the events, much like those of a standard MIDI file:

- before each the time since the last, 7 bits a byte, the high bit set on all but the last byte. **It is left out when the event before had
  the high bit set on its last byte**: both come at once. That bit isn't part of the value.
- a status byte, which may be left out when it is the same as before;
- one byte for a note's end (0x8n: the note) and a program (0xCn); two for a note (0x9n: note, velocity), a control (0xBn) and a bend (0xEn: low, high);
- 0xFF, a kind and a size: 0x51 the microseconds of a quarter note, 0x2F the end.

**Loops** (MODMIDI.IRX, 0x7C4): control 99 with 0 begins one and with 1 ends it, control 6 then gives its number, and after an end control 38 how often it
is gone through, 0 for ever. Each of the four has one loop, for ever, so what stands behind it is never heard.

| Track | Beats a minute | Loop, s |
|---|---|---|
| 71 | 146 | 0.7 to 27.0 |
| 72 | 130 | 22.2 to 59.1 |
| 73 | 110 | 0.7 to 44.4 |
| 74 | 120 | 0.1 to 64.1 |

Used are the controls 7 (volume) and 10 (pan) and, by track 72, bends.

## 3. How they are played

The synthesizer is the one of sound_bank.md §4, on sound channel 10 (0x1D6900): its level is 0x100 × the music's volume / 0x3998, so BGM VOLUME counts. The song is
told to start over at its end. While it plays the volume of the sound chip's effect is 0xFFF, in the room of race_sound.md §8, for the samples that go there. [C]

Ours works the song out into sound for the music's queue. A length check says the times are right: loops of two seconds and of a bar at 110 beats a
minute are as long in the bank as between their notes. Not in ours: the limit of 48 voices. [I]
