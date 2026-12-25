# Spec: tuning parts (ids, names, the player's inventory)

Changelog
- 2026-12-23: §7 new: buying, fitting and selling at the PARTS SHOP.
- 2026-12-22: §6.2 new: the speed a car can reach, with its drag.
- 2026-12-22: §6 new: the weight, power and torque of a car with parts (0x31D8E0, 0x31D1D0, 0x31CA30, 0x362110, 0x361A20,
  0x173750, 0x174040, 0x187C00, 0x187950).
- 2026-12-22: §3 the counts' limits; §5 new: what fitting and taking off do to the inventory and the settings, which parts a
  car can take, the lists for tyres and wheels, the wheel's size (0x2992C0, 0x298750, 0x31AA80, 0x31C160, 0x29A6B0).
- 2026-12-20: first version: part ids and their decode table, the names and values the game builds for a part, the
  inventory in the save, how a car's fitted part is matched to an id. Written for STATE CAR's PARTS sheet
  (frontend.md §15.11).

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`).

## 1. Part ids [C]

Every tuning part the player can own is a **part id** 0–781 (0x30E ids; the game's loops stop at 0x30E). 0x35E210
turns an id into five bytes: **category, a, b, c, d**. A table of 6-byte records at 0x3E02B0, one per category
(0–48; only 1–39 name real parts), holds a 16-bit first id and four sizes `n1 n2 n3 n4`; the category's ids are
`first … first + n1·n2·n3·n4 − 1` and, for `r = id − first`:

    a = (r / (n2·n3·n4)) mod n1     b = (r / (n3·n4)) mod n2     c = (r / n4) mod n3     d = r mod n4

(a size of 1 gives 0). Categories 0, 9, 16 and 24 are groups that span the categories after them (the engine parts,
the muffler, the LSD, the tyres); the leaf categories are:

| Cat. | First id | Sizes | Part | b | c | d |
|---|---|---|---|---|---|---|
| 1–3 | 0, 120, 240 | 1 4 5 6 | ENGINE PARTS A / B / C | engine layout (S, V, H, R) | maker (AKP, HRM, BAS, UNI, HVN) | level 0–5 |
| 4 | 360 | 1 1 1 2 | BOLT ON TURBO | | | 0–1 |
| 5 | 362 | 1 1 1 6 | TURBO KIT | | | level |
| 6–8 | 368, 398, 428 | 1 1 5 6 | INTER COOLER / TURBINE / AIR CLEANER | | maker (TZM, GME, KW, TRM, CRA) | level |
| 10–11 | 458, 482 | 1 4 1 6 | MUFFLER, kind L / H | layout | | level |
| 12–15 | 506 + 6k | 1 1 1 6 | COOLING MODULE, ROM, TRANSMISSION, CLUTCH | | | level |
| 17–19 | 530, 534, 538 | 1 1 1 4 | LSD 1WAY / 1.5WAY / 2WAY | | | level |
| 20–23 | 542 + 6k | 1 1 1 6 | SUSPENSION, BRAKE, REINFORCE, WEIGHT DOWN | | | level |
| 25–28 | 566 + 6k | 1 1 1 6 | SPORTS / RACING / WET / SPIKE TIRE | | | level |
| 29–38 | 590 … 617 | 1 1 1 2–5 | RALLY KIT … WINKER TUNE (sizes 2 3 3 4 2 2 2 5 4 2) | | | state |
| 39 | 619 | 1 1 1 163 | WHEEL | | | wheel number 0–162 |

## 2. Names and values [C]

The name (0x319C50, jump table 0x3DEDA0) is string **2406 + category**, except: categories 1–3 put the layout prefix
first (string 2498 S-, 2500 V-, 2499 H-, 2501 R- for layout 0, 1, 2, 3); 10–11 are the prefix and 2415 MUFFLER;
17–19 are 2422 LSD.

The value (0x3198A0, jump table 0x3DED00), where "state" is 0x31AD20(category, x) (frontend.md §15.9's state
strings: NORMAL / LEVEL n / ---- / COLORED …):

| Category | Value |
|---|---|
| 1–3 | if level > 0: maker string 2469 + c, string 814 (a space); then state(cat, level) |
| 6–8 | the same with makers from 2474 |
| 10, 11 | if level > 0: 2467 L / 2468 H, a space; then state(cat, level) |
| 17–19 | if level > 0: 2479 + (cat − 17) (1WAY …), a space; then state(cat, level) |
| 5, 12–15, 20–28, 30–32, 36, 37 | state(cat, d) |
| 29, 33, 34, 35, 38 | state(cat, 0) |
| 39 | d = 0: 2347 NORMAL; else the wheel design's name 2348 + design and its number among wheels of that design (as EQUIPMENT's WHEEL) |

## 3. The inventory [C: a real save, matched against the real game's PARTS sheet]

The save holds the player's parts at **+0x4650**: one signed count byte per part id (784 bytes), then at
**+0x4960** a bit array of 800 bits, bit `id` set when the part is owned (bit `id & 31` of word `id >> 5`). The
game reaches both through a pointer: 0x35D8C0(inventory, id) reads the count, 0x35D8A0(inventory) gives the bits
(inventory + 0x310).

One more of a part (0x239C80): the count goes up to at most 99 and the bit is set. One fewer (0x239BF0): not below 0, and the
bit goes with the last one.

## 4. A car's fitted parts [I]

0x31BF60(record + 0x0A, id) answers whether the car record has part `id` fitted, by category, from the same
record bytes EQUIPMENT reads (frontend.md §15.9): engine parts layout +0x0A, level / maker pairs +0x0B…; turbo
kit +0x12; inter cooler … +0x13…; muffler layout +0x19, kind +0x1A (0 → category 10, 1 → 11), level +0x1B;
+0x1E … +0x21; LSD type +0x22 (category 17 + type), level +0x23; +0x24, +0x25, +0x27, +0x28; tyres front type
+0x29 (category 25 + type) level +0x2A, rear +0x2D / +0x2E; wheels +0x2B / +0x2F; dress up +0x31 …. Ours builds
the fitted part ids from those bytes [I: the function's category switch was read, its per-category byte offsets
were not traced one by one].

## 5. Fitting and taking off [C: page 23's code unless tagged]

**The inventory swaps.** On "Equip?" YES (0x2992C0) each part the car no longer wears goes back, one more of it, and each it now
wears is one fewer. NORMAL parts never count. For tyres and wheels each axle counts: front and rear take two copies and give two back.
Taking off (0x298750) gives the part back too, except **FULL AERO and WINKER TUNE, which are lost**. ALL gives back every fitted
part but those two and leaves a BOLT ON TURBO on the car. [?] ALL also works out the record's price +0xD4 again; ours leaves it.

**A turbo kit** fitted or taken off sends the inter cooler, the turbine and the air cleaner back and sets them to NORMAL. One of
those three with a level above the kit's (record +0x12) is refused.

**Settings** (0x31AA80): a part of a lower level than the one before, and always when a part is taken off, puts back the settings
(frontend.md §19.2) that hang on it:

| part | record bytes | value |
|---|---|---|
| ROM | +0x6B | 0 |
| TRANSMISSION | +0x40 … +0x51 | 0 |
| LSD | +0x52 … +0x55 | 2 |
| SUSPENSION | +0x58 … +0x63 | 0 |
| GT WING | +0x6A | 0 |

BRAKE NORMAL and LIGHT NORMAL also set the colour (+0x26, +0x3E) to the first.

**What a car can take** (0x31C160, car database +0x2F0): a clear bit forbids a dress-up part. Bits 0–9 are categories 29–38 in
order, and RALLY KIT needs bits 10, 11 and 12 as well. 147 of the 264 cars have all thirteen set. The function also refuses an LSD 1.5WAY or 2WAY to a
car that isn't 4WD, but the PARTS LIBRARY asks it for the LSD's group category (16), so the test never applies there.

**Lists for tyres and wheels** (0x29A6B0): front and rear offers a part with two copies, counting the inventory and each axle that
wears it; front alone or rear alone offers the owned parts and the one on that axle. NORMAL is always there: id 566 (in the SPORTS
kind only) and 619.

**A wheel's size** (record +0x2C front, +0x30 rear): the stock rim plus 0, 1 or 2 inches, up to 20. For front and rear the list goes by the larger
stock rim, and each axle gets the row or what is left to 20, whichever is less.

## 6. A tuned car's weight, power and torque [C]

What the spec rows and the SPEC sheet show. Checked by running the game's own routines on 20,000 records (the save's 47 and random
ones) next to ours: every value the same. The EVO IV of the real game's screenshots gives 1,210 kg, 495 PS / 8,400 and 50.4 / 5,000.
Ours: `src/game/tuned_spec.*`.

| Value | Function |
|---|---|
| weight | 0x31D8E0 |
| displacement | 0x31D570; parts never change it |
| aspiration | 0x31C380: 0 NA, 1 a fitted bolt-on kit (record +0x11), 2 a stock turbo |
| power, its rpm | 0x31D1D0, 0x31CE30 |
| torque in tenths of kg·m, its rpm | 0x31CA30, 0x31C690 |

Each copies the record, builds the car's set-up from it (0x362110, 0x361A20, 0x173750, 0x174040) and reads the result, shown cut to a
whole number. A record of kind 2 (+0xC4) and a value the database has as 0 keep the database's. The console's
float unit cuts each result toward zero; ours does the same, because the last digit depends on it.

**Weight** = the body (database +0x214) + the parts + two front and two rear wheels (each wheel's +0x34). By level 1–5 unless
said otherwise:

| Part | Record | Kilograms |
|---|---|---|
| engine | the engine level, below | 4 6 8 10 10 12 12 10 10 10 for engine levels 1–10, times 0.8 1 1.4 1.15 1.55 1.55 1.8 1 by cylinder layout (database +0x2C4); half on a car with a stock turbo |
| BOLT ON TURBO | +0x11 | 3 % of the body |
| TURBO KIT; INTER COOLER | +0x12; +0x13 | 0.25 0.35 0.4 0.45 0.5; 0.05 0.1 0.15 0.2 0.25 |
| TURBINE | +0x15 | 0.15 0.3 0.45 0.6 0.75 |
| MUFFLER, COOLING MODULE | +0x1B, +0x1E | −0.3 −0.6 −1.2 −2.25 −3 |
| TRANSMISSION; CLUTCH | +0x20; +0x21 | 5 10 15 12 10; 0 1 2 3 4; both times the number of gears (database +0x170) / 5 |
| SUSPENSION | +0x24 | −6 −8 −9 −10 −12 |
| BRAKE, each wheel | +0x25 | −0.25 −0.5 −0.75 −1 −1.25 |
| a shop wheel, each | +0x2B, +0x2F | −3, and +1 for each inch up (+0x2C, +0x30) |
| REINFORCE; WEIGHT DOWN | +0x27; +0x28 | +1 3 5 7 9 %; −4 8 12 16 20 % of the body |
| RALLY KIT; +0x35; +0x38 | +0x31; +0x35; +0x38 | +3; +1; +2 % of the body |
| bonnet; trunk lid | +0x32; +0x33 | value 1: −11, 2: −9; value 1: −14, 2: −12 |
| GT WING | +0x39 | types 1–4: 2 4 3 3, less 3 on a car with a stock wing (database +0x2EC) |

**Engine level.** Ten times the mean of the three engine parts' levels (+0x0B, +0x0D, +0x0F) indexes a table at 0x3E03E0
that gives 0–10: 0 below a mean of 0.3, 1 below 1.0, 2 up to 1.5, 3 up to 2.0 and so on by halves, 9 below 5.0 and 10 at 5.0. The
database holds one engine for each (car_db.md §2b): a rev limit, a torque and a curve.

**Torque** = that engine's torque times one factor for each part:

| Part | Factor by level 1–5 |
|---|---|
| engine parts matching (the EQUIPMENT badge, frontend.md §15.10) | 1.03 MODERATE, 1.05 CRITICAL |
| BOLT ON TURBO | 1.25; 1.3 when database +0x2E8 is set |
| TURBO KIT | 1.007 1.015 1.022 1.03 1.037 |
| INTER COOLER | 1.006 1.012 1.018 1.024 1.03 |
| TURBINE | 1.01 1.02 1.03 1.04 1.05 |
| AIR CLEANER | 1.005 1.007 1.01 1.012 1.015 |
| turbo parts matching | 1.03, 1.05 |
| MUFFLER | 1.01 1.02 1.03 1.04 1.05 |
| COOLING MODULE | 1.003 1.006 1.009 1.012 1.015 |

The turbo rows count only on a car with a turbo, and the last three turbo parts count no higher than the kit's level. ROM's level
(+0x1F) changes nothing by itself. The shown torque is the product / 9.8.

**The curve** has 32 values, one every 400 rpm from 400, as shares of the peak. The muffler's kind raises one side of it by 5 % for each
level: L (+0x1A = 0) the values under the peak, H the ones over it. Going outward from the peak, a value grows only if it is below
0.99 (L) or 0.975 (H) of its neighbour nearer the peak, and no further than that.

**Moving the peak** (0x187C00, 0x187950): ROM SETTINGS' byte +0x6B (signed) × 100 rpm shifts the torque's peak, to 800 rpm at least and the rev limit
at most. The parts of the curve before and after it stretch or shrink linearly to fit, and the curve is read again at every 400 rpm. The torque's
rpm is the moved peak. The power is the highest of rpm × torque × 2π / 9.8 / 4500 over the steps, and its rpm is that step.

### 6.1 The curve as drawn [C: 0x142210]

ROM SETTINGS (frontend.md §20.4) draws the curve through its points (rpm, torque in kg·m, power in PS). A place t from 0 to 1 falls evenly over
the stretches between points: the first and the last stretch are parabolas through three points, the ones between them Catmull-Rom.

### 6.2 The speed a car can reach [C: 0x2EC5C0 and the set-up of 0x173750]

GEAR RATIO (frontend.md §19.4) sets a gear's speed against the one where drag eats up the pull, for the car as tuned on its stock ratios:
3.6 · √((T · final · top gear / r − 9.8 · 0.015 · m) / (0.6 · Cd · height · width)) km/h, with T the torque of §6 in N·m, r the front tyre's
radius and m the body's weight without the wheels. The drag coefficient (car_db.md +0x23C) takes three factors: × 0.975 with a GT WING
(record +0x39), × 0.975 with the part of record +0x32, × 0.925 with FULL AERO (+0x38).

## 7. The PARTS SHOP's rules [2026-12-23; C: page 24's code unless tagged]

### 7.1 What is on sale

The parts marked as on sale in the save, of the row's categories (§4) and of level 1 or more. Engine parts and mufflers must be of the car's engine layout.
Engine parts, inter coolers, turbines and air cleaners are listed by maker (five). Rims are listed by maker too, from the wheel's design number (car_model.md, the
paint table's flag): the last designs of makers 1 to 11 are 5, 15, 21, 26, 32, 36, 39, 43, 46, 51, 54; the shop has 1–7, 9 and 11.

### 7.2 What a purchase checks, in this order

1. less money than the price: refused;
2. 99 owned already and the car can't wear one: refused;
3. an inter cooler, turbine or air cleaner above the turbo kit's level: can be bought, not fitted;
4. for ENGINE to BODY, against the part in the same row: the same level, or a lower one, asks again. A muffler or LSD of another kind isn't compared.

### 7.3 Buying

- To the inventory: one more, up to 99, less the price.
- Fitted at once: the part in the row goes to the inventory (§5), the new one never passes through it. Tyres and wheels for both axles cost the price twice, and
  both old ones come back. A turbo kit sends inter cooler, turbine and air cleaner to the inventory. Settings stay.
- **Bolt-on turbo**: the price of part 361; sets record +0x11. Taking it off costs 150,000 CP, clears +0x11 and sends the kit and its three parts to the
  inventory. A car with a turbo from the factory (car database) can't have it taken off.

### 7.4 Selling

- The shop pays 0.6 of the price, cut to whole thousands.
- From the inventory: 1 to all of one part.
- From the car: the row is cleared, and the settings that belong to categories 13, 14, 17–20 and 36 go back to their defaults. Selling a
  turbo kit sends the inter cooler, turbine and air cleaner to the inventory.
- Tyres or wheels sold from **both axles at once bring nothing**: the original takes the price off before adding it. Kept, as it is what the game does. One axle at a
  time pays as shown.
