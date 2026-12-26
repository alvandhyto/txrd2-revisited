# Spec: what a race pays, and its records

Changelog
- 2026-12-26: §8: the third index of the lists is the category of the car; the rest of the mode is record_challenge.md.
- 2026-12-24: what is called a sticker in §3 and below is a medal, shield or trophy (formats/prize_model.md), but for those on a car.
- 2026-12-23: first version.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). The tables are those of
formats/race_table.md. Offsets with a + are in the save state (frontend.md). Money is in thousands of CP. Code: `src/game/career.*`
for the Conquest, `src/game/race_records.*` for time attack.

**Compared** with the game's own routines in the interpreter of physics.md, starting from a real save with its figures changed at
random. 20,000 ends of a race in the Conquest, of every sort, with every class and nearly every kind of driver: the whole save
(2.7 billion bytes), the things told, the purses, the sponsors' pay and the random numbers drawn were the same. 14,000 runs of a time
attack: the points, the lists and the whole save were the same.

## 1. Which races count [C]

The results page (0x2119A0) goes through the session's races. In the Conquest it calls 0x22D0B0 for each, except those with reason 6. The
byte 0x3B3524 is 2 for a time attack (§8). 3 is another mode with lists of eleven (0x3183C0, 0x317DB0) [?].

The race's row says at +0xEE4 on what terms it was: 1 organised, 2 against a driver, 3 an invitation [I for the names]. Others leave
nothing.

## 2. The driver's figures [C]

After terms 1 and 2. The race's figures are those of race_rules.md; means are weighed by their counts.

| Save | Becomes |
|---|---|
| +0xC08 | 1 if a wall was hit fast, else 0 |
| +0xC34 | plus the walls' penalties |
| +0xBFC, +0xC80 | the highest top speed |
| +0xC00 with count +0xC04, +0xC64 with +0xC68 | mean km/h, counted in seconds |
| +0xC84 | plus the way in km |
| +0xC18, +0xC74 | the best bend, kinds 1 and 6; +0xC0C is set to 1 when +0xC74 rises |
| +0xC54 with +0xC58 | mean points of a bend, kinds 1 and 6 |
| +0xC5C with +0xC60 | mean share of the spirit that was left, kind 0 |

The car driven: its record's +0xCC gets the way, its +0xC8 (wear, held between 0 and 100) the wall mark × (1 − t(record +0x27) +
t(record +0x28)) with t = 0, 0.4, 0.5, 0.6, 0.7, 0.9 for levels 0 to 5.

## 3. An organised race (0x231700) [C]

**The place.** 6 if given up (reason 3); 5 if not won. A win in kinds 3 and 4 is place 0. In kinds 2, 5 and 7 it is the first goal the time
does not exceed, in kinds 1 and 8 the first goal the points reach, within the limit; none is place 5. Kinds 0 and 6 have no place but 5.

**Money.** Places 0 to 4 have their prize, 5 one thousand, 6 nothing. Place 0 adds the sponsors' pay (§4). For a race that gives a thing
the first prize is 0 until it is won once, and the first win pays only the sponsors' share.

**What it changes**
- Races by rank (0 to 2, trials 3) and by first, prize or none: +0x28, +0xB90 and +0xBCC, twelve bytes a rank. Not for place 6.
- Place 0 adds the race's points to +0xD0B4 (at most 9,999) and raises the standing +0xD6C, and with it +0xC30, by 1, 5, 10 or 0 for ranks
  0 to 3, by 1 in a marked stage (§6). Every other place lowers the standing by the same, not below 0.
- Won races are bits: ranks 0 to 2 at +0xD04C, +0xD054, +0xD058; trials at +0xD05C (drifting) and +0xD088 (gymkhana), a word a course.
- The money goes to +0xD70 (at most 999,999,999) and to the sums +0xC24, +0xC28 and twice to +0xC78, which is the game's own slip.
- A sticker: a bit at +0xD03C and a 12-byte record at +0xCE5C (1, the race, the day), +0xC3C. A part: one more in stock (at most 99),
  +0xC38. A car: a new one in the garage; it does not count as bought.

**The level** is 1 to 20 by the points: 0, 4, 15, 40, 70, 100, 150, 210, 290, 390, 510, 640, 790, 970, 1,170, 1,390, 1,640, 1,930, 2,280,
2,680. A higher one is told (§7).

## 4. The sponsors' pay (0x32DB90) [C]

For each of the sixteen places for a sticker on the car (record +0x6C, −1 empty) the sponsor with that sticker pays one of six sums, by the
place: 4, 4, 0, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 1, 5, 5. The purse has the total × 1, 2 or 3 for ranks 0 to 2; for the ten trials × 1, 1.2,
1.3 and so on to 2.0, truncated.

## 5. Against a driver [C]

**The stake (0x235C50).** From drivers 0 to 356: until they are beaten, what their row names; after that its money. A member of a team
races with the stake of the team's head, unless the head is beaten; winning it from a member pays no money, losing it costs.
A car is worth its price, a part its price, and money is halved in a marked stage. From class 2: the part at +0x5678. From the unknown
driver: kind and value at +0x5834 and +0x583C. The loser pays the worth in money, down to 0; +0xC2C and +0xC7C add it up. Class 1 stakes
nothing.

**Against drivers 0 to 356** (0x234850, 0x2357C0). Their status is six bytes at +0x49CC: losses and wins (at most 999), and a state.

| | By the driver's kind, 0 to 15 |
|---|---|
| Standing for a win (1 in a marked stage) | 1, 1, 2, 3, 5, 3, 10, 40, 20, 2, 30, 30, 30, 30, 15, 10 |
| Standing for a loss | 2, 2, 4, 6, 6, 6, 25, 50, 5, 10, 100, 100, 100, 100, 15, 10 |
| One win in so many impresses, own engine's torque higher | 10, 10, 15, 35, 20, 20, 1, 1, 16, 50, 100, 100, 120, 255, 75, 75 |
| The same, torque not higher | 40, 40, 45, 100, 70, 55, 1, 1, 50, 255, 400, 400, 1000, 300, 300, 1000 |

- The state becomes 2 after a race, and 3 when a win impresses the driver, which is told [I for the meaning]. One random number is drawn
  for it while the state is below 3.
- The first win gives the stake, the driver's sticker (record with 0 and the driver), and for kinds 9 to 12 something is told. Kind 9
  ends the stage if it is the driver's (§6); 10, 11 and 12 set bits 2, 1 and 4 of +0xCD4. Later wins give the row's money.
- Counts of wins and losses for the day, the stage and all told: +0x24, +0x60, +0xBC8, +0xC50 and the words before them with a bit per
  kind beaten for the first time; +0x5FC, four bytes a driver, and the list of drivers met at +0x64 (count +0x5F8).
- Five losses to a driver never beaten (ten to kind 9) in the driver's own stage mark the stage.

**For a part** (0x234400, 0x235620): a win gives the part; either way +0x5673 becomes 6, and +0x566D goes from 5 to 2 with bit 4 of +0x5680,
from anything else to 8.

**The unknown driver** (0x234010, 0x235440) has kind 7 every 21st time (+0x5838), else 6, and the standing of that kind. After a win the
next one is drawn (0x32C7E0, not done here [?]).

**Invitations** (0x22D0B0): drivers 397 to 436. A loss costs 3 of the standing, a win gives 15 (1 in a marked stage). The first sixteen won
of the forty are kept as bits at +0xCE54 and counted at +0xC20.

**The board** of accepted races, five times six words at +0x5258, loses the driver after every win over classes 0, 2 and 3 and every
invitation, but a team's member only once the head is beaten; the first win over a head takes the whole team off. After a loss it
loses the kinds 3, 4, 6, 14 and 15, class 2, and the unknown driver of kind 6.

## 6. The stage [C]

The stage is that of the highest open course of +0x49C4, bits 0 to 10: 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 5. The other courses 11 to 18 belong to
1, 2, 2, 3, 3, 4, 5, 5 (0x329220).

**A mark** (0x23AC30) is one of two bits in the word +0xC88 + 4 × stage: bit 0 for losing to one driver again and again, bit 1 for winning
fewer than a fifth of ten or more races of the stage. It is made only in stages 1 to 3 and while +0x04 is 0. It takes a fifth
of the standing and sets +0xC10; the first one keeps the bytes +0x17 and +0x18 at +0xCD0.

**The end of a stage** (0x23AF70) clears its counts and the drivers lost to (+0xCA0), sets bit 0x10 of +0x5680, brings the two bytes back if the
stage was marked, and pays 1,500, 2,500 or 3,500 for stages 1 to 3; if it was marked 3,900, 6,500 or 9,100. More for a marked stage is
what the game does.

## 7. What is told [C]

Entries for the list of frontend.md §10.2, a type and up to three numbers. 0: a thing won (0 sticker, 1 car, 2 part; its number). 1: the
new level. 4: an invitation (0 won and kept, 1 lost, 2 won after the sixteenth; its number). 5: a driver of kinds 9 to 12 beaten.
8: a driver impressed. The accepted challenge of the driver (type 3) goes off the list after a win of class 0 and any race of class 2.
For a car or part won from a driver the number told is the one of the driver's own row, also when the thing was the team's head's. What the
messages say is open. [?]

## 8. Time attack (0x1B37D0, 0x1B3140) [C]

A finished run (reason 1) is worth 1 point, and

| | |
|---|---|
| kind 1 | 2 for each time the best bend was bettered; the bend becomes the one to beat (+0xD4C4 + 0x17A8) |
| kinds 2, 7 | 5 if the time is the best of the list, and the race's own bonus if it is below the goal |
| kinds 1, 8 | 5 if the points are the best of the list, and the race's own bonus if they reach the goal |
| no wall hit | 15 on courses 0 to 10, 5 on 11 to 18, 1 in the park (19, 20) |

The time is that of the gates with the penalties'. The points of all runs add up at +0xD4C4 + 0x17A4, at most 999 (0x315E70).

**The lists** follow at +0xD4C4: one for each course number (course.md §1.1), direction and condition (0 to 2, the race's +0xF8C: the car's category, record_challenge.md §1), in this
order, the condition fastest. In the park the test's number, 0 to 9, takes the place of course and direction. Course 19 has none.

| From +0xD4C4 | Lists | Bytes each |
|---|---|---|
| 0x17AC | points, 19 courses | 0x100 |
| 0x89AC | times, 19 courses | 0x108 |
| 0xFF3C | points, park | 0x100 |
| 0x11D3C | times, park | 0x108 |

A list has ten nodes of two shorts (next, entry), the first free node (0x28), the first node (0x2C), the count (0x30), ten entries of 16 bytes
(0x34), and from 0xD4 the best run's parts: ten gates and their count, and for times the penalties' time and the walls hit. An entry:
car (short), weather, night (bytes), walls hit, points or time without the penalties, and the whole time or the penalties'. Times are
packed: bit 0 the sign, 15 bits of minutes, 6 of seconds, 10 of thousandths. An empty list has the nodes in order, all free, and −1 as
the first (seen in a real save).

A run goes behind those as good as it or better. The tenth drops out. The game also keeps the run's film (row +0xF8D), which is
not done here.

## 9. Open

- The draw of the next unknown driver (0x32C2B0) [?]; which races stand on which day (0x232690) [?].
- What the standing +0xD6C is called in the game [?].
- The other mode's lists (§1) [?].
