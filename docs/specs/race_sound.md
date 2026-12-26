# What a car sounds like

Changelog
- 2026-12-24: §5.6: the flames themselves are in race_effects.md.
- 2026-12-23: §8, the echo in the tunnels.
- 2026-12-23: §7, the music of a race, the sounds of the place under it, and the music of the result.
- 2026-12-23: §6, how a car is heard from where the camera is, the other car's sounds with it; §5.5, which of two cars bangs.
- 2026-12-23: the car's sounds go on for the 90 frames after the end and stop with event 12 (0x1DEE70).
- 2026-12-23: §1: silence in a pause.
- 2026-12-23: §5, the other sounds of the player's car, and what chooses the banks of slots 1 and 2.
- 2026-12-23: first version: the car's nine sounds by name, its engine.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`). How a bank's notes become sound is
formats/sound_bank.md §4.

## 1. The sound channels and the car's sounds [C]

The sound manager (0x1D7820) has three streams for music and ten channels for effects, and channel *n* plays the bank in slot
*n*. A channel can start a note (program, note, velocity), stop it, and while it sounds change its volume, pan and pitch bend;
each of its 16 MIDI channels also has a volume of its own. SFX VOLUME sets the level of all ten, 0x180 × setting / 15 (0x1D7040).

While the race is paused (race_hud.md §5) every car's sounds are stopped (0x1CC790) and start anew after it.

In a race by oneself the slots hold these banks. The bodies are 71 entries on. Where there are two, the first is heard from behind
and the second from the driver's place.

| Slot | Header | Heard in |
|---|---|---|
| 0 | 2,872 | the system's sounds |
| 1, 2 | 2,879 and 2,876; weather 1 and 4 one more, weather 2 and 5 two more (0x1CCC90) | tyres, wind |
| 3, 4 | 2,875 and 2,874 | turbo, joints, backfire, walls |
| 5 | 2,882 | blow-off |
| 6 | 2,873 | off the road |
| 7, 9 | the car's engine, §2 | |

Every car has an object (0x4CC080, 1,260 bytes, made by 0x1CCFF0, once a frame 0x1CC590) with nine sounds:

| At | Each frame | Sound |
|---|---|---|
| +0x10 | 0x1D3030 | the engine, §3 |
| +0xC0 | 0x1D2730 | the turbo, §5.1 |
| +0x118 | 0x1D1C60 | the wind, or the ground off the road, §5.2 |
| +0x1B8 | 0x1D1600 | joints in the road, §5.3 |
| +0x240 | 0x1D0D40 | the tyres, §5.4 |
| +0x32C | 0x1CFDA0 | walls, other cars, landings, §5.5 |
| +0x42C | 0x1CEA60 | the blow-off, §5.1 |
| +0x480 | 0x1CE6B0 | the muffler's flames, §5.6 |
| +0x4D0 | 0x1CE300 | the echo in the tunnels, §8 |

All cars go through this, the player's too, but not a ghost (bit 8 of the record's +0x6A0). How loud, from which side and how high
each is heard goes by where the camera is: §6.

## 2. Which engine [C]

There are 30, five for each of six kinds: 0x3BF910 is a list of six {address, 5}, each the address of a list of five
descriptions.

**The kind** (0x1DE2A0) goes by the car database (formats/car_db.md): below 1,500 cc it is 0, unless the cylinder layout (+0x2C4) is 7 or the
displacement 0. Else by the layout:

| Layout | 0, 1 | 2 | 3, 4 | 5, 6 | 7 | above |
|---|---|---|---|---|---|---|
| Kind | 3 | 4 | 1 | 5 | 2 | 0 |

**Which of the five** (0x1DE1B0) goes by the tuning: a SPECIAL car (database +0x2E0 = 2) has the last. Else *l* is the mean of the
levels of the three engine parts (record +0x0B, +0x0D, +0x0F) + 0.05: 0 for *l* < 1, 1 below 2.6, 2 below 4.1, 3 below 5, else 4.

A **description** is read from the user's own copy of the program:

| At | Content |
|---|---|
| +0x00, +0x04 | header and body of the bank that sounds from behind (slot 7), 2,883 to 2,912 and 2,954 to 2,983 |
| +0x08, +0x0C | the same for the driver's view (slot 9), 2,913 to 2,942 and 2,984 to 3,013 |
| +0x10 | the first set: the engine as it pulls |
| +0x32C | the second set: the engine as it turns |

A **set** is a u32 volume of 127 (90 in all) and up to six layers of 132 bytes, ended by a layer with note −1: +0x00 the note (60 to
64), +0x04 eight pairs of floats {turns, volume 0 to 1}, +0x44 eight {turns, bend 0 to 16,383}. A list ends at the pair with
turns −1. Straight between two points, and level outside them.

## 3. The engine, once a frame (0x1D3030) [C]

- Turns *x* = 8,000 × mean rpm (car +0x8C0) / the rev limit's rpm (+0x500 of its figures).
- The pedal is the throttle (+0x12C), in reverse the reverse pedal (+0x130). It counts as 0 while the ignition is cut at the rev limit
  (+0x8D8) and while a gear goes in (+0x8EC above 0), unless that is from neutral (+0x8E0 = 0).
- Load += 0.25 × (pedal − load).
- The second set plays on MIDI channel 1 as program 1, at *x*, strength 1.
- The first plays on MIDI channel 0 as program 0, at *x*, strength *x* / 8,000 × (0.3 + 0.7 × load). (0x1D2ED0. Above *x* = 12,000 the
  strength takes 7,600 for *x*.)

**A set at *x*** (0x1D35C0), which counts as 8,000 at most. For each layer:
- *v* = its volume at *x* × 127, whole. At 0 the note is stopped if it sounded; otherwise it is started if it didn't, at velocity 127.
- The note's volume is *v* × 0.55, whole; its bend 8,192 + 0.75 × (the bend at *x* − 8,192); its pan the middle.

If any layer sounded, the MIDI channel's volume is the set's × strength, 127 at most.

**The view** chooses the slot: 9 from the driver's, 7 from behind. When it changes, everything that sounds is stopped (0x1DE4A4) and the
next frame starts it in the other bank.

The engine also gets a factor by record +0x28 (0.90 at 0, 0.02 more a step, 1 from 5 and for a SPECIAL car), which nothing reads.

## 4. Ours

`src/game/engine_sound.cpp` has §2 and §3, `src/game/car_sounds.cpp` §5, `src/game/car_hearing.cpp` §6; `src/audio/engine_player.cpp` and
`src/audio/car_sound_player.cpp` play them, both through `src/audio/note_player.cpp`. A frame's volumes and pitches are reached over
the next bit of sound the computer asks for, where the console jumps to them: ours, against clicks when the computer's bits and the
game's frames don't line up.

Rolling backwards over a joint is silent in the port. The original turns the negative volume into some other byte.

## 5. The other sounds of a car [C]

What each is called is [I]: it follows from what sets it off and from the recording. A note starts at velocity 127 and its pan is
the middle. *Volume* is the note's, cut to a whole number, then × 0.9 and cut again, except in §5.2's ground. The bend is given from
its middle, 8,192. Note 60 unless it says otherwise. A sound that goes on has a recording with a loop, the others end by themselves.
When the view changes everything stops (0x1CC790), and what still has a reason starts again in the other bank.

### 5.1 The turbo

**The whine** (slots 3 and 4, program 10, volume 15) goes by the boost (car +0xB90). It starts when that is above 1 and rising, and
stops below 1.2, but neither is asked for 32 frames after a start. While it sounds and the boost doesn't fall, the bend rises by
32 + 16 × the rise in boost a frame, to 8,191 at most. While it doesn't, the bend falls by 127 a frame, to 0.

**The blow-off** (slot 5, program 0, volume 127, note 60 from behind and 61 for the driver) goes off when car +0xB94 comes on, unless
it was on within the last 32 frames. Nothing happens in neutral. Only the player's car has it.

### 5.2 The wind and the ground

While a grounded wheel is on ground of kind 8 (course_ground.md), the ground sounds instead of the wind. It goes on for 8 frames
after the last such wheel, counting as one.

**The wind** (slots 1 and 2, program 1): by km/h (0x3D6C40) the volume is 0 at 0, 25 at 10 and 100 from 100, straight between. The
bend goes with the volume, at volume ÷ 127 of the way from −8,192 to 8,191 in the dry; in the wet it is always 1,882.

**The ground** (slot 6) is a set as in §3, played by 0x1D35C0 at *x* = the mean of |spin| (rad/s) of the wheels on it, or of all four
during the 8 frames, with a layer's volume × 1 instead of 0.55. The strength goes half of the way a frame to wheels ÷ 4, 0.3 at least.
The pointers to the sets are at 0x3BFF98 (program 0) and 0x3BFF9C (program 1, for the player's car); each points at the bank's
two entries, and the set is 8 bytes on. Both views have the same.

### 5.3 Joints

When either wheel of an axle gets on ground of kind 4: slots 3 and 4, program 8 for the front axle and 9 for the rear one, volume
127 × km/h ÷ 128. Again only after both have left it.

### 5.4 The tyres

**How a tyre slides**: the velocity of the car at the wheel's mount, along the wheel's heading less spin × radius, and across. The length
of the two is its slide. *Slip* is the slip ratio (wheel +0x108) of the grounded wheel that slides most, 0 unless one slides above 30
km/h.

| Sound | Slot, program, note | When | Strength |
|---|---|---|---|
| A | 1 and 2, 0, 60 | a wheel slides above 22 km/h | 0.425 + 0.425 × *n* ÷ 4 |
| B | 1 and 2, 0, 61 | slip above 0.5, so the wheels spin | 0.275 + 0.275 × *n* ÷ 4 |
| C | 6, 2 from behind and 3 for the driver | slip beyond ±0.1 | *m* ÷ 4 |

*n* counts the grounded wheels on any ground but kind 8, *m* those on kind 8. A and B need *n*, C needs *m*; without they stop at once. The
wet banks have no note 61, so B is silent there.

**Volume** = strength × 127, or 95 while slip is 0. **The bend** is the same for all three and goes a third of the way a frame to a target:
8,191 − 30 × frames for the first 15 frames that any is on; then 8,191 × slip above 0.5, and −8,191 × slip up to there. Both
are kept while none is on, and the frames and the bend start anew once none sounds any more.

**After it is over** (0x1D05B0) a sound goes on for a sixth of the frames it was on, 10 at least and 25 at most. In frame *f* of them
its bend is halfway from the shared one to 128 × *f*.

### 5.5 Walls, other cars and landings

By the flags of race_place.md §5. After a bang, and in between a scrape, some frames pass before any of this is looked at again.
All of it is in slots 3 and 4. *Loudness*(*F*) = 32 + 95 × *F* ÷ 4,500, 127 at most.

- **Another car**: *F* = 5 × the blow. A bang, program 3 + the whole of *F* ÷ 3,000 (2 at most), at loudness(*F*). Then 8, 16 or 24
  frames' rest. Of two cars that touch, only the first makes it (0x1CF6A0): a bang sets bit 8 of 0x4CC0B0, and a
  car that finds it set clears it and keeps still.
- **A wall**, only without a car: *F* = the blow × km/h ÷ 120. Above 10 the scrape sounds (program 7) at loudness(*F*), with 4 frames'
  rest; above 500 also a bang as above. The scrape ends the third time there is no wall. (0x1CEFC0)
- **A landing**: program 6, volume 127 × frames in the air ÷ 60, 127 at most. (0x1CEDC0)

### 5.6 The muffler's flames

When the gauge of physics.md §5.5 pays out (car +0x9B8): slots 3 and 4, program 2, volume 95.25 + 31.75 × what it pays (+0x9BC), 127 at
most. The flames are drawn in the same frame (race_effects.md §2).

## 6. How a car is heard [C]

Once a frame, for each car before its sounds (0x1CC590), three values are set at 0x4CC078. All effect channels but slot 0 share them
(0x1D5570), so what a car plays goes by its own. *Way* is the direction from the camera's eye (+0x420) to the car's place (body +0xD0).

- **Loudness** (0x1CC370; +0x00): *f* = (1 − (metres − 4) ÷ 128)², the bracket kept within 0 to 1. For a car behind the camera
  (*way* against the looking direction) *f*² instead. The value is the whole part of 127 × *f* × the car's own factor (+0x0C): 1 in a race.
  It is 0.75 in state 4 of the race's sound object, which event 3 brings instead of event 6; what sends that is open [?].
- **Side** (0x1CC250; +0x01): the part of *way* × looking direction (cross product) along the camera's up (+0x440), −1 to 1, right
  above 0. The value is the whole part of 64 + 64 × that, 127 at most, less 64.
- **Pitch** (0x1CC050; +0x04): (170 + *l*) ÷ (170 − *c*), with *c* the car's speed towards the eye and *l* the eye's towards the car in m/s,
  the latter from its place a frame ago (+0x4C0) × 60. The value is the whole part of 8,192 × that − 8,192, kept within
  −8,192 to 8,191. So sound goes at half its real speed.

At loudness 0 all sounds of the car are stopped (0x1CC790) and it gets no frame.

**On a note** (channel functions 0x1D5580 to 0x1D5890): × loudness ÷ 127, whole, goes on its velocity when it starts, on its volume, and in the
sets of §3 on the volume of the MIDI channel, so an engine fades with the third power. The velocity stays as it was at the start: an engine's
note that begins far away stays quiet until it begins anew. The pan gets the side added (0 to 127), the bend the pitch (0 to 16,383).

**The other car's banks** (0x1CC860): its engine is in slot 8, always the one from behind, but the driver's in races whose row has
4 at +0xED1 [?]. The rest it shares with the player's car, by the view. It has no blow-off, and the ground's set of its own (§5.2).

When the view changes, that frame has no sound at all (0x1DE4A4).

## 7. The music [C]

Ours: `src/game/race_music.*`, used by `src/game/car_run.cpp`. The race's sound object keeps three pairs of a track (formats/music.md) and a stream:
the music, the sounds of the place while one drives, and those while the race is paused. Its state is at +0x724.

| When | What |
|---|---|
| the race is ready, before the countdown (event 6; 0x1DF690) | tracks are chosen (0x1E0BC0) and begin (0x1E1520) |
| the pause menu opens (0x1DF1C0) | the music waits, the driving sounds stop, the paused ones begin |
| it closes (0x1DED70) | the music goes on where it was, the paused sounds stop, the driving ones begin anew |
| the race ends (event 11; 0x1DF020) | the result's track is chosen; what plays goes on |
| 90 frames later (event 12; 0x1DEE70) | both stop, the result's track begins, alone |

**The music** (0x1E1940), by the race row's night (+0x07) and weather (+0x06). Every track starts over from its beginning at its end.

| Weather | Tracks at | Day | Night |
|---|---|---|---|
| 0, 3 dry | 0x3D6E58, one of three by rand() | BATTLE_01 to 03 | BATTLE_06 to 08 |
| 1, 4 rain | 0x3D6E60 | BATTLE_04 | BATTLE_09 |
| 2, 5 snow | 0x3D6E68 | BATTLE_05 | BATTLE_10 |

Rivals of the paddock have themes of their own, by the kind of opponent (+0xEF8): 15 has 18, 14 has 19, 13 has 20, 10 to 12 have 21, 9 has 17, 3 has 16.
The calendar's races and the trials leave it at 0. A replay has 41 by day and 42 by night (0x3D6E70). A lone run of another mode (+0xED1 = 0)
has no music; a test run has it [I]. Not in ours yet: replays.

**The place** (0x1E1830). Sets of 64 bytes from 0x3D6E80; which one a row of the course table takes is chosen by a jump list at 0x3D7280:
rows 0 to 6 sets 0 to 6, 7 and 8 set 12, 9 to 12 sets 7 to 10, 13 to 20 set 11. A set has 32 bytes for day and for night, in each a pair of words {driving, paused}
for four kinds of weather (0x22AF60): 0; 3; 1 and 2; 4 and 5. 255 is no track. The tracks are ENV_01 to ENV_14. Set 12, the lots of rows 7 and 8, is empty.

**How loud.** The music: BGM VOLUME as everywhere (frontend.md §6.6), 0x3998 × setting / 15. The place: the same with the whole part of setting × 0.4
(0x3C0678) × *k* for the setting; *k* is 0.90, 0.92, 0.94, 0.96, 0.98 for the levels 0 to 4 of the player's WEIGHT DOWN (record +0x28), 1 above. A
volume moved in the pause menu is heard at once (0x1DEA90).

**The result** (0x1DF020). None after an end by reason 4, 5, 6 or 8 (race_rules.md §7), nor after a run by oneself. Else RESULT_WIN (43) for a win, RESULT_LOSE
(44) without one, also after giving up. In a race of the calendar or a trial, a win in first place also has the system's sound 22, once. The place goes by
points in kinds 1 and 8 and else by time, also against a rival, where no times are set and so the sound never comes.

## 8. The echo [C unless tagged]

Ours: `src/game/course_echo.*` for where, `src/audio/echo.*` for the sound itself (dev/AUDIO.md).

**Where.** Two rows of the course table have a stretch with an echo (0x1CE4F0, by the race row's +0x04), each a list of pairs of places
{area, segment} with a pair of zeros at its end: row 3 at 0x3BFFB0, row 15 at 0x3BFFC0. Both have a single pair: area 0, segments 48 to 57, and area 1, segments 12 to 37.
Row 3 is OMOTE ROKKO, row 15 HAPPOGAHARA (names 734 + row, as rows 7 and 8 are the oval and the gymkhana lot [I]). Seen in ours: on row 3 it is the tunnel by the start.

**How much** (0x1CE300). Once a frame, for each car, by the place on the line of its body's tracker (car +0x13F0), both ends of a pair inside: its own level goes up by 511
or down by 511, within 0 to 0x3FFF, so it comes and goes in 33 frames. When it changes, it becomes the effect volume of both of the sound chip's cores (0x1AAF80), left and right.
With two cars the last to change it counts. When a car's sounds are stopped (a pause, a change of view, out of hearing, the end), its level goes to 0 at once (0x1CE2B0).

**Which sounds.** Those that the banks send to the effect: bits 2 and 3 of a sample's byte +0x29 (formats/sound_bank.md §2). In all the banks of the cars every sample
has them; the system's sounds don't, but for one. The music doesn't echo: its voices, 0 and 1 of each core, are left out (0x1ACC34).

**The room.** At start-up (0x1ACC10) both cores get mode 4 of the sound library's `sceSdSetEffectAttr`, a big studio, with their effect volume at 0. Channel 10,
which plays the front end's songs (formats/sequence.md), sets it to 0xFFF while it does (0x1D6B94).
