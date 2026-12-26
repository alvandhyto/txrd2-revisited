# Spec: the sponsors' team, one driver who comes with the second stage

**Changelog**
- 2026-12-26: first version, built: `src/game/sponsor_team.hpp`, `rival_challenge.hpp`, parking.md states 27–29. Still missing: its place among the people of the paddock (§6).

Tags: [C] read in the program or seen on data of the disc, [I] inferred, [?] open. Everything here is [C] unless tagged. Not compared with pictures of the original yet.
Offsets are the save's; "+n" alone is in the team's record at 0x566C. "rand" is the C library's.

One of three drivers, Musashi Daitou, Hideyuki Sakai or Miki Saegusa, writes to the player from the second stage on, buys cars and now and then races for a part. Each has 20 rows of the
drivers' table, one for each car: 447–466, 467–486, 487–506 (kind 2).

## 1. The record

| At | Size | What |
|---|---|---|
| +0 | 1 | who, 0–2 |
| +1 | 1 | the state (§2) |
| +2 | 1 | the course it races on |
| +3 | 1 | the course where it is seen in the paddock; 21 at a new game |
| +4 | 1 | how it asks: 0 in the parts shop, 1 at the new cars, 2 by letter |
| +5, +6, +7 | 1 each | days until the weekly letter, until it may have another car, until a challenge ends |
| +8 | 3 | the last weekly letter's parts |
| +11 | 1 | its line of the day, 0–19 |
| +12 | 2 | the part it races for |
| +14 | 2 | its driver row |
| +16 | 4 | the cars it hasn't had yet, 20 bits |
| +20 | 4 | 1 the player's fans noticed, 2 the losses noticed, 4 raced it, 8 a car bought, 16 a stage begun. The last three are cleared every morning |
| +24 | 216 | its car, a garage record |

## 2. The morning (0x22E580)

Every state but 0, 1, 6, 7 and 8 first counts the three days down and draws the line of the day (0x32CC50). When the weekly letter is due it is written (§3) and is due again in 7 days.

If any of the three lowest bits of 0xCD4 is set (what sets them: race_rewards.md) and the state is 2–5: a challenge by letter lapses, it takes a car and asks for its last race by letter, state 6.

| State | What the morning does |
|---|---|
| 0 | from stage 2 on: who it is, by battles won over battles driven (0x24, 0x26): all won 0, at least 0.8 is 1, else 2, also with none driven. State 1 |
| 1 | after a day with a battle or a race of the first rank won: first letter 115 + who, its first car, the weekly letter in 14 − (day − 1) mod 7 days. State 2 |
| 2 | another car, if the last has had its days and one is left: always after a new stage, one time in five after the player bought a car, one in three after a race with it. Letter 121 + who, state 3. Otherwise a challenge (below), state 4 |
| 3 | with no challenge's days left it asks, state 4; else 2 |
| 4, 5 | the days over: the letter lapses, state 2 |

It asks when its last challenge's days are over and one of these holds: the player beat a driver of kind 9, 14 or 15 the day before (bits 0x200, 0x4000 and 0x8000 of the day's word [I: a bit a kind, formats/race_table.md §4]), won a race of the
second or third rank, has 500 fans for the first time, or has more battles lost than won for the first time.

- **A car** (0x32CA10): one at random of the five of the stage before that it hasn't had, by the driver row's own record, with all the best parts fitted (0x32DE50). No other for 6 days.
- **A challenge** (0x32C840): for 6 days; the way at random, a letter for the last race; an open long course at random; and a part: one of 16 categories (table 0x3DF4A0), kind and maker at random, the highest
  level, going down the numbers to the first that is on sale.

## 3. Letters

115–117 the first, 118–120 a challenge, 121–123 a new car, all to IMPORTANT; 124–126 the weekly ones, to NORMAL. A weekly letter (0x232B10) has three parts of the writer's 99 texts: a greeting of 0–9, one of three on the first
of 23 things that fits the week (from 20 on, three each; else one of 89–98), and a farewell of 10–19. Letters and their values: connection_net.md §3.

## 4. Where it waits (0x22DD30)

- **It asks** (states 4 and 6): in a shop an event of type 2 with place 0 (new cars) or 2 (parts) and its row. By letter there is only the letter.
- **The player says yes** (0x233AD0, 0x22F220): state 4 becomes 5, else 7, and an event of type 3 puts it in the parking area of its course, by day for the shops, at night for a letter.
- **Others meet there too**: a driver waits in one of these places by its row's ways (formats/race_table.md §4) while its course is open, it is about, known and never beaten, team members left out.

| Bit of the row's ways | Place |
|---|---|
| 2 | 0, the new car dealer |
| 8 | 1, GO PASS |
| 4 | 2, the parts shop |

What the shops and GO PASS do with it: frontend.md §11.2.

## 5. The race

parking.md §5: the whole course, kind 4, against its own car. The stake is the part (race_rewards.md). Won or lost, its challenges go off the list and another can come in 6 days; state 5 goes back to 2 with flag 4, state 7 to 8, the end.
Afterwards the parking area shows it once more with line 22 (it lost) and the part, or line 23.

## 6. Its lines (0x3209D0, 0x22F1A0)

24 for each: strings from 10,260, 10,236 and 10,212 by who. 0–19 are its lines of the day (0x22F120), 20 the greeting in the parking area, 21 the challenge in a shop, 22 and 23 after the race. What is filled in is said by
entries 3131–3133, three kinds a line, the same kinds as the letters' (connection_net.md §3).

The lines of the day belong to the paddock, where it stands on course +3 (0x22F470); not built yet.
