# Spec: what a race is seen from, and where the car's pieces stand

Changelog
- 2026-12-26: §1: BACK VIEW, traced.
- 2026-12-24: §4: the two shadows of a car, traced; they no longer go out in the air.
- 2026-12-23: §5: the light of another car's headlights.
- 2026-12-23: §7: the driver's mirror.
- 2026-12-23: §6: what the player's car reflects.
- 2026-12-23: §2 corrected: the search for the segment beside the eye goes ten each way, one by one.
- 2026-12-23: first version: the two cameras of VIEW CONFIG (§1–§3), the wheels (§4) and the light on the cars (§5).

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). Metres, y up; a car's own axes are x
forward, y up, z across. Code: `src/game/race_camera.*`, `src/game/car_run.cpp`. Compared by eye with the GS dump of a night start
on row 1 (EVO IV, behind view, …20261221154317): road, signs and car stand at the same places of the picture.

## 1. Which camera [C]

0x132BE0 runs the camera of the kind in use, 0x131EF0 sets the kind from VIEW CONFIG's VIEW (frontend.md §6.2): 0 the driver's
(0x1394B0, each frame 0x1392B0), 1 the one behind (0x139000, 0x138F70). VIEW CHANGE goes from one to the other (0x131FA0). The view
point is copied from the configuration (+0x29, 0x133494). Both are 55° wide (half of it has the complement 62.5°).

The car's length, height and width come from the car database, +0x2CC on (formats/car_db.md).

BACK VIEW (controls' bit 0x80, held; 0x132F60): with the press the kind in use is remembered and the driver's camera set. Every frame
the driver's camera runs as always, then its target goes to the other side of the eye: straight back, up stays up. The view has no
mirror for that time (its flag +0xC, which the mirror's frame asks too, 0x1F8DC0), but for all else it is the driver's: his dials
show and his own car isn't drawn (0x156400). Letting go sets the remembered kind again, from its beginning.

What VIEW CHANGE does while BACK VIEW is held is not traced (ours: nothing). Replays and the views of two players aren't either. [?]

## 2. From behind [C]

- It stands by the mean of the four wheel mounts, at a distance D = 4.5 + length / 2.
- The angle of the view point is 6, 9, 12, 17 or 22° (table 0x3D3120). The eye is at (−D cos, height / 2 + D sin, 0) from there.
- The part (0.75, 1.8, 0) of that turns with the car at once. The rest turns with a smoothed turn of the car, which goes 0.07 of the
  way each frame.
- It looks at a point 1.3 above the wheel mounts' mean; the picture's up is the world's.
- 0x137C00 keeps the eye over the road. It looks for the segment of the driving line beside the eye (the last one, then one ahead of it,
  one back, two ahead and so on, up to ten each way). From each edge a slope rises 0.5 m to the middle; an eye below it or outside goes in by 0.85 and up by 0.15 of what it is
  over. The whole counts by a value that goes 1/16 of the way to 1 − clamp((km/h − 8) / 240) each frame. On row 8 it is left out.

## 3. The driver's [C]

- The eye is at (−length / 10, height / 2, 0), looking at (length / 2, height / 2, 0), both in the car's axes; up is the car's.
- The driver looks to the side the car turns to: the angle between the car and its smoothed turn (0.05 of the way each frame), as
  (1 − cos) × 2 with its sign, mean of the last 30 frames.
- The player's own car isn't drawn, when one player has the whole screen (0x13C1E8).

## 4. The car's pieces [C]

0x13AF20 places a car's pieces, 0x13BDE0 one wheel.

- The body has the car's frame, whose origin lies between the hubs. The model's own origin is lower: its wheel locators
  (formats/car_model.md §9a) are where the hubs are. [C: 0x362450 does the same at the dealers, and the dumps agree with it]
- A wheel, in the car's axes, from the first turn to the last: about its axle by the wheel's angle, its camber, about y by its toe and
  for the front wheels the mean steering angle (car +0x14C), and for the front wheels 6° about the axle's direction, their castor. Its
  middle is the hub of the car's figures (+0x370, not the foot at +0x380) raised by the spring's travel.
- A wheel that turns faster than 15.7 rad/s is marked, probably for a blurred picture. Not drawn. [?]
- Brakes hotter than 780° glow, full at 800°. Not drawn. [C for the numbers]
- Ours: the calipers follow their wheels without its turning [I].

**The shadows (0x1839B0, 0x1812A0) [C].** A car has two models for them in its shared entry (formats/car_model.md §4): part 0, a soft
sheet, and part 1, a shell of the car's shape. Both are pressed flat on the road and drawn black over it, tested against the depth but
leaving none:

- The plane goes through the mean of the four places of the road below the wheels, 0.01 m above it. Its direction is the mean of two
  triangles that those places make. The places are looked for below the wheels wherever those are, so the shadows are there in the air too.
- Every point of the model, in the car's axes, goes along one way until it meets the plane. For part 0 that is straight down. For part 1
  it is the sun's light's own way + straight down, made 1 long, so the sun's shadow is shorter than a true one.
- Part 1 is drawn by day in any weather. At night there is one instead for each of up to three lights of the course within 18 m, the
  light's strength (18 − distance) / 18. Which lights those are is open, and they are not drawn [?] (0x189070).
- Strength = 0.587 R + 0.114 G + 0.29 B of the light on the road under the car (the weights stand like that in the code), but at least
  0.5 and at most 0.9 on a fine day, 0.7 and 1.0 at night or in other weather. The alpha of a vertex is its byte × strength / 256. The
  night dump has 70 of 128 for the byte 200, which is 0.7 [C].

Ours leaves a hundredth of the model's height standing, so that no two layers lie in one plane [I]. Code: `shadow_places()`,
`shadow_strength()` in `src/game/car_lamps.*`. By GRAPHICS' SHADOWS the car's own shape is drawn instead (dev/RENDER3D.md).

## 5. The light [C]

0x13C3F0 fills a car's light from the course's (formats/course.md §9), 0x1861D0 uses it. *Road* is the mean of the road's colours under
the four wheels.

| Light | By day | At night (race row +7 is 1) |
|---|---|---|
| all around | the ambient colour | the same |
| from the sun | (road − ambient, not below 0) × sun colour | the same |
| from above | sky colour × road | sky colour |
| the other car's headlights | none | below |

**The other car's headlights (0x13B0FC) [C].** Only at night, from the car whose light is the strongest here. With d the way from its origin
to this car's, made 1 long, and c = d · its forward, above 0: c³ ÷ max(1, metres ÷ 5) × L, × 1.2 with the high beam, 0 with neither beam. L is
0.7, 0.8, 0.9 or 1 by its LIGHT part (record +0x3D). The colour is (1, 0.86, 0.76) without the part, else by the light's colour (+0x3E):
(0.78, 0.74, 0.54), (0.51, 0.59, 0.66), white. It shines along d.

Not traced, and left out: fog on cars. At night the game also looks for the three nearest of a list of lights within 18 m of a car (0x189070);
what they do is open. [?]

## 6. What the car reflects [C unless tagged]

Each frame the game draws the surroundings into a picture of 128×128 and uses it where the garage has its studio picture
(formats/car_model.md §9f; dev/RENDER3D.md). Read from the code and checked against the numbers of the night dump.

**The view (0x156900; `reflection_at`).** The eye is the car's origin raised by 0.5. It looks at the main camera's eye lowered by 1.57, with the main
camera's up. Both half angles have a tangent of 2. The picture is a mirror's: its right is the main camera's right, so the sense of every
triangle on it is reversed, and one-sided materials still show their front. It agrees with the dump within 0.0002. It is the same for
both cameras of §1.

**What is in it.** The sky's meshes with view bit 8 (fog set 6), then, for each visible group, all its meshes with view bit 8 in draw
order and its sprites with flag bit 8 (fog set 4). No far scenery and no spectators; also the gates and corner signs.
The game chooses the visible groups once for all views; ours chooses them for this view by itself. [I]

**The light in it.** With the fields of the course's light record (formats/course.md §9):

1. The picture is multiplied by +0x40 / 128.
2. The studio's dome (item 0) is drawn over it in the main camera's axes, adding for each of §5's lights: its colour × +0x48 ×
   max(0, r · l)^p, only where n · l > 0. n is the dome's normal, r the view direction reflected about it.
3. p is a power of two from the exponent e in +0x4C: 2^k with the smallest k for which 2^(k+2) − 2 ≥ e. 7 gives 4, 64 gives 32.

A second picture, multiplied by +0x44 / 128 instead, is made beside it; its use is open. [?]

The dome isn't a sphere. At a place of the picture (x to the right, y down, 1 at the edge, ρ the distance from the middle) its normal is
(x, y, 1.0914 − 1.0794 ρ) made 1 long, z towards the viewer; this fits the mesh within about 0.002. Ours works the highlights out per pixel
with it instead of drawing the mesh. In the dump's row they come out 0.23 of 255 off (root mean square).

**On the car** it is the environment pass of the garage, unchanged. Ours makes the picture only while the car is seen (view 1).

Every car has the same pass and there is one such picture, so ours gives the rival's car the player's. [I]

## 7. The mirror [C unless tagged]

Read from the code; no capture of the driver's view with the mirror has been compared. [?]

**When (0x132BE0, 0x156CB0).** In the driver's view, with one player on the whole screen and GAME CONFIG's BACK MIRROR on.

**The view (0x156900, 0x156500).** The main camera's eye and up, looking the opposite way. The picture is a mirror's: its right is the
main camera's right, and one-sided materials still show their front. It is 256×64 pixels. The distance from the eye to the picture, in
pixels, is the main camera's × 256 / 640 / 2: 122.9, so it sees 92.3° across. The pixels' shape is the main picture's (0x163940), which
makes it 31.8° high.

**What is in it.** For each group, the meshes with view bit 2 in draw order and the sprites with flag bit 2, with fog set 7. No sky and
no far scenery: behind everything is that set's clear colour. What the view can't see is left out by the view itself (table 0x3B2CE0).
Other cars are in it (0x13BB54); the player's isn't (§3). The gates and corner signs are too; ours has no signs yet (course.md §9.7). The headlights' light on the
road isn't drawn in it by ours. [I]

**On the screen (0x18FB20, 0x162A80).** Drawn unchanged, pixel for pixel, at (192, 72), over the course and under the meters, whose group
30 is its frame (race_hud.md §2). The sun's sprite is not drawn while its middle lies on it (course.md §9.8). Ours has as many pixels as the
window has there.
