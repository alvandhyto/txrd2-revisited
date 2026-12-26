# Format: streamed music (entries 3,026 and 3,027)

Changelog
- 2026-12-26: §3 rewritten: the music of each page; tracks 71 to 74 are songs of notes (sequence.md); nothing fades.
- 2026-12-23: §3, how a track loops, the three streams, and the race's tracks.
- 2026-12-06: first version: the track index, the stream layout (checked against the title movie's PCM), which
  track the main menu uses.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`).

The sound start-up code (0x1D47E8) sets up a stream with archive entries 3,026 (index) and 3,027 (data), a
buffer value of 0x4000 and two more values (0x20, 4). [C for the entries]

## 1. Index (entry 3,026, 5,696 bytes) [C]

A 16-byte header: two zero words, the track count (71) at +8, a zero word. Then one 80-byte record per track:

| Offset | Field |
|---|---|
| 0x00 | u32 format, 1 in every record |
| 0x04 | u32 sample rate: 44,100 or 48,000 |
| 0x08 | u32 size of the sound in bytes |
| 0x0C | u32 bytes reserved in the stream: the size rounded up to a multiple of 0x8000 |
| 0x10 | name, NUL-terminated, padded with 0xCC (64 bytes) |

A track starts where the previous one's reservation ends: the reservations add up to the stream's size
exactly (1,102,381,056 bytes).

Tracks: 0 TITLE, 1 HOME_DAY, 2 HOME_NIGHT, 3 HOME_SLASHER, 4 PADDOCK_DAY, 5 SPONSOR_SELECT, 6–15 BATTLE_01–10,
16–21 named battle themes, 22–32 course "_SLASHER_IN" stings, 33–40 rival "_IN" stings, 41–44 replay and result,
45–55 endings, staff rolls, course appear/clear, Conquest opening, intermissions, 56 PRIZE_GET, 57–70 ENV_01–14.
`txrd2rtool music <iso>` lists them with their lengths.

## 2. Stream (entry 3,027, 1.1 GB) [C]

Stored uncompressed. Each track is stereo Sony ADPCM (the frames of sound_bank.md §3), interleaved in blocks of
0x2000 bytes per channel, left then right. No frame carries a flag in the two tracks scanned (TITLE, HOME_DAY):
there are no loop marks in the data. The last block of a track is shorter and split evenly between the channels
(HOME_DAY ends with 2 × 4,992 bytes). Each channel's decoder state carries over from block to block.

Checked against a reference: track 0 (TITLE, 48 kHz, 32.1 s) is the same music as the title movie's PCM soundtrack
(pss.md §3). Decoded this way, its left channel correlates with the movie's at 0.9997, 28 samples (one ADPCM
frame) apart. The interleave was found by comparing candidate sizes: only 0x2000 gives correlated channels and
smooth block joins.

## 3. Choosing a track [C unless tagged]

Ours: `src/game/menu_music.*`, used by `HomeMenuMode`.

The front end keeps the track it wants at `*(0x501498)+0x30` and the one it has at +0x2C. Once a frame (0x20D190), when they differ, it stops what plays and,
as soon as nothing is being loaded, starts the other from its beginning (0x1D8420). There are no fades.

*Home* below is track 3 (HOME_SLASHER) while a driver of kind 9, 10 or 11 (race_table.md) may be met and was never beaten, of a course of the present
stage or a later one; else 1 by day and 2 by night (save +0xD14). *Entry* is 71 by day and 72 by night, *parking* 73 and 74 (sequence.md).

**On the way to a page** (0x20D9C0, table at 0x3D8030):

| To page | Track |
|---|---|
| 0, 15 (name, main menu) | 0 TITLE |
| 3, 5–8, 10, 12, 13, 16–20, 24, 27, 39–41, 44–46, 54 | home |
| 11 (GO PASS) | entry |
| 28, 30, 31, 33, 35 | 1 |
| 29, 47 | 71 |
| 34 | 49 RECORD_TOUR_STAFF_ROLL |
| 36 (RIVAL INFO) | home, but none from page 14 or from no page |
| 43 (TIE-UP SPONSOR) | 5 SPONSOR_SELECT from the hubs 12 and 13; parking from page 9, or when the visit began there (0x31DFC0); else 5 |
| 14, 48, 51, 52, 53 | none |
| 1, 2, 4, 9, 21–23, 25, 26, 32, 37, 38, 42, 49, 50 | as it is |

From pages 49 and 50 it stays as it is too.

**In a page**, when it opens and whenever it goes into another state (0x20D430):

| Page | States | Track |
|---|---|---|
| 2 race entry | 10, 11 the paddock | 4 PADDOCK_DAY |
| | 12 a sticker won | 56 PRIZE_GET |
| | others | entry |
| 4 COURSE INFORMATION | 0 | 1 or 2 by night, without the drivers' rule |
| | 1, 2 | entry |
| 9 parking areas | 19 a sticker won | 56 |
| | 18, 20, 21, 25, 26 | 43 RESULT_WIN |
| | 23 | as it is |
| | others | parking |
| 42 TEST RUN | 2 to 5, 8 | entry; 71 when it was opened from pages 28 to 34 |
| | others | home; from pages 28 to 34 as in the next row |
| 21, 23, 25, 37, 38 | all | home; entered from page 29 track 71, from 28 and 30 to 34 track 1 |
| 32 | 5 to 8 | 71 |
| | others | 1 |

At its end a track is started again. PRIZE_GET is started again once only, so it is heard twice; PADDOCK_DAY only while the page stands open.

When the front end hands over to a race or a movie (pages 52 and 53) there is none, and the page it comes back to has its own.

VS BATTLE over a network is the port's: its page has 71, after the music of a race's result.

A race chooses by the weather, the time of day and the course: specs/race_sound.md §7.

**Streams** (0x1D71C0) [C]: tracks 0 to 56 play on stream 0, the ENV tracks 57 to 70 on stream 1 at the same time, 71 to 74 on stream 2; track 255
is a stream that does nothing.

**The end of a track.** Tracks are started with a loop flag (method +0x14; the stream's +0x18), which the stream's upkeep hands on to the
sound library (0x1AA7A0) [C]. Neither the index nor the data has a place to loop to, so it goes on from the start [I].
