# Spec: the effects of a race

Changelog
- 2026-12-24: §3, the smoke of sliding tyres; §4, what is known of the others.
- 2026-12-24: first version: a car's backfire. The other effects are only named.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). Metres; a car's own axes are x forward,
y up, z across. Read from the code; not compared with a picture of the game yet. Code: `src/game/car_flames.*`, `add_flames()` and
`place_flames()` in `src/render/car_scene.*`; `src/game/tyre_smoke.*`, `GpuCourseRenderer::set_smoke`.

## 1. The system [C]

The object at 0x5045A0 runs all of them. Their pictures are the 17 of archive entry 19,727, by number: 0 the flame, 1 the flash (32×32
both), 3 a butterfly, 4 and 5 grain, 6 and 11–16 smoke, 7 and 8 petals, 9 and 10 leaves. 0x3764A0 makes an effect by its kind; kind 6 is
a car's own (0x3759D0), made for the player's car and for the rival's (0x32F160) and run each frame by 0x375620. Of the
car's own effects only the backfire (§2) and the smoke of sliding tyres (§3) are drawn; §4 names others.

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

## 4. Others that are known but not drawn [?]

In 0x374640 and its neighbours: dust from ground off the road, by the smaller of s and the wheel's spin / 120; spray on wet roads (0x373CA0);
tyre marks (0x373390, 0x37CC00, 0x37C880); leaves (0x373A00) and petals (0x373750) thrown up from ground of kinds 6 and 5.
