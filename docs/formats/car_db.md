# Car database (archive entry 2,870)

Changelog
- 2026-12-23: §2b, +0xC8 and +0xC9, the meters' dials.
- 2026-12-23: +0x2CC to +0x2D4, the size in mm.
- 2026-12-22: §2c, everything the car on the road takes; the tyres' values in §2a.
- 2026-12-22: +0x2E0 and +0x2E4; the ready-made cars (§4) and the parts' prices (§5), entries 3,101 and 3,134.
- 2026-12-22: +0x174…+0x1A0 the gear ratios, +0x20…+0x28 the size, +0x23C the drag.
- 2026-12-22: +0x2F0, the dress-up parts the car can take.
- 2026-12-12: the dealer colour table (§2b).
- 2026-12-12: displacement, power, torque, aspiration and drive layout (checked against the real game's dealer).
- 2026-12-11: wheelbase, tracks and the two wheel blocks (§2, §2a).
- 2026-12-08: first version: record size and count, the fields the dealer needs (name, maker, price), how the game
  finds a record, and the companion entry 2,869.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`).

## 1. Where it comes from [C]

At start-up 0x186740 loads archive entry **2,870** (pointer kept at *(0x3FAF08) + 0xC) and entry 2,869 (+0x8).
0x186610(id) returns the record of car `id`: base + id × **7,168**. Entry 2,870 is 1,892,352 bytes: **264
records** of 7,168 bytes, no header.

Car ids follow the text bank: id `n` is named by string **22 + n** (0x31B120) and its model code by string
**322 + n** (0x31B110, e.g. 323 "K100P"). Ids 0–189 are production cars (22 "GARAIYA" … 211 "Alfa Crosswagon"),
190–218 tuner and special cars ("RIDOX SUPRA" …), 219 on rival cars ("RIVAL CAR nnn"). [C for the strings; I
for the grouping]

## 2. Record fields [C unless tagged]

Wheelbase and tracks match the real cars (Garaiya 2,370 mm, Midget II 1,840 mm) and the wheel positions in the
car models (car_model.md §9a).

| Offset | Type | Field |
|---|---|---|
| 0x00 | char[8] | short internal name, space-padded ("GARAIYA ", "MIDGET  ", "RX7_SA  ") |
| 0x288 | u16 | **displacement**, cc (1,998; 659) — matches the dealer's spec row (real-game screenshots) |
| 0x28C, 0x290 | f32 | **power** in PS and its rpm (204 / 7,200; 31 / 4,900) |
| 0x294, 0x298 | f32 | **torque** in kg·m and its rpm (21.0 / 5,200; 5.1 / 3,200) |
| 0x2C5 | u8 | **aspiration**: 0 NA, 1 turbo (172 of 264 cars), 2 and 3 rare [?: supercharger, twin] |
| 0x2F0 | u32 | **dress-up parts it can take**: a clear bit forbids one (0x31C160, specs/parts.md §5) |
| 0x2F6 | u8 | **drive layout**: 0 FF, 1 FR, 2 MR, 3 RR, 4 4WD — the order of strings 841–845 (GARAIYA MR, MIDGET II FR, MIRA FF) |
| 0x2C8 | u16 | weight in kg (930 for the GARAIYA, 570 for the MIDGET II) [C: 0x31D8E0] |
| 0x30 | f32 | centre of gravity, metres along the car from the middle of the wheelbase [I]; splits some parts' weight over the axles (parts.md §6) |
| 0x170 | u8 | number of gears [C as used, parts.md §6] |
| 0x174 | f32 | final gear ratio [C: 0x2E7580] |
| 0x180 | f32 | reverse gear's ratio, negative [I: by its value] |
| 0x184 | f32[6] | ratios of gears 1–6, 0 past the last [C] |
| 0x1A0 | f32 | the other end of a continuously variable gearbox (cars 8, 37, 102), else 0 [C as used, frontend.md §19.4] |
| 0x20, 0x24, 0x28 | f32 | the car's length [I], height and width in metres: height × width is the area of its drag (parts.md §6.2) |
| 0x23C | f32 | drag coefficient, 0.29 on the GARAIYA (parts.md §6.2) |
| 0x214 | f32 | weight of the body without its wheels, kg [C] |
| 0x2C4 | u8 | cylinder layout: scales the engine parts' weight [I for the meaning] |
| 0x2E8 | u8 | set: a BOLT ON TURBO gives 30 % instead of 25 % [C] |
| 0x2EC | u8 | set: the car has a stock wing, which a GT WING replaces [I: 3 kg less] |
| 0x310 | 11 × 0xCC | **the engine at tuning levels 0–10** (§2b) |
| 0x2DC | u32 | **base price in CP** (the GARAIYA 9,480, the MIDGET II 599, the NSX TYPE R 11,957) |
| 0x2E0 | i32 | the state its records get (+0xC4): 0 NORMAL, 1 REALITY, 2 SPECIAL, 3 RIVAL; a car of state 2 is sold once (frontend.md §12.3) |
| 0x2E4 | i32 | of a state-2 car: not 0 when it is sold from the second stock set |
| 0x2F5 | u8 | **maker**: a string id 0–21 ("ASL", "Daihatsu", "Honda" …); 0x31B0F0 |
| 0x218 | f32 | **wheelbase**, metres (GARAIYA 2.375, MIDGET II 1.84) |
| 0x21C, 0x220 | f32 | **front and rear track**, metres (1.52 / 1.53; 1.135 / 1.10) |
| 0x224, 0x228 | f32 | added to each **half-track** when the car wears its FULL AERO body (0x362450): 0.05 / 0.05 on the SUPRA RZ, 0.06 on car 69, 0 on cars without an aero body [C] |
| 0xBD4, 0x1360 | 0x5C bytes each | **front and rear wheel** (§2a) |
| 0x2F8 | char[…] | full name in ASCII ("GARAIYA", "IMPREZA STi …"), then the short name again |

The rest (the repeated 92-byte blocks from 0xC20, …) is open [?].

## 2b. Engines (record +0x310, 11 blocks of 0xCC bytes) [C: parts.md §6]

One block per engine level 0 (stock) to 10. +0x14 f32 the rev limit; +0x18 f32 the torque, in kg·m × 9.8; +0x1C f32[32] the
torque curve, one value every 400 rpm from 400, 1.0 at the peak and 0 past the end. The rest of a block is open [?].

## 2c. The car on the road [C as used, specs/physics.md §5 and §6]

Copied by 0x361A20 and 0x173750; `CarHandling`. Axle values are front; rear.

| Offset | Field (car 78) |
|---|---|
| 0x10 | f32[3]: how the weight resists turning about each axis, before × 0.8 × weight (0.39, 2.07, 1.99) |
| 0x30, 0x34, 0x38 | centre of gravity: ahead, up, aside (0.17, 0.33, 0) |
| 0x40, 0x50 | f32[3] each: low and high corner of the box that walls stop, m (specs/course_walls.md) |
| 0x60; 0xA0 and 0x64; 0xA4 | camber and toe, degrees |
| 0x68; 0xA8 | camber gained as the arm swings (0) |
| 0x6C; 0xAC | tyre grip (1) |
| 0x88 … 0x90; 0xC8 … 0xD0 | the differential: share while driving, while coasting, its own hold (rear 0.5, 0, 79) |
| 0x98, 0x9C; 0xD8, 0xDC | how far the spring goes in and out, m (0.1, −0.2; 0.08, −0.16) |
| 0xE0; 0xF4 | spring, thousands of kg a metre (5.95; 4.63) |
| 0xE4, 0xE8; 0xF8, 0xFC | damping while closing and opening, share of critical (0.1, 0.35; 0.25, 0.35) |
| 0xF0; 0x104 | stabilizer, as the springs (5.94; 4.70) |
| 0x10C; 0x11C, 0x138 | brake torque (1.8; 1.8), hand brake (1.22) |
| 0x128, 0x12C | hottest brake, and where it starts to fade, degrees (800, 350) |
| 0x164 | i32 drive: 0 front, 1 rear, 2 a clutch between the axles, 3 fixed shares, 4 and 5 by the wheels' speeds |
| 0x168, 0x16C | i32 which of six ways that clutch works; the front's share of the torque |
| 0x178, 0x17C | final drive: inertia (0.01), efficiency (0.9) |
| 0x1C8 … | f32[9]: efficiency in reverse and by gear (1, then 0.98) |
| 0x1EC … | f32[9]: shift times, s (0.8) |
| 0x230, 0x234 | lift, front and rear (−108.26, −108.26) |
| 0x240, 0x244 | +0x244: the body's friction against walls. +0x240: unknown [?]; cars against cars don't use it. 0.75 both |
| 0x248 … 0x250 | how driving and braking lift the corners (0) |
| 0x258 | idle, rpm (800) |
| 0x25C … 0x264 | stiffness (0.9) [I]; scales of the sideways and lengthways pull (1, 1) |
| 0x22C | how long the reverse pedal takes, s (0.01) |
| 0x268, 0x26C | how long a pad's steering takes to turn all the way and to come back, in eighths of a second (5.33, 2.28) |
| 0x270, 0x274 | how fast the steering narrows (9), its widest, degrees (36) |

An engine block (§2b) also has: +0x0C the rpm its other figures are shares of (12,800), +0xA0 torque scale (0.9), +0xA4 engine braking (1), +0xA8
flywheel (0.135), +0xAC set with a turbo, +0xB0 to +0xBC boost gain (2.5), top (1.6), blow-off (10) and share (0.22), +0xC8 and +0xC9 (bytes) the dials of the speed and rev meters (specs/race_hud.md §2), +0xC0 set for boost
that is always full.

## 3. Entry 2,869: wheel colours [C 2026-12-14, GS dumps of the tuning shop's wheel screen]

7,128 bytes = 162 records of 44 bytes, looked up 1-based (0x1865E0: base + 44·i − 44). Each is one colour of one
shop rim design; the names are the brand codes with "_W" (ZIG, AD, EN, TA, **VR** = RAYS Volk Racing, GR, BS, SP,
WA, SL, PR). The car record's own 44-byte record at **+0x1BC8** has the same layout: the stock wheel's colour
(code = the car's short name; (0, 0, 125) silver on most cars).

| Offset | Type | Field |
|---|---|---|
| 0x00 | char[8] | brand code + "_W" (or the car's short name) |
| 0x08, 0x0C | HSV ×2 | colours of the rim's layer-1 and layer-2 meshes: short hue (°), byte saturation (/255), byte **value (/128: 128 = 1.0)** |
| 0x10 | u8 | the rim's environment strength × 2 (96 → 48/128) |
| 0x14, 0x18 | HSV ×2 | second pair: the tyre's lip ring takes 0x14 [I: equal to 0x08 in every dumped case] |
| 0x1C | u8 | the lip ring's environment strength × 2 (96 → 48/128; 128 on the RX-7 → 64/128; 100 on the TE37 "2" → 50) |
| 0x20 | i32 | 0 / 1 / 2 [?] |
| 0x24 | f32 | 3.0 in all [?] |
| 0x28 | i32 | **design**: the shop rim is rim **219 + this** (VR00 = 27 → rim 246, the TE37; VR01 = 28 → rim 247, the CE28N) |

Checked on the EVO8 with TE37 "1" / "2" (records 81, 82) and CE28N "1"–"3" (83–85): the spokes' vertex colours
have the records' hue and saturation (TE37 "2" (27, 120, 90): vertex colours (70, 51, 36)), the rim and lip
environment strengths are the extra bytes / 2, and TE37 "1" (value 210) reaches vertex colour 238 under rows 0.7 —
only possible with value / 128.

## 2b. Dealer colours (record +0x1AEC) [C for the layout, I for the second pair]

+0x1AEC: the car's short name (8 bytes), then **up to 12 entries of 16 bytes** at +0x1AF4 + 16·k, each four HSV
colours {short hue (degrees), byte saturation (/255), byte value (128 = 1.0)}: colour 1, colour 2, colour 3,
colour 4 (= 3 in all seen). Most cars have colour 1 = colour 2 and (0, 0, 184) for 3 and 4. The body meshes take
them by layer bit: bit 0 colour 1, bit 1 colour 2, bit 2 colour 3 [C for 1 and 2: the AE86's first colour is white /
black (0, 0, 210) / (0, 0, 13), drawn white over black in the GS dump 2026-12-14; I for 3: its stripe]. The number of entries is the int at
**+0x1BC4** (the dealer's colour count, 0x31C670); +0x1BC8 follows with the car's own paint record. **Entry 0 is
the colour the dealer shows first** — checked against the real game: GARAIYA (15, 240, 165) orange, MIDGET II
(160, 160, 145) green, MIRA TR-XX (0, 0, 13) black, MAZDA6 (47, 255, 191) yellow (user screenshots 2026-12-12;
disc test `car_scenes_on_disc`). `CarSpec::dealer_colours`.

## 2a. Wheels (record +0xBD4 front, +0x1360 rear; 0x5C bytes each) [C for the copy, I for meanings]

0x186890(record, …, rear) returns one of the two; car setup copies them to setup +0x4AC / +0x508 (0x361A20).

| Offset | Type | Field (car 0 / car 1) |
|---|---|---|
| 0x00 | char[8] | the car's short name again |
| 0x08–0x24 | f32 | tyre grip curve values (99,750, 10,000, 0.1, 0, 70,000, 10,000, 0.1, 0 in all checked) [?] |
| 0x2C | f32 | **tyre radius**, metres (0.302 front / 0.318 rear; 0.265) |
| 0x30 | f32 | **tyre width**, metres (0.215 / 0.255; 0.145) |
| 0x34 | f32 | **weight of one wheel**, kg (24.5 / 18.0) [C: parts.md §6] |
| 0x38, 0x3C | f32 | how fast the tyre wears (1), and the share of its grip that costs once worn (0.2) [C: specs/physics.md §5.2] |
| 0x40, 0x44 | f32 | grip on dry and wet ground, 1.018 both [C as used] |
| 0x48, 0x4C | f32 | 1.2 and 4,934 / 3,894 N: their product is the load the tyre is made for [C as used] |
| 0x50 | f32 | **rim size in inches** (17; 10) |

Tyre radius and width differ front and rear on some cars (car 0: 0.302 / 0.318 m). Read by `CarSpec::front` /
`rear` (src/formats/car_db.cpp).

## 4. Entry 3,101: ready-made cars [C 2026-12-22: 0x328660, every one compared with the game's own result]

529 records of 388 bytes: rivals' cars, the TUNED CAR DEALER's (507–526, frontend.md §22.2) and others. The first 76 bytes are about the
driver (race_table.md §4). 0x328660 makes a car record (frontend.md §12.3) of the rest, starting from the empty one. Offsets from byte 76, shorts
unless said:

| Offset | To the record |
|---|---|
| 0x00–0x0B, 0x0C | twelve bytes: gears 1–6 (+0x42); the final gear (+0x40) |
| 0x0E–0x3E | the set-up (+0x52…+0x6A, frontend.md §19.2) |
| 0x40–0x5C, 0x60–0x8C | the parts (+0x0B…+0x34), in the record's order but with maker before level and type before level |
| 0x5E | the muffler's design 0–8, as remainder and quotient by 3 (+0x1C, +0x1D) |
| 0x8E | above 0: FULL AERO (+0x35) with bonnet n − 1 (+0x36) |
| 0x90–0xA0 | the dress-up parts and the lights (+0x37…+0x3F) |
| 0xA4–0xC2 | sixteen bytes at +0x6C |
| 0xCC, 0xD6; 0xE0, 0xF4 | the stickers' numbers and places (two groups of five: +0x7C, +0x9C) |
| 0x108, 0x120 | the plate's six characters (words), its design (+0xBD, +0xBC) |
| 0x124, 0x126 | the car; its colour (+0 and +2) |

BOLT ON TURBO (+0x11) is set when a turbo kit sits on a car the database has as NA.

## 5. Entry 3,134: the parts' prices [C 2026-12-22]

One i32 per part id (specs/parts.md §3), in thousands of CP.
