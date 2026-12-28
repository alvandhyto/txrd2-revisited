# Spec: the results and the menu after a race

Changelog
- 2026-12-28: §5d: ours has RETRY after every race.
- 2026-12-26: §5c: the RECORD CHALLENGE.
- 2026-12-24: §5b: after a sponsor's test.
- 2026-12-23: §5b: against a rival of the parking areas.
- 2026-12-23: §5a: practice.
- 2026-12-23: §1, the music.
- 2026-12-23: first version: the races of the Conquest's calendar and the trials.

Tags: **[C]** confirmed in the program, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`).
Ours: `src/game/race_results.*`, used by `src/game/car_run.cpp`.

## 1. When [C]

Once the picture is dark (race_hud.md §6) the menu is set up (0x1DCA30 → 0x1EB960; object at 0x4CC0E8), for every sort of run below 10. A frame is
0x1EC340 (input 0x1E95D0, states 0x1E9010), drawing 0x1EC160. The music of the result begins with it (race_sound.md §7). The sort (HUD object +0x138, set at 0x2011D4) is

| Run | Sort |
|---|---|
| the Conquest, by the terms (race row +0xEE4): 0 a run by oneself | 10: no menu |
| 1 a race of the calendar or a trial: by its rank, NORMAL, ADVANCE, MASTER; a trial counts as NORMAL | 0, 1, 2 |
| 2 and 5 against a driver; 3 an invitation; 4 practice | 3; 4; 6 |
| the other modes (0x3B3524): 2, 3, 4; 5 a replay | 7, 8, 9; 11: no menu |

§2 to §5 are about sorts 0 to 2; §5a is what differs for 6, §5b for 3 and 4. Ours can't run the others.

## 2. Screens [C]

All animations are from bank 19,183. The strings are the race's (text.md §1).

| Entry | What |
|---|---|
| 19,118 | backdrop |
| 19,163 to 19,182 | the course's name, by the row of its table (0x3D7C70 → rows at 0x3C09F8); item 0 of up to five places. 0 to 20: 19,165, 163, 170, 168, 166, 172, 171, 170, 182, 164, 167, 173, 169, 175, 176, 177, 178, 181, 179, 180, 174 |
| 19,131 | the sheet: §4 |
| 19,115 | date, money, weather: §3 |
| 19,129 | kind of race, conditions, how it ended: §3 |
| 19,116 | key bar over the sheet; CANCEL (item 2) is pale, palette 1 |
| 19,123 | the menu |
| 19,117 | key bar over the menu, with a line of help in item 0 |

SHORT CUT MENU is pale on both bars. Order from the back: by the items' layers (race_hud.md §1), so the menu and what it darkens lie behind the date and the key bar.

## 3. Date and conditions (0x1E9C50) [C]

- 19,115 is laid out like the front end's bar (frontend.md §12.4), without the sky: digits are pictures 8 to 17, weekdays 20 to 26, item 12 picture 18 DAY or 19 NIGHT, item 18 palette 1 at
  night. The day shows at most 999. Day and money come with the race's row (+0xEE8, +0xEEC), so they are those from before the race [I].
- Item 17, the weather 0 to 5: pictures 3, 4, 5, 2, 7, 6. The sky (0x1FBC80) is an entry of its own, 400 × 48 at the place of item 21, between that and the
  items before it [I for the depth]: 19,276, 278, 280, 274, 284, 282 for weather 0 to 5, the next entry at night.
- Item 11 is an event's badge; it hides when a byte of the row (+0x19) is 4 [?: what sets it]. Ours always hides it, as in the front end.
- 19,129: text 10 two words (863, palette 4): TIME ATTACK (933, 865) or in MASTER TA BATTLE (931, 867), the first replaced by the kind of race: 0 → 926 SP, 1 and 8 → 873 CA, 3 → 894 FL,
  4 → 906 LF, 5 → 932 TAC, 6 → 875 CAT. 11 is 820 UPHILL for direction 1, else 819 DOWNHILL, on the lot 881; 12 the weather: 825, 826, 829, 827, 828, 830; 13 is 831 DAYTIME or 832 NIGHTTIME.
- Item 14, how it ended: RETIRE (picture 2) after giving up; in MASTER YOU WIN!! (4) or YOU LOSE (3); else RANKING (0) with a place and DROPPED OUT OF RANKINGS (1) without.

**The place** (0x1EABE0): 6 after giving up, 5 without a win; in MASTER, and against a rival (kinds 3, 4), a win is 0; in kinds 1 and 8 it goes by points (0x1B1AD0), else by time (0x1B19E0). Both are in
race_rewards.md. Item 26 of the sheet shows 1ST to 5TH, not in MASTER.

## 4. The sheet (0x1E4A50) [C]

| Text | Shows |
|---|---|
| 16 (palette 3), 17 | NORMAL, ADVANCE or MASTER with RACE (863: 913, 866, 910; 920) and the race's name (676, 646, 636 + n); on the lot GYMKHANA (898) and LEVEL n + 1 (941) |
| 18, 22 | PRIZE (918) and the place's prize; place 5 → 1, that is 1,000 CP; retired nothing |
| 19, 23 | SPONSOR BONUS (928, 871), only for the first place |
| 20, 24 | TOTAL PRIZE (934, 918), the sum |
| 21, 25 | C-EXP (872) and the race's points (954) for the first place, else 0; the row, group 31, isn't there on the lot |

Labels have palette 1, amounts the CP sign in palette 4 (0x222A40). The first place flashes: 1ST with animation 46, in MASTER YOU WIN!! with 45, looped while the sheet is up.

## 5. States [C]

The picture comes out of the dark over 21 frames, then the sheet answers.

- **Sheet**: Confirm opens the menu (sound 5); Back is refused (sound 8).
- **Menu**: 19,123 opens with animation 53 (37 frames, the picture behind goes darker) and closes with 54. CONTINUE and REPLAY; the frame is group 10 with the pulse, animation 42; text 8 names the
  chosen one (876, 922), once the menu stands, and the help is 1705 + the item. Moving has sound 7, Back goes to the sheet, sound 6.
  An item that can't be chosen has its icon (group 9) at 0.3 opacity and is skipped: REPLAY after giving up.
- Confirm (sound 5): the frame goes, the picture goes dark over 21 frames, then the choice is carried out (0x1DCDB4). CONTINUE leaves the race mode; the front end pays and tells (race_rewards.md, frontend.md §25.2).

## 5a. Practice (sort 6) [C]

- The sheet is 19,132 (0x1E48A0). Text 4, palette 1, is TOTAL TIME (863: 934, 933) or for CA ATTACK TOTAL CA POINT (864: 934, 873, 917). Text 5 is the time
  (949: minutes, seconds, thousandths, at most 99'59"999), the points (954), or RETIRE (1691) after giving up. Item 14 of 19,129 is hidden.
- The menu is 19,124, animations 55 and 56: RETRY (923), REPLAY (922), REPLAY SAVE (922, 924) and EXIT (893). Icons group 16, frames group 17, name text 14, help
  1705 + 1 to 4; the cursor begins on RETRY, and goes round the ends. The two of the replay can't be chosen after giving up.
- RETRY loads the same race again (message 14); EXIT leaves the race mode, as CONTINUE does (0x1DCDB4). Nothing is paid.
- Lists and animations of all the menus: 0x3D72E0 and 0x3D7350.

## 5b. Against a rival (sort 3) [C]

- Item 14 of 19,129 is YOU WIN!! (4) or YOU LOSE (3), the latter after giving up too (0x1EAE80). The menu is 19,125, animations 57 and 58, with CONTINUE, REPLAY and REPLAY SAVE.
- The sheet goes by the kind of race. Labels have palette 1; times, points and RETIRE as in §5a:

| kinds | sheet | labels | values |
|---|---|---|---|
| 0, 3, 4 | 19,133 (0x1E40B0) | 4 BATTLE TIME | 5 the time |
| 2, 5, 6, 7 | 19,134 (0x1E43D0) | 8 what to beat, 9 the total; points for kind 6, else time | 10, 11 |
| 1, 8 | 19,135 (0x1E4770) | 16, 17 points to beat and total, 18, 19 the same of the time | 20, 21 points, 22, 23 time |

- Without a win kinds 2, 5 and 7 show 1699 instead of a time, kind 5 without spirit left 884. Beaten before the end (reason 2) kinds 1 and 8 show 1699 and no points (883), kind 6 no points.
- All races of a row (parking.md §5) are paid after the last sheet.
- An invitation, the sponsors' tests (sort 4), has all of this but the menu: that is the one of sorts 0 and 1, 19,123 (0x1FE640 chooses the row of the table 0x3D72E0).

## 5c. RECORD CHALLENGE (sort 7) [C]

- The header is 19,120: category (text 7), the RP earned (8), and the car (9 to 11). The course's picture, the date and 19,129 aren't drawn; the sheet has their words.
- The sheets: 19,137 (time, 0x1E3D20), 19,136 (points, 0x1E3960), 19,141 and 19,140 for the short courses (0x1E30C0, 0x1E2E20), 19,138 and 19,139 for gymkhana (0x1E3710, 0x1E33E0).
  Each has this run's sections and sum, and beside each how far it is from the best run before it: palette 6 for better, 3 for worse, 0 for equal or without one.
- Given up: RETIRE (1691) for the sum, the empty figures 882, 883, 884 elsewhere. Gymkhana for points that ran out of time has 1699.
- The menu is 19,126: RETRY, REPLAY, REPLAY SAVE, GHOST SAVE (choice 5) and EXIT, and the password of record_challenge.md §6, empty in ours. REPLAY, its saving and
  the ghost's can't be chosen in ours.

## 5d. RETRY after a race that counts (ours)

Not in the original, by the player's wish: the menus of sorts 0 to 4 have RETRY too, second after CONTINUE, on which the cursor still begins.
- Sorts 0, 1, 2 and 4 are drawn on 19,125 (three icons) instead of 19,123, and sort 3 on 19,124 (four) instead of 19,125, with those screens' own animations. The icons
  are put in our order: CONTINUE is item 2 of 19,125, REPLAY and REPLAY SAVE are items 3 and 4 of 19,124 (`ScreenView::show_picture_of`). RETRY's is our
  own, two arrows going round in CONTINUE's colours (`draw_retry_icon`), by the player's wish: practice's icon for it is the same as CONTINUE's, the RECORD CHALLENGE's a flag.
- It does what RETRY in the pause menu does (race_hud.md §5): the same race from its loading on. The race just driven, won or lost, isn't paid or told, and
  nothing is saved. In a row of races only the last one is driven again.

## 6. Open

- PLACEHOLDER: ours keeps no replay, so REPLAY and REPLAY SAVE are never to be chosen.
- The other sorts: their sheets, menus (19,126 to 19,128) and saving. They come with those runs.
- Compared only with itself: a capture of the real screens is wanted.
