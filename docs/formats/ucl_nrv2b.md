# UCL container with NRV2B streams (32-bit LE bit buffer)

Changelog
- 2026-12-01: first version. Container layout and bitstream confirmed by unpacking all 19,603 compressed
  BUILD.DAT entries to exactly their TOC sizes with no leftover input (disc test `every_compressed_entry_unpacks`).

Implementation: `src/formats/ucl.cpp`. Tags: **[C]** confirmed, **[I]** inferred, **[?]** open.

## 1. Container

All multi-byte header fields are **big-endian**. [C]

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | magic `00 E9 55 43 4C FF 01 1A` (contains "UCL") |
| 8 | 4 | flags. Bit 0: an Adler-32 of each block's *output* follows its block header. Bit 1: an Adler-32 of each block's *input* follows. All entries on the disc: 0 [C] |
| 12 | 1 | method. Every entry on the disc: `0x2B` [C] |
| 13 | 1 | compression level (informational) |
| 14 | 4 | block size: the largest output any block produces |

Then blocks, until a block header whose output length is 0:

| Size | Field |
|---|---|
| 4 | output length (0 = end of container, nothing follows) |
| 4 | input length. Equal to output length means the block is stored, not compressed |
| 4 | Adler-32 of output, only if flags bit 0 |
| 4 | Adler-32 of input, only if flags bit 1 |
| n | block data |

**The method byte doesn't match the stream.** In standard UCL, `0x2B` means NRV2B with an 8-bit bit buffer. On
this disc, every stream uses a **32-bit little-endian bit buffer** instead (standard UCL calls that variant
NRV2B_LE32). Decoding with the 8-bit buffer fails on the first token of every entry; decoding with the 32-bit buffer
reproduces every entry exactly. [C] Whether the game's own decoder ignores the method byte has not been checked
in the executable. [?]

## 2. Bit input

- Flag bits come out of a 32-bit **bit word**, most significant bit first. [C]
- When a bit is needed and the current word is used up, the next 4 bytes of the input are read as a little-endian
  word. [C]
- Bit words, literal bytes and offset bytes share one input stream. Each is read at the moment the decoder needs
  it, so they interleave. [C]

## 3. Tokens

The decoder keeps the output written so far and a "last offset", which starts at 1.

### 3.1 Literal
A `1` bit is followed by one input byte, which is copied to the output. Repeat while the next bit is `1`.

### 3.2 Match offset
A `0` bit starts a match. A number *v* is then read in a gamma code: start with *v* = 1. Repeatedly, *v* becomes
*v*·2 + (next bit), then one more bit is read, and a `1` there ends the number. So *v* ≥ 2.

- *v* = 2: reuse the last offset.
- otherwise: offset = (*v* − 3)·256 + (next input byte) + 1, and this becomes the new last offset. If
  (*v* − 3)·256 + byte equals 0xFFFFFFFF, the stream ends (§3.4).
- *v* larger than 0xFFFFFF + 3 is corrupt.

### 3.3 Match length
Read two bits as a number *n* from 0 to 3. If *n* is 0, read a gamma number *g* (same code as §3.2) and set
*n* = *g* + 2. If the offset is greater than 0xD00, add 1 to *n*.
Then copy *n* + 1 bytes, one at a time, starting `offset` bytes back from the end of the output. A copy may
overlap the bytes it is writing, which repeats a short pattern.

### 3.4 End
The end marker is a match whose offset decodes to 0xFFFFFFFF. A valid stream's end marker is its last input byte.
The disc test checks that no input is left over.

## 4. Where it is used

- 19,603 of the 19,869 BUILD.TOC entries, each one container. [C]
- Possibly elsewhere (save data, streamed data). Not checked yet. [?]
