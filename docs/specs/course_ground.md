# Spec: the ground of a course

Changelog
- 2026-12-22: §1: the driving line and the start are in course_line.md. What this said about the block numbers of the line's
  file was wrong and came from reading the file's points in the wrong order (formats/course.md §4).
- 2026-12-22: the comparison with driven cars repeated from other places; walls and the car's floor are in course_walls.md.
- 2026-12-22: first version: finding the road under a place, the ground under a wheel, the tyres' table.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). The layout of the road file
is in formats/course.md §3 (areas, blocks, faces). Code: `src/game/course_ground.*`.

Compared with the game's own routines, run in the interpreter described in specs/physics.md: 348,000 places over all 58
road files of the disc, and 936 cars driven on all 21 courses (course_walls.md), with every value the same.

## 1. Trackers [C]

Everything that moves on a course carries a tracker, 0x60 bytes: area and block of the road (s16 each), area and segment
of the driving line (s16 each), and at +0x10 its place, +0x20 the road's colour there, +0x30 the road's normal, +0x50 the
kind of ground. A car has five: one for each wheel (car +0x1450, each 0x60) and one for its body (+0x13F0).

Once a frame, after the car's step, the car (0x1712D0) sets the body's tracker to the place of its model's origin and each
wheel's to the wheel's mount, and brings them up to date (0x1929D0):
1. find the block (§2);
2. raise the place by 0.5 m and settle it on the road (§3), taking colour and normal; if that fails, the height goes back;
3. find the segment of the driving line (0x193CF0, course_line.md §2).

**At the start** the area and block come from the driving line's file (course_line.md §3).

## 2. Finding the block (0x18FFE0) [C]

A place is *over* a block (0x1924F0) when its height is within 1,000 of the block's, the mean of the outline's points is at
most 250 away in x and in z and 62,500 in squared distance, and it is inside each edge of the outline, to 0.001 (edge
length times distance). It is *near* an area (0x18FEE0) when it is inside its bounds and 10 more on each side.

In this order, stopping at the first hit:
1. the tracker's block; then the next, the one before, two on, two back, three on, three back. From the second on, they
   wrap round inside the area.
2. If the next block is past the end of the area, or the one before is not above the first: look within four blocks of that
   end, then within four of each block the area's links name, then from the other end of the area that was reached
   (0x191560). A block of 0 is set when nothing fits.
3. Otherwise the blocks that the area's links name, whichever block they start from.
4. The blocks within four of each link's, and then the link's whole area.
5. Only if there is no block at all: every block of the linked areas and of all the areas (0x191D40), then the block with
   the nearest middle (0x191F90).

So an object that is nowhere on the road keeps its last block, and a new one (area −1) is looked for everywhere.

## 3. Settling a place on the road (0x190550) [C]

**The face** (0x1908E0) is the first one of the block whose edges the place is inside of, seen from above, to 0.001. When
the block has none, the search goes on in blocks 1 on, 1 back, 2 on and 2 back (round the area), then in the linked
blocks, then in the same four around those. The last look doesn't stop when it finds a face; it goes on with the links of
the area it has just found, and can lose it again.

**The kind of ground** (0x1928B0) comes from the face's surface number and a mask in the race's settings (row +0x0C, one row
of 0xFB0 bytes per race at the pointer 0x4CBA88):

| Surface | Kind | Kind when bit (surface − first + 1) of the mask is set |
|---|---|---|
| 0 to 7 | the same | |
| 8 to 14 | 0 | 8 |
| 15 | 8 | |
| 16 to 22 | 5 | 8 |
| 23 to 29 | 6 | 8 |
| 30 to 36 | 4 | 8 |
| 37 up | 0 | |

Who fills the mask is open. [?]

**Kind 4** lies on top of another face. The height is then that of the face under it: the same search over the block and the
blocks 1 on, 1 back, 2 on, 2 back (not round the area), passing by faces of kind 4. The kind stays 4.

**The height** is that of the face at the place, plus 0.05; 0.02 less when a face of kind 4 has nothing under it.
- A triangle, or a face without flag bit 0: the plane through its first three corners.
- A face of four corners (0x190F40): both diagonals cut it into two triangles. The place is in one triangle of each pair;
  the height is the mean of the two planes' heights, and the normal the mean of their normals, made length one.

If the place was 100 or more above or below that, it isn't moved and the result is −2 (−1 when there is no face), with the
normal straight up.

**The colour** (0x191790) is the mean of the vertex colours of the triangle the place is in, weighted by where it is, times
0.00403225794 (one over 248, the highest value five bits give here). Which of the three is red is open. [?]

## 4. The ground under a wheel (0x32BF90, 0x32BFE0) [C]

The car's step asks for a place and hands over the wheel's tracker. It gets the gap (height of the place above the road), the
normal and the kind.
- If the tracker's place has exactly the same x and z, its height and last kind are used and nothing is searched.
- Otherwise the place, 0.5 higher, becomes the tracker's, and is settled from the tracker's block. The block isn't changed.
- No ground: gap 0, normal up, kind 0, and the tracker gets the place as it was asked.
- Kind 4 counts 0.005 higher.
- Without a tracker the ground is level at height 0.

## 5. What the ground does to a tyre (0x171790) [C]

Made once per axle when a car is put in a race, for kinds 0 to 8 (0x18 bytes each; from car +0x1600 and +0x16D8).

| Kind | Height | Bump | Extra drag | Which grip |
|---|---|---|---|---|
| 0, 2, 3, 5, 6 | 0 | 0.005 | 0 | hard |
| 1 | 0 | 0.005 | 0 | loose |
| 4 | −0.005 | 0.005 | 0 | hard |
| 7 | 0 | 0.01 | 0 | hard |
| 8 | 0.05 | 0.02 | 0.0002 | loose |

Grip = (0.8 + 0.04 × notch) × the tyre's factor for the kind × the weather's factor. Wear = grip squared. The notch runs in a
line from the first to the second number below as the tyre's level goes from 0 to 5 (record +0x2A front, +0x2E rear); the
tyre is record +0x29 or +0x2D.

| Tyre | Weather 0 | 1 and 4 | 2 and 5 | 3 | Loose |
|---|---|---|---|---|---|
| 0 | 6 to 10 | 6 to 3 | 4 to 1 | 9 to 12 | 8 to 12 |
| 1 | 8 to 12 | 4 to 1 | 2 to 0 | 7 to 9 | 3 to 7 |
| 2 | 1 to 5 | 8 to 12 | 4 to 7 | 8 to 10 | 5 to 9 |
| 3 | 0 to 4 | 0 to 4 | 8 to 12 | 0 to 4 | 5 to 9 |

| Tyre's factor | Kind 0 | 1 | 2 | 3 | 4 to 7 | 8 |
|---|---|---|---|---|---|---|
| 0 | 1 | 0.9 | 0.9 | 1 | 0.95 | 0.9 |
| 1 | 1 | 0.9 | 0.9 | 1 | 0.95 | 0.75 |
| 2, 3 | 1 | 0.9 | 0.9 | 1 | 1 | 1 |

Weather's factor, 0 to 5: 1, 0.9, 0.8, 0.92, 0.88, 0.75.

With the record's flag at +0x6A0 (bit 1, specs/physics.md §6.3) every kind has the hard grip and the factor of kind 0, and
kinds 1 and 8 only 0.95 of it.

The same records also hold a figure at +0x04 that the car's step doesn't read. What it is for is open. [?]
