# Races, trials, sponsors and drivers of the Conquest (entries 3,101–3,104 and 3,126)

Changelog
- 2026-12-26: §5: the prices and goals of the RECORD CHALLENGE.
- 2026-12-24: §3: the test's car and driver.
- 2026-12-23: §4: the race of a driver, its gates and what it asks for; the face; a sponsor's funds.
- 2026-12-23: §4: when a driver comes, and the team's word.
- 2026-12-23: §4: the paces and the habits; §1.2: how a race against a rival is made.
- 2026-12-23: §1: the days, the level, the conditions, the gates and the rival; §2: the trials are held on the lot with the posts.
- 2026-12-23: first version.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Code: `src/formats/race_table.*`; what the figures do is in
specs/race_rewards.md. Prices and prizes are in thousands of CP, times in frames of 1/60 s, words are 32 bits.

## 1. Entry 3,102: the organised races [C]

73 rows of 88 bytes: 33 of rank 0, 30 of rank 1, 10 of rank 2 (0x320B10 finds a row by rank and number).

| Offset | Field |
|---|---|
| 0x00 | 1: held on every day |
| 0x04 | else the days, a bit each: 0–6 the weekday, 7–10 the week of the month, 11–22 the month, 23–26 the save's weather. All four have to fit (0x232690) |
| 0x08 | the level wanted (specs/race_rewards.md §3) |
| 0x0C | 1: both conditions have to hold, else one is enough |
| 0x10 | two conditions of two bytes, a type and a value (§1.1) |
| 0x14 | byte, the course |
| 0x18, 0x1A | shorts, the start and the goal: numbers in the direction's own lists of gates (course.md §2.2). The race goes direction A when the start's is the lower |
| 0x1C | short, the rival of kinds 3 and 4, −1 none: row 437 + n of entry 3,101 |
| 0x1E | byte, the kind of race (specs/race_rules.md): ranks 0 and 1 have 1, 2 and 5, rank 2 has 3 and 4 |
| 0x20 | the limit of kind 1 |
| 0x24 | five goals, for places 1 to 5: frames (kinds 2, 5) or points (kind 1) |
| 0x38 | five prizes |
| 0x4C | points for a win |
| 0x50, 0x52 | short and byte, what the first win gives: a number, and 0 nothing, 1 a sticker, 2 a part, 3 a car. Rank 0 has 0, rank 1 has 1, rank 2 has 2 and 3 |
| 0x54 | byte, the rank |

The races of ranks 1 and 2 must be opened first (save words +0xD044, +0xD048, a bit each); the ones won are in +0xD04C (two words), +0xD054
and +0xD058. The rest is open. [?]

### 1.1 What the car has to be (0x231FB0, 0x2325D0) [C]

| Type | Value |
|---|---|
| 0 | anything |
| 1 | 0 without, 1 with a turbo or supercharger, bolted on or its own |
| 2 | the drive |
| 3 | the cylinders: 0 in line up to six, 1 V6 and up, 2 flat, 3 rotary [I for the names: layouts 0–2, 5–6, 3–4 and 7] |
| 4 | the maker |
| 5 | the tuned weight: below 1,000 kg, below 1,500, from there |
| 6 | one of four lists of cars |
| 7 | a car won from a rival (record +0xC4 = 3) |
| 8 | the displacement: below 1,000 cc, below 3,000, from there; a rotary counts as the middle one |
| 9 | tuned power of 350 or 500 PS and more |
| 10 | tuned torque of 45 or 50 kg·m and more |
| 11 | a maker from 9 to 16 |

A rival's car and a car of maker 17 fit only types 0, 4 and 7, the rival's not type 4.

### 1.2 Against a rival (0x254240) [C]

Kinds 3 and 4 put two cars on the course, the player's first. The rival's is the ready-made car of its row, with pace and habits from §4 and the
row's number as the rival's; the race neither ends early nor denies it the help for catching up. In kind 3 the player starts in front, in
kind 4 behind.

**Tyres** (0x3285D0, 0x3285E0). A compound of its own (+0x2A, +0x2E above 0) gets its kind (+0x29, +0x2D) from the weather: 1, 2, 3, 0, 2, 3 for
0 to 5, and 0 on course row 11. That is done for the rival's car and for the player's if its record's state (+0xC4) is 3, a car won from a
rival, or 2; a car of state 2 gets compound 5 on both axles first.

## 2. Entries 3,103 and 3,104: the trials [C]

Ten trials of five levels each; row = 5 × trial + level (0x320AD0, 0x320AA0). The level is the stage of the course less one
(specs/race_rewards.md §6). All are driven on course row 8, direction A, from gate 0 to gate 1, by the way through the posts of the trial's number
(post_course.md).

- 3,103, gymkhana (kind 7), 44 bytes: five goals in frames, five prizes, the points. The first goal is the limit too.
- 3,104, drifting (kind 8), 48 bytes: the limit in frames, five goals in points, five prizes, the points.

## 3. Entry 3,126: the sponsors [C]

40 rows of 40 bytes. From 0x08 six words, the pay by the kind of place on the car (specs/race_rewards.md §4); at 0x24 a short, the
sticker's number. The word at 0x04 is their funds in thousands of CP, shown in the parking areas (specs/parking.md §4) and paid every 15 days (specs/progress.md §4a). The shorts
at 0x20 and 0x22 are the car of their test, counted from ready-made car 357, and its driver, from row 397 (specs/sponsors.md §4); on the disc both, and the
sticker, are the row's own number. The first word is 1 in the first 20 rows, else 0. [?]

## 4. Entry 3,101: the driver before a ready-made car [C]

529 rows of 388 bytes; the car in them is car_db.md §4. Of the rest:

| Offset | Field |
|---|---|
| 0x00 | what the first win over this driver gives, by 0x0C |
| 0x04 | the money for later wins |
| 0x08 | the sponsor's sticker that comes with the first win, −1 none |
| 0x0C | byte: 1 a part, 2 and 3 a car, 4 and 5 money |
| 0x10, 0x14 | f32, the pace in the dry (weathers 0 and 3) and otherwise (specs/rival_driver.md); 0 counts as 1. The MASTER rivals have 0.8 to 1.05, in both the same |
| 0x18, 0x1C | frames, the time to beat in kinds 1, 2, 5 and 7, and the easier one after a loss. Of kind 6 the first is the row of the points asked for (0x328BB0) |
| 0x20, 0x24 | the points to beat of kind 1, and the easier number. Of kind 7 the first is the way through the posts, from 1 |
| 0x2C, 0x2E | shorts, the start and the goal, as in §1 |
| 0x30 | byte, the kind of race (specs/race_rules.md §2); 210, 25, 25, 24 and 73 of the 357 have kinds 0 to 4 |
| 0x34 | when they come: bits 0–6 the weekday, 7–10 the week of the month, 11–22 the month, 23–26 the weather, 27 by day, 28 at night (0x231110); bit 29 the direction, set for uphill |
| 0x38 | bits: how they can be met; 0 on certain conditions, 4 together with the row before, 5 always (specs/parking.md) |
| 0x3C | short, the fans they ask for |
| 0x3E | five shorts, the cars they race against, −1 any |
| 0x48 | the course |
| 0x174 | the team |
| 0x178 | the group that counts as beaten together (specs/progress.md §2) |
| 0x17C | byte, the face beside their words |
| 0x17D | byte, the kind of driver, 0–15: 1 a member of a team, 2 its head (0x32D930 looks for team and 2) |
| 0x180 | the habits, a bit each (specs/rival_driver.md §7) |

Rows by class (0x328F90): 0–356 race for money and things; 357–436 class 1; 447–507 class 2, who race for a part; 527 and 528 the
unknown drivers; 397–436 are also the invitations' [C]. The kinds of the first 357: 83 of 0, 68 of 1, 38 of 2, 50 of 3, 10 of 4, 31 of 5,
40 of 8, 8 of 9, one each of 10 to 13, 12 of 14, 13 of 15.

## 5. Entries 3,137 and 3,138: RECORD CHALLENGE [C]

- 3,137: a word for each car id, 264: what it costs in RP. 0 is free, −1 can't be had.
- 3,138: 30 rows of 24 bytes, for course numbers 0 to 19 and the park's ten levels. Words: the course's price in RP, the points for reaching the goal, the goal
  in frames down and up, the goal in points down and up. In the park only the first direction's count.
