# Format: memory-card saves (work in progress)

Changelog
- 2026-12-06: first notes: the save kinds and their folders, file names and paths, the card commands the save
  manager uses, the request page 1 sends. Not yet: the bytes of the data file, icon.sys, the icons, checks. [?]
- 2026-12-07: job numbers corrected (1 load, 2 save); page 1's statuses and flows are in specs/frontend.md §8.
- 2026-12-07: the data file (16-byte header with two CRC-16s), what a save writes and in which order, icon.sys, the
  icon (archive entry 0), the checks a load makes. §2: the data file has no second number; §4: +0x10 picks the card.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`).

Goal: our saves are written as the PS2 writes them, into folders that stand in for memory cards, so saves made on a
PS2 can be read and ours can go back to one (CLAUDE.md §3 Phase 6).

## 1. Save kinds [C]

A table of 32-byte records at 0x3C8F30: a folder name (24 bytes), then two words.

| Kind | Folder | Word +0x18 | Word +0x1C |
|---|---|---|---|
| 0 | BASLUS-21394-SYS | 1 | 5 |
| 1 | BASLUS-21394-RCQ | 20 | 5 |
| 2 | BASLUS-21394-RTA | 20 | 5 |
| 3 | BASLUS-21394-RCA | 20 | 5 |
| 4 | BASLUS-21394-REC | 20 | 5 |
| 5 | BASLUS-21394-T | 20 | 5 |
| 6 | BASLUS-21394-C | 20 | 5 |

+0x18 is the number of slots of that kind [I: one system data, twenty of the others]; +0x1C the number of files per
save (icon.sys, three icons, the data) [I]. The folder names follow Sony's rule: region "BA" (America), product code,
then the game's own suffix. SYS is the system data (the option settings and more, specs/frontend.md §6.2); the
others are not traced (RCQ / RTA / RCA / REC: replays or records of the modes; T: Record Tour; C: Conquest) [?].

## 2. Paths [C]

0x19EDF0 builds a name from (slot, file):
- file −1: the folder name, then `.NN` (the slot in two digits) when the slot is ≥ 0;
- file 0..3: `icon.sys`, `icon.00`, `icon.01`, `icon.02` (table at 0x3B31E0);
- file ≥ 4: the folder name, `.NN` for the slot when ≥ 0, then `.NN` for file − 4 only from file 5 on. File 4, the
  data file, so has the folder's own name.

A file's path on the card is `/` + name(slot, −1) + `/` + name(slot, file). Listing a card uses `/` + name(−1, −1) +
`*` and `/` + name(slot, −1) + `/*`.

## 3. The card commands [C]

The save manager queues commands (0x14DDB0 → 0x14D8D0) that a worker (0x14DA50 → 0x14D640) passes to Sony's memory
card library. The command number is the library's RPC function number: 1 get info, 2 open, 3 close, 4 seek,
5 read, 6 write, 10 flush, 11 make folder (open with mode 0x40, 0x1255B0), 12 change folder, 13 list folder,
14 set file info, 15 delete, 16 format, 17 unformat, 18 free space, 19 (0x126578) [?].

The manager's state machine (0x19FCF0, 17 states, table 0x3D5D70) checks the card (get info), offers to format an
unformatted one, lists the folders, makes the save's folder (11), and for each file opens it with mode 0x202
(create, write), writes it (6) and closes it (3); loading opens with mode 1, reads (5) and closes. Deleting uses 15.
[C for the calls, I for the order of the states]

## 4. The request from page 1 [C for the fields, I for their names]

Page 1's constructor (0x36A5A0) fills an 0x44-byte request and passes it to 0x3406F0:

| Offset | Content |
|---|---|
| +0x00 | the job: 0 the autoload at start, 1 load (GAME OPTION's LOAD SYSTEM DATA, icon 4), 2 save (SAVE SYSTEM DATA, icon 5); specs/frontend.md §8 [C] |
| +0x01 | the kind (§1) |
| +0x04 | the save state (0x314C00) |
| +0x08 | 0x21E28, the size of the save state |
| +0x0C | the size of the summary: the first bytes of the data each slot keeps a copy of, for the list of saves (§5.1); 0 from page 22 |
| +0x10 | which card: picks one of the save managers, 0x220 bytes apart (0x19EC00) [I that it is the memory card port] |

0x340B30 clears a request (0x44 bytes, job 3). Job 0 for SYS is the autoload: page 1 sends it on the first visit of
`HOMEMENU`, at boot (frontend.md §3, §8.5); page 35 sends it too (0x314360). [C]
The save's slot within its kind is the save job's +0x88; for SYS (one slot) it is 0. [C for SYS]

So a SYS save writes the whole save state (0x21E28 bytes), of which the option settings are bytes 0x21D40–0x21E27
(specs/frontend.md §6.2).

## 5. The data file [C]

File 4, named like its folder: a 16-byte header, then the data as is (no packing, no scrambling). Four
little-endian words:

| Offset | Content |
|---|---|
| +0x0 | the summary size (request +0x0C) |
| +0x4 | CRC-16 of the first *summary size* bytes of the data, in the low half |
| +0x8 | the data size (request +0x08; 0x21E28 for SYS) |
| +0xC | CRC-16 of the whole data, in the low half |

The CRC is CRC-16/CCITT-FALSE: polynomial 0x1021, most significant bit first, starting from 0xFFFF, no final XOR,
by a 256-entry table at 0x3C9010 (the standard table; each step is `crc = (crc << 8) ^ table[(crc >> 8) ^ byte]`).
With a summary size of 0, word +0x4 is 0xFFFF (the start value). [C]

The data file is 0x10 + data size bytes: 0x21E38 for SYS.

### 5.1 Saving (0x33DC70, states at +0x598, table 0x3DFAB0) [C]

Two words per step, at most 0x2000 bytes copied or summed per frame:
1. copy the save state into a staging buffer (record +0x10, 0x1C-byte record at +0x46C: header, buffer, size,
   source);
2. CRC over the summary → header +0x0/+0x4; CRC over all the data → header +0x8/+0xC;
3. 0x33FBD0 builds the file list and icon.sys and starts the manager's write (0x19F9F0): file 4 (the header, then
   the data as a second piece of the same file), file 1 `icon.00`, file 0 `icon.sys`, in that order. Files 2 and 3
   aren't written;
4. on success, copy the summary into the slot's own copy and mark the slot as holding a save (slot entry +0x10 = 4).

Slot entries are 0x2C bytes from +0x468, one per slot of the kind.

### 5.2 Loading (0x33E0D0, table 0x3DFAE0) [C]

The manager reads the data file whole (0x19FA80). Then the load is refused (slot marked 3, broken) unless:
- header +0x8 equals the expected data size (request +0x08),
- the file's size on the card equals that size + 0x10,
- the CRC-16 of the data equals header +0xC.

Header +0x0/+0x4 (the summary) aren't checked here. When all three hold, the data is copied over the save state.

## 6. icon.sys [C]

0x3C4 bytes, built by 0x33FBD0 at job +0x8C. It is Sony's standard icon.sys:

| Offset | Content |
|---|---|
| +0x00 | `PS2D` |
| +0x06 | u16: where the title's second line starts, in bytes, from the word after the kind's title pointer (table 0x3C8EF0, 8-byte records) |
| +0x0C | 0x60, the background's transparency |
| +0x10 | the four background corner colours, 0x40 bytes from 0x3C8E50 |
| +0x50 | three light directions, 0x30 bytes from 0x3C8E90 |
| +0x80 | three light colours, 0x30 bytes from 0x3C8EC0 |
| +0xB0 | the ambient light, 0x10 bytes from 0x3C8E40 |
| +0xC0 | the title, Shift-JIS, from the kind's title pointer |
| +0x104, +0x144, +0x184 | the icon file for the list, copying and deleting: `icon.00` all three |

The rest is zero. Titles are full-width "TXRD2" on the first line, then the kind (SYS: "System Data"; the replay kinds
end in `．００`). For kinds with two slots or more, the last two characters become the slot + 1 in full-width digits
(the tens are added to the byte 3 from the end, the units to the last byte). [C]

The port reads these tables from the player's own executable when it writes a save, so they stay the disc's.

## 7. The icon [C]

0x340510 loads archive entry 0 (through the index remap) whole, unpacked: 27,806 bytes. It is a standard PS2 3D icon
(it starts with 0x00010000, one shape). `icon.00` is that entry as is.

## 8. Open

- the summary sizes of the other kinds, and the list of saves (0x340200 compares the summary copies),
- the card manager's own states (0x19FCF0) beyond what frontend.md §8 needs, and how long real card operations take,
- when the autoload (job 0, 0x314360) runs and what it does with its answers.
