# Touch controls: how ours work

An addition of the port, for phones (IOS.md). `--touch` shows them on any system; there the mouse is the finger.

Code: `src/input/touch.*` (what is where and what the fingers give, no SDL), `src/menu/tap_targets.*` (tapping a menu's choices),
`src/menu/touch_pictures.*` and `touch_view.*` (our own drawings, as coarse as the original's pictures), `src/app/main.cpp`
(events, once a tick). Tests: `tests/test_touch.cpp`.

## What is on the screen
Everything is measured in heights of the window from its top left corner. A mode says what it needs (`Mode::touch_use`):

| Use | Left | Right |
|---|---|---|
| `Menu` | d-pad, L1, L2 | CROSS (OK), TRIANGLE (back), START, R1, R2 |
| `Pause` | the same, and the way of steering | the same |
| `Drive` | steering; lights, passing light | accelerator, brake, hand brake (P); pause, view, look back |
| `DriveManual` | the same | and the two buttons of a manual gearbox |
| `Skip` (movies) | a tap anywhere is START and CROSS | |

- On a phone the menus' 4:3 picture stays free. In a race the panels and meters stay by the middle
  (`Renderer2D::keep_sides_free`) instead of going to the sides of a wide window, which the controls need.
- They go when a pad or a keyboard is used; the next touch brings them back and does nothing else.
- A finger that is down when the screen's use changes counts again only once it was lifted.

The pictures (`touch_pictures.cpp`) are ours, in the style of the game's: squares with dark shapes and a little gold like the
menus' icons for driving; round grey buttons that turn gold inside, and the help bar's colours for CROSS and TRIANGLE, for the menus.

## Steering
Chosen in GAME OPTION, BUTTON CONFIG, TOUCH SCREEN, or with the button at the left of the pause menu; kept in `extras.txt`
(`TouchSettings`: `steering = TOUCH|SLIDER|GYRO`, `gyro = FAR|NORMAL|SHORT`).
- **TOUCH** (to begin with): two buttons. The whole left half below the small buttons counts, split between the two, and a thumb can
  slide from one to the other. Full lock each way; how fast the wheels follow is the original's, as with the d-pad.
- **GYRO**: the phone is turned like a wheel. `TiltSteering` takes which way is up from SDL's accelerometer and gyroscope; level is
  straight ahead however far the phone leans back, 1.5 degrees around it do nothing, and GYRO TURN sets where full lock is: 45, 30
  or 20 degrees. The sensors run only while driving. Without a sensor there are TOUCH's buttons.
- **SLIDER**: as below.

## Driving
- SLIDER's steering begins where the thumb lands, anywhere in the left half below the small buttons. 0.16 heights from there is full lock;
  beyond it the middle comes along, so the way back begins at once. The value goes to the game as the left stick
  (`stick_for_steering` leaves out the stick's dead part), so all that follows is the original's (specs/driving_controls.md).
- The pedals and buttons are functions as keys give them (`PadState::key_functions`): BUTTON CONFIG doesn't move them, and a second
  tap on the brake, or the brake when standing, reverses. They are on or off.
- A thumb between two pedals presses both: accelerator and hand brake.

## Menus
- The buttons are the pad's. A swipe over the picture is the d-pad: the finger pulls, so to the left is RIGHT.
- A tap on a choice moves the cursor there; a tap on the choice under the cursor confirms. In a YES/NO window and on the
  letters' keyboard one tap does both; a message goes with a tap anywhere.
- The pages know nothing of it: `FrameCursor::advance` offers the frames of its group each frame, and `TapTargets` turns a tap into
  the d-pad's presses that lead there. If the cursor doesn't follow within 24 frames it tries the other axis once and gives up.
  Where a page has no single `FrameCursor` for a list it makes the offer itself (GAME OPTION, the pause menu).

## Scripts
`--tap F[-G]:x,y[>x2,y2]`: a finger from frame F to G, moving to the second place, in shares of the window (0 to 1).

`--tilt <degrees>`: the phone turned that far to the right, for GYRO.

## Known gaps
- NEW CAR DEALER, NUMBER PLATE and the KEYBOARD page have no `FrameCursor`: d-pad, buttons and swipes only.
- No choice of layout or size, no vibration. GYRO has only had made-up readings so far.
- Only seen with scripted fingers and with the software and Vulkan renderers, never on a phone yet.
