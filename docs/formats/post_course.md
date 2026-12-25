# The lots with posts

Changelog
- 2026-12-23: the models of the posts, the arrow and the numbers, and how they are shown. Drawn in ours.
- 2026-12-23: first version.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Code: `src/formats/post_course.*`, `src/render/course_scene.cpp`; what a race does with them is in
specs/race_rules.md §8.

## Where the posts stand [C]

Item 5 of a course's fixed scenery file (course.md §5) is a pack of its own. The first part of row 8's holds 25 points of four
floats (x, y, z, 1) and ends with zeros: five rows of five posts, 20 to 22 m apart. The rules read them by number (0x1B7FD0).

## The runs (archive entry 19,184) [C]

Read for races of kinds 7 and 8 (0x1B5ED0). A count of 10, then that many offsets. Each run:

| Offset | Content |
|---|---|
| 0x00 | u32 number of gates, 10 to 30 |
| 0x04 | u32 511 in all of them, a bit for each of nine posts? [?] |
| 0x08 | per gate two i16: the numbers of two posts |

A gate is passed between its posts, in one direction only. The race's row says which run it is (+0xF40). The number one past the
last run stands for a run in the program: twice through the posts 20 and 21, there and back.

## What is seen of them (0x13A8C0, 0x18D110) [C]

The pack's other parts: 1 nine pictures, the numbers 1 to 9; 2 a post; 3 an arrow on the ground, which points to +x. Every race and run on
row 8 shows them, in every view, after the gates and without the headlights' light.

- **Posts**: the nine in the middle of the grid, 6–8, 11–13 and 16–18. The mask of nine bits that picks them (+0x1150) is always 511.
- **Numbers**: a square of 1.28 m that faces the camera, its middle 2.64 m above the ground, no fog. Not in a replay.
- **The arrow**: between the two posts of the gate that comes next, half way. Turned about the upright axis by 90° (from +x to −z) when
  the second post's number is one higher, by −90° when it is one lower, not at all when it is higher by more, and by 180° when it is lower
  by more. None between posts 20 and 21, the first gate, and none before the race has begun. It is one frame late.
