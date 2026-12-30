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
| `Drive` | steering; lights, passing light, hazard lights | accelerator, brake, hand brake (P); pause, view, look back |
| `DriveManual` | the same | and the two buttons of a manual gearbox |
| `Edit` | all of driving's controls, to be moved, and the editor's own buttons | |
| `Photo` (PHOTO.md) | d-pad; the picture turns, moves and grows with one finger or two | HIDE, CROSS, TRIANGLE |
| `PhotoAlone` | the same without buttons; a tap brings the panel back | |
| `Skip` (movies) | a tap anywhere is START and CROSS | SKIP, which shows that it works |
| `Watch` (what the original doesn't let one skip: the logo and the boot pictures) | | |

- On a phone the menus' 4:3 picture stays free. In a race the panels and meters stay by the middle
  (`Renderer2D::keep_sides_free`) instead of going to the sides of a wide window, which the controls need.
- They go when a pad or a keyboard has been in use for five seconds without a touch (`TouchPresence`); the next touch brings them back
  and does nothing else, except in a movie, which it skips. Playing with both keeps them on the screen.
- They are drawn beside the 4:3 picture, where SDL's GPU renderer lost them whenever a menu had cut something off in the same frame, for
  example while the main menu's background changes: `Renderer2D::clear_clip` keeps a clip rectangle as large as the viewport (round 84).
- A finger that is down when the screen's use changes counts again only once it was lifted.

The pictures (`touch_pictures.cpp`) are ours, in the style of the game's: squares with dark shapes and a little gold like the
menus' icons for driving; round grey buttons that turn gold inside, and the help bar's colours for CROSS and TRIANGLE, for the menus.

## Steering
Chosen in GAME OPTION, BUTTON CONFIG, TOUCH SCREEN; kept in `extras.txt`
(`TouchSettings`: `steering = TOUCH|SLIDER|GYRO`, `gyro = FAR|NORMAL|SHORT`, `touch_opacity = 40%|60%|80%|100%`).
- **TOUCH** (to begin with): two buttons. The whole left half below the small buttons counts, split between the two, and a thumb can
  slide from one to the other. Full lock each way; how fast the wheels follow is the original's, as with the d-pad.
- **GYRO**: the phone is turned like a wheel. `TiltSteering` takes which way is up from SDL's accelerometer and gyroscope; level is
  straight ahead however far the phone leans back, 1.5 degrees around it do nothing, and GYRO TURN sets where full lock is: 45, 30
  or 20 degrees. The sensors run only while driving. Without a sensor there are TOUCH's buttons.
- **SLIDER**: as below.

## Button layout
TOUCH SCREEN's BUTTON LAYOUT opens an editor (`OptionState::Layout`, `TouchUse::Edit`) with every driving control, the gearbox's too:
- A finger drags a control and chooses it. A second finger anywhere pinches it, or - and + change it by 10 %, from 50 to 200 %.
- HIDE takes a control away for driving, but not steering, accelerator, brake or pause. RESET asks once more (SURE), DONE goes back.
- `TouchLayout` keeps for each control how far it is from its first place, in thousandths of the window's height, its size and
  whether it is hidden, as `touch_<name> = x,y,size,hidden` in `extras.txt`; only what was changed is written. R1 DEFAULT on the
  page and ALL DEFAULT reset it too.
- The area around the steering is the half of the screen its buttons are in; with one button in each half only they steer.
  A larger slider needs a longer way to full lock.

### The race's display
The same editor moves the parts of a race's display (`HudPiece`), only where the touch controls are on the screen: a Mac's stays as it is.
- The parts: the panel's left side (car or points) and right side (times), COURSE GUIDE, the course bar, the meters of the view from
  behind, the driver's, the tyre and brake bars, the mirror, and the FPS counter if it is on. All can be hidden.
- `HudSample` draws them in the editor with the race's own code (`RaceHud::Setup::sample`: the meters of both views), without the page's name
  and help bar, whose places they have. `hud_control` has each part's rectangle of the 640x448 screen, which the frame and the finger go by.
- TURN, there while the course bar is chosen, lays it on its side with the start at the left. It has a picture of our own then
  (`draw_lying_bar_picture`): the game's has its ends cut for standing up, which looks crooked lying down.
- `hud_moves` makes a `HudMove` of each: `ScreenView::lean` says what an item belongs to and `Renderer2D::put` applies it to what follows,
  anywhere in the window. The mirror's picture is moved and drawn at its new size.
- In `extras.txt` as `touch_hud_<name>`, with a fifth number, 1, when turned.
- Not movable: the spirit bars, the points of a drift, the countdown and other announcements, the arrows of the bends.

## Driving
- SLIDER's steering begins where the thumb lands, anywhere in the left half below the small buttons. 0.16 heights from there is full lock;
  beyond it the middle comes along, so the way back begins at once. The value goes to the game as the left stick
  (`stick_for_steering` leaves out the stick's dead part), so all that follows is the original's (specs/driving_controls.md).
- The pedals and buttons are functions as keys give them (`PadState::key_functions`): BUTTON CONFIG doesn't move them, and a second
  tap on the brake, or the brake when standing, reverses. They are on or off.
- A thumb between two pedals presses both: accelerator and hand brake.

## Menus
- The buttons are the pad's. A swipe over the picture is the d-pad: the finger pulls, so to the left is RIGHT.
- A tap on a choice moves the cursor there; a tap on the choice under the cursor confirms, or takes the next setting on the pages
  whose rows are settings (GAME CONFIG, GRAPHICS, TOUCH SCREEN). In a YES/NO window and on the
  letters' keyboard one tap does both; a message goes with a tap anywhere.
- The pages know nothing of it: `FrameCursor::advance` offers the frames of its group each frame, and `TapTargets` turns a tap into
  the d-pad's presses that lead there. If the cursor doesn't follow within 24 frames it tries the other axis once and gives up.
  Where a page has no single `FrameCursor` for a list it makes the offer itself (GAME OPTION, the pause menu).

## Scripts
`--tap F[-G]:x,y[>x2,y2]`: a finger from frame F to G, moving to the second place, in shares of the window (0 to 1).

`--tilt <degrees>`: the phone turned that far to the right, for GYRO.

## Known gaps
- NEW CAR DEALER, NUMBER PLATE and the KEYBOARD page have no `FrameCursor`: d-pad, buttons and swipes only.
- The menus' buttons can't be moved. No vibration. GYRO has only had made-up readings so far.
- Only seen with scripted fingers and with the software and Vulkan renderers, never on a phone yet.
