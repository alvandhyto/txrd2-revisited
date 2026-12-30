# txrd2r

A native reimplementation of **Tokyo Xtreme Racer: Drift 2** (PS2) for modern platforms. It is not an emulator
and not a recompilation: no original code runs. All game content is read from **your own disc image** at run time.

Status: early (M2, file formats). See [docs/ROADMAP.md](docs/ROADMAP.md).

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo && cmake --build build -j
ctest --test-dir build                                      # unit tests, no game data
TXRD2R_DISC=/path/to/game.iso ./build/txrd2r_tests          # + disc tests
python3 -I tools/check_program_code.py . /path/to/game.iso  # must print nothing
```

Without CMake:

```bash
CORE="src/base/*.cpp src/disc/*.cpp src/formats/*.cpp src/vfs/*.cpp src/audio/menu_sound.cpp src/input/menu_code.cpp
      src/input/key_bindings.cpp src/menu/cursor.cpp src/menu/key_pictures.cpp src/menu/option_menu.cpp src/menu/tap_targets.cpp src/menu/touch_pictures.cpp src/input/touch.cpp src/save/*.cpp
      src/physics/*.cpp src/render/car_scene.cpp src/render/course_scene.cpp src/render/course_sight.cpp src/render/graphics.cpp src/render/soft_raster.cpp src/game/parts.cpp src/game/tuned_spec.cpp src/game/car_setup.cpp
      src/game/course_cars.cpp src/game/course_ground.cpp src/game/course_line.cpp src/game/course_walls.cpp src/game/driving_controls.cpp src/game/car_hearing.cpp src/game/race_music.cpp src/game/course_echo.cpp src/audio/echo.cpp src/game/car_sounds.cpp src/game/engine_sound.cpp src/game/race_car.cpp src/game/car_lamps.cpp src/game/race_camera.cpp src/game/career.cpp src/game/race_records.cpp src/game/race_rules.cpp src/game/race_calendar.cpp src/game/race_session.cpp src/game/rival_driver.cpp src/game/versus_race.cpp src/net/*.cpp src/game/gearing.cpp src/game/car_record.cpp src/game/parts_shop.cpp src/game/used_stock.cpp"
TESTS=$(ls tests/test_*.cpp | grep -v -e test_boot -e test_screen_view -e test_pad -e test_race_hud -e test_corner_arrows -e test_course_guide -e test_parts_motion -e test_race_results -e test_versus_room)  # those nine need SDL
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Isrc -pthread $CORE $TESTS -o txrd2r_tests
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Isrc -pthread $CORE tools/txrd2rtool/main.cpp -o txrd2rtool
```

## Run

```bash
./build/txrd2r /path/to/game.iso
```

As a Mac app, started without a Terminal: `tools/make_mac_app.sh`, see [docs/dev/MAC.md](docs/dev/MAC.md).

Controls (keyboard). These are the defaults; GAME OPTION, BUTTON CONFIG, KEYBOARD changes them, and `keyboard.txt` keeps them
(`--keys file`; `--no-extras` leaves the page out):

| Key | PS2 button | In menus |
|---|---|---|
| Arrow keys or W A S D | d-pad | move |
| Enter (also keypad Enter) | Cross + Start | confirm; also "press Start" |
| Space | Cross | confirm |
| Esc or Backspace | Triangle | back |
| R | Circle | confirm |
| F | Square | back |
| P | Start | |
| Tab | Select | |
| Q / E | L1 / R1 | |
| 1 / 3 | L2 / R2 | |
| Z / C | L3 / R3 | |

While the keyboard is in use the menus show these keys in place of the pad's buttons; press something on a gamepad and the pad's
buttons are back. `--no-extras` always shows the pad's.

PHOTO MODE in a race's pause menu takes pictures of it with a camera of your own: lens, focus, shutter, filters (docs/dev/PHOTO.md). They are
saved in `TXR Drift 2` in your pictures folder (`--photos dir`); `--no-extras` leaves it out.

Crashes count where the car is seen to touch a wall. In the original they come a little early; `--no-extras` keeps that.

Miles or km: GAME OPTION, GAME CONFIG, UNITS. The choice is kept in `extras.txt` (`--extras file`); `--no-extras` leaves the row out.

Graphics: GAME OPTION, GRAPHICS: quality, full screen, widescreen, 60 or 120 frames a second, resolution, anti-aliasing, textures, draw distance and
reflections, kept in `extras.txt` too. To begin with everything is as in the game. `--graphics name=value` sets one for a run
(`--graphics wide=1 --graphics quality=3`; the names are those of `extras.txt`, and quality 0 to 3).

VS BATTLE: main menu, VS BATTLE, HOST A RACE or JOIN A RACE: a race against one other player over a network. Both need the same build and
the same disc. The host tells the other the room's code; over the internet both are in a private network such as Tailscale, or the host's
router forwards UDP port 47624 and the other types its public address. More in docs/dev/ONLINE.md; `--no-extras` leaves it out.

Sound: the menu plays its sound effects; `--mute` turns sound off. Headless runs are silent unless `--sound`.

Saves: the game saves by itself after every change (docs/dev/APP.md "Autosave"); GAME OPTION's SAVE / LOAD SYSTEM DATA use memory cards emulated as folders, in the PS2's own format
(`memcards/card1/` beside the disc image, or `--cards dir`); see docs/formats/memcard.md. No PS2 card is needed: the first
save makes the folder, and the next start loads it, so CONTINUE is there again. The log's `saves:` line says which folder is used.

TUNE UP's TEST RUN drives the garage's current car on any course. PAUSE goes back. The keys have the functions of BUTTON CONFIG:

| Key | Function | Key | Function |
|---|---|---|---|
| Up arrow, W | accelerate | E / Q | shift up / down |
| Down arrow, S | brake; a second tap reverses | V | change the view |
| Left / right arrow, A / D | steer | C | look back |
| Space | hand brake | 1 | passing light |
| R | reverse | Z | lights |
| P | pause | H | hazard lights |

On a gamepad SELECT is the hazard lights. Gamepads map by button position (south = Cross, east = Circle, north = Triangle, west = Square), the triggers are L2 and
R2, and the left stick moves in menus.

Touch screen: `--touch` shows on-screen controls (docs/dev/TOUCH.md). iPhone: `tools/make_ios_project.sh` makes the Xcode project
(docs/dev/IOS.md).

Headless (no window), for scripts and checks:
`./build/txrd2r game.iso --headless --size 640x480 --frames 120 --shot frame.png [--press 60:start]`

## Tool

```
txrd2rtool info <iso>                                   disc identity, executable, archive summary
txrd2rtool ls <iso> [dir]                               files on the disc
txrd2rtool toc <iso> [first [count]] [--magic]          BUILD.TOC entries
txrd2rtool extract <iso> <out-dir> [first [count]] [--stored]
txrd2rtool extract-file <iso> <path-on-disc> <out-file>
txrd2rtool tex <iso> <out-dir> [first [count]] [--list] [--opaque]   TIM2 textures -> PNG
```

Keep anything you extract outside this repository.

## Docs

- `docs/FORMATS.md`, `docs/formats/`: disc file formats
- `docs/specs/`: research specs of the original's behaviour
- `docs/behaviour/`: player-facing description of each system
- `docs/dev/`: how our implementation works
- `docs/REVERSE_ENGINEERING.md`: the method
- `docs/dev/RE_TOOLS.md`: the analysis tools in `tools/re/`
