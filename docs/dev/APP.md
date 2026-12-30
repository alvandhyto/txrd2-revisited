# The app: how ours works

Code: `src/app/main.cpp`, `src/game/`, `src/render/`, `src/input/`. Targets: `txrd2r` (the game),
`txrd2r_game` (library).

## Start-up
1. Open the ISO, identify the release (refuse unknown discs), open the archive, build the VFS (`--mods` adds
   override directories).
2. Start SDL (video and gamepads) and create a resizable window with an SDL renderer. On macOS that uses Metal,
   on Windows Direct3D, on Linux Vulkan or OpenGL.
3. Enter the mode loop in `INITIALIZE`, like the original (specs/boot.md §1).

Touch controls: TOUCH.md. The iPhone app: IOS.md.

## Main loop
- Game logic ticks at a fixed **60 Hz**. There is one picture after each, with vsync on, or more with FRAME RATE at 120 ("More pictures than ticks").
- After a stall, at most 4 ticks catch up, so the game slows down instead of spiralling.
- Input is sampled once per tick into a DualShock 2 `PadState`. Modes only ever see that, never SDL events
  (`src/input/pad.cpp` maps keyboard, gamepad buttons, sticks and triggers). `PadState::gamepad` is the same without the keyboard. `PadState::controllers` is 2 when a
  second gamepad is connected. The keyboard's driving functions come beside the pad, in `PadState::key_functions`. Front-end modes reduce it to one menu code per frame with `MenuCodeReader`.
- Modes mirror the original's: `ModeId` uses the original ids, and `modes().request(next)` behaves like the
  original's `set_next_mode` (switch after the frame; 6 = quit).

## Rendering (front end)
- Modes draw in the PS2's **640×448** screen space.
- The renderer maps that onto the largest **4:3** area of the window (the PS2 drove a 4:3 TV; races can fill it all, "Graphics settings"), at the window's real
  pixel resolution with bilinear sampling. There is no 640×448 intermediate buffer.
- TIM2 pictures are decoded from the VFS on first use and cached as textures (`PictureRef` = entry, offset,
  picture).
- Screen layouts draw through `Renderer2D::draw_strip`, one triangle strip per sprite or polygon
  (`SDL_RenderGeometry`), so rotated and scaled sprites and per-vertex colours need no extra code.
- The dev VM builds the app with `-DSDL_UNIX_CONSOLE_BUILD=ON` (no X11 or Wayland headers there); headless runs
  don't need a display.

**Renderer (2026-12-14).** With a GPU, the app runs SDL 3.4's GPU renderer (`SDL_CreateGPURenderer`) on an SDL_GPU
device (Vulkan / Metal); the 2D front end keeps the `SDL_Renderer` API on top of it, and 3D (the dealer car,
`GpuCarRenderer`) draws on the same device (dev/RENDER3D.md "GPU renderer"). Headless runs, `TXRD2R_NO_GPU=1` and
machines without a usable GPU use SDL's ordinary renderer (software when headless) with the 3D drawn in software, so
screenshots and tests run anywhere. GLES fallback: not done.

## Headless runs
`--headless` uses SDL's offscreen video driver and software renderer: no window, no GPU needed. Use it with:
- `--frames N` to stop after N ticks,
- `--shot out.png` to save the last frame,
- `--press F:button` for scripted input,
- `--controllers 1|2` to pretend one or two controllers are connected (with `--no-extras` the main menu's VS BATTLE needs two),
- `--host [port]` or `--join where` to go straight to a room of VS BATTLE (ONLINE.md); a headless run then keeps to the clock,
- `--mode homemenu` (or `title`, `movie`, …) to start in a mode instead of `INITIALIZE`,
- `--mode car_run --run course:way:weather:night` to start on a course (course as TEST RUN counts them, way 0 or 1, weather 0 to 5 as in specs/frontend.md §21,
  night 0 or 1) in card 1's current car; this needs the GPU, so leave out `--headless`,
- `--mode car_run --race rank:number:night:weather` to start in a race of the Conquest instead (rank 0 NORMAL, 1 ADVANCE, 2 MASTER, the number from 0 as
  in formats/race_table.md §1, the save's weather), whether it is open or not; it isn't paid,
- `--press F-G:button` to hold a button from tick F to G,
- `--timing` to log what a picture costs the processor and the graphics chip, in ms, the mean of 60 (it needs the GPU; it waits for each picture, so the
  rate it runs at says nothing),
- `--cards dir` to put the emulated memory cards elsewhere (default: `memcards` beside the disc image, whatever the current folder;
  a `memcards` in the current folder is used if only that one has a save; card 1 is `dir/card1`).

## Memory cards
Saves are written as the PS2 writes them (formats/memcard.md), one folder per card: `memcards/card1/` holds save
folders such as `BASLUS-21394-SYS.00/` with `icon.sys`, `icon.00` and the data file. A save folder exported from a
real card can be copied in, and ours copied out. `SystemDataStore` (`src/save/system_data.hpp`) is GAME OPTION's
LOAD / SAVE SYSTEM DATA; `SystemDataJob` (`src/save/system_data_job.hpp`) is the save job's statuses and answers,
and page 1 (`src/game/system_data_page.cpp`) shows them (specs/frontend.md §8).

### Autosave
An addition of ours: the game saves by itself into the same system data, on every build. `Autosave` (`src/save/autosave.*`) looks at the
save state (but for the time played) and the settings every 15 ticks and saves once a change has stood for one look; whatever changes them is covered, no page has to
ask. It saves at once when the mode changes (back from a race, which is paid as HOMEMENU begins), when a phone's app goes out of sight, and
at the end. It never saves between two steps of one thing: `FrontEndPage::settled()` is false while a dealer's car is in the garage and not paid for.
- **Only its own save.** `SystemDataStore::autosave` replaces the save this game was loaded from or last saved to, and compares the card with
  it each time. After NEW GAME with another save on the card, after a save that couldn't be loaded, or when the file was changed from outside,
  it waits until the player uses SAVE SYSTEM DATA (or END GAME's "Save?") once. With no save on the card a new game is saved from its start.
- **Whole at any moment.** `replace_whole_file` writes beside the file, waits for the disk and renames; a first save is made as a folder beside its
  place. `tests/test_save.cpp` kills a saving program 150 times.
- **Copies.** Before a run first replaces a save, and before another game does, the old one goes to `backups/<date>_<time>/` beside
  `card1/`; the newest 20 stay. To go back, close the game and put the `BASLUS-21394-SYS.00` folder from there into `card1/`.
- **Told** at the top of the menus (`AutosaveNotice` in main.cpp): AUTOSAVED (again after 10 s at the earliest), AUTOSAVE FAILED, or that it waits.
- END GAME leaves out "Save?" while autosave keeps up.
- Runs by a script (`--headless`, `--frames`, `--press`, `--tap`, `--race`) don't autosave; `--autosave` and `--no-autosave` decide it.

### Save editor
An addition of ours, hidden: in Conquest's menu (KAIDO WORLD, by day or by night) UP, UP, DOWN, DOWN, LEFT, RIGHT, LEFT, RIGHT, START. The
same on every device: with the keyboard START is P, on a touch screen the d-pad (or swipes) and START beside the picture.
- `SaveEdit` (`src/game/save_edit.*`) has the values and the code, `SaveEditor` (`save_editor.*`) the window. OK writes what was changed
  into the save state, which autosave then sees; CANCEL leaves everything as it was. No other byte of the save is touched.
- **Values:** the money (+0xD70, thousands of CP), the fans (+0xD6C), the race level (the points +0xD0B4 a level starts with), the wear
  of the car driven (record +0xC8) and the weather dolls (+0xCDC; only all four, and none is taken away).
- **Left out:** the open courses (+0x49C4). The stage, the messages, the letters and the rivals follow from them (specs/progress.md), so
  opening them by hand would skip the story's events.
- To go back to a save from before, see "Copies" above.

This is how screens are checked in the dev VM and how future screen tests will run.

## Driving
`src/game/car_run.cpp` is the game's `CAR_RUN`. TEST RUN and the race entry hand over to it (`GameContext::test_run`, and `race` for a race), with the garage's current car. Each
tick: the controls (specs/driving_controls.md), the car and the ground (specs/physics.md, course_ground.md, course_walls.md), the camera
(specs/race_camera.md). Walls stop the car's own outline where the scenery stands, not the original's box at its unseen walls (course_walls.md §7; `--no-extras` keeps those). VIEW CHANGE changes the view, PAUSE opens the game's pause menu (specs/race_hud.md §5), and its RETIRE
ends the run. So does the goal, or whatever else ends the race (specs/race_rules.md): the car brakes by itself and the picture goes dark. RETRY in the
pause menu starts the same race over as if the attempt had never been; only VS BATTLE has none. PHOTO MODE there is ours (PHOTO.md). After a
race the results show and a menu to leave them (specs/race_results.md); then the page it came from is back.
The course and the car are drawn on the GPU (dev/RENDER3D.md); without one a line of text says so.
The meters and the countdown are the game's (specs/race_hud.md); the car is held until GO.
A race of kind 3 or 4 has a second car: `RaceSession::rival` is its row, `RivalDriver` drives it (specs/rival_driver.md), `CourseCars` lets the two
touch, and the referee ends the race by the gap between them. Both are drawn the same way, also in the driver's mirror.
Placeholders: no replay after a race. Races don't wear the car.

## Known gaps
- Boot order (specs/boot.md §4): `INITIALIZE` → `HOMEMENU` page 1 (the autoload) → `MOVIE` (the original's queue:
  `CRAVE.PSS`, the pictures, then the opening and title looped until Start/Circle/Cross) → `HOMEMENU` page 15.
  Placeholder: 0x31E230, called when the title is skipped, isn't traced.
- Page 0, the name entry (frontend.md §9, `src/game/name_entry_page.cpp`): keyboard, 10-letter name, Bs, End
  (`K_taro` when empty), Start → End, Back, the "Is this account name OK?" question; YES plays `02_CNQOP.PSS` and
  opens page 12. YES sets the save state's Conquest flag and name (so CONTINUE lights up; a SYS save keeps them).
  Placeholders: the grid navigator's wrapping [I]; where the screen's animations put the gold bar and "@kaido"
  is unverified; the rest of the new-game set-up (seven routines) isn't done.
- Page 12, the Conquest hub (frontend.md §10, `src/game/conquest_hub_page.cpp`): status panel, the HOME bar (8
  icons when the save's theater flag is set, else 7), the enabled mask (SHOP, OPTION, END GAME only while the
  "no car yet" event exists), help texts, the frame pulse, Back → END GAME, the messages (the tutorial: kinds and
  pages from the original's tables; the window closes and opens per page) and END GAME → "End Conquest Mode?" (NO
  first) → "Save?" (YES: page 1 with a save job, NO: main menu). The panel shows the titles, the fans, the car
  and what is waiting to be read; its picture goes with the cursor. In the morning the
  news show comes first (`src/game/news_show.*`).
- Page 13, the Conquest at night (frontend.md §27, the same class): GO NIGHT TIME and GO DAY TIME change the hour, the
  weather and all that comes with a new day (progress.md, `src/game/new_day.*`, `src/game/progress.*`), and TODAY'S
  BATTLE stands between a night and the next morning. A save the port made before 2026-12-23 gets what it lacks when
  the hub opens. MYSTERIOUS SHOP isn't there yet.
- Page 39, SHOP (frontend.md §11, `src/game/shop_page.cpp`): background and SHOP bar with their entrance
  animations, the five shops (names 992+, help 3046+), the frame pulse, the starting cursor by the shop returned
  from, mask "dealers only" while the "no car yet" event exists, Confirm → pages 20 / 46 / 45 / 24 / 8, Back →
  page 12. Placeholders: the rival encounter (state 1) and its question (state 2); Back to page 13 (save byte +0xD14) isn't modelled.
- Pages 8, 7 and 6, DRESS UP SHOP (specs/dress_up_shop.md): `src/game/dress_up_page.cpp` is the shop and CUTTING SHEET TUNE, with the designs
  in `decals.*`; `sponsor_stickers_page.cpp` is STICKER TUNE, `body_colour_page.cpp` BODY COLOR CHANGE; `colour_sliders.hpp` is in both of
  the colour screens. All are `NetPage`s; the car is a `CarView` that is built anew when its record changes (about 10 ms).
- Page 20, NEW CAR DEALER (frontend.md §12, `src/game/car_dealer_page.cpp`): maker (only makers with stock) →
  car (left/right; PRICE from the car database with the sale days) → the CASH / TRADE / CANCEL window with
  "… will be purchased." → "Switch to this car?" → back to the shop. CASH checks the money and the garage.
  Buying spends the CP, appends the car to the save's garage list, takes it out of the stock, ends the "no car yet"
  event (so Kaido World's icons all light up) and makes message 1 ("Woo! Got your new ride eh?") due. Car data:
  `src/formats/car_db.cpp` (formats/car_db.md). The car step is drawn as the real game's showroom (2026-12-12: backdrop, turning car on a mirror floor
  with shadow, spec row and "No. n/ N" as text in our layout; logo, day panel, dot row and dealer colours missing).
  Before that the car turned in the circle (2026-12-11, dev/RENDER3D.md: software
  3D into a streaming texture; camera, turn speed and light are placeholders). Placeholders: maker, name, model code
  and the player's CP are written as text in a layout of ours; the original's selector and window widgets,
  animations and frames aren't used; no body colour (colour 0), no TRADE, no licence plate; after a purchase the
  page returns to the shop [I]. Save side (`SaveState`): money +0xD70 (2,000 at a new game), stock +0x3BE0 (from
  the event list, frontend.md §13.3), garage nodes/records; the free-slot search
  is ours [I].
- Page 45, TUNED CAR DEALER (`src/game/tuned_car_dealer_page.cpp`, frontend.md §22): the whole page with the game's 18 states, buying for
  cash or with a trade-in, STATE CAR's sheets, and the ways to pages 42, 25 and 21 and back. Walked through without the app; not yet
  seen next to the game. PLACEHOLDERS: the sheets don't slide; TRADE with an empty garage is refused.
- Car records and prices live in `src/game/car_record.cpp`: a new car's record, the ready-made cars, `car_price` with the game's eight modes,
  `buy_record`, `strip_parts`, `leave_garage`. The SPEC and EQUIPMENT sheets and the cars' arrows and dots are
  shared with PLAYER'S CAR in `src/game/car_panels.cpp`.
- Pages 24 and 8 (the other shops) aren't written: asking for them logs it and the shop stays.
- Page 10, GARAGE (`src/game/garage_page.cpp`, frontend.md §14): backdrop, the current car turning, the day /
  money header, the 9-icon bar with its entrance animation, the spec row, confirm to the items' pages (placeholders
  for now) and Back. The turning car and the spec row are shared with the dealers (`src/game/car_view.*`).
  PLACEHOLDERS: the exit animation 724 only plays during the frame(s) before the page changes; no car is shown when
  the save has no current car (the game shows a record at +0x3880); the viewer's settings 2–15 aren't modelled.
- Page 25, PLAYER'S CAR (`src/game/player_car_page.cpp`, frontend.md §15): the car browser (left / right through the
  garage, the 3D car, the logo, "No. n/ N" and its dots, the spec row), the CHANGE CAR / STATE CAR bar, "Ride in this
  car?" (YES makes the car current), the car list on R1 (7 rows: drive, maker, model code, paint swatch, name, miles,
  price, current-car mark; scroll thumb; up / down, L2 / R2 a page) and its SORT menu (the game's seven orders), and
  STATE CAR's SPEC, EQUIPMENT and PARTS sheets (left / right; up / down for EQUIPMENT's four pages; PARTS: up / down
  a row, L2 / R2 ten rows, "Equip" on the viewed car's fitted parts). Parts ids, names and values live in
  `src/game/parts.cpp` (specs/parts.md), shared with the parts shop. The tuned values come from
  `src/game/tuned_spec.cpp` (specs/parts.md §6). PLACEHOLDERS: PARTS lists every owned part less categories 4, 35 and 38 (two run-time
  masks of the game's filter aren't traced); exit animations; the dimming behind the sort menu.
- Page 24, PARTS SHOP (`src/game/parts_shop_page.cpp`, frontend.md §24): buying and selling; the rules are in
  `src/game/parts_shop.cpp` (specs/parts.md §7), the screens it has in common with PARTS LIBRARY in `src/game/parts_screens.hpp`.
  `src/game/parts_motion.cpp` has the lists' slides and the R1 HELP pages (§24.6, §24.7). `open` starts a screen's way in, `close` its way out with what
  comes after it; the page keeps showing the old screen, unfilled, until then. That is `PartsPage` (`src/game/parts_page.cpp`), the base of both pages.
- Page 44, TUNE UP (`src/game/tune_up_page.cpp`, frontend.md §16): the bar (SETTINGS … TEST RUN) over the turning
  current car, confirm to the item's page with the game's refusals (ROM SETTINGS, PARTS LIBRARY, NUMBER PLATE) in the
  message window, back to the garage. PLACEHOLDERS: the pages behind the items; the panel 19,565; the spec row.
- Page 23, PARTS LIBRARY (`src/game/parts_library_page.cpp`, frontend.md §17): EQUIPMENT's eight category sheets, SCRAP PARTS (the shared parts list,
  `src/game/parts_list.cpp`, also used by STATE CAR's PARTS; how many, YES/NO). EQUIPMENT fits parts from the
  inventory (rows, lists, each part's further questions, the tyres' and wheels' own lists, §17.9) with the picture beside the list
  (§17.8); TAKE OFF PARTS clears a row or ALL. What both do to the inventory and the settings is `fit_part`, `take_off_part` and
  `swap_inventory` in `src/game/parts.cpp` (parts.md §5). The spec row shows the car with the part under the
  cursor (frontend.md §12.5). Animations, slides and R1 HELP: frontend.md §17.10.
- Page 42, TEST RUN (`src/game/test_run_page.cpp`, frontend.md §21): the kind of course, the course with its looping movie
  (`MoviePlayer` with `loop`, drawn at a place), way round, weather, time and shift assist. PLACEHOLDER: no race, so YES or NO
  leaves the settings in `FrontEnd::test_run` and returns; further courses only open with a save that has them.
- Page 11, GO PASS (`src/game/go_pass_page.cpp`, frontend.md §23): the course selection and changing tyres. The looping course
  pictures are shared with TEST RUN (`src/game/course_picture.cpp`).
- Page 9, the parking areas (`src/game/parking_page.cpp`, parking.md): five lots in 3D (`src/game/lot_view.*`, formats/parking_lot.md) with the cars
  of who waits there, and the races against them.
- A prize that was won (`src/game/prize_view.*`, formats/prize_model.md): in 3D, on the parking areas and the race entry page. It needs SDL's GPU renderer.
- Page 43, TIE-UP SPONSOR (`src/game/sponsor_page.cpp`, sponsors.md): the contracts and the test for a new one, from the hub and from the parking areas.
  `RaceSession::own_record` is the car lent for it, `back_page` where the race returns to; `src/game/sponsors.*` keeps the contracts in the save.
- Page 36, RIVAL INFO (`src/game/rival_info_page.cpp`, `src/game/rival_list.*`, rival_info.md). A companion's car can be driven: whoever needs the car in use
  asks `SaveState::driven_record()`, not the garage.
- The sponsors' team (`src/game/sponsor_team.*`, team.md) works in the morning (`new_day.*`). `src/game/rival_challenge.*` is "RIVAL ENCOUNTER!!", used by the shop page and GO PASS.
- Page 16, MYSTERIOUS SHOP, and page 5, DOLL (`src/game/mysterious_shop_page.cpp`, `src/game/doll_page.cpp`, `src/game/weather_dolls.hpp`,
  weather_dolls.md): four dolls that fix the weather of the next day or night.
- Pages 3, 18, 17 and 19, CONNECTION NET (`src/game/connection_page.cpp`, `news_page.cpp`, `boards_page.cpp`, `mail_page.cpp`; connection_net.md): the news, the
  boards and the letters. What they share is `net_page.hpp`: states whose screens come and go.
- Page 26, PRACTICE (`src/game/practice_page.cpp`, frontend.md §26): the start, the goal and the run between them, with RETRY in its pause menu and
  results.
- Page 4, COURSE INFORMATION (`src/game/course_data_page.cpp`, course_data.md): the choice of a course and way, and the sheet over the course's model, which
  `CourseMap` (`src/game/course_map.*`) draws with the 2D renderer. The pages that lead there leave what to show in `FrontEnd::course_visit`.
- Page 2, the race entry (`src/game/race_entry_page.cpp`, frontend.md §25): the organised races of a course (`src/game/race_calendar.cpp`) and the
  trials. It makes a `RaceSession` (`src/game/race_session.*`), which `CAR_RUN` drives and `HOMEMENU` settles when it comes back.
  The paddock is a `LotView` of area 5.
- Pages 41, 27 and 40, PLAYER STATS, PRIZE INFO and SPONSOR INFO (`src/game/player_stats_page.cpp`, `prize_info_page.cpp`, `sponsor_info_page.cpp`): what the save says of the player. `SaveState::count_frame` counts the time played.
- Text: `format_text` takes palette arguments for 0xFFFD and pads numbers as the game's codes say (text.md §3.1);
  `cp_text` writes an amount of CP like the game (money header, dealer price, car list).
- The headless software renderer mis-draws sprites turned exactly 90° or 270° (seen on EQUIPMENT's down arrow); the
  window's GPU renderers draw them right.
- Screen sprites modulate like the GS (texture × colour / 128): `ScreenView` passes a colour scale of 2 to the
  renderer when a channel is above 128 (SDL_SetRenderColorScale).
- Pages 3, 4, 5, 11, 13, 14, 27, 30, 33, 36, 40, 43, 44 and 47 are placeholders: their own screens as loaded (archive entries
  through the screen table, frontend.md §1), no logic; Back returns to the main menu. `--mode homemenu --page N`
  opens page N first (dev checks), after loading card 1's system data as the autoload would. Dev switch: `TXRD2R_DEV_SCREENS=19620,19618` makes a placeholder page draw only
  the listed archive entries (to look at a page's screens one at a time).
- `--mode homemenu` counts as a later visit: it opens the main menu, without the autoload.
- Movies play from the archive: `MoviePlayer` demuxes the whole `.PSS` into memory, then decodes MPEG-2 frames
  in step with the 60 Hz loop (29.97 fps video). Decoding runs on the game thread, about 15 ms per frame on the
  dev VM. Sound plays with the picture, and the picture follows the sound (dev/AUDIO.md). Gap: the whole file is
  loaded first (a short pause before the opening movie).
- `HOMEMENU` (`src/game/home_menu.cpp`) holds the front-end state (`FrontEnd`, `src/game/front_end.hpp`: current
  and "from" page, help-bar hints, the shared text renderer, animation bank and help bar) and one page object at a
  time, like the original's page factory (specs/frontend.md §2). A page asks for another with
  `FrontEnd::request_page`; HOMEMENU makes the new page after the frame. Pages written: 15 (main menu) and 22 (GAME
  OPTION). Others are logged and the current page stays. PLACEHOLDER: the switch is immediate; the original's timer
  and fade when leaving a page aren't traced (frontend.md §4.7).
- Page 15, the main menu, from its screen files and the animation bank: entrance, cursor frame, per-mode art,
  caption, Conquest Mode's list (specs/frontend.md §4.2). `ScreenView` keeps each item's record as 32-bit words and
  animations write those words, like the original. Input follows the original's menu codes
  (`src/input/menu_code.cpp`, specs/input.md §3) and cursors (`src/menu/cursor.cpp`, frontend.md §4.3–4.4):
  confirm, back, wrap and skip over disabled items, enabled masks shown as dimmed items, the Record Tour list,
  the state history, and state switches in three phases (close with the exit animation, open, opening; no input
  meanwhile). Coming back from a page puts the cursor on its icon. Placeholders: the stick
  threshold (`MenuCodeReader`), no save data so CONTINUE is always disabled and NEW GAME PLUS locked. Start does
  nothing here, like the original.
- Page 22, GAME OPTION (frontend.md §6): the logic is `OptionMenu` (`src/menu/option_menu.cpp`, in the core library
  so unit tests cover it: states, working copies of the settings, confirm keeps and back drops, R1 defaults, the
  state history); the page around it is `src/game/option_page.cpp` (screens, open / opening / close animations, and
  what the original's draw method sets each frame: frames, value markers, texts with highlight palettes, sliders,
  the help-bar message). The settings are `SystemConfig` (`src/game/system_config.hpp`), owned by `main.cpp` and
  passed in `GameContext::config`. Like the original, a page's per-frame "draw" work (advancing loops, setting
  texts) runs in its tick so it stays at 60 Hz; `draw()` only renders. BUTTON CONFIG works for the controller
  (device list, the two switches, the button assignment with its redundancy check, kept as button maps in
  `SystemConfig::players`). Placeholders: the Driving Force wheels and LOAD / SAVE SYSTEM DATA log and stay
  (frontend.md §6.9); player 2's grid is shown but not driven (one menu pad); the maps aren't used by any input
  yet; no save data, so the settings start at their defaults.
- Shared menu pieces: `Dialog` (`src/menu/dialog.cpp`, the shared message and YES/NO windows of frontend.md §7:
  open, a per-frame phase step that sets the texts, close until gone, and `busy()` while they animate, during
  which the page takes no input), `FrameCursor` (`src/menu/frame_cursor.hpp`, the pulsing frame widget), `HelpBar`
  (`src/menu/help_bar.cpp`, the plain bar or the one with a message, hint bits from the front end).
- Sprites draw with their palette (+0x5C), colour, blend mode and clip rectangle; the renderer has `set_clip` and
  blend modes for this.
- Text: `TextRenderer` (`src/menu/text_draw.cpp`) loads font slots and the text banks on first use, builds one
  texture per font and palette, and draws glyph cells as quads. Spread alignment (0x08, 0x80) is drawn as
  left/top for now, and number and string placeholders draw nothing; GAME OPTION fills its number format
  (`{fffa}`, string 806) itself, in decimal [I]. A text box can be given a starting palette (`ScreenView::set_text`).
  `CAR_RUN` writes what it can't do with SDL's debug font.
- Audio: menu sound effects, movie sound and music (dev/AUDIO.md).
- Every key can be changed in GAME OPTION ("Keyboard" below).
- On the Mac, the first CMake configure downloads SDL3 3.2.24 from GitHub unless SDL3 is already installed.

### NEW CAR DEALER: TRADE checked on screen (2026-12-13)
Headless run: CASH-buy the Midget II (2,000,000 → 1,401,000 CP), back to the shop, re-enter, pick the Mira AVY RS,
TRADE → "Select the car to trade in." with MIDGET II R type 299,000 CP (price ÷ 2, in thousands) → "Select the trade in
method." → TRADE ALL → yes → back to the shop. The pay window's answer bars (groups 45-47 of 19,338) are hidden in the
car-list step. Known gaps: "TRADE CAR ONLY" is wider than its bar (real-game look unknown); TRADE with an empty
garage only plays the refusal sound (no message, as far as traced); the shop page has no top bar yet.

### USED CAR DEALER (page 46)
- `src/game/used_car_dealer_page.cpp` (frontend.md §13): the whole page with the game's 24 states: buying for cash or with a trade-in,
  SELL CAR, STATE CAR's sheets, and the ways to pages 42, 25, 21 and 12 and back. Walked through without the app; not yet seen next to the
  game but for the menu, the cars and the payment window. PLACEHOLDER: the sheets don't slide.
- `src/game/used_stock.cpp`: `next_used_stock` is the game's day at the dealer's, equal to the original's routine over 4,000 days;
  `open_conquest` gives a new game its first cars and parts from the event list. PLACEHOLDER: days don't pass yet, so `prepare_used_stock`
  makes the first cars when the page opens, with our own seed. A save from an older build gets the first cars and parts too, and keeps
  the cars that build had put on sale.
- `car_panels.cpp` also holds what the two dealers share: `fill_state_car` and `car_name_args`.
- Page 21 NUMBER PLATE (game/number_plate_page.cpp): design carousel, backlighting, keyboard and the YES/NO window;
  placeholders: shared YES/NO window instead of 19,685, no slide animations, the designs offered [I] (frontend.md §18).
- Page 37 ROM SETTINGS (game/rom_settings_page.cpp, frontend.md §20): one state machine with the game's 17 states and seven
  screens; the curves come from `tuned_curve` / `curve_at` (game/tuned_spec.hpp) and are drawn as thin quads. Not yet seen next to
  the game.
- Page 38 SETTINGS (game/settings_page.cpp): category bar, POWERTRAIN items, six slider sheets driven by one row table
  (`Sheet` / `Row`), a row's changing state, pages and R1 HELP; the gear ratios and speeds come from game/gearing.hpp. Not yet seen
  next to the game since the 2026-12-22 rewrite; placeholder: a rival car's forced values (frontend.md §19).
  With the extras SUSPENSION and ALIGNMENT show the car beside a pair of rows, and ALIGNMENT has WHEEL OFFSET (frontend.md §19.7). The car
  is built anew for each changed value (about 25 ms in the cloud).

### Keyboard (KEYBOARD in BUTTON CONFIG)
An addition of the port; `--no-extras` leaves it out, and then the device list is the original's.
- **The page.** A fourth line in the device list opens it (`OptionState::Keyboard`; `option_menu.cpp` for the rules,
  `option_page.cpp` for the drawing). It is made of the game's own screens: 19,511's third line drawn once more 32 lower,
  and the button page 19,518 without what belongs to two controllers. Twenty-four rows, ten on screen: the ten functions of
  the button page, PAUSE, HAZARD LIGHTS (the port's own), twelve menu functions (OK, CANCEL, the arrows, and L1, R1, L2, R2, SELECT and START in menus). A row shows its two keys as pictures ("Key pictures" below). The names the game doesn't have, and the help lines, are our own text.
- **The drawing** beside the device list (2026-12-25, `src/menu/keyboard_picture.*`) is ours too, made from lines when it is first shown, so
  nothing comes from the disc. Its style was measured in the game's controller and wheel (19,511 pictures 4 and 5): 256x224, outlines two
  pixels wide and details one, RGB 161,150,143 at the top to 190 grey at the bottom, and a black shadow 3 right and 5 down, spread by 2
  pixels, at 0.4. W A S D, the arrows and SPACE stand out: the default driving keys. The drawing doesn't follow changed keys. It takes the
  place and the opacity of item 30, so it fades in and out with the list.
- **Use.** Left and right choose one of the row's two keys, confirm waits for the new one. The key counts and is written to the file
  at once; nothing has to be confirmed at the end (until 2026-12-23 a SAVE row had to be, and back dropped the changes: easily
  missed). The key already there is removed by pressing it again. A key that another function of the same set has changes places
  with the old one. A pad button ends the wait without a change. The key does nothing in the menu until it is let go. R1 puts the
  defaults back.
- **Defaults** (Dhyto's choice, 2026-12-23): arrows and W A S D to drive, SPACE hand brake, E and Q to shift, V for the view.
- **Reverse** has a key of its own, and the brake key gives it on the second tap (specs/driving_controls.md §6).
- **Two sets** (`src/input/key_bindings.*`): driving and menus are never read at once, so a key may serve one function of
  each. Left and right belong to both.
- **In menus** a key bound to a menu function does only that. Every other key keeps the fixed layout in the README, so the arrows,
  Enter and Esc go on working.
- **In a race** `PadState::key_functions` has one bit per function. It doesn't go through the pad's own button map. `DrivingInput`
  (`src/game/driving_controls.*`, specs/driving_controls.md §6) turns it and the pad into steering and pedals, for CAR_RUN.
- **Kept** in `keyboard.txt` (`--keys <file>`), one `function = key, key` line each and `version = 2`; the original's system data isn't touched. A file
  without a version is from the time of one key each: its changed keys are kept, the others become today's defaults.
- Checked: unit tests, and every state of the page drawn with the software stand-in. Not yet run in the app.

### Metric units (UNITS in GAME CONFIG)
An addition of the port, off to begin with; `--no-extras` leaves it out, and then GAME CONFIG is the original's. The original only
knows miles, yards and mph; the metric pictures of the Japanese release aren't on this disc.
- **The row.** An eleventh one in GAME CONFIG (2026-12-25; before that in VIEW CONFIG), MILES or KM, made of the page's own screen 19,513: its first
  row drawn once more under the others. For the room the rows stand 29 apart instead of 32, and since the white circles of the first nine are one tall
  picture, CA SIGN's single ones stand in for them. Confirm keeps the choice, back drops it, R1 DEFAULT and ALL DEFAULT go back to miles.
- **Kept** in `extras.txt` (`--extras <file>`), a text file for the settings of what the port adds (`src/game/extras.*`); the original's system data isn't
  touched. A race takes the setting when it starts.
- **Numbers.** Speed as km/h, the way to the goal as km, the distance to a rival as metres (`race_hud.cpp`, `course_guide.cpp`); how far
  a car went (`car_panels.cpp`, PLAYER'S CAR), the gears' speeds in SETTINGS and the lengths in PRACTICE and COURSE INFORMATION. They come from the
  game's own values before it turns them into miles or yards. When something is red, warns or fills a bar doesn't change.
- **Pictures.** `src/menu/metric_pictures.*` changes the pictures with a unit in them as `Renderer2D` loads them: the signs mph (19,077), mi
  (19,081, 19,086) and yd (19,086, 19,087), the sheets with a course's LENGTH and HEIGHT (19,413, 19,645, 19,663), and the eight speedometers (19,187 to
  19,194). Found by looking at the pictures of the menus' and races' screens (2026-12-24). The letters are ours, drawn from lines like those of
  the key pictures (`line_letters.*`), in the colour of what they replace. The dials go to 320, 360, 400 and 440 km/h, so that each shows at
  least what it did in mph (290 to 402), and the needle with them. The sheets have the lengths of the game's tables and the heights that were
  written on them: for two short courses the tables have others.
- **Left alone.** Inches of wheels; what is metric already (kg, cc, PS, kg·m, mm); the "300mph" drawn into GAME OPTION's icon. A dealer's sheet about the player's own
  car has the km of the record with a miles sign in the original; with metric units the sign is right.
- Checked: unit tests; pictures of a run by day and by night in both views, races against the clock, for points and against a rival, VIEW
  CONFIG, GO PASS, PRACTICE, PLAYER'S CAR and GEAR RATIO, with the software stand-in. Not seen: the panel of a spirit battle.

### FPS counter (FPS COUNTER in VIEW CONFIG)
An addition of the port (2026-12-26), off to begin with; `--no-extras` leaves it out. A third row, ON or OFF, made of the page's own screen 19,515: VIEW's
line once more under the picture. Confirm keeps the choice, R1 DEFAULT and ALL DEFAULT turn it off; `fps_counter` in `extras.txt`. The number is
how many pictures reached the window in the last half second, as a rate (`src/menu/fps_counter.*`), by the window's top left corner over
everything. With the touch controls it can be moved (TOUCH.md).

### Graphics settings
An addition of the port (2026-12-24); to begin with everything but the cars' shadows (since 2026-12-26) is drawn as the game does, and `--no-extras` leaves the page out.
- **The icon.** GRAPHICS is an eighth one in GAME OPTION, after VIEW CONFIG (2026-12-25; before that a row of VIEW CONFIG). There is just room for it:
  the three that follow move on by one, and a second copy of screen 19,510 has the square and its frame. The picture is ours
  (`src/menu/option_pictures.*`), 64x64 pixels like the original icons: at 256x256 it looked too sharp beside them. So are the letters of the page's tab, GRAPHICS; the band under them is that of 19,512's own tabs.
- **The page.** GAME CONFIG's screen 19,513 without its ON and OFF, eleven rows with our
  words, as close together as with UNITS; the last is the first line of a second copy of the screen. Left and right change a row, which counts at once; R1 DEFAULT and ALL DEFAULT go back to the start. `src/render/graphics.*` has the rows, what they
  can be, their words and their lines in `extras.txt`; `OptionMenu` the input. `--graphics name=value` sets one for a run.
- **When it shows.** SCREEN, ASPECT and FRAME RATE at once, the others in the next race, lot or car that is loaded.

| Row | Choices | What it does |
|---|---|---|
| QUALITY | LOW, STANDARD, HIGH, ULTRA | sets the six rows from RESOLUTION to SHADOWS; CUSTOM when they are another mixture |
| SCREEN | WINDOW, FULL | the system's own way to full screen changes it too |
| ASPECT | 4:3, WIDE | see below; the window changes its shape with it |
| FRAME RATE | 60, 120 FPS | see "More pictures than ticks"; QUALITY leaves it alone |
| RESOLUTION | 50 to 200 % | of the 3D pictures, each way, against the window's pixels |
| ANTI-ALIASING | OFF, 2x, 4x, 8x | samples of a pixel, as many as the graphics card has |
| TEXTURES | ORIGINAL, SMOOTH, SHARP 4x, 16x | smaller copies of a picture for the distance (`GpuTools::surface`, `render/smaller_pictures`), and samples along a slope. The game has neither. Pictures with holes keep how much of them is filled, and only get two smaller copies, or wire fences would vanish |
| DRAW DISTANCE | 75 to 200 % | how far a course is drawn, with the fog's start and end (`CourseAtmosphere::reach`), also in the mirror. Farther pieces that would hang in the sky are left out (formats/course.md §9.5) |
| REFLECTIONS | 128, 256, 512 px | the picture of the surroundings on the cars; the game's is 128 |
| SHADOWS | ORIGINAL, HIGH, VERY HIGH | in races and lots: the game's two models, whose edges show (`--no-extras` has these), or the car's own shape, softened (RENDER3D.md "The shadow of the car's own shape"). HIGH to begin with |
| TIRE SMOKE | OFF, 25 to 500 % | of sliding tyres only, not dust or spray. Under 100 % the puffs are thinner, above there are more of them (`TyreEffects::Setting::smoke`). A slider; QUALITY leaves it alone |

- **WIDE.** Races and the parking lots fill the window, whatever its shape; the height shows what it did, and there is more at the sides
  (`CourseCamera::widened`). A window narrower than 4:3 stays as it was. `Renderer2D::put` says where the 640x448 space lies: in the 4:3 area alone (all menus, movies and results), or in the
  middle or at a side of the window. What stands at the left or right of a race's screen goes to that side of the window (`RaceHud::lean_out`,
  `ScreenView::lean`): time, points, map, course bar, dials, tyre and brake bars. The driver's view's dials, the mirror, the bars of a
  spirit battle, SP, arrows, countdown and the pause menu stay in the middle.
- **Not there.** Menus drawn wide; more detailed models for the distance, as the game has one of each.
- Checked with a software Vulkan device: unit tests; pictures of races of several kinds, runs on five courses by day and by night, both views, the pause menu, a lot,
  windows of 4:3, 16:9 and 21:9, all four qualities. With the first settings the pictures are the same, to the pixel, as those of the version before.
  Not seen: Metal, a spirit battle in WIDE.

### More pictures than ticks
FRAME RATE in GRAPHICS, an addition of the port (2026-12-26). The game itself always runs at 60 ticks a second: physics, clock, rivals, input and VS BATTLE
know nothing of the setting, and nothing that is drawn goes back into them.
- **60 FPS** (to begin with): a picture after each tick. A faster screen shows it more than once; the program waits for the next tick instead of drawing it again.
- **120 FPS**: a picture whenever the screen takes one, so 120 on a 120 Hz screen and 144 on one of 144. On a 60 Hz screen it does nothing.
- **What lies between.** After each tick of a race `CarRunMode` keeps what there is to see (`RaceSight`, `src/game/race_sight.*`): the camera, every car's body, wheels and
  shadows, the light on it. `part_way` puts a picture between the last two of them; headlight beam, mirror, reflections and map follow from that. The tyres' smoke goes back
  along its own way (`TyreSmoke::puffs`). Where the camera cuts, or something jumps more than 8 m in a tick, nothing is put in between.
- **The price** is that the picture is up to one tick (1/60 s) behind. The controls are read as before.
- **When.** `PictureClock` says how far between the two a picture is. The screen shows pictures evenly, but the program comes round to them now earlier, now later; that is evened out.
- **Still 60 a second:** meters, texts, lamps and backfires, all menus, the cars in the garage and dealers, the parking lots, movies.
- **iPhone.** `CADisableMinimumFrameDurationOnPhone` in Info.plist lets an app go above 60; SDL asks for the screen's fastest rate by itself. Low Power Mode keeps the phone at 60.
- `--between 0.5` draws every picture halfway, for looking at one.
- Checked: five races and runs (alone, against a rival, at night, with a pause, from the driver's view with its mirror) driven by the same presses with the version before, at 60 and at 120: place, turn, speed, wheels, tyre
  wear, times and points of every car equal in every bit at every tick. A VS BATTLE between a side at 60 and one at 120 stayed the same race. At 60 the pictures are the same to the pixel as before.
  Only with a software Vulkan device: not seen on a real 120 Hz screen, nor on Metal.

### Key pictures
An addition of the port; `--no-extras` leaves it out, and then the pad's buttons always show.
- **When.** `PadState::keyboard`: true at the start, after a key is pressed, and when the last gamepad is unplugged; false after a
  gamepad button, or a stick or trigger pushed past half. It switches at once, also in the middle of a page.
- **Where.** `src/menu/key_pictures.cpp` lists the places in the game's screen pictures that show a pad button: 81 pictures on 45
  screens (19,303 to 19,697), found by looking at every picture of screens 19,300 to 19,729, and by searching the larger ones for
  the letters (2026-12-23: the L2 and R2 of ROM SETTINGS' curve list had been missed). `ScreenView` leaves the button
  out and draws the key there, in every page alike. None of the game's strings holds a button symbol, so the text renderer needs nothing.
  Not replaced: the button page's own column (19,518), which is the pad's map, and the drawing of the pad in the
  sticker maker's help (19,308).
- **Which key.** `KeyBindings::menu_key`: the key of the menu function, or else the fixed layout's. A changed key shows at once
  after SAVE. For "START" that is START's own key and not Enter, which presses both.
- **The art** is ours: a cap and letters drawn from lines, so nothing comes from the disc. One pixel to a screen unit, like the game's
  own pictures, and in greys near theirs (2026-12-23: sharper keys stood out too much). A long name is
  shortened or squeezed; a key without a name shows its number.
- Checked: unit tests; 82 of the pictures drawn with and without keys and compared by eye, and the KEYBOARD page, with the software
  stand-in. Not yet run in the app.
