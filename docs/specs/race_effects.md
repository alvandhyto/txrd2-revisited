# Spec: the effects of a race

Changelog
- 2026-12-26: §4, dust, spray, leaves and petals; §5, tyre marks; §6, what is open.
- 2026-12-24: §3, the smoke of sliding tyres; §4, what is known of the others.
- 2026-12-24: first version: a car's backfire. The other effects are only named.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). Metres; a car's own axes are x forward,
y up, z across. Read from the code; not compared with a picture of the game yet. Code: `src/game/car_flames.*`, `add_flames()` and
`place_flames()` in `src/render/car_scene.*`; `src/game/tyre_effects.*`, `GpuCourseRenderer::set_effects`.

## 1. The system [C]

The object at 0x5045A0 runs all of them. Their pictures are the 17 of archive entry 19,727, by number: 0 the flame, 1 the flash (32×32
both), 3 a butterfly, 4 and 5 grain, 6 and 11–16 smoke, 7 and 8 petals, 9 and 10 leaves. 0x3764A0 makes an effect by its kind; kind 6 is
a car's own (0x3759D0), made for the player's car and for the rival's (0x32F160) and run each frame by 0x375620. It has
the backfire (§2), the smoke of sliding tyres (§3), dust, spray, leaves and petals (§4) and the marks on the road (§5).

An effect is a set of small squares that face the camera. Each has an age in frames, a life, a speed, and a size and a strength that go
by its age (0x388EB0, 0x378F70, 0x379010). It moves first and is then drawn at its present age, so age 0 is seen, a frame's way along.

## 2. The backfire (0x373640) [C]

**When.** In the frame in which the car's gauge pays out (+0x9B8; physics.md §5.5), the same as the sound's (race_sound.md §5.6). So a
car needs a muffler of level 3 or more. Strength = 1 + what is paid (+0x9BC) / 3. A new one takes the old one's place.

**Where (0x373520).** At each tip that the muffler's model has: up to four locators, the parts after its pipe (formats/car_model.md §10
"Mufflers"), first of each id. When the shared model is read (0x17B790) all its locators are lowered by the mean height of the hubs, so
they are in the car's axes. The flame starts 0.05 m farther from the car's origin than the tip, and it stays with the car as it moves.

**The way.** Straight back along the car, turned to the side by up to the sine of 5°, by chance for each square. The original
tilts a line that points up by that angle, turns it anywhere about the upright and then lays it backwards, without its height.

**The two squares** at each tip:

| | flame | flash |
|---|---|---|
| picture | 0 | 1 |
| drawn | added, times its alpha | blended over by its alpha |
| life, frames | 10 | 2 |
| speed, m/s | 1.5 | 1.0 |
| size times | strength | 1.5 × strength, at least 0.7 |
| half its side in m, by age | 0: 0.06, 1: 0.05, 3: 0.04, 5: 0.03, 10: 0.005 | 0: 0.08, 1: 0.04, 2: 0.08 |
| alpha of 128, by age | 0: 0, 1: 0, 2: 127, 10: 0 | 0: 178, 1: 178, 2: 153 |

Between the ages the values go straight. The alpha is also multiplied by 1 − (age / life)³. The picture is multiplied by the
colour (1, 1, 0.5). Each square is turned in the picture's plane by an angle by chance and keeps it. They are tested against the depth
and leave none; no light falls on them. The flame can't be seen before the flash is over.

**Ours.** The air's drag on them, which is under a hundredth of a millimetre a frame, is left out. The flash's alpha is above 1 in the
original, which makes its picture a little stronger than itself; ours stops at 1 for what is behind [I]. The numbers by chance
come from a seed of their own. In the driver's view the car isn't drawn, so its flames aren't either.

## 3. The smoke of sliding tyres (0x374640) [C unless tagged]

**When.** On weathers 0 and 3, the dry ones: at set-up (0x375840) the car gets one of three routines by the weather, and that of the
others (0x373CA0) has no such smoke. For each wheel by itself, each frame that it is on the ground and the ground under it isn't of
kind 1, 2 or 8 (0x375F00). The wheel's slide is the one its sound goes by (0x170660, race_sound.md §5), and counts only above 40 km/h
(11.1 m/s).

**How much.** With s = the slide / 15 m/s, at most 1, a wheel gathers 0.5 + s / 6 of a puff a frame and leaves a whole one whenever
it has one: up to 40 a second. What is left over stays for the next slide. How fast the car goes doesn't matter otherwise.

**Where (0x37D900).** Where the wheel touches the ground, its height corrected by the wheel's gap (+0x60). A puff belongs to the
course: it doesn't follow the car.

**A puff** (parameters 0x3CD100; 0x379010, 0x3786B0). "±" is an even chance over that range.

| | |
|---|---|
| picture | 13 |
| drawn | blended over by its alpha, with the view's fog; tested against the depth, leaves none; no light falls on it |
| life, frames | 60 ± 20, whole |
| way | up, tilted by 1° ± 45°, turned about the upright by any angle |
| speed, m/s | 0.5 ± 0.2, the same all its life: nothing pulls, slows or blows it |
| half its side in m, by age | 1.3 × (0: 0.3, 60: 0.5, 80: 0.8) |
| alpha of 128, by age | 1: 38, 5: 76, 50: 102, 80: 51 |
| turn in the picture's plane | any, and it keeps it |

Between the ages the values go straight. The alpha is multiplied by 1 − (age / life)³. The 1.3 is the larger of 1.3 and a number by
chance between s and 1.3 s, so it is always 1.3. As in §1 a new puff is moved once and shown at age 0 in the frame that makes it.

**Order (0x37D3B0, 0x19D7F0).** All puffs of one wheel are one batch. It is sorted among the see-through things by the depth of the
middle of the box around its puffs; within it the oldest comes first.

**Which pictures.** The main one and view 1, which is taken for the driver's mirror [I]. Nothing ties the smoke to the car being drawn, so in
the driver's view one's own is there too. It stands still while the race is paused (0x32EFE0).

**Limits.** 20 emitters a car (0x3CCBC0) and 800 puffs for all effects together (0x32F6C0). Two cars' smoke stays below both.

**How it looks.** Thin: the picture's own alpha is at most a quarter. In a fast slide a puff is behind the camera within a few frames, so
it shows best in the mirror and in slow slides. Not compared with a capture of the original yet. [?]

**Ours** draws all smoke after the cars instead of sorting it among the course's own see-through things [I]. The numbers by chance come
from a seed of its own.

## 4. Dust, spray, leaves and petals [C unless tagged]

**Which run (0x375840).** By the weather: 0: smoke and dust (0x374640), leaves (0x373A00), petals (0x373750), marks (0x373390); 3: smoke and
dust, marks; the others: the spray (0x373CA0) alone.

**Common.** A wheel has one emitter for each kind it can throw, which gathers and pays out as in §3. All rates but the smoke's are times 0.7
when the car has mudflaps (its record's +0x34, 0x375E10). w = the wheel's spin in rad/s, without its sign. The place is that of §3, for leaves and petals
without the gap. A strength "k or more" of m: a number by chance between k × m and m; when that isn't above k it is k, else another
such number.

"Loose" is ground of kind 8, "dusty" kinds 1 and 2, "road" the rest (course_ground.md §3).

**Dry.** s = the slide / 15 m/s above 40 km/h as in §3, m = the smaller of s and w / 120, at most 1.

| wheel on | kind | puffs a frame | strength |
|---|---|---|---|
| road | smoke, §3 | | |
| loose | 5 or 6 | 0.41667 × m | 0.8 or more |
| dusty | 9 | 0.7 × m | 0.5 or more |
| road or in the air, with dirt | 5 or 6 | 0.16667 × m | 0.8 or more |
| both rear wheels on loose | 7 or 8 | 0.8 × 0.41667 × a | 0.8 or more |

A wheel's dirt goes up by 1 each frame on loose ground, to 25. With dirt it goes down by 1 and by the puffs it throws. For the last row a = the
sum of all four wheels' m / 4; the place is anywhere on the line between the two rear wheels, one for all puffs of a frame. A ghost (bit 8 of
the record's +0x6A0) has no such cloud. Of each pair the first, which is brown, is that of the emitter's number 7 or 11 (+0x1A1), the second, grey, that
of the others. That number is taken for the course's row in the table (course.md §1): only rows 7 and 11 are made of loose ground [I].

**Wet.** s = the slide / 10 m/s above 5 km/h, m = the smaller of s and w / 50, at most 1.

| wheel on | kind | puffs a frame | strength |
|---|---|---|---|
| road | 1 | m | 1 |
| loose | 10 or 11 | m | 0.7 or more |
| dusty | 10 | m | 0.5 or more |
| road or in the air, with dirt | 10 or 11 | 0.08333 × m | 0.7 or more |

**Leaves** on ground of kind 6: kind 3, 0.25 × (w − 15) / 15 a frame, strength 1. **Petals** on kind 5: kind 4, 0.83333 × (w − 20) / 20,
strength 0.7. Both fractions are held between 0 and 1. No slide is needed.

**The kinds** (0x3CDD50: parameters and picture of each, 0x3CD100 on):

| kind | picture | drawn | colour of 128 | mass | starts | tilt° | speed, m/s | life | alpha of 128, by age | size in m, by age |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 wet road | 15 | added, stands | 20, 20, 20 | 10 ± 5 | S 0.3 | 15 ± 5 | 0.5 | 20 ± 5 | 0: 0, 5: 76, 10: 51 | 0: 0.1, 3: 0.4, 8: 0.8, 18: 1.5 |
| 3 leaf | 9 | cut out | 50, 50, 50 | 1 ± 1 | C 1 | 30 | 4 ± 2 | 80 | 128 | 0.07 ± 0.01, without strength |
| 4 petal | 7 | added | 32, 32, 32 | 20 ± 5 | C 0.7 | 20 | 2 ± 1 | 100 | 255 | 0: 0, 3: 0.03 |
| 5, 9 dust | 6 | over | 84.5, 83.5, 72 | 5 ± 2 | S 0.6 | 20 | 1 ± 0.5 | 30 ± 10 | 0: 0, 10: 229, 20: 102 | 0: 0.2, 5: 0.65, 10: 0.75, 20: 0.9 |
| 6 dust | 6 | over | 84.5 each | 6 ± 1 | S 0.6 | 20 | 1 ± 0.5 | 30 ± 10 | 0: 0, 10: 229, 30: 102, 40: 51 | as 5 |
| 7 behind | 6 | over | as 5 | 6 ± 1 | S 0.7 | 30 ± 5 | 1.5 ± 0.5 | 40 ± 10 | as 6 | 0: 0.5, 10: 0.8, 30: 1, 35: 0.5 |
| 8 behind | 6 | over | 84.5 each | 6 ± 1 | S 0.7 | 30 ± 5 | 1.5 ± 0.5 | 40 ± 10 | as 6 | as 7 |
| 10 wet dirt | 4 | over, stands | 40, 40, 30 | 20 ± 5 | S 0.2 | 15 ± 5 | 0.5 | 15 ± 5 | 1: 51, 20: 25 | 0: 0.4, 6: 0.8, 15: 1.5 |
| 11 wet dirt | 5 | over, stands | 50, 50, 50 | 20 ± 5 | S 0.2 | 15 ± 5 | 0.5 | 15 ± 5 | 1: 76, 5: 127, 20: 25 | 0: 0.4, 6: 0.7, 15: 1.2 |

- Starts: S on the rim of a level square of that side (one of the four sides by chance, 0x378490), C on a circle of that diameter (0x377F40).
- The way is found as for the smoke: tilted from the upright, turned by any angle.
- The size is half the side, times the strength, of a square round its place that faces the camera. One that "stands" has the whole size as its side and
  its place in the middle of its lower edge; it isn't turned in the picture's plane.
- Kinds 3 and 4 turn in the picture's plane by up to 3/256 of a turn a frame, either way, kinds 5 to 9 by up to 1/256, a whole number of 256ths.
- The alpha is also times 1 − (age / life)³, as for all. All have the view's fog and are tested against the depth; only the leaves, which are cut out at half
  alpha, leave a depth.

**What moves them (0x378B90),** added to the way of a frame, each frame, before it moves:
- weight: 0.00272 m (9.8 / 3600) down for kinds 1, 3, 10 and 11, 0.3 of it for 4;
- lift: up by 0.4 (5, 9) or 0.6 (6, 7, 8) of 0.00272 / mass, that at most 0.05;
- the air, for 5 to 9: less by the share f of itself, f = c × |way| / mass, at most |way|, with c by chance from 0.2 to 0.8. At these speeds
  it is hardly anything.

**How it looks.** The spray of a wet road is very faint: its colour is under a sixth. Not compared with a capture of the original yet. [?]

**For two views on one screen** the rates are others (0x3CCC70 instead of 0x3CCBC0); not used yet.

## 5. Tyre marks (0x373390, 0x37C880, 0x37C3B0; numbers 0x3CCBA0) [C unless tagged]

**When.** On weathers 0 and 3, not for a ghost. A wheel on the ground, on road, whose slide is above 30 km/h counts frames, to 500. It leaves
marks from the 15th to the 250th of them. Otherwise the count starts anew and the mark ends.

**What.** Each such frame puts a point where the wheel touches the ground, without the gap: 5 cm above the surface like all heights of
course_ground.md §3. It is tied to the point before unless the mark starts there. A wheel has 250 at most; when it has them no new ones
come. A point lasts 600 frames.

**Drawn** as a black band without a picture, 0.2 m wide, level across, from point to point, blended over by alpha 64 of 128; in the last
180 frames of a point its alpha goes to nothing. Between two points the alpha goes straight. Fog as everything. The depth is tested, none is left. A piece isn't drawn
when both ends are behind the camera, or both more than 50 m ahead of it.

**Ours** draws them after the course and before the cars, turned level by the world's upright and not by the camera's, which it is close to [I].

## 6. Open [?]

What the parameters' second colour (+0x28), +0x14 (1 for the kinds 5 to 9), +0x34 and +0x90 are for: none of the routines read here takes them.
