# Spec: the meters and the countdown of a race

Changelog
- 2026-12-28: §4.1, §4.2, §6: the panel of kind 6, CLEARED after its bends, FAILURE.
- 2026-12-26: §4.3: the panels of the RECORD CHALLENGE.
- 2026-12-26: §5: ours has RETRY in every race but VS BATTLE; the original in practice alone.
- 2026-12-24: §1: ours can show metric units, off to begin with (dev/APP.md "Metric units"). The original has none.
- 2026-12-23: §4.1: the panel of a spirit battle.
- 2026-12-23: §4.1, §5: the panels of practice and its pause menu; §6: RETRY.
- 2026-12-23: §11: COURSE GUIDE, the small map.
- 2026-12-23: §8 to §10: the course bar, REVERSE and the arrows. §1: bit 0 of the display's state is the screen for two players.
- 2026-12-23: §6, §7: the menu after a race has its own page, race_results.md.
- 2026-12-23: §4.1: the panel of the races against a rival.
- 2026-12-23: §4.1: the panels of the races against the clock, for points and with life; §4.2: the drift board; §6: the pictures at the end go by the
  reason, not by the winner.
- 2026-12-23: §6: the fades at the start and at the end; §5: what RETIRE does, which was open.
- 2026-12-23: §5: the pause menu.
- 2026-12-23: §2: the mirror's frame.
- 2026-12-23: first version: the screens, the meters, the countdown, the car's name. Compared by eye with a capture of a run's start at night.

Tags: **[C]** confirmed in the program or in a capture, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`).
Ours: `src/game/race_hud.*`, `src/game/corner_arrows.*`, `src/game/course_guide.*` and `src/game/pause_menu.*`, used by `src/game/car_run.cpp`.

## 1. Screens [C]

Table 0x3D7760 has an archive entry and a number of pictures for each kind of screen: 0 the meters 19,077 (two players: 19,098), 1 the
countdown 19,078 (19,099), 2 REVERSE 19,079, 3 arrows 19,080, 5 the panel of the kind of run (its own table 0x3D7860; TRIAL, kind 14:
19,097). The animations are one bank, entry 19,183 (78 of them).

The object at 0x4CC0F8 holds: +0x138 the sort of run (a test run is 10), +0x139 the kind of panel, +0x388 state (0x1 two players share the
screen, 0x2 shown, 0x20 the countdown runs, 0x200 the pause menu is open, 0x400 it closes), +0x390 what GAME CONFIG lets show (0x1FE300: 8 METER, 0x10 CAUTION BAR, 0x20 BACK MIRROR, 4 COURSE BAR but not in
sort 10, 2 GUIDE, 1 PICT), +0x398 the countdown's frame, +0x39C the driver's view.

**Depth.** A layer L of a screen's items (formats/screen.md, +0x40) is drawn at depth 3 + 2L; smaller is nearer. The dials aren't items:
they lie at depth 19, behind layer 7 (needles) and in front of layer 9 (backs and bars).

## 2. Meters (0x1F8C40) [C]

Two sets of items, for the driver's view and for the view from behind.

| | Driver's view | Behind |
|---|---|---|
| groups | 35, 31, 33 | 36, 32, 34 |
| middle of the dials: speed, revs, boost | (216, 312), (304, 312), (156, 362) | none, (496, 280), (456, 248) |
| mph digits, units first | 7, 6, 5 | 16, 15, 14 |
| gear, AT or MT, side brake | 8, 4, 9 | 17, 13, 18 |

- Group 30 is the mirror's frame, for the driver's view with BACK MIRROR: four corners about (192, 72), 256×64. The picture in it is
  race_camera.md §7. Items 40 to 44 are the course bar (§8).
- Digits: picture 21 + digit of the whole mph, km/h ÷ 1.60934.
- Gear: picture gear + 7, 17 N, 18 R; a car with one gear shows 16, D. AT is picture 19, MT 20; at full throttle it takes palette 1.
- The (!) shows while the side brake is on.
- No boost meter unless the engine has a turbo or supercharger, its own or bolted on (record +0x11).
- Bars, items 37 (brakes: fade) and 38 (tyres: mean wear): width 13 × share; when full, palette 1 and a loop (animations 0 and 2).

**Needles** (table 0x3C0910: angle at the most, at the least, and the most it turns in a frame):

| | most | least | step |
|---|---|---|---|
| speed | 40° | −181° | 5° |
| revs | 127° | −114° | 10° |
| boost | 90° | −180° | 10° |

**Dials** (0x1FF2F0) are pictures chosen by two bytes of the engine's block (formats/car_db.md §2b). Speed, +0xC8 from 1: 180, 210, 230,
250 mph, entries 19,187 on. Revs, +0xC9: three of each top, 7,500 (19,207 on), then 8,000, 9,000, 10,000, 11,000 (19,195 on). Boost goes
from −1 to 2 (19,185). At night 4, 15 and 1 are added to the entries.

## 3. Countdown (0x1F99A0) [C]

Frames are counted from 0; `left` = 211 − frame. From `left` 209 the screen plays animation 24 of 230 frames and goes when it ends.
While `left` is 1 to 179, items 1, 2, 3 show the tenths, hundredths and thousandths of (left % 60) ÷ 6 as picture 6 + digit. System sound 1
plays when (left + 1) % 60 is 0, sound 2 at `left` 1. The race starts after 210 frames; until then the cars are held.

Three words, items 9, 10 and 11, by the sort of run (0x1FA470):

| Sort | Words | Pictures |
|---|---|---|
| 10 | RUN FOR TRIAL | 30, 18, 31 |
| 0, 2 | PREPARE FOR STRUGGLE | 17, 18, 19 |
| 0, 2, race kinds 1, 2, 7, 8 | CATEGORY RACE READY | 23, 24, 22 |
| 4 | SPONSOR TEST READY | 25, 26, 22 |
| 6 | SECTION PRACTICE READY | 20, 21, 22 |
| 7 | ATTACK FOR, and its kind | 27, 18, 28 / 29 / 32 |
| 8 | RECORD TOUR READY | 33, 34, 22 |

## 4. The car's name (panel 19,097) [C]

Text 0 the name (string 22 + car), 1 the maker, 2 the model code (322 + car), in palette 3. Item 3 shows the driven wheels: 11 4WD (12
for car 182), 13 FF, 14 FR, 15 MR, 16 RR.

### 4.1 The panels of the other kinds [C]

Table 0x3D7860 has the screen, 0x3C0C10 the routine. A time is seven digits (minutes, seconds, thousandths), points are six without leading
zeros; "picture n" is the 0. Times stop at 99'59"999, points at 999,999. The words above the times are part of the pictures.

| Kind | Screen | Time to beat | Own time | Else |
|---|---|---|---|---|
| 1 | 19,084 | 6–12, picture 13 | 15–21 | TOTAL POINT 30–35, CLEAR POINT 0–5, picture 2; REST CA SEC, the bends left, 28 and 29, picture 13; §4.2 |
| 2 | 19,088 | 0–6, picture 0 | 7–13 | texts 20 name, 21 maker, 22 code; the driven wheels 26, pictures from 12 |
| 5 | 19,089 | 4–10, picture 1 | 17–23 | the SP bar: items 0 and 1, 68 wide at 12,000 |
| 7 | 19,091 | 3–9, picture 1 | 10–16 | LEVEL, the trial's number from 1, items 1 and 2, picture 1; texts 23, 24, 25; the wheels 30, pictures from 15 |
| 8 | 19,090 | 6–12, picture 13 | 16–22 | TOTAL 31–36, 1ST POINT 0–5, picture 0; LEVEL 14, 15, picture 13 |

| practice, 1 | 19,095 (panel 10) | | 1–7, picture 11 | TOTAL POINT 13–18, picture 0; REST CA SEC 11 and 12, picture 11; §4.2 |
| practice, 2 | 19,096 (panel 9) | | 0–6, picture 0 | texts 10 name, 11 maker, 12 code; the wheels 15, pictures from 12 |

**Kind 6, a goal for every bend** (19,085; 0x1F3590, counted by 0x1DB0C0). It has no clock: the race has no limit.

| Items | Shows |
|---|---|
| 0–5 | NEXT CA SEC CLEAR POINT: the points the coming bend asks for (or the one the car is in), picture 3 the 0, without leading zeros |
| 7, 8 | REST CA SEC, the bends left, picture 14 |

The drift board (§4.2) belongs to it, but no total. When a bend is over and not spoilt, screen 19,110 plays animation 28 once, 40 frames: CLEARED, in the middle; not
in the race's first five frames, nor under the pause menu or after giving up. The routine itself doesn't look at the points. A bend with too few ends the race in
that frame; whether CLEARED then still comes up under FAILURE is open [?], ours leaves it out. Between two players (dev/ONLINE.md) ours shows the panel of kind 1.

**Kinds 3 and 4, against a rival** (19,086; 0x1F3AF0). The own time is in items 7–13, picture 15. Two measures have five places each, of
which one is the point (picture 14); it stands where the most digits fit: 1.234, 12.34, 123.4 (0x1EED80).

| Items, the last first | Shows |
|---|---|
| 4–0 | GOAL DISTANCE, miles: the player's whole metres left ÷ 1.60934 |
| 21–17 | RIVAL DISTANCE, yards, without its sign: metres ÷ 0.9144 |
| 28 | the sign: picture 12 with the rival ahead, 13 behind; unseen at 0 |

The gap is counted by the race's rules, so it stays 0 until GO. The digits flash (palette 2) by a looped animation (0x1DB2D0): the first
(22) under 500 m from the goal; the second (23) in kind 3 while the player leads by less than 5 m, in kind 4 while more than 120 m behind.
Both stand still once the race is over.

**The SP bar** (0x1DB1D0, 0x1F3950). Item 0 is the life, item 1 behind it the life and what was just lost. What a wall takes, in a frame in
which the car touches one, is added to the lost part, which then shrinks by 44 a frame.

**Kind 0, the spirit battle** (19,087; 0x1F4360, counted by 0x1DB820). The own time is in items 20–26, picture 17.

| Items | Shows |
|---|---|
| 11, 12 | the player's spirit, and behind it that with what was just lost: scale x 34 at 12,000, from the middle to the left |
| 13, 14 | the rival's, to the right |
| 0 | the sign: picture 14 with the rival ahead, 15 behind; unseen at 0 |
| 5–1 | the distance in yards, as in kinds 3 and 4; picture 4 is the 0, 16 the point |
| 7–10 | the distance as a bar. s = the gap in metres, at most 50 either way, ÷ 1.60934 ÷ 50 (so it never quite reaches the ends): scale x of 9 and 10 is 7s; x of 7 is 64 − 64s and of 8 64 + 64s; their origin x −4 + 4s and −4 − 4s |
| 27 | the player's titles of the week, one word after the other (862: strings 1004 and 1060 + number, progress.md), palette 1 |
| 28 | the rival's nickname, 1116 + driver, palette 1 |

Strings are those of a race's own bank (formats/text.md §1). What was lost shrinks as below, by 48 with two players. Falling behind takes spirit
without such a trail: only walls leave one.

### 4.3 The RECORD CHALLENGE (sort 7) [C]

| Kind | Screen | Best run | This run | Else |
|---|---|---|---|---|
| 1 | 19,092 (0x1F1C90) | points 18–23, picture 0; 0 without one | points 38–43; the time 26–32, picture 12 | the bends left 36, 37; group 44 at a gate |
| 2 | 19,093 (0x1F0FC0) | 25–31, picture 0; 99'59"999 without one | 32–38 | LOSS TIME 48–54, HIT 55–57; group 58 at a gate |
| 7, 8 | as in §4.1 | in the place of the time or the points to beat | | |

At a gate the group shows CHECK POINT n, what the section came to, and how far that is from the same section of the best run, with a sign; for 60 frames (the last
of them the race's end hides). The difference has palette 2 when it is better, 1 when worse, 0 when equal. Without a best run only the section's own figure shows,
in the middle. The best run is that of the course, way and car category.

### 4.2 The drift board (19,083; 0x1DB400 counts, 0x1EFCB0 shows) [C]

For kind 1 (and 6). Items 12–16 are the bend's points, picture 19 the 0, at most 99,999.

| When | Animation of 19,183 | Sound |
|---|---|---|
| a bend begins | 6, ACTION! | 14, higher by CA SIGN |
| the points rise | 4, looped | 11, for as long |
| the bend is spoilt | 9, STOP JUDGMENT! | 13 |
| the bend is over | 5, then the points run into the total, 20 a frame | 10 from 1,000 points |
| … in kind 6 | | 10 not from 1,000 points but when they reach the bend's goal, and are more than 0 (0x1F02AC) |
| … worth 100 or more | 7, a word | |
| … the second good one in a row, or later | 8 after the word, COMBO BONUS | |

The word goes by the points: up to 1,000 NOVICE FIGHTER!, 2,500 AVERAGE!, 4,000 EXPERT!, 7,500 AMAZING!, above UNCROWNED MONARCH! (pictures 4, 3,
2, 5, 6 of item 11). The bonus shows 1,000, 1,500, 2,000 or 3,000 for two, three, four or more bends. The board stands still while the race is
paused or given up. Ours doesn't play sound 11, and none of the sounds of kind 8 (0x1DAEE0): 11 while the score rises, 13, and 10 when the
wanted points are reached.

## 5. The pause menu (0x4CC0F0) [C]

**When.** Start pauses the running race, not the countdown, and not while the menu of the last pause still closes. Until it is over the
cars, the camera, the meters and the race's clock stand still, the sounds of the cars are stopped and the music waits. The menu is
drawn over everything else.

**Rows.** The sort of run chooses one of five kinds (0x1FE640) and with it the screen (0x3D7970), the rows (0x3D76A0) and the animations.

| Kind | For | Screen | Opens, closes | Rows |
|---|---|---|---|---|
| 0 | every other run, a test run too | 19,111 | 32, 33 | CONTINUE, BGM VOLUME, SE VOLUME, VIBRATION, RETIRE |
| 1 | section practice (6) | 19,112 | 35, 36 | the same, with RETRY second |
| 2 | replays (11) | 19,112 | 35, 36 | CONTINUE, AGAIN, the three settings, END REPLAY |
| 3 | sort 9 | 19,113 | 38, 39 | CONTINUE, EXIT |
| 4 | replays (11) | 19,114 | 40, 41 | CONTINUE, AGAIN, END REPLAY |

Which of 2 and 4 a replay takes is open [?].

Ours has kinds 0 and 1, but shares them out differently, by the player's wish: 1, with RETRY, is the menu of every race and run, and 0 is left to
VS BATTLE (dev/ONLINE.md), where nobody can start over by themselves. Kind 1 has one row more before RETIRE, our PHOTO MODE (dev/PHOTO.md): the screen is
drawn a second time, one line further down, with only its last line showing. The items of 0, on 19,111 (animations are of 19,183):

- Texts 0 to 4 are the rows, 5 and 6 the volumes in digits, 7 ON and 8 OFF; the one that is set has palette 3. Texts show only while the
  menu is open, not while it opens or closes. They are strings 876, 870 + 936, 925 + 936, 935 and 1691 of the race's bank
  (formats/text.md §1), 798 and 799; 863 joins two and 938 writes the number.
- The cursor lights one child of group 92, on VIBRATION one of group 26, which itself shows then; it pulses with animation 42.
- A volume's bar is sprite 58 (BGM) or 60 (SE), its palette the volume. Fifteen squares lie on it, from 28 (group 64) or 43 (group 65):
  those below the volume are hidden, and the last of these blinks with animation 34 or 37 while the cursor is on its row. Off the row it
  stays hidden. While the menu opens and closes the bars stand at 0.

Kind 1, on 19,112: rows are texts 0 to 5, RETRY string 923; the volumes 6 and 7, ON 8, OFF 9; the cursor's groups 101 and 31; the bars 63 and 65, the squares from
33 (group 69) and 48 (group 70). The rest is the same.

**Keys** (0x1DC5E0, 0x1ED540), while it is open:

| | | Sound |
|---|---|---|
| Up, down | the row, round the ends | 7 |
| Left, right on a volume | by 1, from 0 to 15; heard and kept at once | 7, or 8 at an end |
| Left, right on VIBRATION | the other one | 7 |
| Confirm on a setting | nothing | none |
| Confirm on another row | does it | 5 |
| Back | puts the three settings back as they were and goes on | 6 |
| Start | goes on, with the settings as they are now | 9 |

Opening it is sound 9 too. When it goes on, the race runs at once, under the ten frames in which the menu closes.

**RETIRE** ends the run (message 11 with 3, §6), **RETRY** too (with 5). The menu is gone at once, without closing.

## 6. The start and the end [C]

A counter (+0x120) darkens the picture: black, counter × 128 ÷ 20 of 128. It lies in the last but one of a picture's slots for such
sheets (0x1A9A20), so over the meters too [I].

**Start.** The counter is 20 when the screens are made and falls by one a frame while the countdown runs (0x1F99A0).

**End** (0x1DCA30, by message 11; 0x1F6AA0 every frame). The state (+0x388) gets 0x40, the race is over, and

| How it ended | State |
|---|---|
| by the race's rules, RETIRE | 0x80 on, countdown and pause menu off |
| RETIRE, RETRY, AGAIN, END REPLAY, EXIT | 0x100, given up |

- With 0x80, screen 19,107 plays animation 27 (60 frames), with two pictures for the reason (row +0xEC8): RETIRE (6 and 7) after giving up, FAILURE (4 and 5) when beaten in kind 6, else
  CONCLUDE (2 and 3). 0 and 1, CLEARED, are other sorts' [I]. When it has ended the counter goes from
  −6 up to 21, and from 0 on the picture darkens. Sorts of run from 10 on, a test run among them, don't show the screen, but wait for
  its animation all the same. So the last 20 of about 88 frames are the fade.
- Without 0x80 there is no screen, and the counter starts at −70.
- After 90 frames (race_rules.md §1) the picture is dark. A race then shows its results (race_results.md). A test run leaves the race mode without them,
  as sorts from 10 on do; ours goes back to TEST RUN.

Until it is dark the meters go on. The (!) goes out. Given up, the needles stay within a step of where they were and a full bar's loop
stands still.

The car brakes by itself (driving_controls.md §5), the camera stays the one it was, the sounds go on. No fanfare: a race of terms 0
has none (0x1DF020).

**RETRY** (0x1D8830). When it is dark there are no results: the race begins again from its loading on. No music of a result.
Ours does the same in the races that count: the attempt given up leaves nothing in the save, no loss, no money and no distance driven. In a row of
team races it is the race being driven that begins again, with the SP it began with; the ones won before it stay won.

## 7. Open

- The guide of the lot with the posts (0x1F5B30, course row 8) and the screens for two players: found, not written.
- Whether the course's fog dims the map (§11).

## 8. The course bar (0x1F8720) [C]

Only with COURSE BAR on, not on course row 8 and not in a test run. A car's share is its metres of the race (race_place.md §3) by the
race's length, 0 to 1 (0x1DBC84). Items of the meters' screen:

| Item | What | One car | Two cars |
|---|---|---|---|
| 44 | the bar, at (24, 200), 16×224 | | |
| 41 | the player's mark | x 28, y 405 − 195 × share | x 24, the same y |
| 40 | the rival's mark, x 32 | hidden | y 405 − 195 × the rival's share |
| 43 | the way behind, from the foot of the bar up | height 12 × share, in pictures of 16 | 12 × the smaller share |
| 42 | between the cars | hidden | y 408 − 195 × the smaller share, height 12 × the difference |

## 9. COURSE PICT: the arrows of the next bends [C]

Not on course row 8. They are away under REVERSE (§10) and while the pause menu is open.

**The lists.** Table 0x3D7E30 has two addresses for each row of the course table, the list for direction 0 and the one for direction 1. An
entry is 12 bytes: s32 from, s32 to, u8 kind; kind 11 ends a list. The bends are the arrows' own, not those of the course table. A place is
32 × (segment, counted through all areas, + the share to the next one), cut to a whole number (0x2015D0). In direction 1 the places grow, in
direction 0 they fall. Rows 7 and 8 have empty lists. Ours reads them from the player's disc.

| Kind | 0, 1, 2, 3 | 4, 5, 6, 7 | 8 | 9 | 10 |
|---|---|---|---|---|---|
| arrow | right, from an easy bend to a hairpin | the same to the left | ! | straight on, short | straight on, long |
| picture | 2, 4, 6, 8 | 1, 3, 5, 7 | 0 | 10 | 9 |

**Which ones** (0x2018B0). Every frame at most two entries, in the order of the list: those
- the car is in, with how far through it is as a share;
- the point ahead of the car is in, with 0.01. It is v² × 0.004 ÷ 0.078125 places ahead, v in km/h and at least 100: 512 places are 16 segments, 40 m;
- that were among them a frame ago, until the car is past their end.

For a car that is turned round the direction is taken the other way, so nothing fits.

**Coming and going** (0x1F6F10). Each entry shown has a counter that grows by 0.01 a frame. From 0 to 0.1 the arrow comes in; then it jumps to
0.9 and rests there as long as the entry is among the two; then it goes, and at 1 it is gone and the others move up. An entry whose share is
over 0.05 when it is first seen begins at 0.8, so without coming in. The first two are drawn. Once the race is given up the counters stand.

**Where** (0x1F78E0), on screen 19,080. An arrow rests at the place of item 0, (320, 144). Item 1, 43 to the left and 51 above, gives the
offsets and the size of one that waits behind; item 2 is never seen. With *w* the counter:

- y = 144 − 51 × (1 − w ÷ 0.1) coming in, 144 + 51 × (w − 0.9) ÷ 0.1 going, else 144; but at least 48 above the arrow before it (the first: above 448).
- *n* = 1 − |144 − y| ÷ 51. The size goes from item 1's at n = 0 to 1 at n = 1.
- Above the rest it stands 43 × (1 − n) to the right for kinds 0 to 3, to the left for 4 to 7, in the middle for the others.
- Opacity: n; n ÷ 3 below the rest; n + 1/3 for the second one at or above the rest.

## 10. REVERSE (0x1DC010, 0x2008D0) [C]

While the race runs, the car goes the wrong way (race_place.md §5.1) and no two players share the screen, screen 19,079 shows with animation 25
looped. A counter goes round 0 to 39; system sound 3 plays at 1. The pause menu doesn't stop it.

## 11. COURSE GUIDE, the small map (0x1F62F0, 0x329FA0)

With COURSE GUIDE on, for one player, in sorts of run below 9, so not in a test run, and not on course row 8. [C: 0x1FE480]

**The screen** is 19,081: a frame at (24, 72), GOAL and mi, and four digits, items 0 to 3 from left to right. Pictures 3 to 12 are 0 to 9,
13 is the point. They show the player's whole metres to the goal ÷ 1.6093423 as whole thousandths of a mile *n*: below 10,000 with two
decimals, from there on with one; the rest is cut off. [C]

**The maps.** Table 0x3C89A0 has an archive entry for each row of the course table:

| Row | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| entry | 18,970 | 18,966 | 18,976 | 18,990 | 18,962 | 18,964 | 19,000 | 18,988 | −1 | 18,972 | 18,994 |

| Row | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 |
|---|---|---|---|---|---|---|---|---|---|---|
| entry | 18,974 | 18,980 | 18,996 | 18,982 | 18,968 | 18,998 | 18,986 | 18,984 | 18,978 | 18,992 |

Each is a pack of two models in the format of the gates (formats/course.md §8.1), without textures and white. Model 0 is the course, a flat strip
some 14 m wide whose middle is the driving line at 1/100 of its size, heights too. Model 1 is a car's arrow; its tip is towards −z. [C: compared
with the driving lines of all 20 courses]

**The picture.** [C]

- The window is 127×127 at (24, 72). First 64 of 255 is taken from every colour in it. Then the course, white, then an arrow for each car, the
  player's last. Colours: the player's (159, 4, 42), the other's (7, 90, 147).
- All of it is drawn with the 3D scenery, before the screens of depth below 12, so the frame and the text lie over it (0x204FC0: such screens are in list 2,
  the scenery and the map in list 1, screens of depth 12 on in list 0).
- An arrow is 0.6 as wide and 0.9 as long as its model, flat, turned by the car's heading, at the car's place × 0.01.
- The camera is 16 units above the player's car and looks straight down; up is where the car points, so the map turns and the player's arrow doesn't.
  Its distance from the picture is the main view's in pixels, 614.7 across and 560.9 down. So the window shows about 330 by 360 m, and
  higher parts of the course look a little nearer.
- The map has the main view's fog range and its materials ask for fog. On the rainy variants, where fog starts in front of 0 m, it would take away about
  a quarter of the colour. Whether it does is open; ours has none. [?]

Ours draws the arrows over the course without comparing depths. The game compares them, which differs only where a road crosses over the
car's own. [I]
