# The parking lots in 3D

Changelog
- 2026-12-26: area 5 is the paddock, and drawn.
- 2026-12-24: first version, drawn in ours. Read from the code and from all 86 files; no picture of the original has been compared yet.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. All [C] unless tagged. Code: `src/formats/parking_lot.*`, `build_lot_scene` in
`src/render/course_scene.cpp`, `src/game/lot_view.*`. The page that shows them is specs/parking.md; page 2 of the front end uses the same scene.

## 1. Which file (0x360CC0)

Archive entries 18,735–18,820, one for each lot of an area at a time of day and in dry or wet weather.

| area | entry | courses (row numbers) |
|---|---|---|
| 0–3 | 18,735 + 20 · area + 10 by night + 5 when the weather isn't 0 + lot | 0: 0, 1 · 1: 2, 3, 4, 10 · 2: 5, 6, 7 · 3: 8, 9, 16 |
| 4 | 18,815 + lot | 11–15 and all others |
| 5 | 18,820, a garage with seven places | the paddock of the race entry (specs/frontend.md §25.7), always by day and in weather 0 |

The weather is a race's, 0 to 5 (specs/race_place.md §4).

## 2. The file

A pack of seven.

| item | content |
|---|---|
| 0 | the model, a file as a gate's (course.md §8.1). View bits 1 and 8; the draw orders used are 0, 1, 50–54 and 102; its pictures are set 0. It has the sky in it |
| 1 | the pictures, TIM2 |
| 2 | sprites: the glow of lamps (course.md §6.2) |
| 3 | animations, a pack of three. Page 9 doesn't play any (request 5, 3 = none); not read further [?] |
| 4 | cameras, 32 bytes each: eye, target, two floats |
| 5 | 64 bytes: the sun's place, colours, and a word at +48: whether the sun is drawn. In five files, area 0's on a dry day |
| 6 | places of the cars, 24 bytes each: where, then the brightness of the ground there, 1 = full (0.75 on a wet day, between 0.14 and 0.7 by night) |

There are six places, in a row along x and 3 m apart; seven cameras in areas 3 to 5.

**The cameras' floats** are 50 and 41.42 (43.2 in area 1): a lens and its film, in millimetres [I]. The game takes atan(first / second) for
the whole angle across (0x365AF8), 50.4° (49.2°). Up is y; the pixels' shape is a race's (course.md §9.2).

## 3. The light (0x3CBED0)

50 addresses of records in the program: 12 · area + 6 by night + weather for areas 0 to 3, 48 for area 4, 49 for area 5. A record has five
lots of 52 bytes:

| offset | content |
|---|---|
| +0x00 | how much of the scenery's brightness the cars reflect, 128 = all (specs/race_camera.md §6) |
| +0x04 | the same for the second picture made beside it; use open [?] |
| +0x08 | 1 [?] |
| +0x0C | the way to the sun, any length |
| +0x18 | the size of the sun's picture, wide and high; +0x20 the same in what cars reflect |
| +0x28 | ambient, sunlight, and light straight down: 0xRRGGBB, **255** = full, where a course's record has 128 |

and after them, for all five: +0x104 the exponent of the highlights and +0x108 their strength, as a course's record has them; three sets of
fog of 20 bytes, laid out as a course's (course.md §9.3): +0x10C the picture (seen for 300 m, in area 2 mostly 150), +0x120 what cars reflect, +0x134 the shadows.

## 4. The picture (0x360A50, 0x365920, 0x365610)

1. What the cars reflect: the meshes with view bit 8, seen from the place that is looked at (specs/race_camera.md §6, the car being the
   place).
2. The meshes with view bit 1 up to draw order 49, the shadows, the meshes from 50 on with the lamps' glows.
3. The cars. They face +z, stand on their wheels as at the dealers (formats/car_model.md §10, camber and toe included) and are lit as on a
   road as bright as their place.
4. The sun, if its word is set: picture 0, drawn as a course's (course.md §9.8) without the glow and the light in the lens.

**Lamps.** The low beams are on by night and in every weather but 0, the side lamps in weathers 3 to 5, all others off, and at full level at
once. The cars are built with a lit number plate at any time of day (0x3661AC).

**The camera** goes to another place in 10 frames (0x3CC440), evenly, eye and target each on a straight line. To the first place of another
lot it jumps.

## 5. Open

- Rain and snow (object at +0x68, table 0x3CCEA0) and the thunder in weather 4 (0x366500: lightning after 8 to 999 frames; the sound 16 at a
  level of 65 to 96, after another 10 to 59). Ours has no rain anywhere yet.
- The shadows: ours draws the soft one of the car's file, as in a race. [I]
- The lamps that light the cars: up to three glows within 30 m are handed to each car (0x360DB0). What they do there is open on the road as well. [?]
- Two factors of the cars' state, +0x30C and +0x310: 0.5 and 0.9 on fine days, else 0.7 and 1.0. On the road the same. [?]
- The animations.
