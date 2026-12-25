# Spec: boot and the mode loop

Changelog
- 2026-12-23: §4: the queue also takes the movies before and after a course's boss.
- 2026-12-07: the boot order after INITIALIZE (§4): HOMEMENU first (page 1, the autoload), then MOVIE runs a queue
  of `CRAVE.PSS`, the five pictures, `00_OP.PSS` and `01_TITLE.PSS`.
- 2026-12-01: the title screen is the movie `01_TITLE.PSS` (§4).
- 2026-12-01: boot pictures traced: per-picture durations, 30-step fades and the skip rule (§2–3). They are
  shown by the MOVIE task, not INITIALIZE (§4).
- 2026-12-01: first version. Mode loop and mode table read from the executable. Boot pictures identified in the
  archive. Timings and the order of modes after INITIALIZE are not traced yet.

Addresses: NTSC-U (`SLUS_213.94`). Names: `tools/re/labels_us.tsv`. Tags: **[C]** confirmed, **[I]** inferred,
**[?]** open. Player-facing summary: [../behaviour/boot.md](../behaviour/boot.md).

## 1. The mode loop

`main` (0x131DD0) runs system set-up (0x1626D0, which also opens the archive), then the **mode loop** (0x162540)
starting in mode 2, then shutdown (0x162640, which closes the archive). [C]

The game runs one **mode** at a time. Modes are listed in a table of 32-byte records at 0x397910. Each record
points (at +0x18) to a descriptor whose first word is the mode's name: [C]

| Id | Name | Role |
|---|---|---|
| 0 | `CAR_RUN` | driving [I] |
| 1 | `HOMEMENU` | main menu and the front end around it [I] |
| 2 | `INITIALIZE` | first mode after boot [C] |
| 3 | `TITLE` | title screen [I] |
| 4 | `MOVIE` | movie playback [I] |

The first three words of each record look like memory sizes, and the byte at +0x1C is 2, 1, 1, 0, 0 for modes
0–4. Their meanings are open. [?]

Entering a mode: [C]
1. Store its id as the current mode (byte at 0x3F58B0).
2. Pass the record's +0x14 and +0x1C bytes to a set-up call (0x1635C0) and the record to another (0x163180).
3. Install its descriptor in the task system (0x1A0D00) and register two frame callbacks.

Each frame: [C]
- Run the system update calls (0x162F70, 0x14B970, 0x144C90).
- Increment the frame counter (0x4CC0B8).
- Run the drawing and task calls (0x1D71D0, 0x1D7360, 0x1D4720, 0x1A0AA0).

The mode ends when the task runner (0x1A0AA0) reports it is done. The loop then:
1. reads the **next mode** from 0x3FB000 (via 0x1A0A40),
2. releases the mode's memory pools (0x163130), and
3. starts the next mode.

**Mode 6 ends the loop** and the program shuts down. [C]

### 1.1 Requesting the next mode
`set_next_mode` (0x1A0A50) does three things: [C]
- saves the current request at 0x3FB018,
- stores the new mode at 0x3FB000,
- sets a "change pending" flag at 0x3FB040.

Only four functions call it. All four are reached through function-pointer tables, so they are task functions. [C]

| Function | Requests | Notes |
|---|---|---|
| 0x22A3F0 | 1 (`HOMEMENU`) | after looping over two ports: `INITIALIZE`'s request (§4) [I] |
| 0x20B2E0 | 0 (`CAR_RUN`), 4 (`MOVIE`) or 1 (`HOMEMENU`) | the front end, on pages 52, 53 and 54 (frontend.md §8.5) [C] |
| 0x3299A0 | a mode stored in its own state (+0x1C8) | probably `MOVIE` returning to whoever started it [I] |
| 0x1D8510 | (from a table) | race code [I] |

Which task belongs to which mode is decided at run time (tasks are registered through pointers), so it isn't
confirmed yet. [?]

## 2. Boot pictures

Archive entries 1–10 are five full-screen 640×448 pictures. Each is split into a left and a right 320×448 TIM2
(8-bit, 256 colours) in consecutive entries: [C]

| Entries | Picture |
|---|---|
| 1, 2 | Genki logo with `http://www.genki.co.jp` |
| 3, 4 | Genki Racing Project logo |
| 5, 6 | disclaimer about real manufacturers and cars, over a blurred road |
| 7, 8 | trademark notices (Alfa Romeo, Opel, Volkswagen, Audi, Fiat) |
| 9, 10 | trademark notices (DaimlerChrysler, Renault, Peugeot, Citroën, Honda, Nissan) |

Their alpha channels aren't opacity: they must be drawn opaque (tim2.md §5). [C]

They are shown by the movie task (0x3299A0, the one that hands back to a stored mode, §1.1). Its helper
0x3295B0 loads each picture's two halves with `archive_read_ex`. A table at 0x3D87E0 gives each picture
(left entry, right entry, frames): [C]

| Picture | Entries | Frames |
|---|---|---|
| Genki | 1, 2 | 60 |
| Genki Racing Project | 3, 4 | 60 |
| disclaimer | 5, 6 | 120 |
| trademarks 1 | 7, 8 | 120 |
| trademarks 2 | 9, 10 | 120 |

The order comes from a list of five picture numbers in the task's state, stepped through modulo 5. Its default
values are 0–4, so archive order. [I] (the list's initial values are read from data, not yet traced to the
exact table)

## 3. Timing

The picture task is a four-state machine, with a frame counter at state +0xA4 and the state at +0x8: [C]

| State | What happens |
|---|---|
| 0 fade-in | black overlay = 1 − counter/30; counter counts 0…30, then state 1 |
| 1 hold | counter counts up; when it passes (picture frames − 30), state 2 |
| 2 fade-out | black overlay = counter/30; counter counts 0…30, then state 3 |
| 3 done | overlay 1 (black). Next picture, or finish |

So a picture takes about frames + 34 game frames in all: 94 for the logos, 154 for the text screens. The exact
off-by-one at state changes is our reading; the harness (M5) will confirm it. [I]

### 3.1 Fade value
Both fades pass a float to one helper (0x329490): 1 − c/30.0 for the fade-in, c/30.0 for the fade-out, and 1.0
when done. It behaves as black-overlay strength (1 = black). [C for the values, I for how it's drawn]

### 3.2 Skipping
In state 0, a branch sets counter = 30 − counter and switches to state 2. A fade-in that is skipped turns into a
fade-out from the same brightness, with no jump. [C] What triggers that branch (which button, or whether only
after the first boot) hasn't been identified yet. [?] Ours uses Start, and also lets Start end the hold early. [I]

## 4. After INITIALIZE [C unless tagged]

The boot goes through `HOMEMENU` before any picture or movie:

1. `INITIALIZE` → `HOMEMENU`. Only four routines request a mode (§1.1); `MOVIE` is only asked for by the front end
   (0x20B2E0) and race code, so `INITIALIZE`'s request is 0x22A3F0's `HOMEMENU`. [I, strongly: no other route]
2. `HOMEMENU`, first visit: page 1 runs the autoload of the system data (frontend.md §3, §8.5).
3. Page 1 then queues three entries for the movie task and asks for page 53, so `MOVIE` runs them in order:

| Entry | Items | Kind (+0x25) | +0x26 |
|---|---|---|---|
| 1 | movie 70: `MV0/CRAVE.PSS` (archive 3098), the publisher's logo | movie | 2 |
| 2 | pictures 0, 1, 2, 3, 4: Genki, Genki Racing Project, disclaimer, the two trademark screens (§2) | pictures | 2 |
| 3 | movies 0 and 1: `MV0/00_OP.PSS`, then `MV0/01_TITLE.PSS` (the title screen) | movie | 1 |

   Every entry returns to mode 1 (`HOMEMENU`, +0x24) and lets the buttons 0x1000182 act on it (+0x34) [I: as a
   skip mask]. The front end's +0x6C is 15 [I: the page to open when `HOMEMENU` comes back, the main menu].
4. So `TITLE` (mode 3) isn't on the boot path: the title screen is item 1 of the movie task. [I]

**The movie queue** (0x5014D0: a count, a start, then three entries of 0x30 bytes; cleared by 0x329E00). An entry
holds a list of up to five items at +0x10 (count +0x08, start +0x0C, stepped modulo 5), its return mode (+0x24),
movie or pictures (+0x25, 1 = pictures), a flag at +0x26 (2 for the first two entries, 1 for the movies [?]),
words at +0x28 to +0x30 [?] and a button mask at +0x34. The movie task copies an entry to its state at +0x1AC
(0x3299A0) and plays a movie item through the table at 0x3979B0 (8 bytes per movie: archive entry, a word [?]):
movie *n* is archive entry 3028 + *n*. With +0x26 = 2 the buttons are not checked [I: no skipping the logo and the
pictures].

**Buttons and looping** (0x3299A0, 0x329830) [C]: the pad's pressed logical buttons (input.md §1) are tested
against +0x34: 0x1000182 is Start, Circle, Cross (and bit 24), 2 is Start. With +0x26 = 2 they aren't looked at, so
the logo and the pictures can't be skipped at boot. A skip sets the task's +0x0 and starts a fade-out (from the
fade-in it reverses the counter, from the hold it restarts it); a skipped entry with +0x26 = 1 ends when the
fade-out does, so Start, Circle or Cross during the opening or the title goes straight back to `HOMEMENU`.
Skipping during movie +0x30 (1, the title) first plays system sound +0x2C (4) and calls 0x31E230 [?]. Movies fade in
over 30 frames like the pictures and end without a fade. An entry with +0x28 set starts again when its last item
ends, unless skipped: with no button the opening and the title play in a loop. The third entry is
(1, 0, 1, loop 1, sound 4, item 1, mask 0x1000182); the first two have sound 0x17, item −1 and masks 0x1000182 / 2.

A race against one of the bosses queues one or two movies of the game's list, before it and after the first win, and goes on to the race or the front end
(0x2119A0, parking.md §5) [C].

Open [?]: 0x31E230 at the title skip; whether page 53's later uses (the
attract loop) queue other items; what the words at +0x28–0x30 do.

Ours (dev/APP.md): `INITIALIZE` → `HOMEMENU` (page 1, the autoload) → `MOVIE` running the three entries as above
(`boot_movie_queue()`) → `HOMEMENU` page 15. `TITLE` is only reachable with `--mode title`.
