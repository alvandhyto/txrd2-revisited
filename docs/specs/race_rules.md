# Spec: the rules of a race

Changelog
- 2026-12-25: §2: what the port adds to sort 4.
- 2026-12-23: §1, §2: the rules of a test run, and who ends one.
- 2026-12-23: first version.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). A car's place, `gone` and its touch
flags are those of race_place.md. Code: `src/game/race_rules.*`.

**Compared** with the game's own routines in the interpreter of physics.md: races of every sort and kind on all 58 pairs of road
and driving line of the disc, with random cars, limits, tables, spirits and starting places, driven by the port's rivals and now
and then by chance, and whole races from the grid. In the last 540,000 frames and 140 km, with 374 races decided, all 96 million
values of the two tallies, the results, the final times and the cars were the same, among them 108,000 drift points worked out from
random figures. Left out: gates beyond the ends of their list, and a split time beyond 200 million thousandths (§3).

## 1. Who keeps the rules [C]

An object with states (made at 0x1B9400, its transitions at 0x1B6270) that gets events from a list (0x1B9480). Its state (+0x704)
is also the way the drivers go (rival_driver.md §1).

| State | Meaning | Left by |
|---|---|---|
| 1 | nothing yet | the first frame: §2's first half (0x1B5ED0), to 3 |
| 3 | waits nine frames (0x1B30E0) | event 2, to 2 |
| 2 | getting ready | event 6: §2 (0x1B4A10), to 5 |
| 5 | before the start | event 7, sent 210 frames later (0x1D9130), to 6 |
| 6 | the race: §3 to §8 every frame (0x1B24D0) | event 11 with a reason and a winner: §9 (0x1B4350), to 8 |
| 8 | the end | event 12, sent 90 frames later: 0x1B37D0, to 9 |
| 9 | results | event 14: 0x1B3140, to 2 |

Event 16 goes from 2 and 5 back to 1. In 5 and 8 the race's frames are counted too (+0x1148 of the object at 0x4CC000), nothing
else. Event 9 in the race (0x1B48D0) adds the thousandths of §9 to the times; what sends it is open [?], and so is who else sends
event 11 (0x1BB3B8 with reason 3 when a lone run is left with a button [I]). The pause menu sends it from 0x1DC764 to 0x1DC824, RETIRE with reason 3.
Sort 1 with terms 0 sends event 14 as soon as it comes to 9 (0x1D89A0) and leaves the race mode.

## 2. What a race counts [C]

The race's row says the sort (+0xED1), the kind (+0xED0) and the terms (+0xEE4). Sort 1 is a race of the conquest mode, 0, 2 and 3
a lone run, 4 a race of two players [I]. Two sets of flags follow, one of the race (at the object 0x4CC000) and one of each car
(+0x9C of its record).

| Car's flag | Meaning |
|---|---|
| 0x1 | time |
| 0x2 | the time limit (row +0xED4) ends the race; 0x8 it is only kept |
| 0x4, 0x800 | times and points from gate to gate |
| 0x10 | the goal |
| 0x40 | gates between posts (§8) |
| 0x80 | touches cost spirit (§6) |
| 0x100 | drifts in the course's bends (§5); 0x200 every bend has a minimum |
| 0x400 | the points wanted (row +0xED8) decide at the goal; 0x2000 they are only kept |
| 0x1000 | drifting counts everywhere |
| 0x4000 | the best bend so far is row +0xED8 |
| 0x8000 | mean speed, top speed, distance |
| 0x10000, 0x20000, 0x40000 | walls cost time, are counted, are marked (§4) |

Sort 1: the first car has 0x1 and 0x8000, with terms 1 or 2 also 0x20000 and 0x40000. By kind:

| Kind | Race | First car | Second car |
|---|---|---|---|
| 0 | 0x2 spirit | 0x10, 0x80 | the same |
| 1 | | 0x10, 0x100; terms 1: 0x2, 0x2000; terms 0, 4: no more; else 0x2, 0x400 | |
| 2 | | 0x10; terms 1: 0x8; terms 0, 4: no more; else 0x2 | |
| 3, 4 | 0x4 distance | 0x10 | 0x10 |
| 5 | | 0x10, 0x80; terms 1: 0x8, else 0x2 | |
| 6 | | 0x10, 0x100, 0x200 | |
| 7 | | 0x40; terms 1: 0x8, else 0x2 | |
| 8 | | 0x40, 0x1000, 0x2; terms 1: 0x2000, else 0x400 | |

and with row +0xF00 the race has 0x10: it may end early (§7).

**A test run** (0x34E5D0) has sort 1, terms 0 and kind 2, so the goal without a limit. The test course and the gymkhana have kind 9
(0x22B100), which has no goal: it ends by RETIRE only. The sort is 6 in the menu's row and becomes the mode's byte 0x3B3524 (0x1B1810).

Sorts 0, 2 and 3 have 0x1; kind 1: 0x10, 0x100, 0x800, 0x4000, 0x20000, 0x4; kind 2: 0x10, 0x10000, 0x20000, 0x4; kind 7: 0x40,
0x10000, 0x20000; kind 8: 0x40, 0x1000, 0x20000, 0x2. Sort 4 has 0x1 for both; kind 0: race 0x2, 0x10, 0x80; kind 1: race 0x8,
0x100; kind 2: 0x10.
The port's own, for races over a network (dev/ONLINE.md "Battle modes"): kinds 3 and 4 race 0x4, 0x10; 5: 0x10, 0x80; 6: 0x10, 0x100, 0x200, for both.

When the race's row has bit 0x20 at +0xD70 and two cars, the first car's limit and points come from the row kept at 0x504594 if it
has none: a run against one's own shadow [I]. Not in the port.

## 3. Time [C]

A time is a word: bit 0 the sign, 15 bits minutes, 6 bits seconds, 10 bits thousandths. The car's own is its frames ÷ 60, cut to a
thousandth (0x315160). The port keeps thousandths in a whole number.

**Gates** (0x1B8B50): the next gate is the one of the goals' list whose number is the start's plus or minus one more than the times
taken. A car at its segment or beyond has reached it. Its time is the time so far less the sum of the earlier ones, set back by
the part of the last frame that was driven beyond the gate:

- moved = |number − last number| + share − last share; to the gate = |gate's number − last number| − last share
- time − 1000 × (1/60) × (1 − to the gate ÷ moved)

One gate a frame at the most. Points from gate to gate (0x1B81A0) go the same way without the last step. A car that is put down
beyond a gate and stands still gets a time without meaning, up to the ends of a whole number; the port stops at 200 million.

## 4. Walls [C]

A frame with a touch of a wall or a post adds blow ÷ mass (m/s) to a sum, and starts 60 frames of waiting if none runs. At 230 km/h
or more in the frame before it also leaves a mark of its own (+0x78 of the other record). When the time is over, or at the goal if
it still runs, the sum is judged (0x1B7A80) and starts anew:

| Flag | Judged by the sum |
|---|---|
| 0x40000 | half of 0.005, 0.01, 0.018, 0.05, 0.1, 0.15, 0.25, 0.5, 1 below 0.5, 1, 3, 5, 10, 20, 40, 50 and from there on, added to a mark (+0x08) |
| 0x10000 | half a second times 1 to 8 below 1, 5, 10, 15, 20, 30, 40 and from there on, added to the penalty time |
| 0x10000 or 0x20000 | one more hit |

After 999 hits the last two stop. What the mark is for is open [?]. The penalty time isn't in the car's time.

## 5. Drifts [C]

**Points of a frame** (0x1B71C0): the slide angle in degrees, nothing below 10. Times v × (1 + 0.1 × (v − 8.33) ÷ 2.78), with v in
m/s, nothing below 30 km/h. × 1.5 when the wheels are steered against the slide; × 1.2 or 1.4 with one or both front wheels
slipping more than 0.3; × 1.2 with more than half throttle (the reverse pedal in reverse, none while a gear is changed or the
engine is cut) and the rev count above half the limit; × (1 + 0.3 × the front axle's share of the torque); × 0.02, and cut to a
whole number.

**Bends** (0x1B8450). The course's corners (course.md §2.2) that lie between start and goal count, in the order of the race. When
the car comes into the next one, its points start at 0 and add up from the next frame on.

- Touching a wall or falling below 3 km/h ends it with nothing, and the count of good bends in a row too.
- Beyond its end the points go to the score (0x1B7E20). 1000 or more make one more good bend in a row, and the second gives 1000 on
  top, the third 1500, the fourth 2000, every further one 3000. Fewer points end the row.
- The mean of all bends (spoilt ones as 0), the best one and how often it was bettered are kept.

**A minimum for every bend** (flag 0x200): row +0xF88 picks one of six lists of 6 to 8 numbers at 0x3C86C0, 200 to 600 points. When
the car goes on to the next bend with fewer points than the list says, it has lost. Their sum is the points wanted.

## 6. Spirit [C]

12,000 at the start (P +0x40). In a chain of races the first car starts with what it had left and 4,000 more, 12,000 at the most.

**Behind** (0x1B6FC0): a car more than 50 m behind the other loses each frame the whole part of 2 + 14 × w × (metres behind − 50) ÷ 150,
the last factor at most 1. w comes from the engines' torque: 1.5 when they are within 5 N·m; beyond 5, 10, 20 and 30 it is 1.6, 1.7,
1.8 and 2.0 if the first car's is the stronger one, 1.4, 1.3, 1.2 and 1.0 if it is the weaker. The game works out the other car's
figure too, but uses the first car's for both.

**Touches** (flag 0x80), by the latest contact of the car's list: 40 × a for a wall or post, 10 for a car if more than 3,000 are left,
else nothing; times blow ÷ 1000, but never less than that number. a is 1.5 in kind 5, 0.5 in kind 0 for a car with bit 1 of its
record's +0x6A0, else 1.

A car at 0 has lost.

## 7. Who wins [C]

In this order, and the first that applies ends the race. A result is a reason (1 the goal, 2 beaten, 6 ended early) and the winner:
1, 2, or 3 for nobody. A lone car that fails loses to 2.

1. Race flag 0x10: spirit above 9,000 against less than 3,000, or a gap of more than ¾ of the way between the two limits of 3. The
   first car wins.
2. Spirit (§6), by being behind.
3. Distance: the first car wins when it is 200 m ahead (kind 4: 100), the second when the first is 100 m behind (kind 4: 150).
4. Points (sort 4, kind 1): when both have reached the goal, the higher score, or nobody.
5. For each car: the time limit is over; the goal is reached, where flag 0x400 asks for the points; a bend with too few points; no
   spirit; the last gate between posts.

With race flag 0x10 a win of the first car always gets reason 6.

## 8. Gates between posts [C]

Posts and runs: formats/post_course.md. Each frame (0x1B7FD0) the way from where the car's origin was two frames ago to where it is
now is held against the line between the next two posts. It counts when it goes from one side to the other, the right way round, and
between them. The time at the last one (0x1B7480) is set back as in §3, by where the last frame's way meets the line.

## 9. The end [C]

0x1B4350. The winner's time is made exact: at the posts, or the sum of the times between the gates, or as in §3 at the goal. A car
beaten by its limit gets the limit. All others get the first car's segment number, modulo 17, as thousandths. Every time is held
between 0 and 99'59"999. Then all of it goes to the race's row (+0xD90, 0x94 a car).

## 10. Open

- What a result is worth is in race_rewards.md, and the kinds of the organised races in formats/race_table.md. The lists of terms, and the
  menus' own numbers for them, are open [?].
- The HUD's use of the tallies, and what state 5 shows while it counts [?].
