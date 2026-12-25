# Format: streamed music (entries 3,026 and 3,027)

Changelog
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

## 3. Choosing a track [I unless tagged]

The front end keeps the requested track at `*(0x501498)+0x30` and the playing one at +0xC0, and starts a change
through 0x1D8420 (0x20D190). 0x20D430 picks the track when the page changes: for several pages it uses 1 or 2,
by a byte of the save state (+0xD14), which matches HOME_DAY and HOME_NIGHT [I], and 3 (HOME_SLASHER) under another
condition; for page 15 itself it keeps what is playing. Values 0x47 and 0x48 are past the last track and are
special. [?]

When the front end hands over to a race or a movie (pages 52 and 53), 0x20D190 stops the stream (0x1D82F0) and notes 255 as the playing
track, so the requested one starts again when the front end is back. [C] Ours: `MovieMode` stops the music, `HomeMenuMode` starts it again.

Ours plays HOME_DAY on the main menu (there's no save data yet).

A race chooses by the weather, the time of day and the course: specs/race_sound.md §7. [C]

**Streams** (0x1D71C0) [C]: tracks 0 to 56 play on stream 0, the ENV tracks 57 to 70 on stream 1 at the same time, 71 to 74 on stream 2; track 255
is a stream that does nothing.

**The end of a track.** Tracks are started with a loop flag (method +0x14; the stream's +0x18), which the stream's upkeep hands on to the
sound library (0x1AA7A0) [C]. Neither the index nor the data has a place to loop to, so it goes on from the start [I]. How tracks fade is not traced. [?]
