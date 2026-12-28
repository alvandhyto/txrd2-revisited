# Spec: the walls of a course

Changelog
- 2026-12-28: §7: the port's own outline of the body and walls moved out to the scenery; §6: the closed gates.
- 2026-12-23: the flags +0x18F1 are explained in race_place.md §5.
- 2026-12-22: cars against cars are in car_contact.md; §4: some cars don't get the wall's friction.
- 2026-12-22: first version: the car's box, finding walls, how a wall and a post are met, what they do to the car.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). The wall records are in
formats/course.md §3. Code: `src/physics/hull.*` (box and answer), `src/game/course_walls.*` (search, meeting, a car's frame), `src/game/wall_fit.*` (§7).

Compared with the game's own routines in the interpreter of specs/physics.md: 936 stock cars thrown about on the 58 road
files of all 21 courses, with 60,793 contacts with walls and 3,288 with posts. Every value of the car, its trackers, its box
and its contacts was the same (69 million).

## 1. The car's box [C]

Walls don't see the car's model, only a box: low and high corner from the car database (+0x40, +0x50; figures +0x6E0,
+0x6F0) in the model's axes, with its floor raised by the least spring travel of the four wheels at that step (0x16D910
stores it, 0x15A100 uses it). The box is placed with the frame of the model's origin.
A box keeps its middle, half its size, eight corners (bit 0, 1, 2 of the number: low end along the first, second, third
axis) and six sides. Two are kept: the last frame's and this one's.

## 2. A frame [C]

After every car's step and trackers (0x1712D0) the engine's collision step runs (0x159340, called from 0x32AB54):
1. each box: the present one becomes the last, a new one is made (0x15A100); the last frame's contacts are dropped;
2. cars against cars (car_contact.md);
3. for each car: walls (0x32BF20) and the answer to them (§4), then its floor against the road (§5);
4. the trackers are brought up to date a second time (0x171DB0), since the car may have been moved.

## 3. Finding and meeting a wall [C]

**Blocks** (0x196200): for each wheel's tracker in turn, unless its block is on the list already: its block, the next one,
the one before, and those that a link of its area joins to one of these three.

**Walls** (0x195C50) of these blocks, each once (area and both points; the list holds 64). Id 0 is a wall, 17 to 26 a
post; any other id is skipped, which is how the gates of a start or goal stand open. Its foot is 1 m below the lower of its
two points, level, and must be within 100 m of the middle of the box in height. It is 100 m tall.

A gate is closed when the race is set up (0x32AD70, 0x18FBE0): the id that belongs to the start of the same number
of the way that isn't driven becomes 0, which makes its walls stand for good. The id is 2 × marker, or 1 less when the race's setting +0x05 is 1.

**A wall** (0x195830):
1. The move is the way the box's middle went since the last frame. A test of separating axes (0x1966E0) looks for a time from
   0 to 1 at which the present box, moving on by that much, overlaps the wall: along the wall's normal, the box's three axes,
   and each wall edge across each box axis. The first time of overlap is t; 0 when they overlap already.
2. The wall is cut to the part inside the present box (0x1965D0); nothing left means no contact.
3. The point is the mean of that part's corners; its height is half of (middle of the box + foot of the wall), which
   nothing uses (§4). The normal is (top of b − top of a) × (top of a − foot of a), at length one.
4. The distance d is the length of the mean of the ways the middle and corner 0 went. With c the size of the cosine between
   that way and the normal, the depth is (0.85 − t)² × d × (0.95 c + 0.05), and at least 0.01 + 0.004 × (1 − c).

**A post** (0x1950F0) stands halfway between the record's two points and is as wide as they are apart; only seen from above.
Of the box's twelve edges (table 0x3B3170) the one nearest to its middle counts, if it is nearer than the radius r and the
circle crosses it. The contact is the nearest place on the edge. When that place is beyond the edge's end, the depth is
r − distance. When it lies between the ends, the game takes the crossing with the circle instead, moves it by 1/60 m along the
way the car slides past, and the depth is √((r − distance)² + 1/3600). The normal points from the middle of the post to the
contact. Least depth and the share of c are as for a wall. The height of the point is always 1: the game stores a 1 meant for
the word behind it over the height it has just worked out.

At most 32 contacts are kept; further ones replace the last.

## 4. What it does to the car (0x157E90) [C]

1. The deepest contact, if deeper than 0.01, moves the car out along its normal by its depth, box included.
2. Contacts of the same wall count as one, at the mean of their points. (One frame gives at most one for each wall.)
3. For each contact, with v the car's speed at the start of this:
   - The height of a wall's point becomes that of the centre of mass, so walls never tip a car over.
   - Closing speed at the point along the normal; no closing speed, nothing happens.
   - The *blow* is the push that stops it: closing speed ÷ (1/mass + what the arm of the point adds). The push is 1.05 × the
     blow (half of 0.1 plus the wall's own bounce, 0 for all kinds).
   - Friction against the speed along the wall: at most push × (the car's 0.75 + 0.5 for a wall, + 0 for a post), and no more
     than stops it. For a post it is taken away instead of added.
   - The whole push changes the speed. Only the part along the normal turns the car, times 0.85^v; at a post nothing does.
   - After a contact deeper than 0.01, a car hardly moving along the normal, below √2 × 9.8/60 m/s, gets that much more
     speed away from the wall at the point (0x16EA10).
4. The contact is kept until the next frame, with its blow. Standing still looks at it (specs/physics.md §5.5), and the car's
   flags +0x18F1 (0x32AB54) which other parts of the game read.

A car whose record has bit 1 of +0x6A0 set (0x171758, object +0x10C) has only its own 0.75 at a wall.

The car's figures: the friction is car database +0x244. Neither walls nor cars read +0x240 here.

## 5. The floor against the road (0x32BAA0) [C]

The lowest of the box's four lower corners, measured from the last height of the ground under the wheel beside it, is
asked about like a wheel when it is below that. The answer names the kind of ground (0 to 8) where the collision code
expects a class of material, so 0x157E90 never does anything with it: a car's floor can't touch the road. What stays is
the kind of ground in that wheel's tracker. The port copies this.

## 6. Open

- The port has the routine that closes a gate (`CourseGround::close_gate`, §3) but nothing calls it yet: the walls beside the start of the way
  that isn't driven stay open.

## 7. The port's own: walls that stop a car where it is seen to touch them (2026-12-28; not with `--no-extras`)

Asked for by the player: the original counts a crash while there is still air between car and rail. Two things make that air, both the
original's own:
- **The box.** Its sides fit the body within a few cm, but its corners stand out past the rounded ends of the car: 5 to 20 cm with
  the car at 15 degrees to the wall, up to 29 cm at 40 degrees (44 cars measured).
- **The walls** stand before the rails that are drawn, by 3 to 39 cm (the median of each course), in some places by a metre.

`src/game/wall_fit.*` works out two things when a race is loaded, for all cars alike:
- **The body's outline** from above: the convex hull of the model's body up to 0.6 m over its lowest place (bumpers, sills and wings, not the
  mirrors), at most 12 points. It takes the box's place against walls and posts. The part of the wall inside it gives the contact, with point,
  normal and depth as for a box that overlaps already (§3); a post meets the outline's sides as it does the box's edges. A car
  lying on its side has the box. Cars against each other still use their boxes, and what a wall does to a car (§4) is unchanged.
- **The walls' ends** move out, up to 0.6 m, to 2 cm before the first solid scenery at 0.2 to 1 m of height, looked for every half metre along the
  wall. A wall stays where nothing is seen within 2 m behind it, where something stands before it already, and at
  sharp corners. It goes no further than 8 cm past the road's surface, so that a wheel's middle always has ground under it; on many courses the road ends
  at the wall, and there some of the air stays. Ends that walls share move together, and a wall comes back in by at most 1 in 40.
  The rival's driver still looks at the road's own edges.

Both are worked out in whole numbers (1/1024 m), so that two machines have the same race; `VersusLobby::kBuild` went up to 2.

Checked with four cars thrown at walls at all angles, some 30 times on each course, before and after: air between body and scenery at the first touch
(median of a course) 13 to 56 cm before, -10 to 25 cm after (below 0: the frame in which they touched had the car that far in already, at 14 m/s towards the wall). As
many cars met a wall, none got through, and wheels were off the road as often as before. Cars left to scrape along a wall at full throttle come about 5 % less far,
from the outline's rounder corners; the moved walls change nothing there. A search takes 8 us in place of 12, the fitting up to 0.25 s for a course.
