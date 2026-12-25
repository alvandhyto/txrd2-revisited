# Spec: the car's physics

Changelog
- 2026-12-24: §6.4: the gauge is the muffler's flames for certain (race_effects.md).
- 2026-12-23: §5.5: what the gauge sounds like.
- 2026-12-23: §1.3: arc cosine.
- 2026-12-22: §6: how fast a pad steers; the pad itself is in driving_controls.md.
- 2026-12-22: §5.5: a touched car doesn't decide about standing still, only walls and posts do.
- 2026-12-22: walls are in course_walls.md; §5.5: standing still beside a wall.
- 2026-12-22: the ground of a course and the tyres' table for it are in course_ground.md.
- 2026-12-22: §6 new: how the figures come from the database, the parts and SETTINGS; §1.3 power and arc sine.
- 2026-12-22: §5 new: what every part of the car's step computes; §4 completed; what is left.
- 2026-12-22: first version: the console's arithmetic, the shared vector routines, the rigid body, and the order of the
  car's step.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). "Compared" means that the
port's routine and the game's own were given the same inputs and agreed in every bit; the game's side ran in an
interpreter whose arithmetic is §1's, so a comparison proves the algorithm and the order of operations, while §1 itself
rests on what is said there.

## 1. Arithmetic

### 1.1 The main unit (`src/base/ee_float.hpp`)

All of it single precision. The rules, which come from public documentation of the console and of the emulator the
reference captures were made with:

- Sums, differences and products are cut off towards zero, never rounded [C].
- Before a sum the smaller operand loses every bit more than one place below the larger one's last [C]. A difference is
  the sum with the sign turned.
- There are no denormals: they count as zero going in and become a zero of the same sign coming out [C].
- There are no infinities: what overflows is the largest number, 3.4028235e38 [C]. So is a division by zero, with the sign
  of the two operands together [C].
- A division is cut off too [I]; the emulator can also round it to nearest, which its own notes call a leftover.
- A square root is rounded to nearest [I].
- "Multiply, then add to the sum so far" is two operations, each cut [C].

### 1.2 The vector unit

Sums are the exact sum cut off, without the dropped bits of the main unit [C]; products and divisions as above; its square
root is cut off as well [I]. The two units differ in the last bit now and then, so every routine has to be done on the
one the game does it on.

### 1.3 Sine and the like (`src/base/ee_math.*`) [C]

The compiler's maths library is the freely published single-precision "fdlibm", compiled for that arithmetic: sine
0x122CC8, cosine 0x122A78, tangent 0x122D80, arc tangent 0x122780 and 0x120638 (of y and x), floor 0x122B40. Its constants
are cut off rather than rounded, so many are one unit below the published ones. Compared: 400,000 values each, 600,000 for
the two-argument arc tangent. Angles beyond 128 quarter turns take a longer way through a table of 2/π (0x121AF0), which
is not ported: the car's step keeps its angles within a turn.

Power (0x122E68) and arc sine (0x122E08) are used while a car is set up. Compared: 200,000 values each, the arc sine up to a
half; the part beyond is not ported, a wheel's toe never asks for it.

Arc cosine (0x122DF0) is used by the rivals' driving. Compared: 400,000 values over its whole range.

## 2. Shared vector routines (`src/physics/vector.*`) [C]

Vectors are four numbers, the fourth normally 0. A matrix's rows are the thing's axes and then its place, and a point is a
row on the left. All compared.

| Routine | Address | Unit | Note |
|---|---|---|---|
| copy, scale, add, subtract | 0x142DB0, 0x142DE0, 0x142E40, 0x142E20 | vector | 0x143020–0x143230 are wrappers |
| dot, length, square root | 0x142D60, 0x143240, 0x141130 | vector | sum in the order x, y, z |
| make length one | 0x142B10 | vector | returns the old length; no length stays no length |
| cross | 0x142F80 | main | first product, minus second |
| rotate, transform, rotate back | 0x141D10, 0x141C80, 0x141BE0 | main | sum in the order y, x, z, then the place |
| matrix product | 0x141BD0 | vector | |
| turn (quaternion) about an axis | 0x1429B0 | main | sine and cosine of half the angle; angle 0 is no turn |
| turn × turn, make length one | 0x142560, 0x142700 | main | |
| turn to matrix, matrix to turn | 0x141E30, 0x142760 | main | |

## 3. The rigid body (`src/physics/rigid_body.*`) [C]

An object of 0x210 bytes (constructor 0x1702E0, defaults 0x16FEC0). It is held by its **momentum**: the speed is worked
out of that each step. It turns about its centre of mass. All compared, over 36,000 steps of random forces.

| At | What | Default |
|---|---|---|
| +0x00 | byte: fixed, takes no steps | 0 |
| +0x04, +0x08 | mass in kg, and one over it (0 when fixed) | 1 |
| +0x10 | place of the centre of mass, m | |
| +0x20, +0x30 | velocity in m/s; the most it may be | largest number |
| +0x40 | force gathered since the last step, N | |
| +0x50 | turn (x, y, z, w) | none |
| +0x60, +0x70 | spin in rad/s along the world's axes; the most it may be | largest number |
| +0x80 | torque gathered since the last step | |
| +0x90, +0xA0 | velocity at length one; speed | |
| +0xA4 | share of the momentum lost in a second | 0 |
| +0xB0 | momentum | |
| +0xC0, +0xD0 | centre of mass in the model's axes; the model's origin in the world | |
| +0xE0, +0x120 | the body's axes placed at the centre of mass, and at the model's origin | |
| +0x160, +0x170 | moments of inertia about the body's axes, and one over them | 0.4 |
| +0x180 | share of the angular momentum lost in a second | 0 |
| +0x190 | angular momentum | |
| +0x1A0 | inverse inertia in the world's axes: back × (one over the moments × axes) | |
| +0x1E0, +0x1F0 | gravity as an acceleration; weight = gravity × mass | (0, −9.8, 0) |

**Forces.** 0x16F310 adds a force at a point of the world: the force to the sum, and (point − centre) × force to the
torque. 0x16F2B0 does only the torque. 0x16FA10 gives the velocity of a point: velocity + spin × (point − centre).

**A step** (0x16F3C0, seconds `dt`):
1. angular momentum += torque × dt; if +0x180 is above 0, times (1 − it × dt); torque = 0.
2. spin = angular momentum through the inverse inertia. If its square is above the limit's, spin and angular momentum are
   both scaled by limit / length.
3. If it spins at all: turn by |spin| × dt about the spin's axis (the new turn on the left), make the turn length one, and
   renew the axes and the inverse inertia (0x16FBC0, 0x16E7D0). The game does this last part twice with the same result.
4. force += weight; momentum += force × dt; if +0xA4 is above 0, times (1 − it × dt); force = 0.
5. velocity = momentum / mass, with its length; above the limit both are brought back to it.
6. place += velocity × dt, and the model's origin from it (0x16E970).

0x16F680 is steps 1, 2, 4 and 5 without the weight and the two losses, and moves nothing.

## 4. The car's step: order of operations [C]

One step (0x16D910, `Car::step`) is a sixtieth of a second. Inside it the tyres and the drive line are worked out in
⌊600 × seconds⌋ = 10 smaller steps. Everything in this section and the next was compared: 29 drives of 300 to 600
steps with over a dozen cars and random steering, throttle, brakes and hand brake, on flat and on wavy ground with
several kinds of surface, all kinds of drive, automatic, manual and stepless gearboxes, starts from rest, at speed,
from the air and upside down, with traction control, anti-lock brakes, tyre wear and boost. Each routine by itself,
and the port's whole step over a whole drive, agree with the game in every bit of every field listed in
`src/physics/car.hpp`.

| | Address | Does | Port |
|---|---|---|---|
| 1 | 0x16DC50 | sets the step length, clears the forces | `begin` |
| 2 | 0x16D580 | takes the place, axes and speeds from the body; places the wheels | `read_body` |
| 3 | 0x16D160 | asks for the ground under each wheel, its surface and slope; the slip angle of the car | `probe_ground` |
| 4 | 0x16CFE0 | the springs, least loaded wheel first (0x168120, 0x168290) | `suspend` |
| 5 | 0x16CE20 | traction control | `control_traction` |
| 6 | 0x1686A0 | gearbox and clutch | `run_gearbox` |
| 7 | 0x16CC10, 0x16C730 | steering; each wheel's direction, toe and camber | `steer_wheels`, `point_wheels` |
| 8 | 0x16C590, 0x16C510 | the body's lean from drive and brakes; the load on each tyre | `lean_on_drive`, `take_loads` |
| 9 | 0x16C2C0 | what each tyre can hold | `grip_tyres` |
| 10 | 0x16BFE0 | how a four-wheel drive shares its torque | `share_torque` |
| 11 | 0x16BDD0, 0x16BA80 | the engine's torque; boost | `run_engine`, `run_boost` |
| 12 | 0x16B6C0 | standing still | `hold_still` |
| 13 | 0x169740 | the anti-lock's limits | `set_slip_limits` |
| 14 | ten times 0x1667B0, 0x1666A0, 0x166060, (inside 0x16D910), 0x16B950, 0x16ABA0 | anti-lock, brake torque, tyre slip and force, the mean over the step, rolling resistance, drive line and wheel speeds | `control_brakes` … `turn_drive_line` |
| 15 | 0x16B460 | drag and downforce | `push_air` |
| 16 | 0x16B220 | all forces into the body, which then takes its step (§3) | `move_body` |
| 17 | 0x16D580, 0x16D160, 0x16C730 | as 2, 3 and 7, at the new place | |
| 18 | 0x16A080, 0x169E00, 0x169B20 | brake temperatures, a gauge, tyre wear | `heat_brakes`, `fill_gauge`, `wear_tyres` |
| 19 | 0x169A00, 0x169800 | the wheels' angles for drawing; putting a car back on its wheels | `turn_wheels`, `set_upright` |
| 20 | 0x16D8F0 | keeps the pedal for the next step | `end` |

The ground comes through a function pointer (0x3F4FB4) that is asked about a place and gives the gap down to the
ground, its slope and the kind of surface, so the step does not need to know the course. On a course it is 0x32BF90
(not ported). While the forces go into the body the game also keeps lines for drawing them (0x166BE0); they change
nothing and are left out.

## 5. What each part computes [C]

x is forward, y up, z sideways. Wheels are 0 to 3: the front pair, then the rear pair; in a pair the first has the
positive z. "Per axle" values come from the set-up (`car_spec.hpp` lists them with their offsets).

### 5.1 Wheels and springs

- **Place.** A wheel hangs at its point of the car, raised by its travel. The ground is asked from there; the contact
  point is the unraised point less that gap (0x16D160 really does take it from there). A surface can add height.
- **Directions on the ground.** Up is the mean of the four slopes; forward is up × the car's side axis; side is
  forward × up.
- **The car's slip angle** is the angle of its speed to forward (as a plain quotient when below 0.3), times the
  squared speed (at most 10) over 10, with the sign turned.
- **Spring.** First the wheel is pressed by the gap. If that gap opens faster than the spring can follow, by (9.8 ×
  the corner's mass + spring × travel − anti-roll × half the difference to the other wheel) × dt / damper, it opens by
  just that much and pushes nothing (the only place where the anti-roll figure counts). Otherwise the ten small steps
  move the corner's mass on spring and damper, with a damper for closing and one for opening; beyond 0.8 of the full
  travel there are 20 more springs. The push on the body is the change of momentum over dt, plus the static load;
  below 0, or beyond the end of the travel, the wheel is off the ground.
- **Bumps** of a surface: −(1 + sin(2π(x/0.3413 + z/0.5848))) / 2 × its height.
- **Steering.** The wheels can go as far as the top angle; with easy steering only s × top / (s + speed − 1.3). The
  side the car slides to is opened further: when 0.6 × slip angle − 0.4 × turning speed is beyond that reach it
  becomes the reach, up to a quarter turn. The stick then picks a part of the reach on its side.
- **Toe** changes with the arm's angle (±0.1 of it) and with the mean side force of the last step (3.56e-6 rad/N
  front, −1.78e-6 rear). **Camber** is the set camber less a share of the arm's angle.

### 5.2 Tyres

- **Load.** Each wheel's mean force along the road in the last step, times a share, lifts or presses its corner: front
  −dive, rear by one share when braking and another when driving. The slope's part of the push turns the body.
- **Curve.** All three curves are the published "magic formula", D sin(C atan(B((E/B) atan(Bs) + (1−E)s))):

| | B | C | D | E |
|---|---|---|---|---|
| grip by load | 5.4 | 1.855 | 1 | −0.207 |
| force along, by slip | 26.66 | 1.5 | 1 | 0.643 |
| force aside, by slip | 7.11 | 1.41 | 1 | 0.0815 |

- **Hold** = curve(0.2 × load / the load it is made for) × tyre × surface × (1 − |lean + camber| / 90°) × axle's grip
  × the load it is made for.
- **Slip** = (tread speed − road speed) / the larger of the two speeds, along and aside, within ±1; the divisor is at
  least 0.0006 / small step. Each force is curve × |its slide| / slide; both are scaled back when they are longer than
  1 together; then × hold. A surface's drag takes off hold × speed × |speed| × drag.
- **Rolling** resistance is 0.015 × load × radius against the wheel's turning.
- **Wear** (modes 1 and 2) is 1e-6 × slide × load × the tyre's rate × the surface's × dt, at most 0.05, times 0.15625
  or 0.3125; all four wheels take the mean. An axle's grip is (dry or wet grip) × (1 − loss × wear⁴). With one help on
  and the brake above 1 it is ×1.25.

### 5.3 Engine and gearbox

- **Torque** is read from 33 points, the first at 1/32 of a unit of turns and then one every 1/32, straight between
  them; nothing from one unit up. What the pedal does not ask for brakes: × braking share × (turns − idle) / (limit −
  idle).
- **Limiter.** At the limit the pedal is taken away for 0.05 s.
- **Boost** = gain × (turns / idle) × pedal, between 1 (0.6 without pedal) and the top; with the pedal right down it
  is 1 + gain × (turns / idle), between 1 + 0.7 × (top − 1) and the top. Above 0.8 of the limit it loses half of what
  the turns are above that share. Torque × (1 − share × (top − boost) / (top − 0.6)). It blows off when 1.6 × (wind −
  1) × (1 − pedal) is above a share of the top.
- **Automatic.** Up when the driven wheels turn faster than their gear's speed, the clutch is closed and they slip
  less than 0.1; down below 0.8 of the last gear's.
- **A shift** opens the clutch for the gear's time. It closes early once the engine has caught up: down above 0.8 of
  the rev limit, up when slower than the shaft. In the meantime the game itself takes the pedal away (up) or gives
  it (down). From neutral into first the clutch closes over 0.3 s, or over the first shift time when the engine is
  above half its limit.
- **Clutch.** The hand brake opens it, except with front drive; so does braking in second or higher below twice the
  idle (manual only). It closes by 0.05 a step.
- **Reverse** goes in below 1 m/s; neutral below 1.5 × idle without pedal, or when first gear rolls back faster than 1
  m/s.
- **Stepless** cars (a spec with one gear) move their ratio towards what the pedal asks by at most 0.347 % a step.
- **Traction control** counts up to 29 while the driven wheels slip more than its limit and turn faster than 30 rad/s,
  down otherwise; the pedal is × (1 − count / 30). The pedal it lowers is the
  one it was given, so the pad gives it anew before every step (driving_controls.md §4).

### 5.4 Brakes and drive line

- **Brake force** at the tread = pedal × static load × the axle's figure × (1 − 0.8 × fade / 100), rear also the hand
  brake. Anti-lock lets go of a braked wheel whose slip, along and aside together, is beyond 1 − its limit, above 10
  km/h.
- **Drive line.** Clutch² of the engine is stiffly joined to the driven wheels: one equation gives the common
  acceleration from the engine's torque and what brakes and road do to the wheels, corrected so that engine and shaft
  agree after the small step. The rest of each turns freely.
- **Differential.** It holds the two wheels together as long as the difference of what they pass on is less than its
  own hold + share × |torque| (one share for drive, one for coasting); beyond it moves half of that from one to the
  other.
- A brake stops a wheel but never turns it back; what it did not need goes to the other wheel.
- **Four-wheel drive**: a fixed share; or by the wheels' speeds, the front never above half; or a clutch in the middle
  that sends more to the front, up to half, the more the rear outruns it, by a curve over the sideways pull.
- **Heat.** A brake warms by 0.01 × tread speed × brake force × dt and cools by 150 × dt × (heat − 20°) / (top − 20°).
  Above the fade point each brake adds 0.2 × (heat − fade point) / top to the fade in a step; the fade shrinks by 0.5
  a second. A term for the car's speed exists but its factor is never set.

### 5.5 The body as a whole

- **Air**: 0.6 × drag × area × speed², ahead and aside. Downforce is half the squared speed × the axle's figure, on
  both wheels of the axle each, and costs 2 × both figures along the way the car goes.
- **Standing.** Below 0.08 m/s without pedal or gear, or while held on the start line, the car is pinned: no speed but
  the vertical, no spin, neutral. A pedal or 1 m/s lets it go. Below 1 m/s without a pedal, a wall or post touched in the last
  frame with a blow under 70 decides instead: pinned if the way from the centre of mass to it, taken level, doesn't point
  against the ground's normal.
- The centre of mass is another one while no wheel is down.
- When the car's up axis leans more than about 26° from the world's, its spin is replaced by one that rights it.
- **Upside down** below 2 m/s it is put back on its wheels. The original builds the new frame with a slip: its forward
  axis comes out as nothing.
- **The gauge** (+0x9B4) fills with pedal and turns and pays out on a shift or a lifted pedal. Paying out sounds
  (race_sound.md §5.6); what shows it is open [?].

## 6. From the garage to the road [C]

A car's figures are built once, before it is put on the road, in this order: the database's (0x173750), the fitted
parts (0x174040), SETTINGS (0x1758E0), then units and everything that follows from them (0x165B50, 0x1650E0). Ours:
`physics_spec` in `src/game/car_setup.cpp`; the database's side is `CarHandling` in `formats/car_db.hpp` (car_db.md
§2c). Weight, torque and the curve are parts.md §6. Compared: all 264 cars as sold and 4,000 cars with random parts
and settings, every figure of `car_spec.hpp` and every field of the car it makes equal in every bit; then 63
of them driven for 400 steps, still equal.

### 6.1 Parts

By level 1 to 5:

| Part | Record | Changes |
|---|---|---|
| engine level (parts.md §6) | | idle +100 rpm from level 3, +150 from 6 |
| BOLT ON TURBO | +0x11 | gives the car boost, up to 1.5 + 0.15 × engine level |
| TRANSMISSION | +0x20 | every shift time − 0.12 s × level, at least 0.2 s; final drive's efficiency +0, 0.5, 1, 1.5, 1.9 % |
| CLUTCH | +0x21 | every gear's efficiency + 0.5 % × level; torque scale + 1 % × level; flywheel − 10 % × level |
| SUSPENSION | +0x24 | springs and stabilizers + 10 % × level |
| BRAKE | +0x25 | brake torque × 1.08, 1.18, 1.28, 1.38, 1.5; fades 30, 75, 120, 180, 240 degrees later, at most at the top heat |
| REINFORCE | +0x27 | torque scale + 1 % × level; stiffness + 0.04 × level |
| WEIGHT DOWN | +0x28 | stiffness − 0.04 × level |
| GT WING | +0x39 | drag × 0.975; rear lift + 162.38266 |
| bonnet | +0x32 | drag × 0.975; front lift + 32.4765282 |
| CANARD | +0x35 | front lift + 75.7785721 |
| FULL AERO | +0x38 | drag × 0.925; the wider tracks; front lift + 108.255104, rear the same or half of it beside a GT WING |

Efficiencies, torque scale and stiffness stop at 1. A heavier or lighter body scales how it resists turning about its
upright axis. "Lift" is positive where it presses down. Stiffness does nothing in the car's step; two more values made
from it (+0xB88, +0xB8C of the car) are not traced [?].

### 6.2 SETTINGS

The bytes are those of frontend.md §19.2, signed, n below. "Notch" is a factor of 1.14869833, so five of them double a
figure.

| Record | Changes |
|---|---|
| +0x40; +0x42 … | final ratio; the gears' ratios: + n / 1000 |
| +0x52, +0x53 | the differential's own hold: 8 × n |
| +0x54, +0x55 | its share: n / 4 while driving; while coasting the same, half or nothing for an LSD of kind 2, 1, 0 (+0x22) |
| +0x57 | the anti-lock's limit: n / 10 |
| +0x58, +0x59 | toe + the angle that n / 2 mm make on the tyre's diameter |
| +0x5A, +0x5B | camber + n / 4 degrees |
| +0x5C, +0x5D | spring + 2 % × n of spring and stabilizer together, at least 0 |
| +0x60, +0x61 | stabilizer, likewise |
| +0x5E, +0x5F | both dampers, n notches, at most critical |
| +0x62, +0x63 | ride height, 6 mm × n: moves the axle down, its travel up, and the centre of gravity up by the mean of front and rear |
| +0x64, +0x65 | brake torque × (1 + (n − 5) / 10) |
| +0x66; +0x67 | hand brake; how fast the steering narrows: n notches |
| +0x68, +0x69 | when on, and only on four-wheel drives: front share = 1 − n / 20 |
| +0x6A | with a GT WING: rear lift + 103 × 103 × 0.04 × n / 9.8 |
| +0x6B | the torque's peak (parts.md §6) |

The differential's three bytes count only with an LSD (+0x23 above 0) and only on driven axles; else the database's
stand.

Three more values can come with the record from outside the garage: a loss of torque and one of the final drive's
efficiency, in percent (+0x6A8, +0x6AA), and a flag (+0x6A0, bit 1) that stops the brakes from fading, takes away the wall's own friction (course_walls.md §4) and lowers the
centre of gravity by a fifth. Who sets them is open [?].

### 6.3 What follows

- **Units**: angles from degrees; lift × 0.00092774292; turns as shares of the engine's unit (12,800 rpm); the
  engine's inertia is 0.00002 × torque × the sum of its curve.
- **Wheels** hang at half the wheelbase and half the track, lower by the tyre's radius, with the camber's part; a
  wheel's inertia is weight × radius².
- **Centre of gravity** = the mean of the four wheels' places + the database's offset. How the car resists turning =
  0.8 × factor × whole weight.
- **Load** on a wheel at rest = half its axle's share of the weight, by the distances to the centre.
- **A corner's mass** is what a push straight up feels there, turning included. The rear's is asked for at the front's
  height, a slip of the original without effect, because a push up does not care about the height.
- **Springs** are thousands of kilograms a metre; dampers are shares of critical damping, 2 √(mass × spring).
- **The spring's lower end** is where it carries nothing any more, if that is nearer than the database's.
- **The sideways pull's scale** comes out as 0 on every car, because the sum behind it takes the tyres' rated loads
  for small numbers and is then cut off at 0. So a clutch between the axles never sees the car corner.

### 6.4 The car made from them (0x167C40)

At rest at the origin (whoever makes it puts it on the ground), in neutral, with the clutch open, at most 103 m/s and 4 rad/s. **Shift speeds** of the
automatic (0x169380): each gear goes up at the first speed, in steps of 1/36 m/s, where the engine is above 95 % of
its limit or the next gear would pull more than the present one / 0.9; the last at 103 m/s. The original looks for
them before it has noted which wheels drive, so it uses the front wheels' radius and inertia for every car.

The player's car (0x171570) also gets traction control when +0x56 is above 0 (it steps in at a slip of 1 − 0.09 × n),
anti-lock when +0x57 is above 0, and the gauge of §5.5 when the muffler's level (+0x1B) is 3 or more, with the level
as its speed; a car of state 2 counts as 5. The flames at the muffler come when the gauge pays out [C] (race_effects.md §2).


## 7. Open

- Nothing of the step itself is known to be missing. Who fills the controls besides the pad: driving_controls.md §6.
