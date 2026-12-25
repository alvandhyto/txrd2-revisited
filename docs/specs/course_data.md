# Spec: COURSE INFORMATION (page 4)

Changelog
- 2026-12-24: first version. Ours was looked at on all 19 courses and from all five pages that lead here. No capture of the original yet.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. All [C] unless tagged. Code: `src/game/course_data_page.cpp` (§1 to §3), `src/game/course_map.*` (§3, §4).

Constructor 0x24B470, method table 0x3E38F0: its screens 0x24B340 (list 0x3C67D0), update 0x2494C0, draw 0x24B090, a state's entrance 0x24A880, what keeps the keys
away 0x24A4F0, closing 0x24A250, confirm 0x2491D0, back 0x249060, the course's plate 0x249E30, the sheet's texts 0x249840.

A course's number here is its place in GO PASS: 0–10 the long ones, with ten places each, P0 at the bottom; 11–18 the short ones, with two; 19 the oval; 20 the
lot with the posts. Texts and models go by another order, `kCourseOrder` (0x22AE80), "order" below.

## 1. Screens

| Screen | Page's number | Content |
|---|---|---|
| 19,645, 19,647 | 167, 169 | the course's plate and the map of Japan, GO PASS's own (frontend.md §23) |
| 19,384 | 379 | backdrop |
| 19,385 | 380 | LONG COURSE and SHORT COURSE: text 8, pictures group 11, frames group 12, outlines group 13 |
| 19,386 | 381 | the way: text 8, pictures 10, frames 11, outlines 12 |
| 19,387 | 382 | the sheet over the model: texts 0–8, 11 and 12; 21 CA AREA, 22 SECTION, 23 and 24 the signs of L1 and R1, 27 the arrows, 29 what slides |
| 19,388 | 383 | the posts' backdrop |
| 19,389 | 384 | the posts: item 0 LEVEL, picture 22 + n; item 12 the way through them, picture 2 + n |

## 2. States

| State | What | Drawn, from behind | Help |
|---|---|---|---|
| 0 | long or short | 379, 380 | 3038 + cursor |
| 1 | the course | 379, the looping picture, 167, 169 | 3040 |
| 2 | the way, downhill or uphill | 379, the picture, 381, 167 | 3041 |
| 3 | the sheet, SECTION | the model (§4), 382 | none |
| 4 | the sheet, CA AREA | the same | none |
| 5 | the posts | 383, 384 | 814, blank |

The header with day and money is there in 0, 1, 2 and 5.

### 2.1 Keys

- Left and right go round over what is open: a kind, a course of the kind (save's open courses), a way, a section. Sounds: moved 3, nothing else to choose 4, confirm 0, back 2.
- State 0 to 1 to 2 to 3 with confirm, back goes the same way. In the sheet confirm and back both leave it: to 2, or to the page one came from.
- L1 shows CA AREA and R1 SECTION, only when the page was entered from the garage. Otherwise the signs of the two keys are away, and so is the name of the other view.
- Short courses have only the whole way in place of sections.

### 2.2 Animations

| Screen | In | Out | Looped or sliding |
|---|---|---|---|
| 379 | 136 at first, 138 coming back, 137 going on to 1 | | 139 |
| 380 | 140 | 141 | |
| 167 | 556 | 557 | 558 forward, 559 back; arrows 584 |
| 169 | 562 | 563 | 564 |
| 381 | 142 | 143 | |
| 382 | 144 with 146 (SECTION) or 145 (CA AREA) | 150 or 149 | 147 forward, 148 back; arrows 584 |
| 383, 384 | 151, 153 | | 152 |

Frames loop with 583. The plate stays between 1 and 2, the backdrop between all.

### 2.3 Who asks for what

| From | Shows |
|---|---|
| the garage (page 10), or anything not named here | state 0 |
| PRACTICE (26) | the way between the two places chosen: state 3 for TA ATTACK, 4 for CA ATTACK |
| the race entry (2) | a trial: state 5, n its number. A race: its gates, state 4 for kinds 1 and 6, else 3 |
| the parking areas (9) | a driver with course 20: state 5, n = score − 1. Other drivers and sponsors: as a race, by the row's gates and kind. Those who race for a part, and the unknown: from 9 to 0, state 3 |

It is the way down when the goal has the smaller number. Of the sections, only those of the run can be chosen.

Back there: PRACTICE opens on its menu (0x2C443C); the parking areas on the menu of the place that was looked at (0x2705BC), with everything in place already; the race entry on its bar
(0x25166C, 98 finished) or the trials' bar (0x251A68, 104 finished).

## 3. What the sheet says

- Texts: 0 = 734 + order, the name in capitals; 1 = 713 + order; 2 = 819 or 820, the way; 3, 5 and 7 = 3022 LENGTH, 3023 HEIGHT, 3024 START-GOAL; 4, 6 and 8 their values with 3025, in whole yards (metres ÷ 0.9144).
- LENGTH is the section's, or the run's when the whole is chosen; HEIGHT and START-GOAL are always the run's.
- Text 12 is the section, 11 the one that slides away: 3026 FULL; downhill 3036 − n, uphill 3026 + n. They are numbered from the start, so section 1 downhill lies between P9 and P8.
- Lengths and climbs are PRACTICE's tables (frontend.md §26.4): 0x31B660, 0x31B230, always positive.
- 380's text 8 is 3036 + cursor, 381's 819 + way. A kind without an open course is dim (0.3).

The pictures with a course's data on 19,645 say something else for two short courses: HAPPOGAHARA has 98 yd there and 30.3 m in the table, YOKOHAMA 33 yd and 90.4 m. They look swapped in one of the two. [I]

## 4. The model

Class 0x3E48F0: request 0x363B80, set-up 0x363EF0, frame 0x363C30, draw 0x36C6F0, camera 0x36CA50.

### 4.1 Files

Table 0x3CC5A0 has an archive entry for each course by order, the odd ones from 18,961 to 18,999, −1 for the oval and the lot. Each is a pack (formats/pack.md) of six:

| Item | Content |
|---|---|
| 0 | the course, a model like the scenery's (formats/course.md §8), without pictures |
| 1 | the ground: material 0, and the lines of the grid, material 1, which are taken away from what is there |
| 2, 3 | the signs START and GOAL |
| 4 | camera places |
| 5 | the course's places, ten or two |

Items 4 and 5: a word with the number of 16-byte headers, a word with the number of pairs, from 16 · (headers + 1) on the pairs, each two vectors of four floats. In 4 a pair is where the camera is and what
it looks at: the whole course, then each section. In 5 it is a place and a direction nothing reads.

### 4.2 Colours

Pairs of a material and a part, ended by −1, say what is drawn and in which order: 0x3CC600 for the long courses, 0x3CC700 for HOKKAIDO (order 11), 0x3CC6E0 for the short ones (order 13 and up). The part gives the
colour, for the whole material. Colours to begin with: 0x3E0990.

| Part | What | Colour |
|---|---|---|
| 0 | | 255, 0, 0 |
| 1–9 | the road of each section | white in the run, else 63, 63, 63 |
| 10–18 | the stretches of each section where drifts count | CA AREA: 0, 100, 201 in the run; SECTION: white; else 63, 63, 63 |
| 19–25 | seven corners, in sections 1 to 7 | 201, 100, 0 when bit 1 to 7 of the course's word for tonight is set (progress.md §4, by day none); else white, or 63, 63, 63 outside the run |
| 26 | | 201, 100, 0 |

So part 19 + k goes with bit k + 1 and with section k + 1, counted from 0.

### 4.3 Camera

0x3CC510: from (0, 40, 0) straight down with −z at the top, 45° across, pixels 0.9125 as wide as high. Whenever another section is chosen it goes to that section's place in a straight line, 15 frames, even speed; so it does at first too. All
camera places look straight down. The order of drawing is the only depth: ground, course, START, GOAL. The two signs stand at the first and last place of the run.

## 5. Open

- What the seven corners that are marked at night have in a race.
