# VS BATTLE (page 47)

Traced from the US program, 2026-12-25. The page's object is made at 0x3103B0; its methods are in the table at 0x3E44F0: load 0x30FA00, update 0x30C620,
draw 0x30F3A0, open a state 0x30E300, its opening 0x30DE20, close 0x30D770, confirm 0x30BE00, back 0x30BCA0, start of the race 0x30FE00.
The port uses the pages of §2 for its races over a network (dev/ONLINE.md); the original's race for two on one screen isn't written.

## 1. Screens

| Entry | |
|---|---|
| 19,297 | VS BATTLE in large letters, the background of the course's page |
| 19,298 | the course's conditions |
| 19,299 | background of all pages from there on |
| 19,300 | BATTLE MODE |
| 19,301 | CAR CATEGORY and the tab 1PLAYER |
| 19,302, 19,592, 19,593 | MAKER SELECT and the makers' signs |
| 19,303 | CAR LIST |
| 19,413, 19,414 | the course's name, plate and arrows; the map |
| 19,590, 19,591, 19,724, 19,613 | the car, and the picture while the race loads |

Animations (the words at 0x3C74A0 and on): 0 to 2 for 19,297 and 3 for its title, 4 to 6 for 19,298, 7 and 8 for 19,299, 9 and 10 for 19,300, 11 and 12 for 19,301,
13 and 14 for 19,302, 15 for 19,303; 205 and 206 for 19,413 with 207 and 208 when the course changes, 209 to 211 for 19,414.
Slot 0 has the entrance, 1 the exit, 2 what goes round.

## 2. States

| State | | Kept at |
|---|---|---|
| 0 | the course, one of 19; help 960 | +0x230 |
| 1 | START POINT, WEATHER, TIME (strings 1000, 999, 933; help 961, 963, 964), as TEST RUN's sheet for a course | +0x231 row, +0x232 way, +0x233 weather, +0x234 time |
| 2 | BATTLE MODE: three pictures; strings 10,284 to 10,286, help 10,287 to 10,289 | +0x235 |
| 3 | "Turn on collision detection for rival cars during battles?" (10,290), not for SP King | +0x236 |
| 4, 9 | what kind of car, for 1PLAYER and 2PLAYER | |
| 5, 10 | the maker | |
| 6, 11 | the model | |
| 7, 12 | the colour (10,297) | |
| 8, 13 | "Enable shift assist?" (835; help 846, 847) | |
| 14, 15 | the cars of a memory card (959) | |

## 3. The race

- Sort 4 (0x3B3524), so the cars start side by side (course_line.md) and the rules are those for two (race_rules.md §2). [C]
- The kind comes from the table at 0x3C8270, 02 01 00: Speed King is kind 2, CA King 1, SP King 0. [C]
- "No" in state 3 sets 0x8 in the flags of both cars; what reads them isn't traced. The port leaves out the contact between the cars. [I]

Open: which courses can be chosen [?], the screen for two players (race_hud.md §10), the results of such a race [?].
