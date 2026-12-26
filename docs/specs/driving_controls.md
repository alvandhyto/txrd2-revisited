# Spec: from the pad to steering and pedals

Changelog
- 2026-12-26: §7, vibration.
- 2026-12-26: the port's hazard lights, bit 0x400 (§6).
- 2026-12-23: §5: a player's car after the end. The keyboard is §6.
- 2026-12-23: the brake key reverses on its second tap (§6).
- 2026-12-23: the direct way to the wheels (§4) is written and compared, rivals use it; what LIGHT and PASSING do, and the rivals' controls, moved to
  race_place.md and rival_driver.md.
- 2026-12-22: first version.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). Logical buttons are those of
input.md §1, the button map and the two switches those of frontend.md §6.10. Code: `src/game/driving_controls.*`, and
`Car::turn_to` and `Car::press_reverse` (`src/physics/car_wheels.cpp`).

Compared with the game's own routines in the interpreter of specs/physics.md, from the pad's raw bytes to the car: 260 cars
driven for 240,000 frames with random buttons, sticks, pressures, button maps and switches, automatic and manual. All 1.2
million values of the controls and all 182 million of the cars were the same.

## 1. The way through a frame [C]

Each player has an input object. Once a frame (0x1BC3F0) it reads its device (0x1BE720), makes a *record* of what the player
asks (0x1BBE20) and leaves it at the pointer 0x4CCA70 + 4 × player. The car takes the record in 0x1712D0 (→ 0x1713B0), right
before its step. Rivals and replays fill the same record in other ways (0x1C3CD0, 0x1C42E0, 0x1C4EE0; 0x1BA680).

The record, 0x14 bytes, cleared by 0x1BE500:

| Offset | Content |
|---|---|
| +0x00, +0x04 | f32 throttle, brake, 0 to 1 |
| +0x08 | f32 steering, −1 (left) to 1 |
| +0x0C | f32 hand brake, 0 to 1 |
| +0x10 | u16 bits (§3) |
| +0x12 | u8 device: 0 pad, 1 steering wheel, 2 a rival; 2 is treated as 1 |

## 2. How far a button is pressed [C]

**The driver** (0x14BFB0) keeps a figure from 0 to 255 for every logical button. A button with a pressure byte gives that byte
when the pad reports pressure, otherwise 0 or 255; Select, Start, L3 and R3 always 0 or 255. Each stick axis *v* serves two
logical buttons: 2 × (127.5 − v) below 127 for left or up, 2 × (v − 127.5) from 128 on for right or down, cut to whole
numbers. The figure ÷ 255 is the button's value.

**A function's value** (0x22CB90) is the largest among the buttons that the map leads to it.

**Its travel** (0x1BFD60; numbers at 0x3D6B70): nothing below the first figure, half at the second, all from the third on, in
straight lines between them.

| Function (logical button) | Nothing | Half | All |
|---|---|---|---|
| accelerate (8) | 0.1 | 0.2 | 0.3 |
| brake (9) | 0.1 | 0.5 | 0.9 |
| hand brake (13) | 0.1 | 0.4 | 0.7 |
| left, right on the d-pad (4, 5) | 0.2 | 0.6 | 0.965 |
| left stick left, right (20, 21) | 0.3 | 0.65 | 0.95 |
| right stick up, down (18, 19) | 0.3 | 0.65 | 0.85 |

## 3. The record from the pad (0x1BE8D0) [C]

- **Steering** = larger of d-pad right and stick right − larger of d-pad left and stick left, held within ±1.
- **Throttle** and **brake** = their functions; with "accelerate with the right analog stick" on, the larger of that and the
  right stick up (throttle) or down (brake). **Hand brake** = its function.
- **Smoothing** (0x22A4C0): the throttle is then the mean of its last 15 frames and the brake of its last 4. Steering and hand
  brake aren't smoothed (a mean of one). The weights at 0x3C76C0 are all 1.
- **D/A SETUP off**: throttle, brake and hand brake are 1 when their bit is set and 0 otherwise, so without smoothing.
- **Standing still**: a counter, 60 at the start and at most 60, grows by one each frame in which the car is held on the start
  line, or in which neither the throttle nor BACK is pressed and the car makes less than 3 km/h; otherwise it returns to
  nothing. At 60 the brake is pressed all the way.

The bits; "pressed" is the first frame of a press, "held" every frame of it:

| Bit | Set by |
|---|---|
| 0x1, 0x2 | SHIFT UP (logical 11), SHIFT DOWN (10) pressed |
| 0x2000 | either of the two held |
| 0x4, 0x8, 0x8000 | throttle, brake, hand brake above nothing, before smoothing |
| 0x10, 0x20 | steering left, right |
| 0x40 | VIEW CHANGE (6), 0x1000: Start (1), both once the press has lasted four frames in a row (0x1BE720) |
| 0x80 | BACK VIEW (15) held |
| 0x100 | PASSING (12) held |
| 0x200 | BACK (7) held: the reverse pedal |
| 0x4000 | LIGHT (14) pressed |

**One byte a value.** Before the car gets the record it is packed into seven bytes, as replays keep it, and unpacked (0x1BBE20,
0x1BE200): the bits without 0x803C; throttle, brake and hand brake × 255; steering as 128 + 255 × half of it; the device. All
cut to whole numbers. Coming back, the pedals are ÷ 255, and steering is 2 × (byte − 128, or − 127 from 129 on) ÷ 255, held
within ±1. The left-out bits are set again from the values. This happens in every race, recorded or not.

## 4. The car takes it (0x1713B0) [C]

- **Steering with a pad** (0x167550). The car's steering value moves towards the record's by at most a rate × 1/60 s. The rate is
  1 / (0.75 × turn time / 6), or 1 / (0.75 × return time / 6) with the car database's figures +0x268 and +0x26C (car_db.md §2c;
  physics.md §6): 1.5 and 3.5 a second on the cars looked at. The return rate is the one used when the wheels' angle minus the
  car's slide angle has the sign that the new movement takes away. It also marks the car as steered by a pad, which narrows the
  steering with speed (physics.md §5.2).
- **Pedals and hand brake** are taken as they are.
- **Reverse pedal** (0x167430): with bit 0x200 it grows by 1 / (database +0x22C) a second, 100 on the cars looked at, so it is
  down at once; without it, 0.
- **Gears.** An automatic takes bit 0x2000 as its clutch being held. A manual takes bit 0x1 (up), or else 0x2 (down).
- **Steering with a wheel**, and a rival's (0x167250), is direct: sin(value × widest angle) ÷ sin(widest angle), without narrowing.

## 5. After the end [C]

When a race ends, by the goal or by RETIRE, the player's input object is given a driver too (0x1BC6C0 sets bit 0x4, vibration
stops). From then on its record is that of a rival after the goal (rival_driver.md §10): full brake and hand brake, steering along the road.
So nothing the player presses counts.

## 6. The keyboard (the port's own)

The original has none. A key does what its function's button on the pad does when pressed all the way: throttle, brake and hand
brake at 255, left and right as the d-pad's, so everything from §2's travel on is the original's, smoothing and steering rates
too. Keys keep their function whatever the pad's button map says. A key and a button of the same function count as one, the
stronger wins. L2 and R2 follow a modern gamepad's triggers.

The brake key is also the reverse pedal, on the second tap. A press that starts while the car stands (under 1 m/s, where reverse goes
in), or within 20 frames of the press before, asks for reverse for as long as the key is held: it brakes until the car stands, then
it is BACK instead. In reverse gear it is BACK at once. Every other press brakes, however long it is held. The pad's buttons don't do this.

**Hazard lights** are the port's own too (race_place.md §4): bit 0x400 in the first frame of a press of SELECT (logical 0, which the
original doesn't use while driving and BUTTON CONFIG can't move), of the key H, or of the touch screen's button. Being in the record it
goes over the network like the rest.

## 7. Vibration (0x1BB720) [C unless tagged]

Only while the player drives: not before the start, in a pause or after the end, and only with VIBRATION on (frontend.md §6.2). Player 1 is looked after
in every even frame of the race, player 2 in every odd one. What is found then is given to the pad the next time, two frames later (0x1BE580).

Only the large motor turns, at 0 to 255; the small one is never used. Its strength is that of the first of these that applies:

1. **Landing** (touch flag bit 2, race_place.md §5): 127 after 10 to 19 frames in the air, 255 after more.
2. **A hit** (bits 0 and 1): 0.4 × the blow in N s, at most 255. Of several contacts in the frame the oldest that has a blow counts; without one it is 0.
3. **Rough ground**, while a wheel is on the ground: 178.5 × roughness × (speed in km/h, at most 100) / 100, at most 178.5. Roughness is 0.7 on
   ground of kinds 3 and 7, 1.5 on 4, 0.6 on 8, that of the last wheel that has one. Above 100 km/h it is times 1 − 0.4 × (speed − 100) / 20, the speed at
   most 120. When its whole part is odd, or it isn't above 8, there is none: so it comes and goes as the speed changes.
4. Else nothing. The figure the steering leaves at car +0xC2C (0x166A60, 0x166920) is fourth, for steering wheels only.

A steering wheel is given the others too, in turn. [I]

**Ours** (`src/game/pad_shaking.*`, `PadInput::shake`): the strength goes to the first gamepad's low motor as it is. It doesn't shake while
the keyboard is in use.

## 8. Open

- The controls of a car that drives by itself (0x1C4790).
- Bits 0x400 and 0x800, which no pad sets in the original (race_place.md §4).
