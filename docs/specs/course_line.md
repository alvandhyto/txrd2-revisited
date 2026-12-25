# Spec: the driving line and where cars start

Changelog
- 2026-12-23: segment −1 of an area has points too (race_place.md §2), and a car can stay beside it.
- 2026-12-22: first version: places across the road, following the line, putting a car at the start, the grid.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). The file is in
formats/course.md §4. Code: `src/game/course_line.*`; putting a car down is in `src/game/course_ground.*` (`CarFooting::start`)
and `src/game/course_walls.*` (`CourseCar::start`).

Compared with the game's own routines in the interpreter of specs/physics.md, over the 58 road and line files of all 21
courses, every value the same: 174,000 places followed (119,584 of them jumps), 217,500 places across the road, 76,973
places on grids, and 174 stock cars put down, left to settle and then driven (13.8 million values).

## 1. The line [C]

A place on the line is an area and a segment, two s16. Segments are 2.5 m apart; the last area of most courses has 9 or so
that are 250 m apart and lead away past the end of the road. Segments also have a running number through all areas in
file order (0x138C00, back 0x138AE0); numbers off either end give the first or last segment. The game steps along
the line with these numbers (0x138720, 0x13F0C0).

A segment past an end of its area is carried over by the areas' first links (0x194270): forwards not from an area whose
type ends in 2 or 4, backwards not from 1 or 3. Without a link before it, an area counts round itself; without one after it,
it stops.

**Places across the road** (0x192EF0), by number: 0, 3, 4 the centre; 1 edge a; 2 edge b; 5, 6 are 3 m in from edge a and edge
b; 7, 8 are 1.5 m from the centre towards a and b; 9, 10 are 1.2 m in; 11, 12 are 2 m in; 13, 14 are 2.5 m from the centre.

**So far from the end** (0x193880): 250 m a segment back from the last one, and the rest in a straight line towards the segment before.

## 2. Following it (0x193CF0) [C]

The last step of a tracker's update (course_ground.md §1), with the place already on the road.

A place is *beside* a segment (0x194990) when
- it is within the area's bounds and 20 m more (0x193BA0);
- the next segment, in the linked area at the end of this one, has its centre within 100 m in height. There is none when the
  area links to itself;
- it lies between the lines across the road (edge a to edge b) at the two segments, on either or both.

Its distance is that to the next segment's centre, seen from above.

The present segment is tried first, then the next, the one before and the hint (another segment the caller names; trackers
pass their own). At the first segment of an area without a link before it, the hint also stands for the one before. If none fits,
the search (0x194440): every segment of the linked areas, then those round the hint's area if it isn't the present one, then
every area with a type of 48 or more. A stage's nearest counts when it is within 250 m; the last one takes any. If there is
nothing at all, the segment found before is kept, else segment −1 of the hint's area. From there on the present segment is −1, and
whether the car is still beside it is told with the points race_place.md §2 gives.

The result has to be within 150 m in height and 250 m in distance. Otherwise the search runs again, and only the height decides
between its result and the first.
A result of the first search always runs it twice, since it doesn't hand over its distance. This changes nothing but the time.

Two slips of the game are kept: for the hint's area, it means to look in that area itself but looks in none, and it then
reads on in the links of each area it has just looked in instead of the hint's.

The routine also tells the caller whether the segment went on to the next area (1), back (2) or elsewhere (top bit). The trackers
don't use it. The search with a branch other than 0 (links 1 and 2) isn't in the port; no area on the disc has more than one link.

## 3. Putting a car down (0x170840) [C]

Given: a place on the line, a spot across the road, a facing, a speed in km/h and a distance from the line's end (0: use the
place). Facing 1 is the way of the race.

1. The body's tracker takes the segment, its centre, and the road area and block of the line's file, and is brought up to date
   (0x192A80, as course_ground.md §1).
2. With a distance, its place becomes that far from the end.
3. Ahead is from the segment before to the one after (with a distance: 2.5 m either way), side is from edge a to b, both turned
   round when the car faces down the line. Up = side × ahead, side = ahead × up. These are the car's axes 1, 3 and 2.
4. The velocity is ahead × speed. The model's origin goes 0.3 m above the tracker's place.
5. It is moved sideways from there:

| Spot | |
|---|---|
| 0 | not |
| 1, 3, 5 | 1.5, 3, 4.5 m towards edge a |
| 2, 4, 6 | 1.5, 3, 4.5 m towards edge b |
| 7, 8 | 1.5 m towards b, a |
| 9, 10 | half way to edge a, b |

6. The tracker's place becomes the origin. With a distance, its block is the first of the area with a face there, and it is
   brought up to date again.
7. The wheels' trackers are copies. The spin is 0.

**Which way the race goes**: down the line when the goal is before the start in area and segment. Course row 7, the only one
that goes round, goes by its direction byte instead: 0 is down. On the others 0 comes out as down as well, but for row 8,
whose start and goal are the same place.

## 4. The grid (0x13ED20) [C]

From the start gate of the race's settings: 3 segments back. The gap from a car to the next one behind, the order and the spots depend on
two bytes at the end of the race's row, +0xED0 and +0xED1. What they mean is open. [?]

| In this order | Gap | In front | Spots |
|---|---|---|---|
| +0xED1 is 4 | 0 | | 7, 8, 7 … |
| +0xED0 is 4 | 4 segments | the last car | all 0 |
| +0xED0 is 3 | 4 segments | the first car | all 0 |
| one car, or one has bit 3 of its record's +0x6A0 set | 0 | | all 0 |
| else | 2 segments | the last car | 7, 8, 7 … |

Spots that take turns begin with 7 when the race goes down the line, else with 8.
Then each car runs 60 steps (0x1712D0) with its controls let go and +0x958 set, which holds it on the line, before the first frame.

## 5. The other start (0x13F830) [C]

Used when the row's +0xF04 is 2 or 3 and two more conditions hold (0x13FF50); which races these are is open. [?]
The last car begins far down the line, facing the other way: on row 16 at segment number 243 and on row 6 at 4,280, at rest; on the
others 245 m from the line's end at 70 km/h. The first car is at the start gate, or with +0xF04 = 3 it is at spot 10, 387.5 m
from the end, facing the same way as the last. Its way is up the line when
exactly one of these is so: the direction byte is 0, the race goes down the line. On the disc's courses it is down (row 8 aside).
