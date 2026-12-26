# Spec: day and night in the Conquest, and what opens as it is played

Changelog
- 2026-12-26: §4b, who is in the paddocks.
- 2026-12-26: §4a, the team's morning and who waits in the shops (team.md).
- 2026-12-26: §4a, what the morning tells of the races, and the sponsors' pay.
- 2026-12-26: letters really come and news have their time (connection_net.md); the 10th and 11th and the last two boards were the wrong way round.
- 2026-12-24: §4: what the night's words mark, as far as COURSE INFORMATION shows it.
- 2026-12-23: first version: the list of events, the guide's messages, the change of day and night, the weather, the week's titles, what is
  waiting to be read. Ours ran beside the game's routines over 24 made-up careers of 240 steps each, the whole save and the random numbers
  compared after each step, without a difference (but for what §6 leaves out).

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. All [C] unless tagged. Code: `src/game/progress.*`, `src/game/new_day.*`, `src/save/save_state.*`.
Offsets are the save's. "rand" is the C library's (frontend.md §13.3). "Stage" is the player's tier by the furthest open course, 1–5 (same place).

## 1. What a new game sets (0x23C730, 0x23B390)

Almost everything goes to 0. What doesn't: the titles 20 (+0x17…+0x1A, +0xCD0, +0xCD1), the weather's setting 4 (+0xCE0), day 1 (+0xD10), 2,000 of money,
the garage's limit 50 (+0x3878), −1 in the parking areas (+0x5258, 120 bytes) and in the table at +0x52D0 (924 bytes), the team at +0x566C (three −1 at +8, 21 at +3,
short 1 at +0xC, 447 at +0xE, 0xFFFFF at +0x10), 4 at +0x5837, and empty car records at +0x3880, +0x5684 and +0x575C.

**Lists** in the save are all of one form: n nodes of two shorts (the next node, the record's slot), then five shorts: the first free node, −1, the first node,
−1, how many are used. The garage, the used cars, the letters (two boxes of 120 at +0x8EA8 and 8,140 bytes on) and the things to tell are such.

**Things to tell**: 32 nodes at +0xD0B8, records of 28 bytes from +0xD144: a byte, the type (11 none), and three pairs of words, whether there is a number and the
number. New ones go to the end. Type 9 has none (no car yet), 10 the message's kind and number, 3 the course, night and driver of an accepted challenge.

## 2. The list of events (0x238290)

Archive entry **3,135**, 955 events in the form of frontend.md §13.3. It is gone through at a new game and every morning, again and again until nothing more comes of
it, for one thing may bring another. An event whose rewards are all given is passed over. Each condition has a kind and a number *a*:

| Kind | Holds when |
|---|---|
| 1–20 | post *a* of a board has been read (its byte ≥ 2) |
| 21–40 | it was answered (3) |
| 41–59 | course kind − 41 has been open for *a* days (+0xD18, a word per course) |
| 60 | it is day *a* or later (999 at most) |
| 61, 62, 63 | bit *a* at +0xD04C, +0xD054, +0xD058 is set; the disc uses 63, the organised races that were won [I] |
| 65, 67 | driver *a* was beaten; has beaten the player |
| 66 | everyone of team *a* was beaten (rows' word +0x178) |
| 68 | the letter about driver *a* was accepted |
| 72 | the fans (+0xD6C) are *a* or more |
| 73 | *a* stickers are owned (+0xD03C, 40 bits) |
| 74 | the unknown driver was met 21 · *a* times (+0x5838) |
| 75 | stage *a* carries a mark (+0xC88, a word per stage, bits 0 and 1) |
| 79 | never |

Kinds 64, 69–71 and 76–78 exist in the program and not on the disc.

**How many must hold** is one of twenty rules (0x3C7E20): 0 nothing; 2 and 19 the first; 1, 6, 5, 8, 7, 18, 9 all of the first 2, 3, 4, 5, 6, 8, 9; 3, 4, 10 any of the first 2, 3, 4;
11 (1 or 2) and 3; 12 one of 1–3, or 4 and one of 5–6; 16 the same with 5–7; 13 all of 1–3, or 4 and one of 5–7; 14 both of 1–2 or both of 3–4; 15 all of 1–3 or all of 4–6; 17 the first and one of 2–3.

| Reward | Gives |
|---|---|
| 1–20 | post *a* of a board: its byte 1, its word +4 the day |
| 21 | driver *a* may be met (byte +4 of the driver's six at +0x49CC) |
| 22 | an invitation of sponsor *a* (+0xCE44; the first 20 also at +0xCE4C) |
| 23 | a piece of news: 16 bytes at +0x5844, 295 at most, count +0x6AB4: the console's clock in six bytes, whether it was read at +8, *a* at +12; and a bit at +0x6AB8 |
| 24 | a letter (connection_net.md §3); and a bit at +0x8E98 |
| 25, 26 | a car or a part on sale (frontend.md §13.3) |
| 27 | course *a*, open for one day |
| 28, 29 | bit *a* at +0xD044, +0xD048: the races of the second and third rank |

**The boards**: posts of 8 bytes from +0x6AE0, everybody's board first and then a course's each, with 274, 51, 55, 59, 58, 62, 63, 70, 67, 57, 56, 64, 29, 31, 29, 28, 17, 28, 21 and 24 posts. Two pairs of them lie the other way round in the save (connection_net.md §2).

At a new game 13 and 14 of the first course and 35, 37, 38 and 39 of the second are among the drivers who may be met. Of the 357 rivals 271 come at night only and 86 by day (their
row's word +0x34, formats/race_table.md §4).

## 3. The guide's messages (0x237E80)

Entry **3,136**'s events with reward 3 are these; the rest is the used dealer's. They are looked through whenever the hub opens (pages 12 and 13). Conditions: 2 it is day *a* of the month; 3 message *a*
was shown; 4 driver *a* was beaten; 5 there are *a* cars or more; 6 the night byte is *a*; 7 letter *a* came; 8 course *a* is open; 9–19 post *a* of board kind − 8 came. The rules
(0x3C7E70) all begin with messages that must not have been shown. What each message is: frontend.md §10.2.

## 4. Day and night (0x23A700)

Called when page 12 is left for page 13, when page 13 is left for page 12, and after a race that ends the Conquest's story [I].

1. By day it becomes night (+0xD14 = 1). By night it becomes the day after (+0xD10 + 1).
2. **Weather** (+0xCD8), both times: the setting +0xCE0 0–3 is that weather, 4 draws it (0x329280): one time in *a* 3, else one in *b* 2, else one in *c* 1, else 0. A month is 28 days, the year has twelve.

   | Month | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 |
   |---|---|---|---|---|---|---|---|---|---|---|---|---|
   | a (3) | 30 | 25 | 35 | 35 | 40 | 12 | 12 | 12 | 6 | 30 | 35 | 25 |
   | b (2) | 15 | 12 | 15 | 20 | 40 | 8 | 10 | 40 | 10 | 18 | 20 | 15 |
   | c (1) | 25 | 15 | 20 | 30 | 25 | 3 | 15 | 40 | 8 | 30 | 30 | 20 |

3. **At night** only this follows (0x22F780): 11 words at +0xCE4, one per long course, are set anew. A few of the open courses are drawn, by the stage rand % 3, rand % 6, 3 + rand % 6, 5 + rand % 4 or
   6 + rand % 6 of them, not the last three when the weather is 2 or 3; each gets some of the bits 1–7 (course 8 of 1–6), by the stage rand % 2, rand % 3, 1 + rand % 2, 2 or 2. They mark seven corners, orange on COURSE INFORMATION's model (course_data.md §4.2). They go to a race's set-up too; what they do there is open [?].
4. **In the morning**: every open course's days + 1; every garage car's +0xD0 + 1; the list of things to tell is emptied; the list of events (§2); the team's morning (0x22E580, team.md §2); the used dealer (frontend.md §13.3); the tuned
   dealer (§22 there); who is in the paddocks (§4b); the team's meetings (0x22DD30, team.md §4) and what §4a says; +0x5840 = 0; on the first day of a week the week's titles (§5), then its figures go to 0 (136 bytes from +0xBC0); and the day's figures go to 0
   (2,920 bytes from +0x58).

### 4a. The rest of the morning (0x22DD30)

After the used dealer's day, when the list of things to tell already holds what came due:

- **Races** (0x2313C0): one item of type 7 with rank and number for each race of the second and third rank (30 and 10) that isn't won yet, whose course is open and that is held today
  (0x232690), but not for those held on every day. The first rank is left out. The news show tells of them (frontend.md §10.6).
- **The sponsors' pay**: on every day that divides by 15 (999 at most) the funds (formats/race_table.md §3) of all sponsors with a contract are added to the money, and message 11 names the sum (type 10).
  Confirmed by a real save of day 195: the item left in its list has the very sum of its contracts.

- **The team** and **who waits in a shop or at GO PASS**: team.md. They come before the races.

### 4b. The paddocks (0x22F470)

Every morning and at a new game, for each of the 11 long courses and each rank of races, 7 words at +0x52D0 + 28 · (3 · course + rank): driver rows, −1 for nobody. Bits of a row's ways
(formats/race_table.md §4) say who may come to its own course: 0x40 anybody, 0x80 to the second rank and 0x100 to the third, those two only when a race of the rank is held there today. Rows 0–356.

- The team's driver, on its course +3, comes to the second and third rank's, in the last of the seven places, unless its story is over.
- Five places are left, four beside the team. They are filled from the highest down to the first: first the rank's own guests, one drawn after the other, then from the regular ones. The sixth place always stays empty.

A real save of day 195 fits: its rows, their places and which courses had guests.

## 5. What the menus tell

**The titles of the week** (0x23B770): two numbers at +0x17 and +0x18 (those of the week before move to +0x19 and +0x1A), shown as strings 1616 + the first and 1672 + the second. The first of these that fits draws both,
each on its own, from the numbers given:

| The week's figures | Titles |
|---|---|
| the stage's mark, bit 0; bit 1 | 51–52; 53–54 |
| word +0xC34 = 0 and 14 battles or more | 21–23 |
| every organised race won, 15 or more | 24–26 |
| f32 +0xBFC ≥ 250 | 27–29 |
| word +0xC18 ≥ 12,000 | 30–32 |
| f32 +0xC00 ≥ 150 | 33–35 |
| word +0xC14 = 0, no battle lost, 14 or more won | 36–38 |
| word +0xC20 ≥ 8 | 39–41 |
| 30 organised races or more | 42–44 |
| word +0xC08 ≠ 0 | 45–47 |
| word +0xC34 ≥ 250 | 48–50 |

Battles won and lost are the shorts +0xBC8 and +0xBCA; the organised races nine words from +0xBCC, three per rank, the first of each the wins. Otherwise the titles are 20 less a sum of five grades each, a grade being 4 to 0:

- the first: drivers of kind 9 ever beaten (8, 5, 3, 1); of kinds 14 and 15 (25, 20, 15, 10); battles lost a day (under 2, 4, 6, 8); the share of battles won (1, 0.9, 0.8, 0.7) and of organised races won (0.9, 0.8, 0.7, 0.6), each a millionth to spare;
- the second: battles with anyone, all told (251, 151, 101, 51); f32 +0xC64 (100, 80, 70, 60); f32 +0xC80 (230, 200, 180, 170); f32 +0xC54 (over 3,700, 3,500, 3,000, 2,500); f32 +0xC5C (over 0.7, 0.6, 0.4, 0.2).

**Waiting to be read**: news whose word +8 is 0 (0x319810), letters of either box whose first byte is 0 (0x319360), posts whose byte is 1 on everybody's board and those of the open courses (0x319530).

**Battles**: shorts +0x24 and +0x26 won and lost all told, +0x60 and +0x62 today; whom the player met today: words from +0x64, count +0x5F8; with each driver today: shorts +0x5FC (lost) and +0x5FE (won) + 4 · driver.

**The reward for a stage** (0x23A650), in thousands: 1,500, 2,500, 3,500 for stages 1–3, or 3,900, 6,500, 9,100 when the stage carries a mark.

## 6. Not done

- The unknown driver's car (0x32C2B0) at a new game.
