# Spec: RECORD CHALLENGE

Changelog
- 2026-12-26: first version: the pages 28 to 32, the runs and the custom cars.

Tags: **[C]** confirmed in the program, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`); "+n" after a page is an offset in its
object. Numbers of five digits are archive entries. How screens, animations and texts work: formats/screen.md, frontend.md.
Ours: `src/game/record_challenge.*` (the choice, and the run made of it), `src/game/race_records.*` (the save), and a page each:
`record_challenge_page.cpp` (30), `record_car_page.cpp` (28), `record_course_page.cpp` (29), `record_factory_page.cpp` (31),
`record_exchange_page.cpp` (32). None has been seen beside the game yet; all is from the program.

Time attack, points in the bends and gymkhana with any car, for the best ten runs of each course and for record points (RP). The mode has its
own cars and courses: some are free, some cost RP. Money, days and mileage stay as they are.

## 1. The save [C]

All of it stands behind the Conquest's, from +0xD4C4. 0x316950 fills it once in a save's life, as the short +0x17A2 tells: no lists, no points,
and what costs nothing owned.

| From +0xD4C4 | What |
|---|---|
| 0 | a bit for each car id, 264 |
| 0x24 | a bit for each course number, 19 |
| 0x28 | the custom cars, §8 |
| 0x17A4, 0x17A8 | RP, at most 999; the best bend |
| 0x17AC | the lists, race_rewards.md §8. Their third index, there "condition", is the car's category: 0 NORMAL CAR, 1 PLAYER'S CAR, 2 CUSTOM CAR |

Prices and goals are formats/race_table.md §5.

## 2. The menu, page 30 (0x2CED10) [C]

Screen 19,437 with 19,438, seven icons (frame in group 26); the name 2599 + n in text 23, the help 2606 + n.

| Icon | Goes to |
|---|---|
| 0 TIME ATTACK, 1 CA ATTACK, 2 GYMKHANA | two lines (19,439): PREPARATION, §3; RANKING, §6 |
| 3 CUSTOM FACTORY | two lines: CUSTOM, unless all 30 places are taken (message 2683); INSPECT CAR, if there is one (2684). Page 31 |
| 4 RP EXCHANGE | two lines: cars, courses, while there is something left. Page 32 |
| 5 OPTION | page 22 |
| 6 EXIT | asks 2618, then 2619 whether to save: page 1 or the main menu |

Page 1 comes back to the icon it was left at, the other pages to where they were opened. A new attack begins at its first course, by day, without a car or a ghost.

A sequence of buttons (0x22A830) gives 1,000 RP in the original [C]; ours doesn't have it.

## 3. The sheet of a run [C]

19,432 to 19,435, of gymkhana 19,436: what is chosen, the best result of that course, way and category, and three icons, GO ATTACK, COURSE
AND GHOST (page 29) and CAR SELECT. GO without a car says 2645. The kinds of race are 2 and 1, of gymkhana 7 and 8.

CAR SELECT asks for the category first (19,405): PLAYER'S CAR needs a car in the garage, CUSTOM CAR one in the registry (0x2C70A8). Then page 28:

- NORMAL CAR: the makers of the owned cars (19,406 with the strip of frontend.md §12.6), the maker's cars, the colour. Maker 17's cars have no colours to choose.
- The others: the cars one by one; R1 opens PLAYER'S CAR's list for either (frontend.md §15.12). That list can't be sorted for custom cars in ours [I].
- Last, whether to have the shift assist, as in frontend.md §21.3.

## 4. Course and ghost, page 29 (0x341E50) [C]

The owned courses with outline, place on the map and name. Then the way, the weather and the hour; the short courses, 11 to 18, leave only the way
to choose. For gymkhana the level, then time or points, one of six weathers, and the hour. Last the ghost: a saved one, the run before (only on the
same course under the same conditions, 0x341C90), or none.

PLACEHOLDER: ours keeps no ghosts, so only the last can be chosen.

## 5. The run [C]

- A long course goes from its first gate to its ninth section's end, a short one is one section. Uphill is direction 1. Gymkhana goes through the park's posts, level n on way n.
- The car is a copy; it takes the tires of the weather like a car of the Conquest.
- The panels are race_hud.md §4.3, the sheets race_results.md §5c. After the goal the run goes into the lists and earns its RP (race_rewards.md §8). Given up it leaves nothing.
- RETRY runs again, EXIT returns to the sheet of §3.

## 6. The rankings [C]

19,427 with 19,430 for times and 19,431 for points: ten runs, three of them on the screen. Left and right change the course, of gymkhana the
level; R1 turns the way round, of gymkhana between time and points; R2 changes the category.

The line PASSWORD (915) has twenty letters made of the best run (0x2CD210, 0x387FD0), for a contest that is over. PLACEHOLDER: ours shows it empty, string 2685.

## 7. RP EXCHANGE, page 32 (0x354E80 …) [C]

Cars by maker, or courses, that aren't owned and have a price. Confirm asks (2652, 2654), or says that there are too few points (2656). YES says
2653 or 2655, and with that message's end the points go and the thing is owned. Then on to the maker's next car, else the next maker, else back.
Where exactly the cursor stands after an exchange is [?].

## 8. CUSTOM FACTORY, page 31 (0x3573E0) [C]

New cars, with any part, for this mode only.

**Kept** at most 30, from +0xD4C4 + 0x28: 30 nodes of two shorts (next, slot), at 0xA0 the first free node, the first node and how many, at 0xAA 30
records of 196 bytes. A record is the first 195 bytes of a garage car's (frontend.md §12.3), so without its state, wear, mileage and price;
those come from the car database. A new car takes the first free node and goes to the list's end; a deleted one's node becomes the first free one.

**States**

| | | Confirm | Back |
|---|---|---|---|
| 0 to 2 | maker, car, colour, as in §3 | NUMBER PLATE, page 21. A car with a state of its own in the database (+0x2E0) skips the colour | the one before, then page 30 |
| 3 | back from page 21: register it? (19,424, string 2678) | 4, or 5 for NO | 5 |
| 4 | message 2680; the car is in the list | 6 | 6 |
| 5 | leave without registering? (2679) | page 30, or 3 | 3 |
| 6 | customize it now? (2665) | 8, or page 30 | page 30 |
| 7 | INSPECT CAR: the registry; R1 its list | 8 | page 30 |
| 8 | five icons (19,421): name 2668 + n, help 2673 + n | below | 7 [I after 6] |
| 10 | EQUIPMENT and TAKE OFF PARTS (19,422) | PARTS LIBRARY, page 23; message 3559 with nothing fitted | 8 |
| 12, 13 to 16 | STATE CAR: SPEC, and EQUIPMENT's four pages, frontend.md §22.5. Maker 17's cars have only SPEC | 8 | 8 |
| 17, 18 | delete it? (2666, begins at NO), and that it is (2667) | page 30 | 8, page 30 |

The icons are STATE CAR, EQUIPMENT PARTS (message 2686 for a car with a state of its own), SETTING (page 38), TEST RUN (page 42) and DELETE CUSTOM CAR.
Those pages are TUNE UP's and work on the custom car instead of the garage's; the record is written back when they return (0x316520).

Parts come from and go to the inventory of the Conquest, as for a car of the garage [I].

## 9. Open

- Ghosts: loading, saving and the run before; the password; replays.
- A comparison with captures of the real pages.
