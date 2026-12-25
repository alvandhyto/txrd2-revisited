# Spec: cars against cars

Changelog
- 2026-12-23: car +0x18F1 is explained in race_place.md §5.
- 2026-12-22: first version.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). The box, and the frame this is a
step of, are in course_walls.md §1 and §2. Code: `src/physics/car_contact.*` (two cars), `src/game/course_cars.*` (all of
them), `Hull::take_pushes` (§5).

Compared with the game's own routines in the interpreter of specs/physics.md, on the 58 road files of all 21 courses: 522
groups of two, four and six stock cars set down near or in each other and driven at one another for 200 to 300 frames. 199,525
records of touching cars and 52,274 of walls; every value of the cars, their trackers, boxes and records was the same (146
million).

## 1. Which pairs are looked at (0x159080) [C]

Every car is paired with those entered before it, the latest first (0x158C20). In a pair, *a* is the one entered later.
A clock counts the seconds of all frames and drops an hour when it passes one.

Each pair has a time before which the two can't meet (0x15CDA0): the clock + (distance between the middles of their boxes −
both boxes' half diagonals) ÷ the sum of both cars' top speeds (103 m/s each). The half diagonal is that of the box before its
floor is raised. A pair is skipped until the clock reaches that time, unless one of the two was put somewhere since the last
frame (0x158AE0). Otherwise the time is worked out anew, and the pair is tested when it lies within this frame.

All pairs are gone through twice in a frame. Each time:
1. every car's *shift* starts at nothing;
2. each pair that is due is tested and answered (§2 to §4). If the two met, walls are looked for and answered for both cars
   right away (course_walls.md §3 to §5), and then both bodies go back to where they were. Their boxes don't: later pairs
   and the walls see them moved;
3. if any pair met, every car's body moves by its shift, of which only a quarter counts in height.

## 2. Whether something is between them (0x15E770) [C]

Both boxes are looked at as they were a frame ago and as they are. A side of either box that has the whole other box before
it both times keeps the cars apart. The pair remembers which one, and asks that side first the next time.
For the full test each box is measured in half sizes of the other, so that the other reaches from −1 to 1, and its eight
corners are marked with the sides they lie beyond.

## 3. Where they meet [C]

**Struck** (0x160200), tried up to ten times: a corner of one box that was beyond a side of the other and isn't any more, with
no side it is beyond both times, came in through it. On the straight way between its two places as the other box sees them, the
time it crosses that side counts if the crossing lies on the side. The earliest of all 16 corners is the contact: the point is
the corner as it is now, the normal is the side's, the depth is how far the corner is behind that side now.

**Overlap** (0x15FC90), when no corner came in, up to three times: the cars are put apart along the line between the
boxes' middles a frame ago, whose height counts for a sixteenth; along the first world axis if that is shorter than 0.1.
Nothing happens when a side has a whole box before it now. Else:
- of the corners inside the other box, the one with the longest way out along that line; the depth is the length of that way,
  the normal is that of the side it leaves through;
- if no corner is inside, the edges that pass through sides of the other box (0x15F730), each of one box with each of the
  other. The normal is square to both and points away from the second box. The depth is how far they are through each other along
  it. It has to be 0.001 or more, the middles of the edges must not be further apart than one of the two is long, and the
  normal must not point against the line. The least depth counts, and the contact is the middle of the second car's edge.

After each contact the present boxes have moved (§4). When a side now keeps them apart in the sense of §2 (0x15E560), that is
the end.

## 4. What a contact does (0x15CEE0) [C]

The normal points from *b* to *a*.
1. The depth and 0.01 m more is shared out: *a* moves by the part mass(b) ÷ (both masses) along the way out, *b* by the rest the
   other way. For struck corners and edges the way out is the normal, for corners inside it is the line of §3. This moves
   body and box and adds to the shift.
2. The *blow* (0x16ED20) is the push along the normal that stops the point's two speeds from closing, from both masses and both
   turning inertias; 0 when they don't close. The push is 1.1 × the blow (0x397540), away from the other car on each.
3. Pushes are gathered, not given yet (0x158820): of all pushes of the frame a car keeps the largest for each world axis,
   and adds up their turning about its centre of mass.
4. Both cars get a record of the touch, like that of a wall. All cars together have 100 records for walls, posts and cars in a
   frame; when they are used up there are no more, but the rest still happens.

There is no friction between cars.

## 5. After the walls (end of 0x159340) [C]

A car with pushes takes in the gathered push, and a fifth of the mean of the turning.

## 6. Open

- Bodies that are fixed, or that only push one way, exist in the engine (masks +0xE8, +0xEC, +0xF4, +0xF8 of an object). Cars as set
  up by 0x171790 all push each other, so the port has only that [I].
- What reads the records of touched cars besides the flags of race_place.md §5. Standing still doesn't (physics.md §5.5).
