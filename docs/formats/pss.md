# PSS movies

Changelog
- 2026-12-06: audio decoded: 4-byte payload prefix, SShd/SSbd, 48 kHz stereo 16-bit PCM in 0x200 blocks (§3).
- 2026-12-01: first version. Video decodes cleanly; the 300-frame disc test on the title movie passes and the
  frames were checked by eye. Audio is identified but not decoded.

Implementation: `src/formats/pss.cpp` (demuxer), `src/formats/mpeg2.cpp` (video), `src/game/movie_player.cpp`
(playback). Export frames: `txrd2rtool movie <iso> MOV/MV0/01_TITLE.PSS <out-dir> [every [max]]`.
Tags: **[C]** confirmed, **[I]** inferred, **[?]** open.

## 1. Container

A standard MPEG-2 program stream. [C]
- Pack headers (`00 00 01 BA`, MPEG-2 form, 14 bytes plus stuffing).
- One system header.
- PES packets:
  - `E0`: video
  - `BD`: private stream 1, audio
  - `F1` and `FB` appear once each; ignored.
- Ends with `00 00 01 B9`.

On `01_TITLE.PSS`: 2,294 packs, 7,659 video packets (31.2 MB of video), 1,515 audio packets (6.2 MB). [C]

## 2. Video

MPEG-2 Main Profile, as checked on `01_TITLE.PSS`: [C]
- 640×448, 4:2:0, 29.97 frames per second
- progressive sequence of frame pictures
- `frame_pred_frame_dct = 1`, so frame prediction and frame DCT only
- I, P and B pictures
- `intra_vlc_format = 1` and the non-linear quantiser scale

Our decoder was written from the standard (ISO/IEC 13818-2) and supports exactly that subset. It reports an error
if it meets field pictures or field prediction. The VLC tables were typed in from Annex B; a unit test checks them
for prefix conflicts.

Colour conversion is BT.601 studio range. The PS2's IPU converts with its own coefficients, which might differ
slightly. [?]

Display is 4:3 like everything else. Some movies are letterboxed inside the 640×448 frame (the opening movie).
[C]

## 3. Audio [C]

Audio travels in private stream 1 (id 0xBD). Every payload starts with 4 bytes, `FF A0 00 00` (sub-stream id
0xFF, then A0 00 00; the same in every packet of the opening and title movies); the audio stream is the rest of
the payloads, concatenated:

| Offset | Field |
|---|---|
| 0x00 | `SShd` |
| 0x04 | u32 header size (0x18) |
| 0x08 | u32 format: 1 = 16-bit PCM |
| 0x0C | u32 sample rate (48,000) |
| 0x10 | u32 channels (2) |
| 0x14 | u32 interleave in bytes (0x200) |
| 0x18 | two u32 −1 |
| 0x20 | `SSbd`, u32 data size, then the data |

The data is blocks of 0x200 bytes per channel, left then right, of little-endian 16-bit samples. The data size
matches the stream exactly (opening movie: 20,928,512 bytes, 109.00 s). Little-endian is confirmed by the
samples: read that way consecutive samples differ by about 5 % of their level, read big-endian they look like
noise.

The first audio and video packets carry the same time stamp (0.042 s in both movies checked), so sound and
picture start together. The title movie's audio is 32.11 s against 935 frames (31.20 s) of video. [C]

## 4. The movies

71 movies under `MOV/`, reached as archive entries 3028–3098 (build_archive.md §2.4).

| Entry | File | What |
|---|---|---|
| 3028 | `MV0/00_OP.PSS` | opening movie [C] |
| 3029 | `MV0/01_TITLE.PSS` | **the title screen itself**: logo, "PRESS START BUTTON", copyright line, over moving footage [C] |
| others | `03_CRS*`, `04_CLA*`, `05_IM*`, `06_BOS*`, `07_BED*`, `08_STF01` | course, class, boss, ending and staff, judging by the names [I] |
| 3068–3097 | `MV2/*_D`, `*_N` | TEST RUN's courses by day and night, 288 × 400, silent, looped (specs/frontend.md §21.4) [C] |
