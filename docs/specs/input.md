# Spec: controller input as the game logic sees it

Changelog
- 2026-12-26: how often a held button repeats (§2).
- 2026-12-26: §4: a button still held when a page comes is no new press there.
- 2026-12-22: how the buttons are read while driving is in driving_controls.md; §1: which stick is which, and its threshold (the 0.4 was taken for seconds).
- 2026-12-05: first version. Logical buttons, the per-frame menu code, its priority order, auto-repeat (§1–4).

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`).

Three layers sit between the pad and a menu.

## 1. Logical buttons [C]

A driver turns each controller's raw state into 26 *logical buttons*. A table at 0x397230 gives each logical
button a pair: the bit of the pad's 16 digital buttons (libpad order) and the analog byte that also drives it
(pressure bytes and stick axes). The driver keeps a mask of logical buttons per frame, plus two derived masks
(0x14BFB0, 0x14C840).

| Logical bit | Button | Logical bit | Button |
|---|---|---|---|
| 0 | Select | 10 | L1 |
| 1 | Start | 11 | R1 |
| 2 | Up | 12 | L2 |
| 3 | Down | 13 | R2 |
| 4 | Left | 14 | L3 |
| 5 | Right | 15 | R3 |
| 6 | Triangle | 16, 17; 18, 19 | right stick left, right; up, down |
| 7 | Circle | 20, 21 | left stick left, right |
| 8 | Cross | 22, 23 | left stick up, down |
| 9 | Square | 24, 25 | unused (no source) |

The digital bits come straight from the pad. The stick bits are set when the axis's half passes 0.4 × 255 = 102
(0x14C6A0, 0x14CA80, compared in 0x14C840; the halves are in driving_controls.md §2), 51 away from the centre [C]. The bytes
the table names tell the sticks apart, and the setting "accelerate with the right analog stick" reads 18 and 19 [C].

A per-device remap table, identity by default, sits between the driver and the game (0x22C760, 0x22C5E0).

## 2. The three masks [C for the existence, I for the names]

The device object exposes three masks through its method table (offsets +0x20, +0x24, +0x28 at 0x3E34A0):
*pressed* (went down this frame), *released* [I] and *repeat* (pressed, then repeated while held). The driver
computes repeat from per-button hold times (0x14C840, 0x14CA80). The parameters are set per button as
shares of a figure the device gives (255 for the pad); the unit of the second line's is open [?]:
- the PS2 pad driver (0x14C6A0): the stick bits 16–23 have the threshold of §1 with 10 and 20 as extra arguments, whose meaning
  is open [?];
- the front end's input object (0x22C040) overrides the left stick's left/right bits (20, 21): 0.0625 and
  0.046875, or 0.25 and 0.21875 when the device reports a capability bit (+8 bit 2 of its info).

How often a held button repeats in menus (0x144580, once a frame) [C]: each button has a count of the frames it has been held, 0 in
the frame it goes down. When the count is at least 20 and a multiple of 9, the button repeats and the count goes back to 20; then
it goes up by one. So the first repeat comes 27 frames after the press and the next ones every 7 frames. The 20 and the 9 are set for every
button (0x22C040); the left stick's left and right have 30 and 30, which gives 30 frames each time. Two methods of the
front end's input object can change them (0x22C930 for a button, 0x22C8D0 back again); no caller was found. [?] Ours uses
27 and 7 for the stick's left and right as well.

## 3. The menu code [C]

Every frame the front end reduces each controller to one *menu code* (0x2196E0, stored per pad at
`*(0x5014B8)+4` and `+8`). The first test that matches wins:

| Order | Mask tested | Logical buttons | Code | Meaning |
|---|---|---|---|---|
| 1 | pressed | Circle, Cross, bit 24 | 0x10 | confirm |
| 2 | pressed | Triangle, Square, bit 25 | 0x20 | back |
| 3 | pressed | Start | 0x40 | |
| 4 | pressed | Select | 0x80 | |
| 5 | repeat | Left, left stick left | 0x04 | left |
| 6 | repeat | Right, left stick right | 0x08 | right |
| 7 | repeat | Up, left stick up | 0x01 | up |
| 8 | repeat | Down, left stick down | 0x02 | down |
| 9 | repeat | L2 | 0x400 | |
| 10 | repeat | R2 | 0x2000 | |
| 11 | repeat | L1 | 0x200 | |
| 12 | repeat | R1 | 0x1000 | |
| 13 | pressed | L3 | 0x800 | |
| 14 | pressed | R3 | 0x4000 | |
| — | | nothing | 0x100000 | none |

A controller that isn't connected (its device's method +0xC returns 0) gets code 0x80000.

So Circle and Cross both confirm, and Triangle and Square both go back.

A second, similar code word per pad (`+0xC`, `+0x10`) is built from the *released* mask for Start, Select and L3
(codes 0x40, 0x80, 0x800). [I] Its users are not traced. [?]

The pad manager is created by 0x219D60: two pads, codes reset to "none", an enable mask of 0x187FFF per pad (every
code above plus "none" and "not connected") at +0x14/+0x18, and a player count of 1 at +0.

## 4. How a menu reads the code [C]

A menu takes pad 1's code if its enable mask allows it, otherwise "none". When the player count isn't 1, only "not
connected" is passed through (main menu update 0x23EE30, the same pattern in other menus). The code then goes to
the menu's navigator (frontend.md §4.4).

The masks belong to the device, not to the menu: a button that is still down from the page before is not pressed anew on the next, but goes on repeating.
