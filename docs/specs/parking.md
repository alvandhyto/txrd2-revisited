# Spec: the parking areas, where rivals are met (page 9)

Changelog
- 2026-12-24: the prize of state 19 is drawn (formats/prize_model.md). "Sticker" in this document and in our code: they are medals, shields and trophies.
- 2026-12-24: sponsors lead to page 43 (sponsors.md); states 22 and 24. The panel slides with 699 to the right, not to the left. The assist question answers to up and down.
- 2026-12-24: COURSE INFORMATION leads to page 4 (course_data.md), and back to the menu of the same place.
- 2026-12-24: the lots are drawn in 3D (§4.1); what is drawn behind each state.
- 2026-12-23: §2 to §6, the page and its races. Seen beside no picture of the original yet: only positions and texts from the disc's own screens.
- 2026-12-23: §1, who waits where. Ours ran beside the game's routine on 24,000 made-up saves (a third of a million people placed), the whole save and the random
  numbers compared: no difference.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. All [C] unless tagged. Code: `src/game/parking.*` (§1), `src/game/parking_page.cpp` (§2 to §4), `src/game/race_session.*` (§5). "rand" is the C library's (frontend.md §13.3); rows and kinds are
formats/race_table.md §4's.

## 1. The board (0x22FDB0)

Five lots of six places at save +0x5258, a word each: a driver, or −1. Drawn when the page is entered from GO PASS (page 11), for the chosen course, and only then: coming back from a race finds whoever is left. Who was raced
goes off it (0x32EDE0).

### 1.1 Who is about (0x231110)

All of these, from the row: its bit for day (27) or night (28); the weekday, (day − 1) % 7, of bits 0–6; the week of the month, (day − 1) / 7 % 4, of bits 7–10; the month, (day − 1) / 28 % 12, of bits 11–22; the weather of
bits 23–26; the fans (+0xD6C) at least the short +0x3C; and one of the five shorts at +0x3E is −1 or the current car (the record at +0x3880 when there is none).

### 1.2 Four groups

1. Rows 527 or 528 (the latter when +0x5838 % 21 = 20), the unknown driver, into the first group, when one of bits 0–2 of +0xCD4 is set, byte +0x5835 is the course and word +0x5840 is 0.
2. Rows 397–436, a sponsor's test driver each, into the third, when the course is theirs, their invitation came (bit at +0xCE44), its bit at +0xCE4C is not set, and they are about.
3. Accepted challenges, events of type 3 (course, hour, driver) for this course and hour: a team's head (kind 2) into the second group, others into the first.
4. The course's rivals, rows 0–356, from the last to the first. Not who was beaten today, nor, of kinds 3, 4, 6, 14 and 15, who won today and was never beaten. For a team's member (kind 1) its head is judged.
   - Beaten before: into the fourth group, if the row has the bit of the hour.
   - Never beaten: they must be about, and may be met (byte +4 of the driver's six, progress.md §2). With bit 5 of the row's word +0x38: the first group, a head the second. With bit 0: at most ten a day, in the order asked (a list
     at +0x522C, its count at +0x5254); teams into the second group, others the third. With neither they don't come.

A head never beaten brings the whole team (all rows of the same +0x174), and a member never comes alone. Once the head was beaten each comes for themselves.

### 1.3 Places

- Each lot first draws its places, rand % 10 of {0,1,4}, {0,2,4}, {0,3,4}, {0,1,5}, {0,2,5}, {1,2,5}, {0,3,5}, {1,3,5}, {0,4,5}, {1,4,5}.
- The groups follow each other. Out of a group rand % its size is drawn, by row; from the second group the last row, which is a head before its members.
- A lot is rand % 5, again from the choice of the driver if it is full. A head needs an empty lot, and a team of four gets the places {0,1,4,5} there; members follow into the same lot. The place is rand % the free ones.
- Ten are placed, but all of the first two groups, and then still one of the others.
- If somebody has to be placed and there is no place, the original never ends. It took saves no game makes. Ours leaves them out.

## 2. Screens (0x268B00)

| entry | what | in / out |
|---|---|---|
| 19,661 | backdrop, in place of the lot while the overview is shown | 693 / 694 |
| 19,662 | the overview: five lots, the six places of each | 695 |
| 19,663 | the course's name | 697 |
| 19,664 | the panel of whoever is looked at | 698; to the right 699, to the left 700 |
| 19,665 | the sign of their kind, at the lower left | 707 |
| 19,666 | the lots' letters along the bottom | |
| 19,667 | a sponsor's picture | 701 / 702 |
| 19,668 | the sheet of a rival's car (R1) | 703 / 704 |
| 19,669, 19,670 | the team while its head is unbeaten, and its sticker | 705 / 706, 707 / 708 |
| 19,671 | GO BATTLE, RIVAL PROFILE, COURSE INFORMATION | 709 / 710 |
| 19,672 | the profile | 711 / 712 |
| 19,673, 19,674 | the gambling questions, for a part and for a car | 713 / 714, 715 / 716 |
| 19,675 | what is missing for a gamble | 719 / 720 |
| 19,677 | a new friend | 721 / 722 |
| 19,649 | the speech bubble with the face | 571 / 572 |
| 19,650, 19,652 | backdrop of news, the lines of a prize | 573, 575 |

They overlap by their items' layers (formats/screen.md §2.2), not by a fixed order: the face is behind everything else and the bubble in front of the panel.

The panel has two places side by side: items 0–4, 12–15 and 22 are who is shown, 5–9, 17–20 and 23 who comes in while it slides. Afterwards the first takes over and the panel jumps back [I].

## 3. States

The page's own numbers (+0x4 of its state object). OK, unless said otherwise, leads on, Back returns to where one came from.

| state | what |
|---|---|
| 0 | the overview. Left and right go round the five lots. Back: page 11 |
| 1 | the places of a lot. Left and right stop at the ends, without a sound there; L2 and R2 change the lot, without going round. The first place shown is the first taken one from the last looked at. OK on an empty place does nothing |
| 3 | the greeting |
| 4 | the car's sheet, only of the drivers of rows 0–356 |
| 5 | a sponsor, with 16 contracts already: 3740. With fewer it is page 43 (sponsors.md), and Back there leads to state 1 with the same lot and place |
| 6 | the menu. The battle isn't open against a team's member before the head was beaten; the profile only for rows 0–356 |
| 8 | not enough CP for what could be lost |
| 9 | a car could be won, and the garage is full |
| 11 | the profile: four lines at a time of 22 pixels, up and down |
| 12, 14 | the car at stake, and its question |
| 13 | the question for a part |
| 15 | "Enable shift assist?" (0x267FA8): preset by the last of the option switches; a car whose lowest ratio is above 0 always has it, and choosing is refused. Up and down |
| 18, 19, 20 and 21, 25 | after a race (§5): a part, a sticker, a car and its name, a friend |
| 22, 24 | after a sponsor's test (0x272DF0): the contract, or none; screens 19,460 or 19,461 and 19,459 over 19,650 (sponsors.md §3) |
| 23, 27–29 | after a race for a part (§6) |

The battle asks in this order (0x267FA8): the money, the stake, the assist. What is at stake is race_rewards.md's.

## 4. What is shown

- **Overview** (0x26E6A0): a drop for everybody with its picture by the kind of the row: 0, 3 → 5, 4 → 4, 5 → 2, 8 → 3, 9 → 6, a team whose head is unbeaten 1, the other kinds, sponsors and part rivals 7; palette 1 once beaten.
  The mark on it is picture 20 for a beaten one, 21 for a beaten one of kinds 3, 9 and those with 7, 22 for an unbeaten head. 3728 counts the unbeaten of rows 0–356 in the lots.
- **Panel:** name 1087 + driver, nickname 1728 + driver; the race's picture 8, 4, 9, 6, 7, 10, 5, 11 for kinds 0–7; CONQUEST! once beaten; what is lost if the race is, in thousands of CP, or the part or car at stake. A part has two lines, its
  name and its value. A sponsor (rows 397–436): name 2257 + n, 3877 "Funds" and their word +0x04. The unknown driver: 1033 with a level, number − number / 21 + 1 of +0x5838, or 1032 when number % 21 = 20.
- **Greeting:** 5766 + driver before the first win, 6126 + driver after; the unknown's 1031. The face is byte +0x17C + 1; the unknown's number % 11 + 1.
- **Profile:** 4689 + driver, the text alone; the team 2297 + team.
- A look at a place marks the driver as seen: byte +4 of their six becomes 2, a sponsor's bit at +0xCE4C and word +0x5840 for the unknown are set.

### 4.1 Behind the panels (0x210E34)

- The lot with its cars (formats/parking_lot.md): everywhere but in the states below. Its area is the course's, its time of day the save's, its weather that of a race on the course (0x22AFC0). Each place has the
  car of whoever stands there, or none. The camera stands before the place that is looked at. While the lots' overview is up its backdrop covers it.
- The turning car of the garage: states 12, 14, 16, 20 and 21, with the car that is staked or was won.
- State 17: the same viewer after another loading screen (33); 19: the prize in 3D (formats/prize_model.md §4); nothing in 25 and 26.

Loading takes ours up to about half a second, during which the picture stands; the original shows a loading screen (22). [I]

## 5. The races

**One driver** (0x272450, rows 0–356): the course and hour of the page, everything else from the row (formats/race_table.md §4). After a loss, and never beaten, the easier numbers of the row are used and the rival goes at 0.8 of its pace [C 0x328C6C].

**A team**, its head never beaten: all rows of the team, the head last, one race after the other without the front end in between. The next only comes after a win; the spirit is carried over with a rest of 4,000 (race_rules.md). All are settled at the end.
A beaten head races alone.

**A pair:** an unbeaten row whose follower has bit 4 of its word +0x38 races together with them. The first of the two races ends early (+0xF00 of the race's row, race_rules.md §7).

**For a part** (0x2719F0, rows 447–507): kind 4, the whole course down, from gate 9 to 0. **The unknown** (0x271340): the same with the kind of save byte +0x5837 and the car of the record at +0x575C.
**A sponsor's test** (0x272070) has the sponsor's car and starts on page 43 (sponsors.md §4).

**Movies:** before a first meeting with a driver of kinds 9–12, 25 + course. After the first win against one (0x2119A0):

| kind | movies |
|---|---|
| 9 | 14 + course; then 21 + stage when this course was the last of its stage |
| 10 | 36, 39 |
| 11 | 38, 39 |
| 12 | 37 |

Then the day goes on by half and the garage (page 12) follows, not the parking areas.

**Back on the page** the lot and place are kept, §1 isn't drawn again, and the news come first: a sponsor's contract, stickers, cars, parts, then a friend.

## 6. Open

- Rain and snow in the lots (formats/parking_lot.md §5).
- The words of those who race for a part (0x2699A0, 0x26AD80): one of 24 texts from 10,212, 10,236 or 10,260 by their temper, chosen by 0x3209D0 with up to three figures of the player's career (0x233100). Ours leaves the bubble empty.
- States 23 and 27–29.
- The scene before a race (+0xF04 of the race's row: 2 at a first meeting with kinds 3, 4, 7, 13, 14, 15; 3 for the second of a pair).
- Races of kinds 1 and 2 have a ghost of the driver (table 0x3D8900); in ours they are driven alone.
- Another unknown driver after a win (0x32C2B0).
