# RIVAL INFO (page 36): the rivals, their cars, and driving a companion's

**Changelog**
- 2026-12-26: first version; built (`src/game/rival_info_page.cpp`, `rival_list.cpp`, `car_figures.cpp`).

Tags: [C] read in the program or seen on data of the disc, [I] inferred, [?] open. Everything here is [C] unless tagged. Not compared with pictures of
the original yet.

Constructor 0x2DB320, method table 0x3E4190: +0x14 state switch 0x2D5F80, +0x1C update 0x2D6340 (OK 0x2D5B10, Back 0x2D5970), +0x20 draw 0x2DA930, +0x24 open
0x2D9D40, +0x2C opening 0x2D99A0, +0x30 close 0x2D9470. Kaido Theater's page 14 uses the same object with states 8 to 13, which aren't described here.

## 1. Where it is opened from

- The garage's fifth icon (frontend.md §14.2): state 0, the list by number from its beginning. Back goes to the garage.
- START on a post written by a driver (connection_net.md §6.3): state 6 on that driver, whose number is handed over at front end +0x13A8. Back goes to the post.

## 2. What it knows

The 357 rivals, rows 0 to 356 of entry 3101 (race_table.md). Their six bytes in the save (+0x49CC, race_rewards.md) decide what is told:

| Told | When |
|---|---|
| name, nickname, car, kind of race, rank, team | the state byte is at least 2 (seen) |
| the profile, and the mark CONQUEST! | beaten at least once |
| the mark of a companion, and their car to drive | the state byte is at least 3 |

Anything else is "???" (1008), and a rival never seen has UNKNOWN with text 3686 in place of the car.

## 3. The list (screen 19,547) and its orders (19,548)

Nine rows: the icon (palette 0 when beaten, 1 otherwise), the number, the nickname (1728 on) and a word that goes with the order. R2 and L2 turn a page (0x2216D0), R1 opens
the choice of 17 orders. Choosing one sorts the list as it stands and goes to its top; 0x32CF40 is Shell's sort with the steps 1, 4, 13, 40 …

| Order | Name | First come | Word at the right |
|---|---|---|---|
| 0–10 | the course (713 on), ??? while it is closed | those of the course | the rival's course |
| 11 | 3674 CONQUEST | the beaten | CONQUEST or NO DATA |
| 12 | 3675 NO DATA | the others | the same |
| 13 | 3676 CAR NAME | by maker (order 0x3DF250), then the car's name | the car; the maker takes the nickname's place |
| 14 | 3677 TEAM | those in a team | the team (2297 on) or 881 |
| 15 | 3678 COMPANION | the companions | COMPANION or 881 |
| 16 | 3679 DEFAULT | by number | the car |

Within each part they go by number. The comparison for a course answers "after" for any two that are both from elsewhere, so the order of those is whatever the sort makes of
it; the port sorts the same way. A closed course can't be chosen, nor can 12 before anybody is beaten.

## 4. The states

| State | Screens (animations in, out) | Pad |
|---|---|---|
| 0 the list | 19,547 (400, 401; rows 402, 403) | up, down; R1, R2, L2; OK to state 2 |
| 1 the orders | 19,548 (404, 405; rows 406, 407) over the list | up, down |
| 2 the car | 19,549 the name (408, 409), 19,550 rank and team (412, 413), 19,546 for an unknown one | left, right go through the list and round its ends; OK to 3 if beaten |
| 3 the profile | 19,551 (415, 416) over them | up, down move the text by a line of 22; OK to 4 for a companion |
| 4 the question 3672 | the YES/NO window | YES first |
| 5 the message 3673 | the message window | any goes to 2 |
| 6, 7 | as 2 and 3, for whom the BBS asked about | no question |

- The next rival comes with 410, the one before with 411, both 20 frames; rank and team fade with 414. The car and the words change after the tenth frame.
- The race's picture (19,549 item 5): kinds 0 to 8 have 9, 4, 9, 6, 7, 10, 5, 9, 4. The rank's (19,550 item 0), by the driver's kind from 2: 51, 38, 46, 50, 47, 48,
  49, 39, 43, 44, 45, 42, 41, 40; kinds 0 and 1 have none.
- The profile's texts are the parking area's (parking.md); a car whose database state is 2 has strings 774 to 777 for its figures. Drive picture: 4, 5, 6, 7 and 2 for 4WD, 3 for car 182.
- The profile's words can be moved while more than four lines are left [C: as many places as lines less three].
- The help bar has no line of text here. OK is dimmed where it leads nowhere.

## 5. Driving a companion's car (0x239D10)

As state 5 is left, the rival's ready-made car becomes the record at save +0x3880, its state (+0xC4) 3, and the current car (+0x387C) −1. It is then the car shown in the garage and driven
in races, until PLAYER'S CAR or a dealer makes a car of the garage the current one. It stays the rival's: with state 3 the PARTS SHOP, EQUIPMENT and NUMBER PLATE refuse it (frontend.md §16.2).
The port changes the SETTINGS of the record itself [I].

## 6. Open

- The end of the way back from the BBS for a post of a course closed since [?]; it can't happen in the port.
- Viewer setting 2, 1 by day or by night (0x210020) [?].
