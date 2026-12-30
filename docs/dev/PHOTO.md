# Photo mode: how ours works

An addition of the port, after Gran Turismo 4's Photo Mode; the original has none, and `--no-extras` leaves it out. PHOTO MODE is in the
pause menu of every race and run, before RETIRE. VS BATTLE has none, because the race goes on there under its menu. It shows the moment
of the pause from any side, through a lens the player sets, and saves pictures of it. Going back leads to the pause menu, and the
race is as it was.

Code: `src/game/photo_camera.*` (camera, settings, views; no drawing), `src/game/photo_mode.*` (panel, controls, files),
`src/render/gpu_photo.*` with `shaders/photo*` (adds pictures up), `CarRunMode::take_photos` (draws the race for it). Tests: `tests/test_photo.cpp`,
and one each in `test_touch.cpp`, `test_pad.cpp` and `test_race_hud.cpp`.

## Settings
| Row | Choices |
|---|---|
| LENS | 18 to 200 mm, as on 24 x 36 mm film |
| APERTURE | OFF (everything sharp), f/16 to f/1.4 |
| FOCUS | AUTO: the car's side in the middle of the picture, else the car; or 1 to 100 m |
| SHUTTER | FREEZE, 1/500 to 1/15 s |
| PANNING | ON: the camera goes along with the car, and the road streaks; OFF: it stands still, and the car does |
| EXPOSURE | -3 to +3 stops |
| FILTER | NORMAL, VIVID, MATURE, MONOCHROME, SEPIA, WARM, COOL |
| VIGNETTE | darker corners |
| TILT | the camera on its side, -90 to 90 degrees |
| SHAPE | SCREEN, 16:9, 3:2, 4:3, 1:1, 2:3, 9:16 |
| CAR | in races against a rival: which car the camera goes around |

They begin anew with each visit.

## Controls
| | Keyboard and mouse | Pad | Touch |
|---|---|---|---|
| Settings | arrows | d-pad | d-pad, or tap a line, and again to step it on |
| Around the car | W A S D, left drag | right stick | drag |
| Move aside | I J K L, right drag | left stick | two fingers |
| Distance | 1 3, wheel | L2 R2 | pinch |
| Tilt | Q E | L1 R1 | its row |
| Take a photo | Enter, Space | CROSS | CROSS |
| Without the panel | F | SQUARE | HIDE; a tap brings it back |
| Back | Esc | TRIANGLE, START | TRIANGLE |

In the menus W A S D are the d-pad too, so `PadState::letter_dpad` says which of its buttons only the letters press, `letter_move` is I J K L,
and `view` what a mouse or fingers dragged. The eye stays 12 cm over the ground, 1 to 25 m from its point, and the point within 15 m of the car.
It starts at the side of the car that has road under the camera.

## The picture
Focus and motion aren't an effect laid over a finished picture. The race is drawn many times, each from another place on the lens, at another
moment while the shutter was open, and a part of a pixel aside (`photo_view`); `GpuPhoto` adds the light of all up and shows the mean. The
first view is the plain one, so a camera on the move shows that alone.

- The lens: `through_lens` moves the eye within the aperture and slants the axes, so that what is in focus stays where it is.
- The shutter: `CarRunMode` keeps the last six ticks that moved the cars (`past_`), and `sight_ago` gives the moments between them. The
  longest exposure is four ticks. Smoke and spray only go back one tick, as they do in a race's own pictures.
- Light: the views are added as light rather than as the colours of the screen, so out of focus lamps stay bright. One view alone comes out as it went in.
- How many: 24, and more the larger the blur is on the picture, up to 256 (`views_wanted`).
- The preview gathers 2 to 4 views a picture while nothing changes. Exposure, filter and vignette don't need new ones.

## The files
A photo is drawn anew, 3840 pixels on its longer side (2880 on a phone; 2560 or 1920 where the graphics card has no room), and written as PNG
beside the game. TRIANGLE calls it off while it is taken. They go to `TXR Drift 2` in the player's pictures; on a phone into Photos, which asks
once, or into the game's folder in the Files app when the answer is no. `--photos dir` names another folder, `--photo-size n` the longer side.

## Not in it
Photos in places of one's choice, as GT4's Photo Travel has them, and photos of a finished race: the port has no replays.
