# Spec: where a car stands in a race

Changelog
- 2026-12-26: §4: the port's hazard lights in place of WINKER TUNE's.
- 2026-12-23: what reads the time in the air (§6).
- 2026-12-23: §4 corrected and completed: which lamps are lit; the flash counts only while the headlamps are up.
- 2026-12-23: past the end of the table (§3); the flag of a car that goes the wrong way (§5.1).
- 2026-12-23: first version.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). Segments, edges and places across
the road are those of course_line.md. Code: `src/game/race_car.*`.

Compared with the game's own routines together with the rival's driving; see rival_driver.md.

## 1. The order of a frame [C]

1. Every player's controls are made (driving_controls.md §1).
2. For each car in turn: it takes its controls and does its step (0x1712D0), then the block of §2 is made anew (0x171E40), then
   its lamps answer (§4).
3. Cars against cars and walls (0x32AAB0), then the touch flags (§5).

So a driver sees the cars as they were before the last contacts, and the touch flags of those contacts.

## 2. The block at car +0x17B0 (0x171E40) [C]

Zeroed when the car is made (0x173620), which also writes +0xC0. Angles are in degrees unless said otherwise.

| Offset | Content |
|---|---|
| +0x00 … +0x30 | the corners of the car's box at the height of its origin: front and rear on one side, front and rear on the other |
| +0x40, +0x50 | the middles of its front and its rear |
| +0x60, +0x70 | its origin, and how far that came since the last frame |
| +0x80, +0x90 | the way it slides and the way it points, along the ground; the height of both is that of its forward axis |
| +0xA0 | the way of the race: from the centre of its segment to that of the next one in the race, flat, length 1 |
| +0xC0 | how far the front wheels turn |
| +0xC4 | angle between its speed and +0xA0 |
| +0xC8, +0xCC | the angles of +0x80 and +0x90 about the upright axis |
| +0xD0, +0xD4 | how fast it turns: −3 × turning speed ÷ π, degrees in a sixtieth of a second; the same a frame ago |
| +0xD8, +0xDC | slide angle, in radians and in degrees |
| +0xE0 | width of the road at the segment |
| +0xE4, +0xE8 | the car's place across, as a share of the width and in metres from edge a (both never below 0) |
| +0xEC, +0xF0 | the same of the centre |
| +0xF4 | metres past the segment along the centres |
| +0xF8, +0xFC | metres of the race behind it (§3); the same a frame ago |
| +0x100, +0x104 | km/h; the same a frame ago |
| +0x110, +0x114 | the segment, counted through all areas; the same a frame ago |
| +0x118, +0x11C | how far it is from its segment's line to the next one's, up the line, as a share (0x192CD0); a frame ago |

**The share** (0x192CD0): the car is dropped onto the line from edge a to edge b at its segment and at the next one up the line;
the share is how far it is along the way between the two feet.

A car behind the first segment of a line with nothing before it stands at segment −1. The game then reads the points that lie
before the first ones in the file: the last centre for edge a and the last point of edge a for edge b. The port keeps them.

## 3. Metres of the race [C]

When a race is set up (0x1B4A10) the length from the start gate to the goal gate is added up from centre to centre (0x194CC0),
and a table gets the length from the start to every eighth segment, until 40 segments past the goal (object at 0x4CC000: length
+4, table from +8).

Each frame: the table's entry for the segments between start and car, divided by eight, then the rest from centre to centre, then
the share of the present segment, taken away when the race runs down the line. A car that hasn't reached the start has 0: its
segment is before the start's when the race runs up the line, and at or after it when it runs down.

The object is zeroed when a race is set up, so past the table there are zeros: a car that far beyond the goal counts as back at
the start.

## 4. Lamps (in 0x13E430) [C]

Flags at car +0x18F0. Bit 0, the lamps: LIGHT (0x4000) turns them on or off; they are on at the start of a race by night and in weathers
4 and 5. Bit 2, flashing: PASSING (0x100) starts it if it isn't on, and sets a counter (+0x1900) to 32 less what was left in it.
The bits 0x400 and 0x800, which nothing sets that has been traced, turn bits 3 and 4 on and off, and each ends the other.

What is lit is a byte, +0x18F2: 0x1 low beam, 0x2 high beam, 0x4 side lamps, 0x8 tail lamps, 0x10 brake, 0x20 reverse, 0x40 and 0x80 the
winkers. It is made anew each frame:

1. From table 0x3D3EF0:

   | | lamps off | lamps on |
   |---|---|---|
   | night | nothing | 0x0D |
   | day, weather 0 | nothing | 0x0D |
   | day, weathers 1–3 | 0x0C | 0x0D |
   | day, weathers 4, 5 | 0x0D | 0x0D |

2. While flashing, 0x2 is the other way round.
3. If 0x1 or 0x2 is lit, +0x1904 rises by 0.05 a frame up to 1, else it falls to 0. It is how far pop-up headlamps are up, but it counts for
   every car.
4. Below 1, 0x1 and 0x2 are taken out again. At 1, while flashing, the counter falls by one; 0x2 is the other way round only
   while counter / 8 is odd, and at 0 the flash ends: two flashes of 8 frames. Also only at 1, a car with WINKER TUNE
   (record +0x3F = 1) has 0x40 and 0x80 the other way round, so both shine as long as the headlamps do.
5. 0x20 in reverse gear, 0x10 while BRAKE (0x8) is held.

**The port differs here.** Dhyto asked for it (2026-12-26): winkers that shine with the headlamps and never blink look like a fault.
WINKER TUNE does nothing on the road. Every car has hazard lights with a switch of their own instead: bit 0x400 of the controls turns
them on and off (the original's use of that bit isn't ported), and 0x40 and 0x80 are lit for 20 frames and dark for 20, whatever the
other lamps do. They are off at the start of a race, and rivals don't use them.

car_model.md §10 has what each looks like, course.md §9.4 the light on the road. `src/game/car_lamps.*`

## 5. Touch flags (0x32AAB0) [C]

Car +0x18F1, made anew after the contacts of a frame: bit 0 it touched a car, bit 1 a wall or a post (with the blow of the last
of them at +0x18D4), bit 2 it came down after ten frames or more in the air (their number at +0x18D0). The rival's driving reads
bits 0 and 1.

### 5.1 The wrong way (end of 0x171E40) [C]

Bit 5 (0x20) of +0x18F0. A car faster than 4 km/h is turned back when its speed and the way of the race are more than 125° apart,
or more than 90° while the bit is set. Every frame in which that doesn't agree with the bit counts (+0x18DC); at 30 the bit
changes and the count starts anew. Frames that agree don't take from the count. On the courses numbered 19 and 20 (the lots) the
bit stays clear.

## 6. Open

- What reads the blow (+0x18D4); vibration takes the blow from the contacts themselves (driving_controls.md §7). The time in the air is for the sound of landing (race_sound.md §5.5).
