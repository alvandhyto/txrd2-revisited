# Spec: how a rival drives

Changelog
- 2026-12-23: first version.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). The car's figures "+0x17B0 block"
are those of race_place.md, a rival's file that of formats/rival_course.md, "segment" and "edge" those of course_line.md. Code:
`src/game/rival_driver.*`.

**Compared** with the game's own routines in the interpreter of physics.md: one or two rivals on each of the 58 pairs of road and
driving line on the disc, both ways, random cars, tyres, weathers, gates, habits, paces and kinds of race, put anywhere on the
course at any speed, and whole races from the grid. In 470,000 frames and 163 km, all 108 million values of the driver, its
controls, the block of race_place.md and the car were the same.

## 1. The way through a frame [C]

A rival fills the same record as a pad (driving_controls.md §1), once a frame before its car's step. The byte at +0x1510 of its
input object says how:

| Value | When | Routine |
|---|---|---|
| 5 | before the start | 0x1C4EE0 (§9) |
| 6 | the race | 0x1C42E0 |
| 8 | after the goal | 0x1C3CD0 (§10) |

In the race and after it the record's device is 2, so its steering goes straight to the wheels (driving_controls.md §4). The record
is stored as a byte a value like a player's, so it isn't finer than that. The driver keeps its own finer values of the last frame.

In the race, in this order: getting free (§8); otherwise the driving of §2 to §7, or without a file for the course only this: aim
at the centre four segments on, steer 0.4 × angle ÷ reach (§3), full throttle up to 50 km/h and none beyond. Then:

- PASSING at most once in 60 frames.
- Until it has touched something in its present section (and unless it backs away): closer than 3 m to an edge, steering
  towards that edge counts only by the metres beyond 2, and not at all below 2 m.
- The brake bit when the car's own brake is over 0.5. Everything is held in its range.

**Half throttle** below means the throttle at which the engine neither pulls nor brakes: b ÷ (1 + b), with b the engine's
braking.

## 2. What it knows of the race [C]

| In the race's settings | Content |
|---|---|
| +0xD80 | number of cars; the other car counts only when it is 2 |
| +0xED0 | kind of race; kind 4 matters in §6 |
| +0xEF0 | the rival's number; 69 has its line from the start (§3) |
| +0xEF4 | its habits (§7) |
| +0xEFC | its pace |
| +0xF38 | no help (§7) |

**The section** it is in is looked for from the last one on (0x1C8330). Bends of kind 1 and 2 change places when the race runs down
the line. A new section makes it forget having touched something and having drifted.

**The other car** (0x1C70B0). *Gap* is how many metres of the race the rival is ahead; −5 while it hasn't passed the start. Between
start and goal: the other car *flashes at it* when it is flashing and the rival is in its light, and it is *in the rival's light*
or not. In the light (0x1C73A0): up to 50 m ahead of the other's front, and at an angle to its direction of less than the arc
tangent of 2.5 × (1 + distance ÷ 25) over the distance. The rival is *close ahead* or *close behind* below 7.5 m, *ahead* or
*behind* below 20 m if the one behind is the faster one, otherwise neither. At night it doesn't count itself ahead of a car
without lamps.

## 3. Where it aims [C]

**The line** (0x1C74E0): through the file's points, at least 2 m from each edge, a point every two segments. It aims
0.6 s ahead at its speed, 30 km/h at least, with 5 m to a point.

**Before it has its line** (0x1C7850) it aims parallel to the road two segments on in a straight, and at the centre three segments on
in a bend. A rival starts that way. When its first section ends it begins to look for the line; it has it as soon as it is less than half
a metre from it, or has touched something. Number 69 has it from the start.

The point it aims at moves by at most 1.2 × what the car does in a frame, until it has touched something in this section.

**Steering** = gain × angle ÷ reach (reach: +0xC0 of the block). The angle (0x1C6F70) is that from the way the car *slides* to the
point, less what the car will have turned in a fifth of the time it takes to get there, counting how its turning grows. The gain is 0.4
before it has its line and while the front wheels don't slide sideways; otherwise it grows by 0.1 a frame while their mean sideways slip
is at most 0.3 and falls by 0.1 beyond, within 0.1 and 2.

## 4. How fast [C]

**The factor** on the file's speeds (0x1C5F10): the root of (mean of the four wheels' grip × ground grip × the car's grip factor),
÷ the point's third figure, × (0.6 + 0.4 × steadiness ÷ the file's). Steadiness is mass × the sum of the wheels' distances from the
centre of mass ÷ the inertia about the upright axis.

Then × the rival's pace if that is over 0.01; a pace below 1 counts as 1 when it is more than 15 m behind. Then × 0.85 when it is
at most 1 m ahead, otherwise × 0.8. Further × 0.85 less than 30 m behind, × 0.9 while it dodges (§6), and × 0.9 on course row 11 in
direction B in section 94.

**Pedals** (0x1C0CA0). The speed it wants is the mean of five points around the car, blended with that a segment pair on, 10 km/h at
least. When it isn't near the end of a straight or past the middle of a bend, and steers less than 0.1, it looks at the next section's
beginning:

- The speed there is 0.9 × the file's; 10 km/h more if it is going to drift; otherwise, before a bend, × (0.7 + 0.3 × (radius − 30) ÷ 30),
  the bracket within 0 and 1.
- The frames until it is there against those it needs to slow down, with 1.5 × the grip of its brakes ÷ its mass. If it is time: brake
  0.5, then a sixth more each frame while it slows down too little (more than 20 m away), or a tap of 0.2 (closer).
- If it isn't time it goes as fast as it can; closer than 20 m and already too fast, half throttle.

Otherwise it holds the wanted speed: more than 1 km/h too fast, throttle down and brake up by 0.1 a frame; below, brake down by 0.1 and
throttle up by 0.1, half throttle from 95 % on.

## 5. Drifting (0x1C9180, 0x1C03A0) [C]

It wants to when the bend it is in, or the next one when it is on a straight, has a radius of 50 m or less; never without its line, with
the habit 0x8, with the other car close, or more than 10 m behind. Less than 5 m ahead only with the habit 0x20.

It throws the car in when it is over 1.1 × the speed it wants (0.9 × once drifting) in a bend it already steers into: steering × 3, no
throttle, full brake; and once the outer wheels carry more than twice the load of the inner ones (1.5 × once drifting), or it slides by more
than 10°, full lock and hand brake. It ends when it is slow enough or slides less than 1°, once for each section.

Without a drift, a front-driven car, or a 4WD with more than 60 % at the front, pulls the hand brake when it is at half throttle or less and
turns by more than 0.2° a frame the way it steers (0x1C0750).

## 6. The other car and the walls [C]

**Passing** (0x1C60A0). When the other car is 1 to 10 m ahead, and then until the gap is over 5 m or under −10 m and 30 frames have gone by, it
looks whether its way (the lines from its two front corners and its middle, 0x1C6900) meets the other car's box, when it is 3 m behind or more. After 30
frames of that it goes for a side: the one it is on when less than 6.5 m apart, the inside of the bend the other car is in,
or on a straight the side with more room. It aims at the middle of the room there. With 1 m of room or less, or no free way, it
keeps the side for 30 frames while there is half a metre, then changes to the other if that has room. The test for a free
way always takes the point on edge b's side, also when it is on edge a's; the port copies that.

**Walls** (0x1C83D0). Unless the other car is near (within 5 m ahead or behind it; a drifting rival looks anyway), or in a race of kind 4:
it follows the way it slides for one second from its two front corners. If one meets an edge of the road, the steering gets
±0.01 more every frame until none does. Over 0.2 to one side it pulls the hand brake and lifts; the other side has no such limit.

**Within 45° of the road** in a bend, before it has touched anything, it steers at most 0.05 out of the bend, and doesn't brake unless
it drifts.

**With both rear wheels in the air** it doesn't steer.

**Special places** (0x1C59F0 and the end of 0x1C1DE0): no brake on row 14 in direction B past area 2 segment 170, nor on row 17 in direction B
past area 0 segment 520; on row 11 half throttle over 150 km/h from 15 segments before to 5 after area 3 segment 128 and area 2 segment 190.

## 7. Habits and help (0x1C15D0) [C]

Only player 2's rival has habits; the bits of +0xEF4:

| Bit | What it does |
|---|---|
| 0x2, 0x4 | before the start (§9) |
| 0x8 | never drifts |
| 0x20 | drifts also when it is just ahead |
| 0x40, 0x80, 0x100, 0x200 | for 60 frames after being flashed at: throttle × 1.5; full throttle and engine × 1.2; × 0.9; × 0.5 |
| 0x4000 | weaves for 60 frames after being flashed at, on a straight |
| 0x400, 0x800 | more than 10 m behind with the other car in its light, it flashes: three times, or for ever |
| 0x1000 | throttle × 0.8 for one to five seconds after falling 2 m behind |
| 0x2000 | engine and tyres × 1.2 while behind (1.05 without help) |
| 0x8000 | weaves on a straight when it is more than 10 m ahead |
| 0x10000 | with the other car close, moves over to where that is, on a straight |
| 0x20000 | at night: lamps off more than 10 m behind, on again when 2 m ahead |

What stands in for chance is a digit of its speed: (tenths of km/h, last digit, halved, + 1) seconds. With 0x20000 it presses LIGHT whenever
its lamps aren't as wanted.

**Help.** More than 70 m behind, until 50 m, engine and tyres × 1.3, unless +0xF38 is set. While it is passing, engine × 1.1. The engine's
factor stays within 1 and 1.3. The tyres' starts from the pace × 1.176 when the pace is 1 or more, otherwise 1.176, and stays within 0.8 and
1.3 × the same.

## 8. Getting free (0x1C3990) [C]

A frame in which it touches something below 10 km/h counts 10, any other takes 1 away. At 51 it is stuck: on the car, or at the edge it is
nearer to. It backs away, steering to turn along the road, until it is within 20° of the race's way, over the middle, or 61
frames have gone by; then it brakes until it is below 5 km/h.

## 9. Before the start (0x1C4EE0) [C]

By habit: 0x2, full throttle to 90 % of the highest revs, then none until they have fallen to 70, 60 or 50 % (which one, by the revs'
remainder by six); 0x4, it holds them between 88 and 90 %; otherwise nothing for 151 frames, then full throttle. The record's device is 0
here.

## 10. After the goal (0x1C3CD0) [C]

Full brake and hand brake; it steers at the centre five segments on (the course's first segment on row 8) by 0.4 × angle ÷ reach, less and
less from 60 km/h down to 10.

## 11. Open

- The automatic driving of a car by flags +0x18F4 (0x1C4790, called at 0x1BC308). [?]
- Two figures the driver makes and nothing reads (0x1C0930, state +0x98) aren't ported.
