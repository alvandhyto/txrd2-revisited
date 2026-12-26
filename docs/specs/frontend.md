# Spec: front-end pages (HOMEMENU)

Changelog
- 2026-12-26: §28 PLAYER STATS (page 41) and §29 PRIZE INFO (page 27): traced and implemented; SPONSOR INFO (page 40) is in sponsors.md §6. No capture yet.
- 2026-12-26: §25.7, the paddock.
- 2026-12-26: §11.2 and §23.5: rivals' challenges in SHOP and GO PASS.
- 2026-12-26: §14.3: the record at +0x3880 is a companion's car the player drives (rival_info.md).
- 2026-12-26: §10.6, the news show: traced and implemented, with what the used dealer has to tell (§13.3). No capture yet.
- 2026-12-25: §10.7, §12, §15.3: the YES/NO questions of END GAME, NEW CAR DEALER and "Ride in this car?" answer to up and down, not to left and right.
- 2026-12-24: §25: state 12 shows the prize in 3D (formats/prize_model.md).
- 2026-12-24: page 43, TIE-UP SPONSOR, has its own spec (sponsors.md). §25: the slides go forward with the first of their two animations, and the assist question answers to up and down.
- 2026-12-24: page 4, COURSE INFORMATION, has its own spec (course_data.md), and pages 2, 10 and 26 lead there now (§14, §25, §26).
- 2026-12-24: §6: ours has a third row in VIEW CONFIG, UNITS, which isn't the original's (dev/APP.md "Metric units").
- 2026-12-23: §23: ENTER PARKING leads to page 9, which has its own spec (parking.md).
- 2026-12-23: page 13, the Conquest at night (§27), and the rest of page 12's panel: titles, fans, the car, what is waiting to be read, and its picture (§10.4, §10.8). §12.4: the
  bar's hour, sky and weather. The list of things to tell and what comes due are in progress.md. No capture yet.
- 2026-12-23: page 26, practice over some sections (§26): traced and implemented, but for COURSE DATA; §23 GO PASS leads there now. No capture yet.
- 2026-12-23: PARTS LIBRARY's animations and slides, R1 HELP on its rows, SCRAP's how-many window, what Back does in a question and where
  each window leads (§17.1, §17.5, §17.7–17.10): traced and implemented. The icons not chosen are dimmed on the rows, here and in PARTS SHOP (§17.3, §24.6).
- 2026-12-23: §24.6–24.8 PARTS SHOP's animations: what closes when, when texts show, how the lists slide (also the shared list 19,617, on every page that
  has it), and the pages of R1 HELP: traced and implemented. R1 on the wheels has no sound. No capture of anything moving.
- 2026-12-23: §25.6: the menu between a race and page 2 is no longer open (race_results.md).
- 2026-12-23: page 2, the race entry (§25): traced and implemented, but for the paddock and the course data; §23.5 GO PASS leads there now. No
  capture yet. §24.5 SELL's EQUIPMENT list as in the captures. Lists and sliding texts are cut to their windows (formats/screen.md §2.5a).
- 2026-12-23: page 24, PARTS SHOP (§24): traced and implemented, buying and selling; its menu and sheets match captures, the lists,
  windows and SELL have none. §17.9: the wheel tiles' cursor is group 32, group 36 are the tiles' own frames.
- 2026-12-22: page 11, GO PASS, the course selection (§23): traced and implemented as far as the pages it leads to; no capture to
  check its look against.
- 2026-12-22: page 46, USED CAR DEALER (§13): rewritten. SELL CAR and the rest of the page, how its seven cars are picked day by day
  (checked against the game's routine) and what a new game has on sale: traced and implemented. §15.11 the two masks of parts.
- 2026-12-22: page 45, TUNED CAR DEALER (§22) and picking a car on PLAYER'S CAR for another page (§15.12): traced and implemented;
  no capture to check their look against. §12.2 the price modes checked against the game's own routine (truncating doubles,
  nothing off at wear 0), §12.3 which cars leave the stock and what a car bought keeps, §12.3a the lights' colour.
- 2026-12-22: page 42, TEST RUN (§21): traced and implemented up to the race; no capture to check its look against. §13.3: save
  word +0x49C4 is the open courses.
- 2026-12-22: page 38, SETTINGS (§19): the keys, the sheets' pages and animations, the locked rows and R1 HELP traced and
  corrected; GEAR RATIO (§19.4). §12.3a new: the record of a new car. Implemented.
- 2026-12-23: compared with captures in the running app: TUNE UP coming back from PARTS LIBRARY (§16.1), SETTINGS' tiles and
  pills (§19.1), the weekday (§12.4), no top bar on ROM SETTINGS (§20).
- 2026-12-22: page 37, ROM SETTINGS (§20): traced and implemented; no capture to check its look against.
- 2026-12-22: the tuned weight, power and torque (§15.8, parts.md §6) and the spec row's marks beside a part in a list (§12.5, §17.5).
  Implemented.
- 2026-12-22: §17.9 new: the tyres' kinds, the wheels' axle, design and size lists; §17.5 the refusals, the inventory, the turbo
  kit's and the caliper's questions, the library's eight DRESS UP rows lead to the right parts; §17.7 the WHEEL sheet to take
  off, lost parts; §17.3 "------" for a stock wheel size; §17.8 the backdrops. Implemented.
- 2026-12-22: page 23, DRESS UP TUNE's rows past the fifth, the GT WING's steps on 19,494 and the LIGHT's colour (§17.5,
  §17.8), NORMAL and the fitted part in every list, the dimmed rows (§17.3).
- 2026-12-22: page 23, the lists' own screens (§17.5: 19,495, and 19,567 only for the parts with a maker), the car beside
  the BRAKE and dress-up lists, RALLY KIT without a list, the CANARD's three styles, the lists' helps (§17.8).
- 2026-12-22: page 23, the muffler beside the S-MUFFLER lists and the design list staying behind "Equipped." (§17.8).
- 2026-12-21: §19.2a DEFAULT and the OTHERS masks (traced).
- 2026-12-21: §19.2a SETTINGS slider limits by fitted SUSPENSION / LSD level, rows by drive layout and GT WING (traced).
- 2026-12-21: page 38, SETTINGS (§19): categories, POWERTRAIN's items, the slider sheets and the record bytes
  +0x52…+0x6A they change; checked against eleven real-game screenshots.
- 2026-12-20: page 21, NUMBER PLATE (§18): designs, backlighting, keyboard, "Is this ok?", record +0xBC…+0xC2;
  checked against four real-game screenshots.
- 2026-12-20: page 23, TAKE OFF PARTS (§17.7): its header, the rows, one part or ALL, checked against the screenshot.
- 2026-12-20: page 23, a muffler's design (§17.6): nine TYPEs, stored at record +0x1C / +0x1D.
- 2026-12-20: page 23, EQUIPMENT's rows, the part picker and the Equip? / Equipped. windows (§17.5).
- 2026-12-20: page 23, PARTS LIBRARY's EQUIPMENT browsing (§17.3): the header 19,468 and the eight category sheets
  filled from the current car, checked against eight real-game screenshots.
- 2026-12-20: page 23, PARTS LIBRARY's SCRAP PARTS (§17): the shared parts list, the scrap question and message;
  TUNE UP opens on PARTS LIBRARY's menu when coming back from page 23. The parts list is now one widget shared with
  STATE CAR's PARTS (game/parts_list.cpp).
- 2026-12-20: page 44 TUNE UP (§16): constructor, the bar 19,718 and its animations, confirm by item with the
  three refusals and their messages, back. First pass, without real-game screenshots yet.
- 2026-12-20: STATE CAR's PARTS sheet (§15.11): the shared parts list 19,617, the inventory, rows, Equip tags, paging
  and arrows, checked against three real-game screenshots. Part ids and names: specs/parts.md.
- 2026-12-20: car logos come from screen 19,724's own 220-picture set (picture = car id), not entry 19,723 (two
  extra logos at 185-186): fixes the logo of every car from id 185 on (§12.1).
- 2026-12-20: STATE CAR's EQUIPMENT sheet: layout, pages, every row's text from the record and the text builders,
  the CRITICAL / MODERATE badges (§15.9–15.10). Text formats: the money header, prices and the spec row's units in
  the game's palettes (text.md §3.1, §12.4/12.5 here).
- 2026-12-20: PLAYER'S CAR checked against 17 real-game screenshots: the list's price column and "cp", miles,
  swatches, scroll thumb; the sort menu and the seven sort orders (0x326FA0 and its comparators); the SPEC sheet
  (§15.7); the logo and the dots; the tuned values (§15.8).
- 2026-12-20: page 25, PLAYER'S CAR, first pass: states, what each input does per state, the car browser, the
  CHANGE CAR / STATE CAR bar, "Ride in this car?", the car list's rows, the state switch that changes the current
  car (§15). Pages 25, 44 and 5 share the garage's screen list (§14).
- 2026-12-14: page 10, GARAGE: construction, enabled mask (DOLL), starting cursor, the nine items and their pages,
  Back, the bar's entrance / exit animations, the car the page shows, checked against a real-game GS dump and
  screenshots (§14).
- 2026-12-08: page 20, NEW CAR DEALER, first look: flow, money (+0xD70, 2,000 at start), prices and sale days,
  stock (+0x3BE0), garage records and list, what buying does (§12). Car database: formats/car_db.md.
- 2026-12-08: page 39, SHOP: the five shops, their pages, mask, starting cursor, Back, animations (§11).
- 2026-12-08: page 12, the Conquest hub: screens, the save data it reads (theater flag, events, the
  messages-due check), construction, the menu, messages (the tutorial), END GAME, open parts (§10).
- 2026-12-08: page 0, the name entry of Conquest's NEW GAME: keyboard, name rules, End and Back, and what YES
  starts (the Conquest opening movie, then page 12) (§9).
- 2026-12-07: the first page at boot is page 1, not 15: the "where from" byte starts at 6 and is never 0 (§3).
  Page 1 with no page before it runs the autoload, job 0 (§8.5), then hands over to MOVIE. Arguments of the
  messages 1066–1072 (§8.1).
- 2026-12-07: page 1, the memory card page, for GAME OPTION's LOAD / SAVE SYSTEM DATA: the save job's statuses,
  their messages and answers, the load and save flows, the display queue, screen 401 (§8).
- 2026-12-06: BUTTON CONFIG for the controller: device list, the two switches, the button assignment and its maps
  (§6.10); the controls in the settings (§6.2).
- 2026-12-06: the shared message and YES/NO windows (§7); GAME OPTION's ALL DEFAULT (§6.4, §6.5) uses them.
- 2026-12-06: page 22, GAME OPTION: states, navigators, settings, confirm/back rules, drawing (§6). The page
  factory (§2). Pages chain through the front-end state's "from" page (§4.3 now used for real).
- 2026-12-06: the help bar: which screen, its hint bits, drawn last by each page (§5); §4.8 resolved.
- 2026-12-06: state switching: close/open/opening phases, exit animations 748 and 750 (§4.2, §4.7).
- 2026-12-05: navigation, enabled masks, confirm destinations, back, sounds (§4.3–4.6); input.md.
- 2026-12-02: page 15's states, animations, highlight and cursor widgets (§4.2–4.3).
- 2026-12-02: page 15's texts and cursor (§4.1), from the main menu task 0x23F140.
- 2026-12-02: first version. Page table, the page lists, how the first page is picked, page 15 = main menu.

Tags: **[C]** confirmed, **[I]** inferred, **[?]** open. Addresses are NTSC-U (`SLUS_213.94`).

## 1. Screen file table [C]

A table of 12-byte records at 0x3C5270, indexed by a 16-bit "screen number":
(archive entry, a, b). Before loading, the front end reserves `112 · a` and `16 · (a + 13 · b)` bytes per
screen (0x20E3E0, 0x2062F0). `a` and `b` are upper bounds related to the sprite and item counts [I]. 260 records
point into the screen-file range 19,297–19,726.

## 2. Pages [C]

48 pointers at 0x3C74F0, one per **page**. Each points to a list of 16-bit screen numbers ending with −2. The
front end loads and draws the screens of the current page in list order (0x20E1F0 → 0x206AB0).

All 48 lists start with the same 21 screens: the frame shared by every page (top status bar 19,582, bottom help
bar 19,584, the shortcut menu, the name-entry keyboard and others). Each page then adds its own screens.

The current page is the word at +0x18 of the front-end state (pointer at 0x501498). A page change is requested
by writing +0x1C; 0x20E710 copies it over. [C] Page 49 is written by 0x20B2E0 before it starts a race or a
movie [I].

Each page is an object made by a factory, 0x20EA90: a switch on the page number (table at 0x3D8130, 51 cases) that
calls the page's constructor, e.g. 0x23FC40 for page 15 and 0x296F10 for page 22. [C] The object's first word is its
method table; the generic page logic (0x20C610) calls +0x14 at a state switch, +0x1C update, +0x20 draw, +0x24 open,
+0x2C opening, +0x30 close (§4.7). The word at +0x20 of the front-end state is the page the current one was entered
from; page constructors read it (§4.3, §6.1).

## 3. First page [C unless tagged]

The `HOMEMENU` set-up task (0x20B510) asks 0x2119A0 for the first page. It starts from the last page (0x31DFE0,
the word behind 0x502B50), then:
1. On the first visit (flag at 0x5014B0 clear) it sets the flag and takes **page 1** instead.
2. It reads a "where from" byte at 0x3B3524: **0 gives page 15**; 1, 2 and 3 lead to other pages chosen from game
   state (not traced yet [?]); anything else keeps the page from step 1.

The byte starts as **6** in the executable, and no code writes 0 to it: its writers store 1 (several, around races),
2, 3, 4, 5 (0x311760, page 35) and 6 (0x1B1590). So on the first visit `HOMEMENU` opens **page 1**, which runs the
autoload of the system data (§8.5) and then hands over to `MOVIE` for the boot movies and pictures (boot.md §4).
Later visits with the byte at 4–6 go back to the last page. [C for the values and writers, I for when each writer
runs]

## 4. Page 15: the main menu [C for content]

Screens 19,642, 19,643, 19,644 after the shared ones:

| Screen | Content |
|---|---|
| 19,642 | background: blue panel, cars, "MOUNTAIN LEGEND / GENKI RACING PROJECT / KAIDO" title, scrolling decorations outside the screen (x up to 1,216) [I: animated] |
| 19,643 | six mode icons in a row at y = 264 (globe and car, car, chequered flag, VS, camera, controller), a caption pill at y = 224 with a text box for the mode's name, and two rows of 80 × 80 highlight frames |
| 19,644 | a three-line sub-menu (text boxes with arrow and bar sprites) at (80, 272) |

On page 15 the background covers the whole screen, so the shared frame screens drawn before it aren't visible.

### 4.1 Texts and cursor [C unless tagged]

The page's task (0x23F140) finds its screens by screen number (40, 41, 42 = 19,642, 19,643, 19,644) and every
frame:
- draws string 2,589 + *cursor* into text box 20 of 19,643, the caption pill: CONQUEST MODE, RECORD CHALLENGE,
  RECORD TOUR, VS BATTLE, REPLAY THEATER, GAME OPTION. The cursor is the byte at +0xCD of the task's state.
- draws 2,595 (CONTINUE) and 2,596 (NEW GAME) into text boxes 0 and 1 of 19,644, and 2,597 (NEW GAME PLUS) into
  box 2 only when a flag (+0x1F8) is 1 and the cursor is 0.
- moves group 27 of 19,644 by a value from the state (0x222580) and shows or hides group 26 (0x223020, 0x223070).
  [I]

### 4.2 States and widgets [C unless tagged]

The page is a menu object with a method table at 0x3E36A8 (init 0x23FC40, update 0x23EE30, draw 0x23FA40, open
0x23F830, close 0x23F530). It has two states: the **icon row** (draw 0x23F380) and the **Conquest list**
(draw 0x23F140).

Opening the icon row (open method 0x23F830):
- plays animations on the background (19,642): 743 in slot 0, 744 in slot 1 looping, but only when the previous
  state was not the list (coming back from the list keeps the background as it is),
- plays on the icon screen (19,643): 746 in slot 0, 748 in slot 1, 747 in slot 2,
- sets up a **list widget** on group 23 of 19,643 (the six 80 × 80 frames, 0x222350): every child gets the hide
  bit, the one at the cursor is shown with animation 583 looping (opacity 1 → 0.3 and back over 30 frames),
- sets up a **picture widget** on the background (0x2211D0): sprites 18 and 19, picture 12 + index. When the
  index changes, sprite 18 keeps the old picture and sprite 19 shows the new one while animation 745 plays
  (sprite 18 fades and wipes away over 20 frames); then both show the new one. So the art on the right is a
  different picture for each mode (pictures 12–17).

The opening method (0x23F670) advances background slot 0 and icon slots 0 and 2 every frame until they are all
done, then sets sprite 19's opacity to 1; coming back from the list it advances background slot 0 and icon slot 0
only. Icon slot 1 (748) isn't advanced there: it is the icon row's exit animation (§4.7). [C] Until then the current art
is hidden (743 sets sprite 19 to 0 at frame 0); the art widget only runs animation 745 while the old and new
pictures differ, so it doesn't play at opening. [C]

Every frame in the icon row: caption text (§4.1), background slot 1 advances (the looping 744), the two widgets
follow the cursor, group 22 gets the enabled-icons mask (0x222580), the screens draw. In the Conquest list state
all three screens draw, the list on top. [C]

### 4.3 Cursor and enabled items [C]

The starting cursor depends on the page the player comes from (+0x20 of the front-end state): 22 → 5,
35 → 4, 47 → 3, 33 → 2, 30 → 1, otherwise 0 (0x23FC40). These are the pages the icons lead to (§4.5).

The menu keeps two cursors and two enabled masks: the icon cursor (+0xCD) with mask +0xD0, and the list cursor
(+0xCE) with mask +0xD4.
- +0xD0 starts as 0x3F, all six icons. Every frame the update clears bit 3 (VS BATTLE) when pad 1 or pad 2 is not
  connected (input.md §3, code 0x80000), and sets it again otherwise (0x23EE30). So VS BATTLE needs two
  controllers.
- +0xD4 is rebuilt each time a list opens (0x23EB40): bit 1 (NEW GAME) always; bit 0 (CONTINUE) when there is
  something to continue (Conquest: a word of the save state at 0x314C00 equals 1; Record Tour: the halfword at
  save state + 0x210F0 equals 1); bit 2 (NEW GAME PLUS) for Conquest when +0x1F8 is 1.
- Each frame the icon state passes +0xD0 to group 22 of 19,643 and the list state passes +0xD4 to group 27 of
  19,644 (0x222580): each child at a set bit gets opacity 1.0, the others 0.3. Group 26 of 19,644 is shown only
  when +0x1F8 is 1 and the icon cursor is 0 (0x223020/0x223070), and string 2,597 is drawn in the same case.

Moving a cursor (0x1E9B70) steps by ±1 through bit positions 0–31 of its mask, wrapping from 31 to 0 and from 0 to
31, until it lands on a set bit. With a step of 0 it keeps the index if enabled, otherwise searches upward. An empty
mask leaves the index as it is. So both cursors wrap around and skip disabled items. Selecting a state re-checks
its cursor with a step of 0 (0x217230).

### 4.4 Navigation [C]

The menu owns a list of two navigators, one per state; the current state picks one (0x23DE30). Each frame
(0x23EE30):
1. The menu code is pad 1's (input.md §4).
2. A table at 0x3C7EF8 (copied to 0x3D9B50 on first use) maps the 14 codes to a method of the navigator; the
   dispatcher (0x23D9F0, 0x23DEB0) calls it on the deepest focused navigator and walks up to parents while the
   result says "not handled". The result is {handled, a value, a kind}.
3. The icon navigator (method table 0x3E2B80, made by 0x217270) handles **left** and **right**; the list navigator
   (the same object with method table 0x3E36E0) handles **up** and **down**. Every other code is not handled.
   A move returns kind 0 when the index moved the expected way, 1 when it wrapped, 2 when it didn't change.
4. Sounds for a handled move: kind 0, 1 or 3 → menu sound 3; kind 2 → menu sound 4. (Kind 4, "not handled", is
   silent.)
5. If the code is **back**: menu sound 2 in the list state, 4 on the icon row. Then, if the state history (+0xBC
   entries of 8 bytes at +0x3C) is not empty, the last entry is popped and its state requested; otherwise the
   current state is kept. So back leaves the list for the icon row, and does nothing on the icon row.
6. If the code is **confirm**: menu sound 0, then the confirm handler (§4.5).
7. The help-bar hints (`*(0x501498)+0x7C`, §5) are set: 6 (OK, CANCEL) in the list state, 2 (OK) on the icon
   row.

State changes are requested (0x20CEB0, +0x2C of the page object) and carried out by the page frame logic
(0x20C610) with the close and open methods. The animation of that switch is not traced. [?]

### 4.5 Confirm [C]

0x23EB40, by state and cursor:

| State | Cursor | Action |
|---|---|---|
| icon row | 0 CONQUEST MODE | open the list (state 1) |
| icon row | 1 RECORD CHALLENGE | page 30 |
| icon row | 2 RECORD TOUR | open the list (state 1) |
| icon row | 3 VS BATTLE | page 47 |
| icon row | 4 REPLAY THEATER | page 35 |
| icon row | 5 GAME OPTION | page 22 |
| list, Conquest | 0 CONTINUE | page 12, or 13 when a save-state byte (+0xD14) is set; then 0x23B180 on the save state |
| list, Conquest | 1 NEW GAME, 2 NEW GAME PLUS | page 0 |
| list, Record Tour | any | page 33; for CONTINUE also 0x317CC0 on save state + 0x210F0 |

Opening the list sets the list cursor to 0 and rebuilds +0xD4 (§4.3), so it lands on the first enabled line.
Every confirm pushes the old state onto the history. A page request (0x20C5C0) stores the page at +0x28 of the
page object; with a third argument of 1 it also sets a front-end timer (`*(0x501498)+0x4C`) to 40. What the
called routines do with the save state is not traced. [?]

### 4.6 Menu sounds [C for the ids, I for their use]

0x20DDC0 plays system sound effect *n* (0–7) as sound 5, 4, 6, 7, 8, 15, 18, 21 at volume 0x60 with a second
parameter of 0x3C (0x1D80E0). On this page: 0 confirm (sound 5), 2 back (6), 3 cursor move (7), 4 refused (8). The sounds are programs of the
system bank (sound_bank.md §4). [I]

### 4.7 Switching states [C unless tagged]

The generic page logic (0x20C610) runs a state change in three phases, using the page's method table (0x3E36A0:
+0x1C update, +0x20 draw, +0x24 open, +0x2C opening, +0x30 close):
1. **Closing.** When the requested state (+0x2C of the page object) differs from the current one (+0xC), the
   close method runs every frame until it returns 0.
2. **Switch.** The previous state is kept (+0x8), the current becomes the requested one, the open method runs
   once.
3. **Opening.** The opening method runs every frame until it returns 0.

While closing or opening, the pad manager's player count (`*(0x5014B8)+0`) is set to 0, so menus get no input
(input.md §4). [C for the write, I for the effect on this page]

Page 15's close method (0x23F530), by the current state:
- icon row: deactivates the frame widget (0x221AA0 with 0: every frame gets the hide bit, the pulse flag is
  cleared, the current index becomes −1); if the requested state is the list, advances icon slot 1 (animation 748)
  until it ends.
- list: deactivates its frame widget the same way; if the requested state is the icon row, advances list slot 1
  (animation 750) until it ends.

0x221AA0 with 1 shows only the current frame at opacity 1 and hides the others.

So 748 and 750, started at frame 0 when their state opens and held there, are the exit animations. Leaving the
page from the icon row (a page request, §4.5) doesn't animate in this method. The list opening advances list slot 0
(749) only.

### 4.8 Compared with a capture of the original

A capture of the original's Conquest list (with a save present) shows CONTINUE highlighted, NEW GAME, NEW GAME
PLUS, no icons, and the shared help bar along the bottom (copyright, "SELECT SHORT CUT MENU", "○✕ OK",
"△□ CANCEL"). The help bar is drawn by the page itself, last (§5). A faint arrow at about (40–85, 330) in ours
isn't in the capture. [?]

Open: [?]
- the fade or timer when leaving the page (`*(0x501498)+0x4C` = 40, §4.5),
- the stick thresholds and repeat timing (input.md §1–2),
- the background animation (table A, §2.1 of screen.md is the candidate).

## 5. The help bar [C]

Pages don't draw the shared frame screens in list order. Each page's draw method ends with a call to 0x228520,
which draws one of two help bars on top of everything:
- argument −1: screen number 2 (19,584): the copyright on the left and three hints on the right,
- argument ≥ 0: screen number 1 (19,583), the same with a message: the argument is a string id drawn into its text
  box 0 (0x202780, 0x20A080).

The hint bits come from `*(0x501498)+0x7C`. Bit *n* sets sprite property 23 (palette) of hint item *n* to 0 (lit)
or 1 (greyed). On 19,584 the items are 0, 1, 2; on 19,583 they are 1, 2, 3. Bit 0 is SELECT SHORT CUT MENU, bit 1
"○✕ OK", bit 2 "△□ CANCEL".

Nothing is drawn while the byte at `*(0x501498)+0x78` is non-zero and the word at +0x68 isn't 1. [C for the test,
? for when that happens]

Page 15 passes −1 from both of its states' draw methods (0x23F380, 0x23F140).

## 6. Page 22: GAME OPTION [C unless tagged]

The main menu's sixth icon. Constructor 0x296F10, method table 0x3E3F90 (+0x14 0x293380 state switch, +0x1C update
0x293990, +0x20 draw 0x296780, +0x24 open 0x295E20, +0x2C opening 0x2959E0, +0x30 close 0x295530).

Its screens after the 21 shared ones (page list at 0x3C6D40):

| Screen no. | Entry | Content |
|---|---|---|
| 385 | 19,509 | grey background with the wave decorations |
| 386 | 19,510 | "OPTION" title, the seven icons, caption pill (text box 24), two rows of 80 × 80 frames |
| 387 | 19,511 | BUTTON CONFIG's three-line device list and a controller drawing |
| 388 | 19,512 | the tab "OPTION │ <section>" (item 1's picture names the section) |
| 389 | 19,513 | GAME CONFIG: ten rows |
| 390 | 19,514 | SOUND CONFIG: two volume sliders and WINDOW |
| 391 | 19,515 | VIEW CONFIG: VIEW, VIEW POINT and a picture of the view point |
| 392 | 19,516 | controller settings: two rows and a controller drawing |
| 393 | 19,517 | Driving Force settings: two rows and a wheel drawing |
| 394 | 19,518 | button assignment for both controllers, ten rows, "R1 DEFAULT" on each side |
| 401 | 19,525 | a "LOAD SYSTEM DATA" style box (not drawn by the states below) [?] |
| 395 | 19,519 | "R1 DEFAULT" |

It also uses the shared screens 6 (19,588, the message window) and 7 (19,589, the YES/NO window), §7.

### 6.1 States and navigators

The constructor builds two lists of eleven navigators (+0x38 for pad 1, +0x3C for pad 2) and selects both by the
current state, like the main menu's one list (§4.4). Pad 2's entry is an empty navigator except in state 6.

| State | Name | Pad 1's navigator | Cursor / values (bytes of the page object) |
|---|---|---|---|
| 0 | icon row | option, left/right over 7, wrapping | +0x1F9 |
| 1 | GAME CONFIG | list of 10 rows (0x217A20) whose rows are options | +0x1FA; values +0x1FB..+0x204 |
| 2 | SOUND CONFIG | list of 3 rows: two sliders over {0, 16} (0x2162B0), one option over 2 | +0x205; +0x208, +0x20C (words), +0x210 |
| 3 | BUTTON CONFIG device | vertical option over 3 (method table 0x3E37D0: up/down change the value) | +0x213 |
| 4 | controller | list of 2 options | +0x214; +0x215, +0x216 |
| 5 | Driving Force | row of 2 with an enabled mask | +0x217; mask +0x218 |
| 6 | button assignment | a grid (0x214A90) per pad of ten rows of two | pad 1 +0x234, pad 2 +0x238 |
| 7 | calibration | none | |
| 8 | VIEW CONFIG | list of 2 rows: options over 2 and over 5 | +0x21C; +0x21D, +0x21E |
| 9 | ALL DEFAULT question | vertical option over 2 | +0x250 |
| 10 | ALL DEFAULT done | none | |

A value navigator keeps a (min, max, pointer) triple; 0x1EE180 and 0x1EE130 first clamp the byte to max − 1. Its
move kinds are those of the main menu's cursors (0 moved, 1 wrapped, 2 unchanged).

The page also keeps +0x260, the page to go back to (the front end's "from" page, +0x20), +0x258 (set when the page
is being entered or left, cleared by most state requests), +0x25C (1 after a confirm, 0 after a back) and a state
history at +0x40 (8-byte entries {state, +0x258 value}, count at +0xC0).

Starting up: every working value is loaded from the settings (§6.2), the cursors are 0, state 0, +0x258 = 1. Coming
back from page 1 restores the icon cursor and +0x260 from page 1's stash (+0x204, +0x208, read through 0x20E8A0, §8),
and applies the BGM and SFX volumes from the settings again (0x1D82B0, 0x1D8020). [C]

### 6.2 The settings

0x314C00(0) returns the save state; the option settings start at save state + 0x21D40. Defaults from 0x157C10:

| Offset | Setting | Values | Default |
|---|---|---|---|
| +0x24 | VIBRATION | word, 1 = ON | 1 |
| +0x18 | COURSE PICT | 1 = ON | 1 |
| +0x14 | COURSE GUIDE | 1 = ON | 1 |
| +0x10 | COURSE BAR | 1 = ON | 1 |
| +0x20 | METER | 1 = ON | 1 |
| +0x0C | CAUTION BAR | 1 = ON | 1 |
| +0x04 | BACK MIRROR | 1 = ON | 1 |
| +0x1C | GHOST | 1 = ON | 1 |
| +0x00 | MISSION | 1 = AT, 0 = MT | 1 |
| +0x08 | CA SIGN | byte: 0 MAN, 1 WOMAN, 2 SE | 0 |
| +0x28 | VIEW | byte: 0 DRIVER'S, 1 BEHIND | 0 |
| +0x29 | VIEW POINT | byte 0..4 (shown 1..5) | 2 |
| +0x2C | BGM VOLUME | byte 0..15 | 15 |
| +0x2D | SFX VOLUME | byte 0..15 | 15 |
| +0x30 | WINDOW | word: 1 = OPEN | 0 |
| +0x34.. | each player's controls, 0x58 bytes (player 2 from +0x8C), §6.10 | | 0x157B40 |

The page works on copies. A GAME CONFIG byte is 0 when its setting is 1 (ON / AT) and 1 when it is 0, so the first
choice on screen is value 0. R1 restores a section from 0x157BE0 (game), 0x157BB0 (sound: 15, 15, window 0) and
0x157BD0 (view: 0, 2).

### 6.3 Input (0x293990)

After the page logic, each pad's menu code is read like the main menu's (input.md §4), passed to that pad's
navigator (0x23D9F0), and the result kept (+0x1E0, kind at +0x1E8; pad 2 at +0x1EC/+0x1F4). Then:
1. Sounds for each pad's handled move: kind 0, 1, 3 → menu sound 3; 2 → 4.
2. Pad 1's code is back → menu sound 2 (in every state).
3. 0x292CD0: in state 2 the working volumes are written to the settings (+0x2C, +0x2D) every frame, and after a
   normal move (kind 0) of row 0 or 1 the new volume is sent to the sound system (0x1D82B0 BGM, 0x1D8020 SFX). So
   the volumes are heard while they change, and a move's sound still has the old SFX volume. State 5 rebuilds its
   mask (bit 1 when 0x296D80 says so); state 7 runs the calibration task. [I for 5 and 7]
4. Pad 1's code: R1 → in states 1, 2, 4, 6, 8: 0x292800(page, 0) (§6.5) and menu sound 0; back → 0x292E50;
   confirm → 0x293050. Pad 2's R1 → in state 6 only, 0x292800(page, 1).

The page writes no help-bar hint bits (+0x7C of the front-end state); nothing in 0x291000–0x2A0000 stores there, so
the bits stay as the main menu left them (OK lit, CANCEL grey). [I from the absence of writes]

### 6.4 Confirm (0x293050)

Sets +0x25C = 1, then by state:

| State | Cursor | Goes to |
|---|---|---|
| 0 | 0 GAME CONFIG | state 1 |
| 0 | 1 SOUND CONFIG | state 2 |
| 0 | 2 BUTTON CONFIG | state 3 |
| 0 | 3 VIEW CONFIG | state 8 |
| 0 | 4 LOAD, 5 SAVE SYSTEM DATA | page 1 (no timer); then the icon row is requested again and pushed |
| 0 | 6 ALL DEFAULT | state 9 |
| 1, 2, 8 | | back to state 0 |
| 3 | 0 CONTROLLER, 1 Driving Force, 2 Driving Force Pro | states 4, 5, 6 |
| 4 | | state 6 |
| 5 | 0 BUTTON CONFIG, 1 CALIBRATION | state 6, 7 |
| 6 | | back to 3, 5 or 3 by +0x213; refused (sound 4) while +0x248 is set |
| 7 | | nothing, no sound |
| 9 | YES / NO | state 10 / back |
| 10 | | back to state 0 |

"Goes to" pushes {current state, 0} on the history and requests the state with +0x258 = 0. "Back to s" requests the
history entry: with an empty history the state s itself; if s is the current state, the last entry; otherwise the
entries are popped down to the one for s. Every confirm but state 7's plays menu sound 0.

### 6.5 Back (0x292E50) and R1 (0x292800)

Back sets +0x25C = 0, then:
- state 0: leaves the page for +0x260 with the timer (0x20C5C0(…, 1)), +0x258 = 1. Coming from page 12 or 13 with
  a save, +0x260 is first set to 13 when the save byte +0xD14 is set, else 12; coming from 33 without a Record Tour
  save (halfword at save state + 0x210F0 = 0), to 15.
- states 7: nothing; 9: the YES/NO cursor goes to NO; 10: the history is popped down to its icon-row entry [?].
- the others: the last history entry is popped and requested (an empty history requests the current state).

R1 copies the settings, runs the section's default routine on the copy and loads the copy into the working values,
so nothing is kept until a confirm. In state 2 it also sends both volumes to the sound system, redraws both
sliders and sets +0x1E8 to 0.

### 6.6 Keeping or dropping the changes (0x293380, at the switch)

Called with the state being left, before the current state changes:
- after a confirm (+0x25C = 1): state 1 writes its ten values back (+0x1FB.. as `value == 0`, CA SIGN as is);
  state 2 writes WINDOW as `value == 1`; state 8 writes VIEW and VIEW POINT; state 10 resets everything with
  0x157C10 and sends both volumes; state 6 writes the button maps.
- after a back: state 2 puts the volumes saved at the section's start (+0x211, +0x212) back into the settings and
  sends them.
- leaving state 0: every working value is reloaded from the settings and every section cursor set to 0, so each
  visit starts on the first row with the kept values.
- requesting state 7 starts the calibration (0x296C90).

The volume routines: BGM (0x1D82B0) sends `0x3998 × setting / 15` to the music channels (0x1D7F50, 0x1D7120);
SFX (0x1D8020) sends `0x180 × setting / 15` to ten channels (0x1D7F20, 0x1D7040). A menu sound request reads the
SFX byte straight from the settings, and plays on one of the ten channels, so the option works on it twice (formats/sound_bank.md §4).

### 6.7 Opening, opening animation, closing

Open (0x295E20), by the new state:
- 0: if +0x258 is set, the background (385) plays 471 in slot 1 and 472 looping in slot 3; coming back from page 1
  (icon 4 or 5) slot 1 is also rewound (0x223440) [?]. If the previous state is below 9, the icons (386) play 473 in
  slot 1, 474 in slot 5 and 475 in slot 2 (the exit, held). The frame widget is set on group 27 (7 frames, pulse 583).
- 1: 389 plays 476 / 477 in slots 1 / 2; the tab's item 1 shows picture 1; frames on group 162; 395 plays 491
  looping in slot 3.
- 2: 390 plays 478 / 479; tab picture 3; frames on group 86; both sliders drawn without the blink; 395 plays 491.
- 3: 387 plays 483 / 484; tab picture 2; frames on group 28. 4: 392 (485 / 486, group 39). 5: 393 (487 / 488,
  group 27; its item 30 shows picture 9 or 10 by +0x213). 6: 394 (489 / 490, groups 215 and 216 with pulses 583 and
  585; item 223 shows picture 15 + +0x213). 7 and 10: the message window opens (0x21E080 on shared screen 6).
  9: the YES/NO window opens with strings 711 / 712. [C for the calls, ? for the dialogs]
- 8: 391 plays 481 / 482; frames on group 48; tab picture 4; 395 plays 491.

Opening (0x2959E0) advances until done: state 0 background slot 1 and icons slots 1 and 5; states 1–6 and 8 the
state's screen slot 1; state 2 then draws both sliders with the blink. 9 and 10 are done at once.

Close (0x295530): first the frame widget of the current screen (+0x254) is switched off. If +0x258 is set (leaving
the page) the close ends at once. Otherwise the state's screen advances slot 2 (its exit) to the end; state 0 only
when going to a state below 9; state 2 also rewinds slot 3 and draws both sliders at 0.

### 6.8 Drawing (0x296780)

Every frame: the background advances slot 3 and is drawn; states 1–8 draw the tab; then by state (table 0x3DBF60):
- 0, 9, 10 (0x295300): while idle (0x20C4C0: no state or page change under way) the frame widget follows the icon
  cursor; text box 24 shows string 2,719 + icon (GAME CONFIG … ALL DEFAULT); the icons are drawn; the help bar shows
  message 2,726 + icon. States 9 and 10 draw their window with 2,789 / 2,790 and help message 814 (blank).
- 1 (0x294F30): help message 2,748 + row. While idle: 395 advances slot 3 and is drawn; the frame widget follows the
  row; for each row r the value marker (children of group 62 + r: items 41 + 2r + k, row 9 items 59–61) shows only
  the selected value; text boxes 3r and 3r + 1 get ON / OFF (798 / 799; AT / MT 2,743 / 2,744 on row 8) with palette
  3 on the selected one, 0 on the other, and box 3r + 2 the label 2,733 + r; row 9 has MAN / WOMAN / SE
  (2,745–2,747) in boxes 27–29 and its label in box 30. The arrows of row r (group 111 + r) are shown only on the
  cursor row and only while idle. No texts are drawn while not idle.
- 2 (0x294C10): help message 2,772 + row. While idle: 395; after a handled move (+0x1E8 ≠ 4) the frame widget is set
  up again and slot 3 rewound, and the moved row is redrawn: WINDOW shows item 16 for CLOSE or 17 for OPEN, a slider
  is redrawn with the blink; the frame follows the row; slot 3 advances while the cursor row's volume is above 0;
  texts: BGM VOLUME 2,767 (box 1), SFX VOLUME 2,768 (box 3), WINDOW 2,769 (box 6), the volumes through format 806
  (`{fffa}`) in boxes 0 and 2, CLOSE / OPEN 2,770 / 2,771 in boxes 4 / 5 with the selected one in palette 3. Row
  arrows: groups 70 + r.
- 8 (0x293D90): help message 2,762 + row. While idle: 395; frame; VIEW marker items 11 / 12; VIEW POINT markers
  13 + k; texts VIEW 2,759 (box 0), VIEW POINT 2,760 (box 3), DRIVER'S / BEHIND 2,765 / 2,766 (boxes 1 / 2), the
  numbers 1–5 through format 806 in boxes 4–8, selected ones in palette 3. Always: item 30 shows picture
  8 + VIEW POINT. Row arrows: groups 37 + r.
- 3–7: their own draws (0x294710, 0x294510, 0x294280, the calibration message), not traced. [?]

The slider (0x294990, arguments value, BGM?, blink): BGM uses bar 51, square group 55 and squares 21–35; SFX bar 53,
group 56, squares 36–50. The bar's palette (property 23) is set to the value; the group and every square get
opacity 1 and are shown; with the blink, the squares before square `value − 1` are hidden and animation 480 plays
looping in slot 3 on square `value − 1` (square 0 at value 0). 0x223580 / 0x203160 start an animation with its keys'
item replaced by the given one. [C for the calls, I for what the pictures mean]

Compared with the original: not yet; no capture of page 22 exists in the project. [?]

### 6.9 Not traced yet [?]

- states 5 and 7 and the Driving Force Pro's button assignment (device 2 of state 6): the wheels' rows, masks and
  strings (0x292490's other branches, 0x294510), and the calibration task (0x296C90, 0x296B80, 0x296D80),
- how the game reads the button maps during a race (the remap at 0x22C760 / 0x22C5E0, input.md §1),
- page 1 (LOAD / SAVE SYSTEM DATA) and the stash 0x20E8A0,
- what 0x221C10's mode argument 4 changes against a plain move of the frame,
- how the 0x180 SFX channel level combines with a menu sound's request volume.

### 6.10 BUTTON CONFIG [C unless tagged]

**The controls in the settings.** Each player has 0x58 bytes (player 1 at +0x34, player 2 at +0x8C):

| Offset | Content | Default (0x157B40) |
|---|---|---|
| +0x00 | button map for the controller, 26 bytes | identity (0x22CF50) |
| +0x1A | button map for the Driving Force | identity with [0] = 6, [1] = 13, [6] = 1, [7] = 7 |
| +0x34 | button map for the Driving Force Pro | identity with [8] = [9] = 0x1A |
| +0x50 | D/A SETUP: analog pressure for each button, word, 1 = ON | 1 |
| +0x54 | accelerate with the right analog stick, word, 1 = ON | 0 |

A map has one byte per logical button (input.md §1): `map[b]` is the logical button that pressing *b* stands for,
0x1A for none. [C for the layout and the writes, I for the reading at race time]

**State 3, the device list** (screen 387): CONTROLLER, Driving Force(TM), Driving Force(TM) Pro (strings 2,776–2,778
in boxes 0–2, only while idle), help message 2,779 + device, the drawing on the right is item 30's picture 6 +
device, frames on group 28. Up and down choose (wrapping). Confirm: 0 → state 4, 1 → state 5, 2 → state 6. Leaving
state 3 either way loads the chosen device's values (0x293380): for the controller the two switches (+0x214 = 0,
+0x215 = `+0x88 == 0`, +0x216 = `+0x84 == 0` of player 1) and the grid (0x292490).

**State 4, the controller's switches** (screen 392): rows "right analog stick" and "D/A SETUP" (labels 2,782 /
2,783 in boxes 2 and 5, ON / OFF in boxes 0, 1 and 3, 4 with the selected one in palette 3; value markers items 8 /
9 and 10 / 11; row arrows groups 28 + r; frames on group 39), help message 2,784 + row, R1 DEFAULT (395). A list of
two options, wrapping. Confirm goes on to state 6 (pushing 4). R1 loads 0x157B40's values. Nothing is kept here; the
switches are written when state 6 is confirmed.

**State 6, the button assignment** (screen 394), for the controller: a grid per pad (0x214A90; pad 1 +0x234, pad 2
+0x238) of ten function rows: ACCEL, BRAKE, SIDE BRAKE, SHIFT UP/SHIFT LOCK, SHIFT DOWN/LOCK, BACK, VIEW CHANGE,
BACK VIEW, PASSING, LIGHT ON/OFF (strings 2,791 + row in boxes 42 + row). Each row's value is the button that gives
the function: 0 △, 1 □, 2 ○, 3 ✕, 4 L1, 5 L2, 6 L3, 7 R1, 8 R2, 9 R3, 10 none (pad 1 +0x21F + row, pad 2
+0x229 + row).
- The function rows stand for the logical buttons 8, 9, 13, 11, 10, 7, 6, 15, 12, 14 (✕ □ R2 R1 L1 ○ △ R3 L2 L3,
  0x291DE0), and the values for 6, 9, 7, 8, 10, 12, 14, 11, 13, 15, 0x1A (0x291D20; 0x291EF0 is the inverse).
- Loading (0x292490): rows enabled +0x23C = 0x3FF; values allowed +0x240 = 0x3FF for rows 2–9 and +0x244 = 0x3FF
  without bits 6 and 9 (no L3, R3) for ACCEL and BRAKE; every value 10, then for each button b of 6..15 with
  `map[b]` a function's button, that function's row gets b's value (0x292040).
- Up and down move over the enabled rows, left and right over the allowed values (row navigators, 0x217270); both
  wrap and skip like the main menu's cursors. Pad 2 drives the right-hand grid the same way.
- Drawing (0x294060, 0x294280): each enabled row shows its button as item (2 or 12) + row with picture 18 + value;
  two rows of one pad with the same value (not 10) both show their marker (items (72 or 102) + row) and set +0x248;
  the help message is 2,803 "Some buttons are redundant." then, 2,802 otherwise. While idle: the cursor row's bar
  (items (132 or 162) + row), the frames (groups 215 / 216, pulses 583 / 585), the function names, the two R1
  DEFAULT labels (group 212, items 0 and 1 blinking with 491 and 434 in slots 3 and 4) and the marker groups 218 /
  219. A handled move redraws the buttons.
- Confirm is refused (menu sound 4) while +0x248 is set; otherwise it goes back to the device list (state 3, or 5
  for the Driving Force). R1 on a pad: that pad's rows from the device's default map.
- Kept (0x293380 leaving state 6 after a confirm), per player: from the player's map, for each enabled row with a
  button, `map[button] = function`; and every other button 0..15 that gave the function gets 0x1A. Then +0x84 =
  `+0x216 == 0` and +0x88 = `+0x215 == 0` (the same switches for both players). [C]

The port adds a fourth device, KEYBOARD, which the original doesn't have (dev/APP.md "Keyboard").

The opening and closing animations are in §6.7; state 6 also shows item 223's picture 15 + device.

## 7. The shared windows [C unless tagged]

Two of the 21 shared screens every page loads are windows any page can show: screen number 6 (19,588), a message
window with one text box (item 17), and screen number 7 (19,589), a question with two answers (text boxes 0 and 1,
the question in box 35, the answers' frames in group 37). The window's state lives in the screen's run-time object.

**Open** (0x21E080: screen, answer 1, answer 2, pulse): the answers default to strings 711 YES and 712 NO (−1 keeps
them); the phase (+0x1B0) becomes 0. Screen 7: animations 871 (opening, slot 0) and 872 (closing, slot 1), answer
boxes at opacity 1, and the frame widget on group 37 (2 frames, index −1 so all hidden; pulse 585 when the last
argument is 1, else 583). Screen 6: 869 and 870. Both animations start without loop; the closing one stays at its
first frame. +0x1B4 = 1 (frames active).

**Draw** (0x21DB60: screen, cursor, message id), once a frame, runs the phases:
- 0: sets the front end's busy bit 0x40 (+0x80 of the front-end state), then phase 1 at once;
- 1: advances slot 0; when it has ended, phase 2;
- 2: clears the busy bit. Screen 6 draws the message into box 17. Screen 7 moves the frame widget to the cursor
  (0x221C10, mode 4), shows group 37 while +0x1B4 is set (hides it otherwise), and draws answer 1, answer 2 and the
  message into boxes 0, 1 and 35;
- 3: sets the busy bit; screen 7 switches the frame widget off; advances slot 1; when it has ended, phase 4 and the
  busy bit is cleared;
- 4: nothing (the window isn't drawn).
The screen is drawn in phases 1–3. Texts are only drawn in phase 2.

**Close** (0x21CFE0): if the phase isn't 4, it becomes 3 and the call returns 1 (still closing); in phase 4 it
clears a word at 0x501420 [?] and returns 0. Pages call it every frame from their close method until it returns 0.

While the busy bit is set, the pad manager's enable masks (+0x14, +0x18) become 0x180000 (only "none" and "not
connected" pass) instead of 0x187FFF (0x2126B0), so menus get no input while a window opens or closes.

GAME OPTION's ALL DEFAULT (§6.4): state 9 opens screen 7 with 711 / 712 and draws it with its cursor (+0x250, up and
down wrap) and question 2,789; state 10 opens screen 6 and draws 2,790. Both pass help message 814 (blank). Confirm
in state 9 on YES goes to 10, on NO back to the icons; back in 9 only moves the cursor to NO. Confirm in 10 goes back
to the icons, and leaving 10 after that confirm resets every setting (0x157C10, §6.6). Back in 10 pops the history
down to the icon row's entry without a state request, so only confirm leaves the message. The icon row coming back
from 9 or 10 skips its entrance animations (the previous state isn't below 9) and the background keeps running.

## 8. Page 1: the memory card page [C unless tagged]

Page 1 runs one save job (formats/memcard.md §4) and shows its progress and questions. Constructor 0x36A5A0,
method table 0x3E4A10 (update 0x36BA80, draw 0x36B6F0 → 0x36A8D0, open 0x36B4F0, opening 0x36B3E0,
close 0x36B2C0). Coming from page 22 it stashes GAME OPTION's icon cursor and +0x260 (restored when page 22 is made
again, §6.4) and sends the job by icon: **4 LOAD → job 1, 5 SAVE → job 2**, kind SYS, the whole save state, card 0.
Built with no page before it (+0x20 = −1, the first visit of `HOMEMENU`, §3) it sends **job 0, the autoload**, with
title 0 (LOAD SYSTEM DATA), §8.5. From page 47 and from other pages (0x31DF10 / 0x31DF90) it sends other kinds
[?]. Page 35 (0x314360) also sends job 0 when its own job ends with status 3 [C; when that happens is open].

### 8.1 The job's status (job +0x54)

The page steps the job once a frame (0x314D40 → 0x340320) with the frame's buttons. The job's own status picks
the message (0x36A8D0, table 0x3E0860), and how it is answered (table 0x3E0770):

| Status | Message (string id) | Kind |
|---|---|---|
| 1 | — (finished; the page leaves) | |
| 2 | — (deciding) | |
| 3 | — (finished, cancelled) | |
| 4 | 1041/1042 "Quit before loading/saving …?" | question; page 1 skips it: 4 becomes 1 at once |
| 5, 6, 7 | 1043–1045 "Checking …" | progress |
| 8 | 1046 failed to load from the card | message |
| 9 | 1047 no memory card | message |
| 10, 11 | 1048 "… not found" | message |
| 12 | 814 (blank): the slot list of the multi-slot kinds | progress |
| 13 | 1050 "Load … ?" | question |
| 14 | 1051 (SYS) / 1052 not formatted, format and save? | question |
| 15 | 1053 "Save … ?" | question |
| 16 | 1054 "… already exists … Overwrite?" | question |
| 17 | 1055 "… is corrupt. Overwrite?" | question |
| 18 | 1056 "LOADING …" | progress, busy mark |
| 19 | 1057 finished loading | message |
| 20 | 1058 failed to load | message |
| 21 | 1059 formatting | progress |
| 22 | 1060 failed to format | message |
| 23 | 1061 "SAVING …" | progress, busy mark |
| 24 | 1062 finished saving | message |
| 25 | 1063 failed to save | message |
| 26 | 1064 "… is corrupt" | message |
| 27 | 1065 failed to load, corrupt | message |
| 28 | 1066 no more save files | message |
| 29, 30 | 1067, 1068 not enough space | message |
| 31–35 | 1069–1072, 1085: the autoload's questions | question |
| 36 | 1086 "… is corrupt" | message |

Status 0 shows 1037 (blank) and isn't used by these jobs. Arguments, in placeholder order ({fffb} a string id,
{fffa} a number): the data's name (1074 "TXRD2 SYSTEM DATA" for SYS) and the card slot + 1; 1043–1045, 1048,
1050, 1053–1058, 1061–1064 and 1086 take (name, slot); 1046, 1047, 1049, 1051, 1059, 1060 and 1085 only the slot;
1052 (slot, name); 1065 (name, slot, name); 1041/1042 the name; 1066 the number of slots of the kind (job +0x1C);
1067, 1068, 1069 and 1070 (slot, size in KB, name), the size being 170 for SYS and 105 for title 4 or 5 [?]; 1071
(name, slot, 1075 "SYSTEM DATA"); 1072 (name, slot). For 1067–1070 and 1072 the order shown is the one for a
language value (0x3EEE00, build_archive.md §3.3) of 0 or 1; value 2 swaps the size and the name. [C for the table 0x3E06B0, I for
placeholders being taken in order]

A question's answer (+0x6C, or +0x70 for status 4) starts at **0, which is NO**; 1 is YES. Up/left and down/right
move it, wrapping between the two (0x33E660); Back moves it to NO without answering; Confirm answers. A message
waits for Confirm and then becomes 4. [C for the logic, I for which of the job's button bits are which buttons]

### 8.2 LOAD SYSTEM DATA (job 1, 0x33F2D0) and SAVE SYSTEM DATA (job 2, 0x33EE30)

The card manager first checks the card (status 5), lists the save folders (6) and classifies each slot (0x3400B0):
1 no folder, 3 broken (icon.sys not 0x3C4 bytes, icon of another size, data file shorter than the summary), 4 a save,
5 another state [?]. For a kind with one slot the job then decides (status 2):

- **Load:** no folder (1 or 5) → 10 "not found"; broken → 26 "corrupt"; a save → 13 "Load … ?". YES → 18 LOADING:
  the data file is read, its checks run (memcard.md §5.2) 0x2000 bytes a frame, and the data is copied over the
  save state 0x2000 bytes a frame; then 19 "finished loading", or 27 "corrupt" when a check fails. NO → 4.
- **Save:** the file list and icon.sys are built (0x33FBD0; 30 "not enough space" if that fails); no folder →
  15 "Save … ?"; broken → 17 "corrupt. Overwrite?"; a save → 16 "already exists. Overwrite?". YES → 23 SAVING
  (memcard.md §5.1), then 24 "finished saving" or 25 "failed to save". NO → 4.

Status 4 then 1. On 1, and once the job has been reset (0x314D00), page 1 asks for the page it came from: page 22,
without the timer (0x36BDDC).

### 8.3 What is shown when (0x314D40, 0x314E40)

The page shows a queue of statuses, not the job's own: every new status is queued with a hold time of 60 frames
for 5 ("Checking") and 1 frame for the others; the head's time counts down every frame, from the frame it is queued,
and the head leaves at 0 (a ring of 64, job +0x5AC/+0x5B0/+0x5B4). Each frame a status is queued if the queue is
empty or the status differs from the last queued. So "Checking" stays up 59 frames even on a fast card, while the
job, and its answers, have already moved on.

### 8.4 Drawing

Screens 385 (19,509, the background shared with page 22) and 401 (19,525, the window). Open (page state 0):
385 plays 471 in slot 0 and 472 in slot 1 (loop); 401 plays 528 in slot 0, 529 in slot 1 (stopped; the close),
530 and 531 in slots 2 and 3 (loop), 532 in slot 4, and its answer list (group 66, three frames, pulse 583) is set
up. Opening advances 401's slot 0, and 385's slot 0 unless the page came from page 22. Closing hides the list and
plays 401's slot 1.

On every change of the shown status, slots 2–4 restart and the title (item 61, a sprite) takes picture 20 + the
page's +0xE4 (0 for a load: LOAD SYSTEM DATA, 1 for a save: SAVE SYSTEM DATA). By kind: a question shows frames 24 and 25 and hides 26,
writes YES (711) and NO (712) into text boxes 0 and 1, and highlights frame 0 for YES or 1 for NO; a message shows
26 only, writes OK (792) into box 2 and highlights it; progress hides all three and the list. The message goes into
text box 64. Item 60 (six turning frames) shows only during 18 (advancing slots 3 and 4) and 23 (slots 2 and 4).
385's slot 1 advances every frame. [C for the calls, I for what the slots look like]

### 8.5 The autoload at boot (job 0, 0x33F650) [C unless tagged]

On the first visit of `HOMEMENU` page 1 is built with no page before it (§3) and sends job 0 for SYS with the whole
save state. Each frame it steps the job with a sixth argument, job +0x60, set when +0x20 is −1: "at boot".

**The card manager's answers** (0x33E810, by the card state at job +0x56), for job 0:
- no card (state 2, 0x33FA00): **31** (1069 "No memory card … Over 170KB of free space is required … Start the game
  anyway?");
- state 3 [? its meaning]: **35** (1085 "Autoloading … failed. The system data is corrupt. Start the game without
  being able to save …?"); the other jobs get 36;
- not formatted (state 4): **4** at once, nothing asked;
- the slots listed (states 7, 8): the decision below;
- a read that fails (0x33EBC0): **34** (1072 "Failed to load … Start the game without autoloading?"); job 1 gets 20.

**The decision** (0x33F650), made when the card's state has just changed (job +0x58), from the slot's class
(§8.2, 0x3400B0):
- 1, no save: if the save could be written (0x33FBD0, the file list and icon.sys) → **4**, the game starts with the
  save state as it is; else **32** (1070 "Not enough space … Start the game anyway?");
- 3, broken: **33** (1071 "Failed to load … is corrupt. Start without autoloading?");
- anything else (4, a save): the reads are queued (0x19F800) and, once accepted, **18** LOADING, as for job 1.

When the load ends (0x33ECE0): the checks pass → 19 "finished loading", which **at boot becomes 4 at once**,
without waiting for OK; the checks fail → **33** (job 1 gets 27).

**The questions 31–35** start on NO (+0x6C = 0) and move as in §8.1. YES → 4. NO → **3**. After a YES to 33 the
save is checked again (0x33FBD0): if it couldn't be written, 32 follows.

**Page 1 with job 0** (0x36BA80):
- shown status 3: the job is reset (0x314D00) and **job 0 is sent again**, with sound 0; so NO means "try again";
- shown status 1 (the job finished, then reset): the page plays no sound (it does for the other jobs) and, because
  it came from nowhere, does not go back: it clears the movie queue (0x5014D0 / 0x5014D4) and queues three
  entries for `MOVIE` (boot.md §4), sets the front end's +0x6C to **15** and asks for **page 53**, which makes
  0x20B2E0 switch to `MOVIE` (§2: page 52 → `CAR_RUN`, 53 → `MOVIE`, 54 → `HOMEMENU`).

So on a PS2 with a good save the autoload shows "Checking" for 59 frames, LOADING while the data is read and checked
(about 34 frames for 0x21E28 bytes, memcard.md §5.2), and goes on; with no save it shows only "Checking". The
settings, and the rest of the save state, are in place before the boot movies start. [C for the logic, I for the
frame counts on a real card]

## 9. Page 0: name entry (Conquest NEW GAME) [C unless tagged]

Constructor 0x321DA0, method table 0x3E45B0 (update 0x323F70). Screens 43, 44, 45 (archive 19653–19655): the
keyboard of 66 keys, the name line and the End key. The main menu's Conquest list sends NEW GAME and NEW GAME PLUS
here (§4.5).

**The keyboard.** A cursor of row (+0xD8, 0–5) and column (+0xDC, 0–12), moved by the page's grid navigator
(0x23D9F0, the same dispatcher as GAME OPTION); a move plays menu sound 3, a refused one 4. The keys:

| Row | Columns 0–12 |
|---|---|
| 0, 1 | `A`–`Z` (character `A` + 13·row + column) |
| 2, 3 | `a`–`z` (`a` + 13·(row − 2) + column) |
| 4 | `0`–`9` (columns 0–9), `-` (10), `_` (11), **Bs** (12) |
| 5 | **End** |

**The name** is kept at +0xED, its length at +0xE0, **at most 10 characters**, always 0-terminated; for each
character the page also keeps the (row, column) of its key (+0xF8, two bytes each) [I: for drawing]. It starts empty.

**Confirm** (code 0x10, 0x323760), in the keyboard state (0):
- a character key: appended if the name has fewer than 10 characters; with 10, only Bs does anything;
- Bs: deletes the last character, if any;
- End: an empty name becomes the default **`K_taro`** (0x3C7E98, with its key list from 0x3DF230); then the page
  goes to state 1, a question whose answer is +0xD4 [I: "OK with this name?", the text not traced yet].
**Start** (code 0x40) puts the cursor on End (row 5).
**Back** (code 0x20, 0x323650): deletes the last character; with an empty name it goes back to **page 15**. In
state 1 it sets the answer to the NO side (+0xD4 = 1) [I].

**State 1, the answer** (confirm): NO (+0xD4 = 1) returns to the keyboard (the state history, +0xBC). YES (0):
- the new game is started on the save state with the name: 0x23B390 for NEW GAME, or 0x23B190 when the main
  menu's list choice (+0xCE of the front end's page object, 0x20E8A0) is 2, NEW GAME PLUS; then a counter of the
  save state (+0xD70) is clamped at 0 [? what it counts];
- one movie entry is queued, **movie 2, `MV0/02_CNQOP.PSS`** (the Conquest opening, 0x3C8798), sound 0x17,
  item −1, button mask 2 (Start) [boot.md §4 for the fields];
- the page asks for **page 53** (MOVIE) with the front end's return page **+0x6C = 12**.

So NEW GAME is: name → Conquest opening movie → page 12. [C]

**Drawing** (0x323340 → 0x322B20 in state 0): screen 43 is the background, 44 the keyboard and the name, 45 the
question. The key frames are group 109 of 44 (one per key, index 13·row + column, End = 65; pulse 583; 0x221C10
mode 4). The name: child *i* of group 105 shows picture 13·row + column of its key, child *i* of group 104 the same
+ 64 (the reflection); the rest are hidden. 0x322340 places them centred in the group's width W (400; the letters
are 40 wide): x = W/2 + (i − (n − 1)/2)·w − W/20, sliding over 15 frames (+0xE8) from the old length's layout
(+0xE4). The question: text boxes 6 (2598 "Is this account name OK?"), 4 (711 YES) and 5 (712 NO) of 45, frames
group 7 at +0xD4. Opening (0x323150): state 0 plays 576 on 43 (slot 0), 577 on 44 (578 when coming back from the
question), 579 and 580 (looping); state 1 plays 581 and 582 on 45. [C]
579 and 582 are the **closing** animations (slot 1): they wait until their state closes (0x322EB0, by §4.7), so the keyboard is gone
before the question opens and the question before the keyboard comes back (578) or the page is left for the movie. Going back to page 15
from the keyboard has no closing (+0x28 = 15). The opening (0x322FF0) advances slot 0 of 43 and 44, coming from the question of 44 alone. The
question's texts are only there while the state is open (0x20C4C0). [C]

**What YES writes** (0x23B390, the save state): a reset (0x23C730), **word +0 = 1** (the main menu's CONTINUE
test, §4.3), the name at **+0x0C** (11 bytes, when not empty), then bitfields of 80 and 30 entries (0x238290),
0x238A30, 0x2386B0, an 11 × 3 table of 0x1C-byte records at +0x52D0 (0x22F470), 0x22F780, a table of halfwords
at +0x10000 − 0x2F48 (32 × 8), 0x32C2B0 on +0x575C / +0x45EC, and 0x22DBA0 on +0xD0B8. NEW GAME PLUS runs 0x23B190
first. [C for the calls and offsets; ? for what the set-up routines hold: the Conquest data]

Not traced yet [?]: the grid navigator's rules (wrapping, reaching End), the set-up routines' contents.

## 10. Page 12: the Conquest hub, "Kaido World" [C unless tagged]

Constructor 0x244970, method table 0x3E3790 (+0x14 state switch 0x2409D0, +0x1C update 0x240C40, +0x20 draw
0x244750, +0x24 open 0x244130, +0x2C opening 0x243CF0, +0x30 close 0x2438A0; confirm 0x240220 and back 0x240100
are called by the update). Reached after NEW GAME's name entry and the Conquest opening movie, and from the main
menu's CONTINUE (§4.5).

### 10.1 Screens

The page finds its screens by screen number (word 0 of each loaded screen, list at page +0x550):

| Number | Entry | What |
|---|---|---|
| 81 | 19,620 | the status panel: car photo, emblem, text boxes 29 (two strings, string 816), 30 (a number, 806), 31–33 (2557–2559 "New information / e-mail / BBS posts: n", each shown only when its count is not 0), the FANS bar |
| 82 | 19,618 | HOME bar with **7** icons: group 26 icons, 27 and 28 frames, 24 the item's name, 25 two arrows |
| 83 | 19,619 | HOME bar with **8** icons (theater): group 29 icons, 30 and 31 frames, 27 the item's name, 28 arrows |
| 86 | 19,623 | the message window: text box 18, groups 16–17 frame |
| 87–89 | 19,624–19,626 | full-width bands (news show, §10.6) |
| 90–104 | 19,627–19,641 | the news show: shop adverts (RARE ITEM!!, FULL TUNE!!, GOOD PRICE!!, BARGAIN PRICE!! CP) with slogans, race banners (STRAIGHT MATCH OPEN!!, TURBO FESTA, ADVANCE RACE OPEN!!) with course outlines, the race info box (1ST / PRIZE / PARTS) and course photos |
| 34–36 | 19,614–19,616 | logo screens (news show) |
| 7 | 19,589 | the shared YES/NO window (§7) |

### 10.2 The save data it reads

- Save word +4 ≠ 0, or save +0xCD4 bit 2 → **+0xCC = 1: the 8-icon bar** with the KAIDO THEATER; otherwise the
  7-icon bar. [I: the flag means the theater is open]
- **Events** at save +0xD0B8: a header (32 pairs of shorts, then five shorts, +0x80–0x88), then 32 records of 28
  bytes from +0x8C, copied into the page (+0xE8, +0x168, +0x174). A record starts with a type byte (0x0B: empty)
  [C]; the words that follow depend on the type [I: a type-10 record keeps its kind at +8 and parameter at +0x10].
  Search 0x354490 (by type and fields, 0x230F90), fetch 0x354360, add 0x22DBA0, remove 0x234620/0x2346B0.
  Types seen here: **9** "no car yet" (added by NEW GAME, 0x23B390), **10** a message to show (§10.5), 6 and 7
  news items (§10.6).
- **Messages due.** At construction the page calls 0x237E80: 0x237B70 lists the messages (ids 0–30) whose
  condition holds (a condition table at 0x3C7E70) and whose bit in the shown-bitset at **save +0xCE40** is clear; for
  each, the bit is set and a type-10 event is added with a (kind, parameter) from a switch on the id: 0 → (0, 0),
  1 → (1, 0), 2 → (2, 0), 3 → (3, 0), 4 → (4, 0), 5 → (4, 1), 6–16 → (5, 0–10), 17 → (6, 0), 18–20 → (7, 0–2),
  21–28 → (8, 0–7), 29 → (9, 0), 30 → (10, 0) (jump table 0x3D9AD0). When each is due: progress.md §3.

### 10.3 Construction

- Starting cursor by the page entered from (front end +0x20): 10 → 0, 39 → 1, 11 → 2, 43 → 3, 22 → 5, 14 → 6 (8-icon
  bar), 1 → the END GAME item (6 on the 7-icon bar, 7 on the 8-icon bar), anything else 0.
- Entered from page 13 or with no page before it (−1): if a type-6 event (parameter 0–7) or type-7 event
  (parameter 0–2) exists, the page starts in **state 3** (the news show, §10.6); otherwise state 0.
- **Enabled mask**: with a type-9 event only SHOP, OPTION and END GAME can be picked (0xA2 on the 8-icon bar, 0x62
  on the 7-icon bar), otherwise all (0xFF, 0x7F). Disabled icons draw at opacity 0.3 (§4.3).

### 10.4 State 0: the menu

| Cursor (8-icon bar) | Cursor (7-icon bar) | Name | Help text | Goes to |
|---|---|---|---|---|
| 0 | 0 | 974 GARAGE | 2542 | page 10 |
| 1 | 1 | 975 SHOP | 2543 | page 39 |
| 2 | 2 | 976 GO PASS | 2544 | page 11 |
| 3 | 3 | 977 TIE-UP SPONSOR | 2545 | page 43 (sponsors.md) |
| 4 | 4 | 978 GO NIGHT TIME | 2546 | page 13 |
| 5 | 5 | 997 OPTION | 2547 | page 22 |
| 6 | – | 981 KAIDO THEATER | 2548 | page 14 |
| 7 | 6 | 982 END GAME | 2552 | state 5 |

Tables: names 0x3D9CF0 / 0x3D9CD0, help texts 0x3D9D30 / 0x3D9D10, destinations by jump tables 0x3D9C90 /
0x3D9C70. Every page request uses the front end's timer. (2549 "???", 2550 "Change to day time." and 2551 aren't
used by these tables.)

- Input (0x240C40): left/right move over the enabled icons (sound 3; a refused move sound 4); Confirm plays sound
  0 and runs 0x240220; Back plays sound 2 and moves the cursor to END GAME (0x240100) — it doesn't leave the page.
- Help-bar hints: 7 normally, 6 while a type-9 event exists (no SELECT SHORT CUT MENU before the first car [I]).
- **Messages**: while in state 0 and not opening or closing, if a type-10 event exists the page takes its kind
  (+0x53C) and parameter (+0x540), sets the page counter +0x544 to 0 and goes to state 1.
- Open (0x2444E8): unless coming back from states 1, 2 or 5, animation **729** (8-icon bar) or **728** (7-icon bar)
  starts at slot 0 of the bar; the frame widget (0x222350) runs on group 30 / 27 with pulse 583. Unless coming back
  from 1 or 2, the status panel plays **725** (slot 0) and **726** (slot 1, looping), and its art widget (0x2211D0,
  group 2, animation 727) shows the picture for the cursor. Opening advances slot 0 of the panel and the bar until
  both end. Close deactivates the frame widget (0x221AA0 with 0).

### 10.5 States 1 and 2: messages

A message kind is a run of strings: first string and page count from 0x3D9D50 and 0x3D9E60:

| Kind | Strings | What |
|---|---|---|
| 0 | 2562–2564 | Welcome to Kaido World! — buy your first car |
| 1 | 2565–2568 | after the first car: day and night, races, sponsors |
| 2 | 2569–2571 | night, rivals, the Slasher and the BBS |
| 3 | 2572–2573 | end of a day, "That's the essence of life in Kaido World" |
| 4 | 2574–2576 | a Slasher has appeared (course name argument) |
| 5 | 2577 | the Slasher's challenge is on the BBS |
| 6 | 2578–2580 | Slasher beaten, next stage |
| 7 | 2581 | Stage Clear Bonus (CP argument) |
| 8–11 | 2582–2585 | license, mystery rival mail, letter of challenge, sponsor CP |

The window (screen 86) shows string *first + counter* in text box 18 (0x222E40); its open plays **735** (slot 0)
and **736** (slot 1, held: the exit animation, advanced by close). Confirm advances the counter: while pages
remain the page switches between states 1 and 2 (so the window closes and opens again for each page); after the
last, the type-10 event is removed and the page returns to state 0, or shows the next type-10 event if there is
one. Help-bar hints 2 (OK only). [C for the table and the state switching; I for the window's per-page
close/open look]

### 10.6 States 3 and 4: the news show [C]

What the used dealer and the races have to tell this morning, a picture each, before the menu. Drawn by 0x2412C0 instead of
0x242B70, with the top bar (§12.4) and the plain help bar; only OK is lit. Code: `src/game/news_show.*`.

- **Order** (0x240220): a copy of the list of things to tell (page +0xE8) is searched for type 6 with first number 0 to 7, then type 7
  with 0 to 2. Confirm (sound 0) drops the one shown and searches again, going from state 3 to 4 and back; with none left, state 0.
  Back is refused. The save's own list stays as it is. Nothing is animated; sound 7 with each picture.
- **Type 6, a used car**: the first number is its kind (§13.3), the second counts down the list of used cars. A screen for the band, one
  for the texts, one for the pictures. The car turns between the band and the texts [I: by their depths, 15 and 10], in the garage's
  studio and camera; it starts afresh with each one (requests 2, 3 and 6 with 0, 5 with 1). [?] In the original it may turn faster for the
  first moments (car_model.md §12, view 0), here as in the garage.

  | kind | screens | price (§12.2) |
  |---|---|---|
  | 1, 5 | 87, 90, 93 GOOD PRICE!! | mode 2 without parts |
  | 3 | 87, 90, 93 | mode 3 without parts |
  | 4 | 87, 90, 93 | mode 2 with parts; never told of |
  | 2 | 89, 92, 95 RARE ITEM!! | mode 3 with parts |
  | 7 | 88, 91, 94 FULL TUNE!! | mode 2 without parts |

  Two random numbers 0–4 (+0x530, +0x534) choose sprite 0's picture and sprite 1's, 5 further on. The price is group 11: six digits,
  picture 4 + digit, those in front hidden, and three zeros; comma 9 from 1,000 thousand on. Texts: 13 maker, 14 name, 15 model
  code in palette 4.
- **Type 7, a race**: rank and number in the rank; rank 0 shows nothing. Texts on screen 97:

  | item | rank 1 | rank 2 |
  |---|---|---|
  | 0 | 646 + number | 636 + number |
  | 1 | 3826 + number | 3856 + number |
  | 2 | 1027 COURSE, palette 1 | the same |
  | 3 | the course, 734 on | the same |
  | 4 | the first prize, CP in palette 4 | the same |
  | 5 | what is won: a sticker's name, else 881 | the same |
  | 6 | a part with its level or a car's name, else 881 | the same, and sprite 12 is picture 1 for a car, else 2 |

  Screens from back to front: 100, 97, 101, 102, 104 for rank 1, 96, 97, 98, 99, 103 for rank 2. Sprite 0 of 101 and 104 is the race's
  picture (0x2411D0): 0 to 18 for races 1, 2, 4, 6, 8, 10, 12, 13, 15, 16, 18, 19, 21, 22, 24, 25, 27, 28 and 29, 0 for the others. For rank 2 it is the
  number itself, on 98, 99 and 103.

### 10.7 States 5 and 6: END GAME

- State 5 opens the shared YES/NO window (0x21E080) asking 2560 "End Conquest Mode?" with the answer at +0x54C,
  starting on NO (1). YES → state 6 with the answer reset to YES; NO → back to state 0 (a small state stack,
  +0xBC / +0x3C).
- State 6 asks 2561 "Save?". YES → 0x31DF20(1) and page 1 (the memory card page; a save job [I]); NO → page 15, the
  main menu. Both with the timer.
- Both questions are the vertical option (method table 0x3E37D0, set in the constructor at 0x24551C and 0x24557C): up and down
  (0x2185C0, 0x2186D0) go round the two answers, left and right do nothing. "Ride in this car?" (§15, 0x2C1DA8) is the same; NEW CAR
  DEALER's questions are its masked form (0x3E3CC0, §12). [C]
- Close runs the window's close (0x21CFE0) until it's gone.

### 10.8 Open

The timer object +0x708 that plays sound 5 once and sets save +8.

### 10.9 The status panel (0x242B70), also page 13's

- Shown once the menu stands, not while it comes in: box 29 the week's two titles (string 816), box 30 the fans (806; nothing before the first car), boxes 31–33 strings
  2557–2559 with the news, letters and posts waiting, each only when there are any (progress.md §5), sprite 28 while the stage carries a mark, and the current car in the
  dealers' row 19,585 (0x2238B0 with 1, §12.5).
- **The picture** (sprites 48 and 49, 0x2211D0): it goes with the icon under the cursor: 2–8 on the 7-icon bar, 2–7, 9, 8 on the 8-icon bar. Another icon plays 727 (slot 13), which fades 48, the old
  picture, over 49, the new one.
- **Day or night**: bar item 6 has picture 5 by day (a moon) and 9 at night (a sun); sprites 43 and 44 show frame 0 or 1 (property 23), a light or a dark arc.
- What the messages of §10.5 leave open: kind 4's second page and kind 5 name a course (0x31B030), but numbers 8, 9 and 10 of kind 5 are strings 2586–2588; kind 7 an amount (progress.md §5); kind 8 the
  course number + 11; kind 10 the rival at +0x567A (string 1087 + it); kind 11 its number.
- A course's name (0x31B030, 0x22AE80) is string 713 + 1, 9, 0, 4, 10, 3, 12, 2, 6, 5, 11, 20, 13, 14, 15, 16, 18, 19, 17, 7, 8 for courses 0–20.

## 11. Page 39: SHOP [C unless tagged]

Constructor 0x2F4D00, method table 0x3E4330 (+0x14 state switch 0x2F2F90, +0x1C update 0x2F3130, +0x20 draw
0x2F4B20 → 0x2F4000 (menu) / 0x2F3830, +0x24 open 0x2F46D0, +0x2C opening 0x2F44F0, +0x30 close 0x2F4360); confirm
0x2F2BC0, back 0x2F2A90. Reached from page 12's SHOP. Screens (list at page +0xDC): 105 = 19,707 background, 106 =
19,706 the SHOP bar (group 20 icons, 21 frames, text 17 the item's name), 107 = 19,708 "RIVAL ENCOUNTER!!", 172 =
19,649 a message window (text 0), 297 = 19,664 rival data, 31 = 19,611 a backdrop with the logo.

| Cursor | Name | Help | Goes to |
|---|---|---|---|
| 0 | 992 NEW CAR DEALER | 3046 | page 20 |
| 1 | 993 USED CAR DEALER | 3047 | page 46 |
| 2 | 994 TUNED CAR DEALER | 3048 | page 45 |
| 3 | 995 PARTS SHOP | 3049 | page 24 |
| 4 | 996 DRESS UP SHOP | 3050 | page 8 |

Names are 992 + cursor (0x2F4000, text box 17), help texts 3046 + cursor (0x228520). Page requests use the timer.

- **Starting cursor** by the page entered from: 20 → 0, 46 → 1, 45 → 2, 24 → 3, 8 → 4, 0 or 12 → 0; from page 21 it
  looks at the page before (0x31DFC0) the same way.
- **Enabled mask** (+0xD0): with a type-9 event (no car yet, §10.2) **3**: only the two dealers. Otherwise by the
  current car (garage record at save +0xE48 + 216 · index, the index found through +0xE40 / +0x387C): its byte
  +0xC4 = 2 or 3 → 0xF (no DRESS UP SHOP), else 0x1F. [C for the values; I: what +0xC4 means]
- **Confirm** on NEW CAR DEALER or PARTS SHOP: when somebody waits there (§11.2) the page goes to state 1 instead of leaving.
- **Back** from the menu: page 12, or page 13 when save byte +0xD14 is 1 [I: night].
- Open (state 0): the background plays **830** at slot 0 when entered from page 12, and **831** at slot 1 (looping);
  the bar **832** at slot 0; the frame widget on group 21 with pulse 583. Opening advances the bar's slot 0.

### 11.2 "RIVAL ENCOUNTER!!" (also GO PASS states 4 and 5) [C]

Ported as `src/game/rival_challenge.*`. Somebody waits when the day's list has an event of type 2 for the place: 0 the new cars, 1 GO PASS, 2 the parts shop (team.md §4); its second value is the driver's row.

- **State 1**, over the backdrop: 19,708 (833 in, 834 loop), its pictures by the place: items 4 and 5 the dealer, 6 and 7 the parts shop, 8 and 9 GO PASS. 19,649 (571 in, 572 loop): the driver's figure, item 2, and
  words, item 0: string 5046 + row, or the team's line 21. 19,664 (698): what the race is, picture 14; the name 2; the nickname 3, not for the team; the stake 4; items 12, 13 and 24 hidden. OK leads on; Back is refused.
- **State 2** asks 3792 "Accept this rival's challenge?" over it, YES first. Back is refused.
- **Yes**: the team's record goes on (team.md §4), another driver gets an event of type 3: the row's course, day or night as it is now, the row. That puts it in the parking area for certain (parking.md §1).
- Either way the event of type 2 goes, and the page leaves for the shop, or at GO PASS on to the races (state 2).

## 12. Page 20: NEW CAR DEALER [first look, C unless tagged]

Constructor 0x2910B0, method table 0x3E3F50 (+0x14 state switch 0x28C180, +0x1C update 0x28B770, +0x20 draw
0x28FD20, +0x24 open 0x28E8F0, +0x2C opening 0x28E4F0, +0x30 close 0x28DFB0); confirm 0x28AE60. Screens: 109 =
19,326 "NEW CAR DEALER", 110 = 19,328 backdrop, 108 = 19,327 the circle the car turns in (3D), 10 = 19,590 the
selector arrows and dots, 115 = 19,342 CAR LIST / PLAYER'S CAR / PRICE, 75 = 19,419 SPEC ↔ EQUIPMENT, 111 =
19,338 a three-answer window (CASH, TRADE, CANCEL), 112 = 19,339 PRICE and BALANCE, 113 = 19,340 a two-answer
window, 21 = 19,595 loading. 17 states (open jump table 0x3DBCE0).

### 12.1 The flow

1. **Maker** (3507 "Select the maker for the car you want to purchase."): only makers with a car in stock are
   offered (mask +0x1F8, one bit per maker string 0–21; 0x28FFE0).
2. **Car** (3484 "Select a car to purchase."). [C from the user's real-game screenshots, 2026-12-12] The car step is
   a full-screen **showroom**: backdrop 19,328 (grey studio, sky strip), no circle and no title; the car large in
   the middle on a mirror floor with its reflection and a soft shadow; the car's logo top right (**screen 19,724**, whose own TIM2 holds **220 pictures of 176×48**, picture n = car id n
   [C: 0x21FC20 sets sprite 0's picture to the car id; user's screenshots 2026-12-20]; 219 is a generic "RIVAL CAR").
   Archive entry 19,723 is a near-identical set of 222 with two extra logos (Octavia RS, Fabia RS) at 185–186, so
   it is off by two from car 185 on — not the one the game draws (an earlier note here had it as the logo set);
   day panel and
   money at the top; "No. n/ N" with one dot per car of the maker (current one orange) — **screen 19,590**: text box id 45 ("No."),
   group 48 = 20 dot sprites ids 4–23 (dot picture with two palettes: 0 blue, 1 orange), group 49 = a second row of
   21 (ids 24–44) [?], ids 0/1 the big side arrows, 2/3 small arrows at the row ends (group 47); PRICE; a spec row: drive
   layout (strings 841–845), an NA / TURBO badge, maker and name, model code, kg, cc, PS / rpm, kg·m / rpm (car_db.md
   §2). The car is shown in a dealer colour that is not the record's own colour (Garaiya orange, Midget II green,
   Mira TR-XX black, Mazda6 yellow): **entry 0 of the record's dealer colour table** (car_db.md §2b). the cars of that maker in stock, browsed left and right. The page
   keeps a preview car record at +0x23C (216 bytes, §12.3) with the car id at +8, and its price at +0x3EC.
3. **Body colour** (3485): one of the car's dealer colours (car_db.md §2b), count from record +0x1BC4. Ours: left
   and right through them, the car redrawn in each; the choice goes into the bought car's record +0 [I]. Entered from the open routine 0x28E8F0 (help id stored at +0x400), which builds a
   selector through 0x21E760 / 0x2069E0 and a table at 0x4FDA80 (records of 0x24C bytes) and 0x223070(…, 4) [?].
   The colours offered are not the paint table (entry 2,869): that holds **55 paint designs** (codes like
   `ZIG00_W`, `AD05_W`; the int at +0x28 is the design number 0–54, 1–7 colourways each, 162 records) —
   the body-shop liveries [I]. Each car record has one own colour (+0x1BC8, code = the car's short name).
   **Colour count [C for the code]:** 0x31C670(id) returns car record **+0x1BC4** (1–13 over the 264 cars; car 0: 6),
   which the car step stores at page +0x224; the cursor +0x1EC (reset to 0 on each car) is written to the preview
   record's first short (+0x23C) — so record +0 is the colour number [I]. The car setup (0x361A20) reads record
   bytes +0 and +1 and passes them to 0x186890 (the wheel spec reader) [?: so +0 may instead be a variant index].
   What the six colours of car 0 are, and where they're stored, is still open [?]: the record holds only one
   colour record.
4. **Payment** (3494 "… will be purchased. Select a method of payment."): 3486 CASH, 3487 TRADE, 3488 CANCEL
   (help 3489–3491). CASH with less money than the price: 3492 "Insufficient funds."; a full garage: 3493.
   TRADE (3497–3506) trades in a car of the garage: "Select the car to trade in." (3503), then "Select the trade in
   method." (3504): TRADE ALL / TRADE CAR ONLY / STATE CAR (helps 3500–3502); with too little money after the
   trade-in, 3506. Ours: the garage car and its value in the pay window (our layout), the method in its three
   answers, then "Switch to this car?"; the traded car leaves the garage and its value is paid in before the new
   car is bought [I: order]. STATE CAR and the parts' share are not done.
5. "Switch to this car?" (3495), then "Input a license plate number?" (3496).

### 12.2 Money and prices

- The player's money is the save word **+0xD70** (CP). The Conquest reset (0x23C730) sets it to **2,000**.
  0x2900F0 adds (capped at 999,999,999), 0x290140 takes away (never below 0).
- A car's price comes from 0x32E310(record, mode, …). Mode 0 is the database price (car_db.md §2, +0x2DC); mode 7
  the price stored in the record (+0xD4); the dealer uses **mode 1**: the database price, lowered on sale days.
  The day is the save word +0xD10, a 32-bit integer (corrected 2026-12-14: a real save from the player's card holds 195 for "195 DAYS"; capped at 999); the day of the month is ((day − 1) mod 28) + 1; days 21, 22–23,
  24 and 25 take 3 %, 4 %, 5 % and 8 % off (price − price × rate in doubles, truncated). [C for days and rates; I
  that it's a subtraction] Other modes [C for the arithmetic, I for names]: 0 the database price; 2 and 3 the price less a share
  from a 21-step table by the record's +0xC8 (min 100, step 5: tables 0x3C8B30 0.16…0.70 and 0x3C8B90 0.20…0.80),
  plus equipped parts × 0.7 / × 0.65 when asked [?: selling]; 4 the price × 1.25; **5 the trade-in value**: price ÷ 2
  (integer) less record +0xD0, then less the share from table 0x3C8BF0 (0.20…0.80) when +0xC8 > 0, at least 1,
  plus parts × 0.1 for TRADE ALL (the dealer calls mode 5); 6 like 5 with table 0x3C8C50; 7 the price paid (+0xD4).
  Single-float arithmetic, truncated. Ours: `trade_in_value`.
- **Checked 2026-12-22 [C]** by running the game's routine beside ours over the disc's cars (64,000 prices, no difference):
  - The shares of the parts and of the sale days are multiplied in the game's software doubles, which cut towards zero
    instead of rounding; every result is cut to whole thousands. This is where our prices used to be 1 or 2 off.
  - With wear 0 nothing is taken off in modes 2 and 3 either.
  - Parts are counted once each, however many wheels or tyres of one kind the car wears, BOLT ON TURBO (+0x11) with them.
    Their prices are archive entry **3,134** (car_db.md §5).
  - Mode 4, the TUNED CAR DEALER's: (base + parts) × 1.25. Mode 6 uses mode 5's shares and takes parts × 0.125.

### 12.5 Spec row (screen objects 3-5 = entries 19,585 / 19,586 / 19,587) [C for the layout, I for the slots]

- Which of the three is up to the page, by a number it gives 0x2238B0: 1 the first, 2 the last, else the middle one [C].
- 2026-12-20 [C: 0x2238B0, screenshots]: values (texts 6–11) in palette 3 with string 806, the torque with 763
  ("{number}.{one digit}"); the units are strings drawn in palette 4 (navy): 12 = 779 kg, 13 = 780 cc, 14 = 785
  "PS/", 15 = 784 "kg·m/", 16 / 17 = 782 rpm. The row of a car
  with a record (0x2238B0) is given a part id too, or 782 for none. With one it puts the part on a copy of the record (0x187110),
  shows that car's values and marks what changed: 18 weight, 20 power, 21 torque take 787 (up), 788 (down) or 814 (blank), palette 2
  for the better and 4 for the worse; a heavier car is worse. The comparison is of the uncut values. 19, the displacement, stays blank. A value the database has none
  of, and a record of kind 2, show 786 "-----" in palette 3 [C].

The same block at three heights (y 48, 352, 376); the dealer's car step matches 19,586. Group 5 at the left holds
sprite 0, the drive layout (pictures 0/1 "4WD", 2 FF, 3 FR, 4 MR, 5 RR: a label and a little chassis icon) and
sprite 1, the aspiration pill (6 NA teal, 7 TURBO orange). Text boxes (style 1, the narrow coloured digits): 2 maker
(left) and 4 model code (same box, right), 3 name; 6/7 weight and displacement, 8/9 power and torque, 10/11 their
rpm, 12-17 the units, 18-21 narrow separators. Text palettes as in the screenshots: values and units 3 (orange-red),
model code 4 (navy), names 0 (black) [palette numbers C by comparison]. Values from the car record (car_db.md §2).

### 12.4 Top bar (screen 0 = entry 19,582) [C for the layout, I where tagged]

Shared front-end header, drawn by the dealer's draw helper 0x228A10 (screen object 0 through 0x2069E0). Items:
ids 0–3 the day count's digits (ones first, x 30/20/10/0 in group 14), 4–6 the month's, 7–9 the week's (groups 15,
16), each a sprite whose number is picture slot 8 + digit; 12 "DAY" (picture 18) or "NIGHT" (19), 13 the weekday (MON … SUN are slots 33, 37, 38, 36, 32, 34, 35: 0x228B28),
17 the weather's icon, 18 the frame (frame 1 at night), 20 the 400×48 sky strip, 10 a badge, "DOLL", while the weather is set and not drawn (save +0xCE0 ≠ 4), text box 11 the money. Day d is shown as d DAYS (999 at most), month (d − 1) / 28 % 12 + 1, week
((d − 1) mod 28) / 7 + 1, weekday (d − 1) mod 7 [weekday C: 0x228B28; the rest I: fits the screenshot "195 DAYS / 7 M / 4 W / SAT"]. **Money and
prices are stored in thousands**: shown × 1,000 with ", " every three digits and "CP" (2,000 → "2, 000, 000CP"; the
GARAIYA's 9,480 → "9, 480, 000CP"). Ours: `HudHeader`, `format_cp` (src/menu/hud_header.*).

**Weather** [C: 0x228C7C, 0x229420]: icon and sky by the save's weather are 3 and 22 for 0, 2 and 20 for 1, 4 and 24 for 2, 7 and 30 for 3; at night the sky is the next picture. Pages 2, 9, 11, 26 and 43 show the weather at
their course, which differs on ZAO and ASO (courses 8 and 9; 0x22AFC0): 5 and 26 for 2, 6 and 28 for 3 [I: snow].

### 12.3 Stock and garage

- **Stock**: a 288-bit set at save **+0x3BE0** (9 words, bit = car id); the dealer's list is the stock AND the
  cars of the maker (0x328360, maker byte of the database). Event rewards add cars to it (0x23A460, §13.3). A second set at
  +0x3C04 holds the special ones (database +0x2E4), for the used dealer's last place.
- **Garage**: up to N cars [? N] in 216-byte records at save **+0xE48 + 216 × slot**, in a linked list of 4-byte
  nodes at +0xD74 (short next, short slot), head +0xE40, count +0xE44; the current car's position +0x387C (−1:
  none). Record fields known: +0 colour [I], +8 car id (short), +0xC4 a state byte, +0xD4 the price paid.
- **Buying** (0x290F90 → 0x23A0D0): the preview record is copied into a free slot appended to the list. **Only a car whose
  database state (+0x2E0) is 2 leaves the stock** (+0x3BE0 and +0x3C04); the others can be bought again (the real save still has
  them on sale). +0xD4 keeps a price already in the record, else the database's: not what was paid (all 47 cars of the real save
  hold the database's price), save +0xC1C (cars bought) + 1,
  save +0x5680 bit 3 set, and with "Switch to this car?" YES the new car becomes current. The money is taken
  through 0x290140, and the state switch (0x28C180) also removes an event (0x234620 / 0x2346B0) [I: the type-9
  "no car yet" event].

- **A car put in a record** (0x32DD40): +8 the id, +0x0A and +0x19 the engine layout for its engine parts and muffler (0 straight,
  1 V, 2 horizontal, 3 rotary, from the database's cylinder layout), +0xC4 the database's state unless it is 3, +0xD4 the
  database's price. Cars bought in the port before 2026-12-22 lack the layout.
- **A car leaving the garage** (0x239EB0): its node is freed. A state-2 car goes back on sale if its bit in a third set at
  **+0x3BBC** is on: to +0x3C04 when the database's +0x2E4 is set, else to +0x3BE0.
- **Leaving without its parts** (TRADE CAR ONLY): the fitted parts go to the inventory first, but for BOLT ON TURBO, FULL AERO and
  WINKER TUNE, which are lost.

### 12.3a An empty car record (0x186A80) [C, and equal to the unmodified cars of a real save]

Everything 0 but: +0x3E = 2 (the lights' colour); +0x52…+0x55 = 2, +0x56 = 3, +0x57 = 7, +0x64 / +0x65 = 5, +0x69 = 10 (SETTINGS' DEFAULT values, §19.2, set by
0x1878A0); +0x6C…+0x7B = −1; two blocks of 32 bytes at +0x7C and +0x9C with five entries of 6 bytes each (short 360, two bytes 0,
short −1); the plate's six characters +0xBD…+0xC2 = 10. Ours used to leave these 0 in a car bought in the port, so a car bought
before this change shows brakes 0 and so on until DEFAULT is chosen on each sheet.

### 12.6 The maker step's screens (2026-12-12) [C by eye against the user's screenshots, unless tagged]

- **19,592** the big maker logo in the circle: two sprites at (464, 200), 320×176 (item 1 probably the outgoing logo
  of a cross-fade [I]; we show item 0 only). Pictures 0–19: Alfa Romeo, ASL, Audi, Mercedes-Benz, Citroën, Daihatsu,
  Fiat, (a dark wordmark, taken as Gemballa [I]), Honda, Mazda, Mitsubishi, Nissan, Opel, Peugeot, Renault, Special,
  Subaru, Suzuki, Toyota, Volkswagen.
- **19,593** the strip: arrows (items 0/1, group 28), the name pill (items 2/3, text 27 = the maker string, group 29),
  a gold highlight frame (items 4–10, group 30, picture 22), tiles (items 11–18, group 31, pictures 0–19 as above,
  72 px apart) and tile frames (items 19–26, group 32, picture 21). Picture 21 has 8 palettes of 16: a fade-in, 0
  transparent → 7 an opaque light box with a dark edge; the finished screen uses 7. Seven tiles show (the 8th slot
  sits under the right arrow).
- Maker string → picture [I, read off the pictures]: 0 ASL 1, 1 Daihatsu 5, 2 Honda 8, 3 Mazda 9, 4 Mitsubishi 10,
  5 Nissan 11, 6 Subaru 16, 7 Suzuki 17, 8 Toyota 18, 9 Alfa Romeo 0, 10 Audi 2, 11 Fiat 6, 12 Gemballa 7, 13 Opel 12,
  14 Peugeot 13, 15 Renault 14, 16 Volkswagen 19, 17 Special 15. The game's own table is not traced [?].
- The top bar (19,582) shows in the maker step too.

## 13. Page 46: USED CAR DEALER [2026-12-13, rewritten 2026-12-22; C unless tagged]

Factory case 46 (0x20FA8C), constructor 0x30A330, method table 0x3E44B0: state switch 0x3066C0, update 0x305860, draw 0x309FD0
(the menu 0x307C80, buying 0x3076D0, trading 0x307100, the sheets 0x306950, selling 0x306C10), open 0x308900, opening animations
0x308480, closing 0x307E90, confirm 0x304680, back 0x304440, right on a sheet 0x304350. Reached from SHOP; back leaves to it.
Page 45, TUNED CAR DEALER, is built alike: §22.

### 13.1 Screens

| Screen | Page's number | Content |
|---|---|---|
| 19,331 | 162 | backdrop of the menu |
| 19,329 | 163 | BUY CAR and SELL CAR: tiles group 6, frames group 7 |
| 19,330 | 164 | USED CAR DEALER, the choice's name in text 3 |
| 19,332 | 165 | the showroom behind the car |
| 19,333 | 166 | BUY, DEMONSTRATION MODEL: tiles group 10, frames group 11, name in text 8 |
| 19,338 | 111 | the way to pay (§22.1); answers group 45 |
| 19,339, 19,340 | 112, 113 | trading in: the way, the question (§22.1) |
| 19,341 | 114 | the way to sell: title 0, rows 1–3, values 4 and 5; frames group 50 |
| 19,342 | 115 | the price panel |
| 19,590, 19,724 | 10, 14 | the cars' arrows and dots, the car's logo |
| 19,709, 19,536, 19,538, 19,419 | 37, 236, 238, 75 | STATE CAR (§22.5) |

**In the real game** (user's screenshots, 2026-12-13) the menu, the cars, the two tiles and the payment window look as described here.

### 13.2 The list and the prices

- The used cars are car records (§12.3) of 220 bytes at save **+0x3C50**: the garage's 216 and then +0xD8 the kind (§13.3) and
  +0xD9 the place on the lot, 0–6. Their list: nodes of two shorts at +0x3C28, free head +0x3C44, head +0x3C48, count +0x3C4C, kept
  in the places' order. The word per place at **+0x4254** counts the days the car still stays. 0x30A160 takes a car out.
- Price (0x30A260): mode 3 for kinds 2 and 3, else mode 2 (§12.2). Parts count except for kinds 1, 3, 5 and 7 (0x30A210). It gives the
  2,407, 2,800 and 3,346 of the user's screenshots.
- What the dealer gives for a garage car, traded in or sold, is **mode 6**: parts at an eighth of their price, where the other
  two dealers take a tenth (mode 5).

### 13.3 The next day at the dealer's (0x238A30)

Runs at a new game and at each change of day. Ours ran beside the game's routine over 4,000 days without a difference, the random
numbers included.

- Random numbers: **0x141580**, the C library's `rand()`: seed (word 0x396C70) × 1,103,515,245 + 12,345, result (seed >> 16) & 0x7FFF.
- **The player's tier**, 1–5, goes by the furthest long course open (§21.3): 0–1, 2–4, 5–7, 8–9, 10.
- **The calendar**: archive entry 3,136, a list of events (format below), each with conditions of kind 1 (a tier) and 2 (a day of
  the month, 1–28). Reward 1 names a place that has a 1 in 10 chance of a lucky car today; reward 2 names a place and a line of entry
  3,127, a car and the days it stays. Events 107–137, with reward 3, are not about this dealer. [? what they do]
- **Each place 0–6**: a car is drawn from the cars on sale (+0x3BE0), for place 6 from the special ones (+0x3C04); a car of database
  state 2 leaves the place as it is. The day's offer replaces the car at once. Otherwise the days left go down by one, and only at
  0 does the new car come in, for rand % 4 + 3 days, place 6 for 2.
- **Kind** (+0xD8): 0 an ordinary car, 2 a lucky one (rand % 3 + 1 days), 4 a named one. One more when it has all the best parts.
- **Wear** rand % 100 + 1, and by wear ÷ 5 a mileage: a base and a range from table 0x3D93E0, lucky cars from 0x3D9490. The special
  car of place 6 has neither.
- **Parts**: 1 car in 300 gets the best part on sale of every kind (0x32DE50), and they cost nothing; an ordinary one of these stays
  one day. The others get 2, 2, 3, 3 or 4 random parts by the tier: a category (rand % 40) that fits the car, then one of its
  parts on sale (save **+0x45EC**, a bit per part). Engine parts and mufflers go by the engine's layout, dress-up parts by the
  database, turbo parts need a turbo, an LSD a driven rear axle. At last inter cooler, turbine and air cleaner are cut to the
  turbo kit's level.
- A car of any kind but 0, 4 and 6 is told of in the morning (type 6: its kind and its place; 0x22DBA0; §10.6): the lucky ones and
  those with all the best parts. Kinds 6 and 7 never come up here, though the news show knows 7.

**An event list** (entries 3,135 and 3,136): a count, an offset per event; an event is the number of conditions, the number of rewards, a rule
for how many of the conditions must hold, and then 8 bytes for each: a kind and two shorts.

**What a new game has on sale** comes from entry **3,135**, the game's list of things that open up. The events without a condition hold at
once: reward 25 puts a car on sale (its set by the database's +0x2E4, and in +0x3BBC), reward 26 a part. They give about 50 cars and
the first parts, and courses 0 and 1. So most cars of the NEW CAR DEALER come later. All of it: progress.md §2.

### 13.4 States and keys

| State | What shows | Keys |
|---|---|---|
| 0 | BUY CAR, SELL CAR | left / right; BUY CAR → 3, or 1 with no car on the lot; SELL CAR → 15, or 13 with one car in the garage; back → SHOP |
| 1 | "There are no cars currently available for purchase." over the menu | back to 0 |
| 3 | the used cars | left / right; confirm → 2 |
| 2 | BUY, DEMONSTRATION MODEL | → 4, page 42 (§21) |
| 4 | CASH, TRADE, CANCEL | CASH → 11, or 5 without the money, 6 with a full garage, 12 with an empty one; TRADE → 7; CANCEL is back |
| 5, 6, 10 | "Insufficient funds.", "There is no room …", too little even with the trade-in | either key goes back |
| 7 | the garage's cars | left / right; R1 → page 25's list (§15.12); confirm → 8 |
| 8 | TRADE ALL, TRADE CAR ONLY, STATE CAR | → 9 or 10; the third → 19 |
| 9 | the trade's question | YES → 12 when the car in use is traded in, else 11; NO goes back |
| 11, 12 | "Switch to this car?", "Input a license plate number?" | as §22.3; after the first car of a game NO in 12 → page 12, not SHOP |
| 13 | "You only have one car." over that car | back to 0 |
| 15 | the garage's cars | left / right; R1 → page 25's list; confirm → 16, or 14 for the car in use |
| 14 | "Your current car cannot be sold." | back to 15 |
| 16 | SELL ALL, SELL CAR ONLY, STATE CAR | up / down; → 17; the third → 19 |
| 17 | "… will be sold. Proceed?" | YES → 18; NO goes back; the back key moves to NO |
| 18 | "… was sold." | either key → 0 |
| 19 | SPEC | right → 20, refused when the car's state (+0xC4) isn't 0; confirm or back → 8 or 16 |
| 20–23 | EQUIPMENT's pages | up / down; left → 19; confirm or back → 8 or 16 |

- Entries that can't be chosen are at opacity 0.3 and the cursor passes over them: SELL CAR with an empty garage, DEMONSTRATION MODEL
  before the first car, TRADE with an empty garage.
- Buying: the car changes hands on the way to 12 (§22.3), the money is taken and the used car leaves the lot when 12 closes.
- Selling: the car leaves the garage when 18 closes, for CAR ONLY after its parts went to the inventory (§12.3), and its value is added.

### 13.5 Texts

- Names and helps: the menu 3508 + n, 3510 + n; state 2 3512 + n, 3515 + n; state 3 3484; state 7 3503; state 15 3525; state 16 title
  3526, rows 3519 + n, helps 3522 + n. Paying and trading as §22.4. Messages and questions keep the last help line; the sheets have none.
- Messages 3517 (1), 3492, 3493, 3506, 3530 (13), 3529 (14), 3528 (18); questions 3495, 3496, 3527 (17). 3527 and 3528 name the car.
- 19,342: picture 3 PRICE when buying, 2 PURCHASE PRICE for a garage car, with its value parts included; item 0 marks the car in use,
  item 4 (R1 CAR LIST) shows in 7 and 15 only. States 11 and 12 have no price panel.

### 13.6 Animations

| Screen | In | Out | Looped |
|---|---|---|---|
| 19,331 | 77 | | 78 |
| 19,329 | 73 | | |
| 19,330 | 75 | | |
| 19,333 | 79 | 80, not to page 42 | |
| 19,341 | 90 | 91, not to STATE CAR | |

The rest as §22.6. The message of state 18 goes at once, without its closing.

### 13.7 Coming back and what is not done

- From page 42 the page opens in state 2 with the car it had, from page 25 in 7 or 15, wherever the list was opened.
- **Not done:** the sheets change without sliding; days don't pass yet in ours, so the first cars are made when the page opens
  for the first time, with a seed of our own.

## 14. Page 10: GARAGE [2026-12-14; C unless tagged]

Factory case 0x20EE2C → constructor 0x274E70, method table 0x3E3C40 (+0x08 0x274DF0, +0x10 0x274D40, +0x14
0x20CE20, +0x18 0x274D00, +0x1C update 0x274470, +0x20 draw 0x274CB0 → 0x274610, +0x24 open 0x274AF0, +0x2C
opening 0x274A40, +0x30 close 0x274940); confirm 0x2742F0, back 0x2741F0. Reached from page 12's GARAGE. Screens
beyond the shared 21: 286 = 19,678 the backdrop (two 320×224 halves at y 48), 287 = 19,679 the bar, 332 = 19,718
the TUNE UP sub-bar (strings 2839–2848), 10 = 19,590 arrows and dots, 14 = 19,724 the car logo (176×48 at 440, 56),
234 = 19,534 a title, 235 = 19,535 the PLAYER'S CAR sub-bar (CHANGE CAR 3608 / STATE CAR 3609), 78 = 19,420,
346 = 19,565 a three-line panel, 25 = 19,605 a window with a circle. The sub-bars and panels belong to the pages
below (§14.4) [I].

### 14.1 Construction and opening

- **Starting cursor** (+0xC1) by the page entered from (front-end state +0x20): 25 → 0, 44 → 1, 3 → 2, 41 → 3,
  36 → 4, 40 → 5, 27 → 6, 4 → 7, 5 → 8, anything else → 0 — the item whose page the player comes back from.
  A flag +0x1F0 is set for every case but 25 and 5; the draw then calls 0x20FE10 and 0x210020(5, 1) [?: a
  viewer setting].
- **Enabled mask** (+0x1EC) 0x1FF; bit 8 (DOLL) is cleared when none of bits 0–3 of the save's bit array at
  +0xCDC is set (the four weather dolls).
- **Open** (0x274AF0): screen 287 is given animation **723** at slot 0 and **724** at slot 1, neither looping
  (0x223610's fourth argument is the loop flag); the list widget (0x222350) on group 33 with the cursor and pulse
  583. Entered from page 12 or 13 the car viewer is also given the current car's record (below).
- 723 (35 frames) is the entrance: the icon tiles (group 34, items 20–28, picture 11) scale 0 → 1 one after the
  other, two frames apart, then their palette goes 0 → 7; the GARAGE title (item 30) fades to 0.6. 724 (17
  frames) is the reverse for the tiles (palette 7 → 0, scale → 0) [I: played by the close].
- Picture 11 of 19,679 has eight 16-colour palettes: index 13 the outline, 14/15 the fill, 1–12 the drop shadow;
  palette 0 is a white outline only, 7 the full tile (black outline, grey fill at alpha 89/128, the shadow).

### 14.2 The bar, confirm and back

Bar 19,679: text 29 the item's name (strings 983 + cursor, table 0x3DB670), sprite 30 the GARAGE title, group 31
the name pill, group 32 the icons (items 2–10, 56×56; the mask sets their opacity, 0x222580), group 33 the cursor
frames (items 11–19, 80×80 gold), group 34 the tiles. Help texts 2830 + cursor (0x228520).

| Cursor | Name | Help | Goes to |
|---|---|---|---|
| 0 | 983 PLAYER'S CAR | 2830 | page 25 |
| 1 | 984 TUNE UP | 2831 | page 44 |
| 2 | 985 CONNECTION NET | 2832 | page 3 (connection_net.md) |
| 3 | 986 PLAYER STATS | 2833 | page 41 |
| 4 | 987 RIVAL INFO | 2834 | page 36 (rival_info.md) |
| 5 | 988 SPONSOR INFO | 2835 | page 40 |
| 6 | 989 PRIZE INFO | 2836 | page 27 |
| 7 | 990 COURSE INFO | 2837 | page 4 (course_data.md) |
| 8 | 991 DOLL | 2838 | page 5 (weather_dolls.md) |

- **Confirm** (jump table 0x3DB640): the page above; the request's third argument (0x20C5C0) is 0 for pages 25,
  44 and 5 and 1 for the others.
- **Back**: page 12, or page 13 when save byte +0xD14 is 1 (as the SHOP, §11).
- Pad bits as everywhere: 0x20 confirm, 0x10 back.

### 14.3 The car

The draw (0x274610) copies the current car's record (216 bytes) to the viewer (0x210020(1, record)): the garage
record at save +0xE48 + 216 · slot, the slot found by walking +0x387C nodes from the list head +0xE40 (+0x387C is
a list position); with +0x387C = −1 the record at save +0x3880, a companion's car (rival_info.md §5). Then viewer settings 2–15
(0x210020(n, 0)), 2 being 1 when save byte +0xD14 is set [?].

- The camera is the showroom one: solved from the dump of 2026-12-14 (EVO VIII, 280 inliers, 0.025 px median),
  eye 10.0 from the turn axis and 1.52 up, focal 1,080 px — the dealers' camera (dev/RENDER3D.md §8) [C].
- The car turns as on the dealers (screenshots at nine angles) [C by eye].
- The spec row is the dealers' (§12.5), at the same height [C by the screenshots].

### 14.4 Open

- The pages behind the items: 25 PLAYER'S CAR is §15. Pages 25, 44 and 5 have the garage's own screen list, so
  they are entered without the timer and keep the garage's screens loaded [C for the lists, I for the reason].
- What +0x1F0 and viewer settings 2–15 change.
- The garage record's colour field: values −2 are seen in a real save [?].

## 15. Page 25: PLAYER'S CAR [first pass, 2026-12-20; C unless tagged]

Constructor 0x2C0DD0, method table 0x3E4050 (+0x08 0x2C0D50, +0x10 0x2C0CA0, +0x14 state switch 0x2BBD50, +0x18
0x2C0C60, +0x1C update 0x2BC4D0, +0x20 draw 0x2C0AD0, +0x24 open 0x2BF9B0, +0x2C opening 0x2BF480, +0x30 close
0x2BEE50). Screen list: the garage's (§14). Screen numbers it uses: 234 = 19,534 the "R1 CAR LIST / PLAYER'S
CAR" title, 235 = 19,535 the CHANGE CAR / STATE CAR bar, 10 = 19,590 arrows and "No. n/ N", 14 = 19,724 the logo,
7 = 19,589 the YES/NO window, 37 = 19,709 a band behind the list, and among the 21 shared screens 236–241 =
19,536–19,541: 236–238 the STATE CAR sheets (19,538: SPEC / EQUIPMENT / PARTS), 240 the car list, 241 the sort
menu (7 rows).

### 15.1 States and their openings (open 0x2BF9B0, jump table 0x3DCCC0)

| State | What | Opening |
|---|---|---|
| 0 | the car browser | 234 plays **360** at slot 3, looping; the arrows (0x21F840 on 10); the logo hidden (0x21FD10 on 14) |
| 1 | CHANGE CAR / STATE CAR | 235 plays **361** slot 0, **362** slot 1; list widget on group 11 (2 items, pulse 583), mask on group 10 |
| 2 | "Ride in this car?" | the YES/NO window 7 with 711 / 712 (0x21E080) |
| 3 | STATE CAR | 238 377 at slot 7, 237 367/368, 236 363/364/366/365, 37 835/836 [first look] |
| 4–7, 8 | STATE CAR's sheets | [?] not read yet |
| 9 / 11 | the car list | 37 plays 835/836; 240 383 slot 0, 384 slot 1, 387 slot 3 looping; list widget on group 230 (pulse 583); the page arrows (group 223) 584 |
| 10 / 12 | the sort menu | 241 388/389; list widget on group 81, 7 items |

- The starting state (+0xC0) is 0 when entered from page 10. From pages 47, 31, 28, 45, 46 and 20 it is 11 (the list
  for another purpose, flag +0x2D04 set) [first look].
- The viewed car (+0xC8, a garage list position) starts at the current car (save +0x387C).
- The draw (0x2C0AD0) calls per state 0x2BEC20 (0), 0x2BEA60 (1), 0x2BE870 (2), 0x2BE380 (3), 0x2BDAC0 (4–7),
  0x2BD930 (8), 0x2BD6B0 (9, 11), 0x2BD4A0 (10, 12).

### 15.2 Texts

- Help: state 0 **3645** "Select the car to view/ride.", state 1 **3646 + cursor** ("Ride in this car." / "View
  information about this car."), state 2 814 (blank), the others none.
- The bar's names: 3608 CHANGE CAR, 3609 STATE CAR (text 8 of 19,535). The question: **3648** "Ride in this car?";
  3649 "This is the car currently in use." [?: where it shows].
- STATE CAR's labels: 3610–3622 (Make … Distance Travelled), 3632 BODY, 3633 ENGINE, 3634 DRESS UP PARTS, sort
  keys 3636–3643 [I].

### 15.3 Input (update 0x2BC4D0)

The update turns the pad code into a navigator move (0x23D9F0, result at +0x2CE8, handled by 0x2BAC50) and then
calls a handler per code: R1 0x2BAFC0, R2 0x2BB0A0, L2 0x2BB250, down 0x2BB400, up 0x2BB4D0, left 0x2BB5B0, right
0x2BB700, back 0x2BB890, confirm 0x2BBA90. State changes push (state, argument) on the history at +0x3C (count
+0xBC); going back pops it.

- **State 0**: left / right step the viewed car through the garage (navigator); confirm → state 1 (+0xD8, the bar's
  cursor, from 0); R1 → state 9 (argument 1); back → page 10, without the timer; if the viewed car isn't the current
  one the viewer is given the current car again (0x210020(0, record)).
- **State 1**: confirm → state 2 when +0xD8 is 0 (CHANGE CAR), state 3 with argument 1 when it is 1 (STATE CAR);
  back → state 0.
- **State 2**: the answer is +0xD9 (0 YES). Leaving state 2 with YES makes the viewed car current (0x239D00 writes
  save +0x387C) and goes to state 0; NO goes back to state 1.
- **State 9**: R1 → state 10 (sort); leaving the list (state switch with +0x2CFC bit 0) makes the list's cursor
  (+0xDC) the viewed car. Leaving state 10 sorts the garage by key +0xE8 (0x239D70: sorts the list at save +0xD74
  with 0x326FA0, then finds the current car's new position) and copies the list to the page (+0x3164).
- The sounds follow the navigator's result (§4.4); in state 8 a move plays 4 or 0 by a 782-bit array [?].

### 15.4 The car list (screen 19,540; rows 0x2BC7D0 and 0x2BCDC0)

The list shows count(group 230) = **7** rows from the top row's car (cursor +0xDC, row of the cursor +0xE4, count
+0xE0). Row r (0-based) uses:
- texts **7 + 5r** the maker (car database byte +0x2F5, 0x31B0F0), **8 + 5r** the model code (322 + car, palette 4),
  **9 + 5r** the name (22 + car), **10 + 5r** the record's +0xCC divided by 1.609344 (0x3FCDFD8B) with string 778
  (glyph 0x6A "mi") after it, thousands with commas, **11 + 5r** the price 0x32E310(record, mode, 1) — mode 0 (the
  database price) in the garage, 7 (record +0xD4) when +0x2D08 is set — written by 0x222A40 with strings 800–804:
  the number in the box's palette (3), then a switch to palette 4 and glyph 0x21, a navy "cp" [C: screenshots];
- sprites **55 + 5r** shown only on the current car's row, **56 + 5r** hidden when the record has a colour,
  **57 / 58 + 5r** the two paint colours (property 25, RGB from the dealer colour's layers 0 and 1, 0x31C600; with
  colour −2 from the record itself), **59 + 5r** the drive layout (picture = database byte +0x2F6 + 1, 4WD → 0).
- Group 230 (gold bars, 7) is the list widget's: only the cursor's shows, pulsing; group 231 (grey bars, 8) are the
  rows. Items 2 and 3 of group 227 are the scroll thumb: its length is the rows' share of the list over a 280-px
  track from y 32, its top at the top row's share [C by eye: matches the screenshot]. The car isn't drawn under
  the list (screenshots).
- The paint swatches use the GS's modulate (texture × colour / 128): picture 6 is mid-grey, so colours above 128
  brighten it (a near-white paint shows white). Our ScreenView does the same through the renderer's colour scale.

### 15.5 The current car, the garage list and sorting

- 0x239D00 (8 bytes) writes the current car (save +0x387C), a list position.
- 0x239D70(save, key) sorts the garage list (0x326FA0) and keeps the current car by finding its record again.
- 0x326FA0 is a Shell sort (gaps 3h + 1) over the list with a comparator object per key (method tables
  0x3E4640/30/20/10, member pointers 0x3C87A0…): key 0–3 0x327FA0 (cars whose drive, database +0x2F6, is the key
  first), 4 0x327E80 (RANGE: record +0xCC, most first), 5 0x327CF0 (PRICE: 0x32E310 mode 7 = record +0xD4,
  highest first), 6 0x327C00 (DEFAULT). Every key falls back on DEFAULT's order: the maker's rank in table 0x3DF250
  (by maker string id: 1, 3, 6, 7, 8, 9, 13, 14, 15, 0, 2, 4, 5, 10, 11, 12, 16, 17, 18, 19), then the car id, then
  the record's colour (+0). Ours: a stable sort with the same order.
- The sort menu (screen 241 = 19,541): texts 0–6 are string 863 "{string} {string}" of 841 FF / 842 FR / 843 MR /
  845 4WD / 3637 RANGE / 957 PRICE / 887 DEFAULT and 3638 SORT (0x2BD4A0); the list widget on group 81 (7 rows);
  opening 388. Its cursor is +0xE8 (the key). Confirm leaves state 10 with the sort; back leaves without.

### 15.7 STATE CAR's SPEC sheet (screen 236 = 19,536; 0x2BE380)

Texts 13–25: labels 3610–3622 (palette 4). Texts 0–12, values: 0 the maker (database +0x2F5), 1 the name, 2 the
model code, 3 3623 + record +0xC4 (NORMAL / REALITY / SPECIAL / RIVAL), 4 841 + drive (FF FR MR RR 4WD), 5 the
weight with 757 (kg), 6 3627 + record +0x0A (STRAIGHT-LINE / V-LINE / HORIZONTAL / RE), 7 the displacement with 758
(cc; 759 "×2" for a rotary: 0x31DEB0 = 2), 8 3635 NA or 3642 TURBO (0x31C380), 9 power and its rpm with 760,
10 torque (tenths) and its rpm with 762 (kg·m), 11 record +0xD0 with 812 and 3644 "Days", 12 the miles as in the
list. 11 and 12 are left out for a RIVAL car (+0xC4 = 3). The tabs (237 = 19,537): items 2–4 SPEC / EQUIPMENT /
PARTS, the shown one in palette 1 (orange) [C by eye]. Opening 363 (236), 367 (237), 835 (37).

### 15.8 Tuned values [C]

The weight, displacement, intake, power, torque and their rpm on the SPEC sheet, and on the spec row of the browser, the garage and
PARTS LIBRARY, are the car as tuned: parts.md §6. The dealers' row (0x2264F0) uses the database.

### 15.9 STATE CAR's EQUIPMENT sheet (screen 238 = 19,538; 0x2BDAC0) [C: matches the screenshots]

Right from SPEC (state 3) goes to EQUIPMENT (states 4–7, one per page), right again to PARTS (state 8); up / down
step through EQUIPMENT's pages. All sections are children of group 235 (at y 96), which the page moves up by 0, 216,
456 or 672; the sections show through group 235's clip rectangle, y 96 to 358. The page arrows (items 228 / 229, group 237, animation
584 looping) hide on the first / last page; the scroll thumb (items 230 / 231) is a quarter of the 224-px track,
32 + 56 · page. Rows (item: what; record offsets; builder):

| Section (title item, strings) | Labels | Values (palette 4) |
|---|---|---|
| ENGINE TUNE (19; 3633 + 3641, palette 5) | 0, 2, 4: prefix by +0x0A (0 S-, 1 V-, 2 H-, 3 R-: 2498/2500/2499/2501) + 2407–2409 | 1, 3, 5: maker 2469 + (+0x0C, +0x0E, +0x10) + LEVEL (+0x0B, +0x0D, +0x0F); NORMAL at level 0 (0x31A610) |
| TURBO TUNE (48; 3642 + 3641) | 23, 25, 27, 29: 2411–2414 | 24: LEVEL (+0x12); 26, 28, 30: maker 2474 + (+0x14, +0x16, +0x18) + LEVEL (+0x13, +0x15, +0x17) (0x31A5A0); all 880 "----" without a turbo |
| POWER TUNE (70; 3636 + 3641) | 52: prefix (+0x19) + 2415 MUFFLER; 54 2418; 56 2419 | 53: L/H (+0x1A: 0 L, 1 H) + LEVEL (+0x1B) (0x31A460); 55 (+0x1E); 57 (+0x1F) |
| POWER TRAIN (104; 3636 + 3640) | 74–82: 2420, 2421, 2422, 2426, 2427 | 75 (+0x20), 77 (+0x21), 79: 2479 + (+0x22) (1WAY / 1.5WAY / 2WAY) + LEVEL (+0x23) (0x31A300), 81 (+0x24), 83 (+0x25) |
| BODY TUNE (120; 3632 + 3641) | 108, 110: 2428, 2429 | 109 (+0x27), 111 (+0x28) |
| TIRE (136; 3639) | 124, 126: 796 FRONT / 797 REAR | 125, 127: 2493 + type (+0x29 / +0x2D: SPORTS RACING WET SPIKE) + LEVEL (+0x2A / +0x2E) (0x31A3A0) |
| WHEEL (152; 3643) | 140, 142: FRONT / REAR | 141, 143: wheel id (+0x2B / +0x2F): 0 NORMAL (2347), else 2348 + the paint record's design (+0x28) and its number among the ids of that design (0x31A1C0) |
| DRESS UP PARTS (216; 3634) | 156 + 2i: 2435 + i | 157 + 2i: state of +0x31, 32, 33, 34, 35, 37, 38, 39, 3D, 3F |

States by category (0x31AD20, table 0x3DEE90 for 25–38): default "NORMAL / LEVEL n" (2446 + n); 25–28 LEVEL n or
"----" (2465); 29, 33, 34, 35, 38 EQUIPMENT (2466) or "----"; 30, 31 NORMAL (1) / COLORED (2) / "----"; 32 2481 + n
(YELLOW BLUE RED BLACK) or "----"; 36 TYPE n (2457 + n) or "----". Titles in palette 5, labels 0, values 4. The
draw only fills the sections of the shown page (the state).

### 15.10 The CRITICAL / MODERATE badges

Items 18 (ENGINE TUNE) and 47 (TURBO TUNE), set by the opening of states 4–7 (0x2C0010): status 2 → shown, picture 2
"CRITICAL!!"; 1 → picture 3 "MODERATE!"; 0 → hidden. 0x35FE70 (engine parts A–C: level / maker pairs after +0x0A)
and 0x35FBC0 (inter cooler, turbine, air cleaner after +0x12) count the parts with a level whose maker is the one the
engine layout (+0x0A) wants: engine S (0, 1, 3), V (2, 1, 3), H (3, 4, 1), R (4, 4, 1); turbo S (1, 0, 3),
V (3, 4, 2), H (2, 1, 0), R (4, 3, 2). Three → 2, two → 1. For the H layout instead of "two": 1 when the three makers
include both 3 and 4 (engine) / 2 and 1 (turbo), levels not looked at. [C: the screenshots' EVO IV, S layout, makers
0/1/3 and 1/0/3, shows CRITICAL twice]

### 15.11 STATE CAR's PARTS sheet (state 8; 0x2BD930) [C: matches three real-game screenshots unless tagged]

- Right from EQUIPMENT. 0x2BD930 finds screens 37 (19,709), 237 (the tabs), 239 (19,539: the "PARTS" title,
  144×32 at (480, 56)) and **8 (19,617, a shared parts list)**, then fills the list with **0x21A180** (screen 8,
  page +0x2D0C, page byte +0x2CF0, mode 0, current car set) — the same 7 KB routine fills the parts shop's lists
  (its other callers 0x2753B0, 0x29EB50, 0x2B1F10, 0x3370D0).
- **What is listed** (mode 0, 0x21B2A4): the inventory's owned bits (specs/parts.md §3), ANDed with the
  mask at 0x502F60, less the mask at 0x502EF0 and less every part of categories 4, 35 and 38 (0x35D990 per-category
  masks), in id order. 0x502EF0 holds the NORMAL parts, the first of every row, and 0x502F60 all others. NORMAL parts are never
  owned, so ours leaves the masks out.
- **Rows** of 19,617 (0x21AB94 loop): name 29 + 3r (0x319C50), value 30 + 3r (0x3198A0), count 31 + 3r (0x222E40
  with string 806 and the count byte), category icon 18 + r (picture 0x219E90(category): 9 engine parts, 10 turbo
  and intake, 11 muffler / cooling / ROM, 12 drivetrain and suspension, 13 body, 14 tyres, 15 wheels, 16 dress up),
  and the **"Equip"** tag 7 + r (group 140): shown (flag 8 cleared, 0x202700) when 0x31BF60(the viewed car's
  record + 0x0A, id) says the car has the part fitted, hidden (0x202740) otherwise. 11 rows are laid out, 10 show.
- Cursor: a solid bar of group 143 [I: the group by look; the screenshots show no pulse]; up / down a row, L2 / R2
  ten rows; the bar moves until the top or bottom row, then the rows scroll [C by eye: cursor on rows 0 and 8 of the
  first screen, and on the last row of rows 41–50].
- "L2 PAGE UP" (item 137) while the cursor isn't on the first part, "R2 PAGE DOWN" (136) while it isn't on the
  last; the up / down arrows (items 0, 1 of group 138) while rows are hidden above / below; the scroll thumb (items
  2, 3 of group 139) as the car list's on a 224-px track [C by eye].

### 15.12 Picking a car for another page [C: 0x2BB890, 0x2BBA90; no capture]

Entered from 45 or 46 the page opens in the car list (state 11) instead of the browser. Confirm and back both return to that page
with the car under the list's cursor. Ours passes it through `FrontEnd::picked_car`.

### 15.6 Open

- State 11's other uses; PARTS's confirm (equipping a part) and the masks of §15.11.
- The dots of 19,590: 20 shown; ours starts them at the entered car and scrolls them with the cursor [I: the
  screenshots show "No.25/ 47" on the first dot]. The arrows fade in the screenshots [?: an animation].
- The list behind the sort menu is dimmed in the real game [?: by 388].
- Checked against screenshots (2026-12-20): browser, CHANGE CAR / STATE CAR bar, "Ride in this car?", the list, the
  sort menu, the SPEC sheet.

## 16. Page 44: TUNE UP [first pass, 2026-12-20; C unless tagged]

Factory case 0x20F9DC → constructor 0x2F9480, method table 0x3E43F0 (+0x1C update 0x2F8120, +0x20 draw 0x2F9260 →
0x2F8800 / 0x2F83D0 by state, +0x24 open 0x2F8F70, +0x2C opening 0x2F8E10, +0x30 close 0x2F8C20); confirm
0x2F7BF0. Screen list: the garage's (§14). Screens it uses: 286 (19,678, the backdrop), **332 (19,718, the bar)**,
346 (19,565, a three-line panel [?: what it shows]), 6 (the message window, §7).

### 16.1 The bar and its opening

- 19,718: text 17 the item's name (strings **2839 + cursor**: SETTINGS, ROM SETTINGS, PARTS LIBRARY, NUMBER PLATE,
  TEST RUN), sprite 18 the TUNE UP title, group 20 the five icons, group 21 the cursor frames, group 22 the tiles.
  Help texts **2844 + cursor**.
- Open (0x2F8F70): animations **858–862** at slots 0–4, none looping (858 the tiles' entrance, 859 the name pill and
  title fading in, 860 the exit, 861 / 862 the name, title and pill sliding up 32 px and back [I: when]); the frame
  widget (0x222350) on group 21 with pulse 583 and the starting cursor +0xCD. Entered from page 23 (state 1) 861 and 860 are
  put at their end at once (0x223440) and the bar doesn't come in; the page opens when 450 has run.
- Starting cursor (constructor) by the page entered from: 38 → 0, 37 → 1, 23 → 2, 21 → 3, 42 → 4, else 0.

### 16.2 Input (update 0x2F8120, confirm 0x2F7BF0)

| Cursor | Item | Goes to | Refused when (message) |
|---|---|---|---|
| 0 | SETTINGS | page 38 | — |
| 1 | ROM SETTINGS | page 37 | the current car's record state (+0xC4) ≥ 2, or its database byte +0x2E0 is 2 (0x31DEB0) (2849 "You cannot change the ROM settings in this car.") |
| 2 | PARTS LIBRARY | page 23 (through state 1) | no part owned: the inventory's bits 0–0x30D all clear (2851 "You do not currently have any parts you can get rid of.") |
| 3 | NUMBER PLATE | page 21 | record state ≥ 3, a rival car (2850 "You cannot modify the license plate on a rival car.") |
| 4 | TEST RUN | page 42 (§21) | — |

Back: page 10 (0x20C5C0 with 0). The refusals open the message window (§7) [C for the conditions and strings; I
that confirm / back close it].

### 16.3 PARTS LIBRARY (state 1) [C: the open 0x2F8F70 and the real game's screenshots]

- Confirm on PARTS LIBRARY doesn't leave the page: the bar's tiles leave (860, slot 2), the title, name and pill
  slide up 32 px (861, slot 3), and screen 346 (19,565) comes in (450, slot 0): texts 0–2 **EQUIPMENT, SCRAP PARTS,
  TAKE OFF PARTS** (strings 3552–3554), group 29 the rows, group 28 the cursor bars (frame widget, pulse 583, cursor
  +0xCE). Help 3555 + cursor ("Equip parts.", "Get rid of parts completely.", "Remove currently equipped parts.").
  The SELECT short-cut hint is lit on the bar and not here [C by eye].
- Confirm goes to page 23 with the choice; back returns to the bar (451 out, 862 down, 858 in [I: the order]).
- Strings 3558 "You cannot change this car's equipment." / 3559 "You cannot remove this car's equipment." are this
  menu's refusals; ours shows them for special and rival cars on EQUIPMENT / TAKE OFF PARTS [I: the condition].

### 16.4 Page 23 (PARTS LIBRARY's pages, and the parts shop) [first look]

Constructor 0x2A62B0 (6 KB, method table 0x3E3FD0; 0x3E3880 a base); 40 screens after the shared 21:
19,565–19,577 (346–358), 19,678, 19,468–19,477, 19,480, 19,404, 19,482, 19,484, 19,493, 19,488, 19,494, 19,491,
19,495, 19,496, 19,507, 19,508, 19,420, 19,605, 19,606, 19,608, 19,609. By look: 19,566 / 19,574 the blue-swoosh
backdrops, 19,568 the EQUIPMENT title, 19,567 the two-column part list and 19,495 the plain one (§17.5), 19,571 SCRAP PARTS with
"PARTS TABLE", 19,575 REMOVE PARTS with the category icons, 19,469–19,477 and 19,576–19,577 the category sheets
(ENGINE TUNE … DRESS UP TUNE), 19,491 the wheel carousel, 19,468 the PARTS SHOP title (the same page serves the
shop), 19,507 / 19,508 the TURBO KIT / ENGINE diagrams, 19,605–19,609 loading screens.

### 16.5 Open

- Screen 346 (19,565) and what 0x2F8800 / 0x2F83D0 draw on it; the viewer settings (0x210020) per state.
- PARTS LIBRARY uses the shared parts list (0x21A180, §15.11).
- Ours draws the garage's spec row under the bar [placeholder, until screenshots].

## 17. Page 23: PARTS LIBRARY (and the parts shop) [first pass, 2026-12-20]

Entered from TUNE UP's PARTS LIBRARY menu (§16.3) with its choice: 0 EQUIPMENT, 1 SCRAP PARTS, 2 TAKE OFF PARTS.
Screens as §16.4. Back returns to page 44, which opens in its state 1 on the same choice (constructor 0x2F9480: +0xCC
= 1 and +0xCD = 2 when entered from 23) [C].

### 17.1 SCRAP PARTS [C: matches the real game's screenshot unless tagged]

- 353 (19,572) the grey backdrop, the header, 352 (19,571) the "SCRAP PARTS" title and the "PARTS TABLE" pill, and
  the shared parts list 19,617 (§15.11) with the current car's fitted parts tagged "Equip". Help 3595 "Select the
  part to scrap."
- The list holds the parts in the inventory, with their counts; on an empty list Confirm does nothing [C].
- Confirm opens the **how-many window** 354 = 19,573, also for a single part [C: 0x29CF00]: text 40 the part's name and value with string 3596 ("will be
  scrapped. Proceed?", on its own line), text 41 "{n}/{owned}" (1020), 5 YES and 6 NO (cursor bars group 45), the arrows 0 and 1 (group 42). It starts
  at 1 and YES. Left / right change the number (sound 3; refused, 4, at 1 and at all of them), up / down go between YES and NO. Nothing keeps the player from
  scrapping the copies left of a part that is fitted.
- YES shows the part with 3597 ("was scrapped.") in the message window; the parts go when that is read [C: 0x29CC60]. The list stays, its cursor no
  further than the last entry; when nothing is left in the inventory the page leaves for TUNE UP [C: 0x29CF8C].

### 17.3 EQUIPMENT (browsing the categories) [C: matches the real game's screenshots unless tagged]

- 347 (19,566) the blue-swoosh backdrop, the header, **19,468** (sprite 27 the title: picture 0 EQUIPMENT, 1 REMOVE
  PARTS, 2 PARTS SHOP — the same header serves TAKE OFF PARTS and the shop; text 26 the category name, strings
  3409–3416 ENGINE TUNE … DRESS UP TUNE; group 29 the eight icons, 30 the cursor frames, 31 the tiles, drawn in
  their palette 7 [I]) and the category's sheet. Left / right moves through the
  categories; help 3560 + category ("Tune the engine." …).
- On the rows of a category only its own icon keeps its opacity; the others of the group (29; 32 on 19,575) are at 0.3. On the icons all are
  lit [C: 0x222580, called with the category or with all].
- Sheets, with the texts in order (label, value, …) from the current car's record as EQUIPMENT's sections (§15.9):

| Category | Sheet | Texts | Notes |
|---|---|---|---|
| ENGINE TUNE | 19,469 | 0–5: S-/V-/H-/R-ENGINE PARTS A–C | badge sprite 40 |
| TURBO TUNE | 19,471 | 0–7: TURBO KIT, INTER COOLER, TURBINE, AIR CLEANER | the fifth row (texts 8–9, groups 24, 54, 59) hidden for a turbo car [I: BOLT ON TURBO otherwise]; badge sprite 64 |
| POWER TUNE | 19,472 | 0–5: muffler, COOLING MODULE, ROM | |
| POWER TRAIN | 19,473 | 0–9: TRANSMISSION, CLUTCH, LSD, SUSPENSION, BRAKE | |
| BODY TUNE | 19,474 | 0–3: REINFORCE, WEIGHT DOWN | |
| TIRE | 19,576 | 0 FRONT & REAR TIRE (795 + 2497), 1–2 FRONT TIRE, 3–4 REAR TIRE | |
| WHEEL | 19,476 | 0 FRONT WHEEL, 1 the wheel, 2 "+n INCH" (2405 with record +0x2C) or "------" (881) for the stock size [C: 0x31A100], 3–5 the same for the rear (+0x2F, +0x30) | TAKE OFF PARTS has 19,577 instead (§17.7) |
| DRESS UP TUNE | 19,477 | 2–11: the first five of the ten dress-up parts | sixth row (group 19, bar 70) and arrows (0 up, 1 down, group 71) hidden while browsing; choosing a row, five of the eight (§17.5) |

- The badge's picture slots on these sheets: 8 CRITICAL!!, 9 MODERATE! (19,469's pictures 7, 8). The label bars'
  sprites take palette 1 (blue) and the labels palette 4 (navy) while browsing [I: by look; gold is the row cursor's
  colour]; the "R1 … HELP" sprite is hidden while browsing [C by eye] and comes in on
  EQUIPMENT's rows (§17.10).
- **A row's label is dimmed** (opacity 0.3) while nothing can be chosen there [C: 0x29AF60, 0x29B450: one bit a row, set when the
  row's list holds a part other than NORMAL; a capture of RALLY KIT]. In TAKE OFF PARTS: while nothing is fitted there.

### 17.5 Choosing a row and fitting a part [C: matches the real game's screenshots unless tagged]

- Confirm on a category goes down into its rows (not TURBO TUNE without a turbo); the chosen row's label bar turns
  gold (palette 0) [C by eye]. Up / down, back returns to the categories.
- Confirm on a row opens the **picker**: backdrop 133 = 19,404 (the blue band and the dotted panel), the EQUIPMENT
  title 19,568 with the row's part name in its pill (text 3), and the list (five rows; the sixth is laid out for
  scrolling):
  - **147 = 19,495** for most parts: the value centred in text 8 + r, the Equip tag 2 + r on the fitted part, the row's bar
    52 + r, cursor bars group 61, arrows 0 / 1 in group 58, shown when there are more than five [C: twelve captures];
  - **348 = 19,567** for the engine parts and the turbo parts other than the turbo kit, which come from several makers: the
    maker in text 2 + 2r (strings 2469 + maker, turbo 2474 + maker), the level in text 3 + 2r, the Equip tag 20 + r, bars
    81 + r, cursor bars group 90, arrows group 87 [C: code 0x2A4E3C; no capture yet];
  - **146 = 19,494** for the GT WING's three steps after its type (§17.8): text 36 + r, the Equip tag r, bars 32 + r, cursor bars group
    41, four rows, no arrows [C: code 0x2A4E3C].
  The spec row 19,586 at the bottom. Help 3577, but §17.8.
- **What a list holds** [C: 0x29AF60, 0x29B450]: NORMAL first, the owned parts, and the fitted one, owned or not. A part without a list
  (turbo kit, the single dress-up parts) leaves it once fitted, so its row is dimmed and refused. DRESS UP's single parts have no NORMAL.
- The parts offered: the owned parts of the row's categories (frontend §17 table in code: engine parts A–C, turbo
  kit and the three turbo parts, muffler L / H, cooling module, ROM, transmission, clutch, LSD 1WAY / 1.5WAY / 2WAY,
  suspension, brake, reinforce, weight down, the four tyre kinds, wheels, the ten dress-up parts), engine parts and
  mufflers only for the car's own layout [I]. Nothing owned: refused.
- Confirm asks "{part} {value}" / 1014 "Equip?" (YES first, [C: screenshot]); YES writes the part into the record
  (the bytes EQUIPMENT reads, §15.9; the tyre rows: front and rear, front, rear) and shows 1015 "Equipped.". The
  part already fitted can be chosen again. What it does to the inventory and the settings: parts.md §5.
- **Refusals** [C]: a row whose part the car can't take (parts.md §5) shows 3569 "{part} cannot be equipped on this car."; an inter
  cooler, turbine or air cleaner above the turbo kit's level shows 3606. Both play sound 0 and
  leave the list as it was.
- **The windows' keys** [C: 0x29C3A0]: in a question Confirm plays sound 0 for YES and for NO; **Back only moves the cursor to NO** (sound 2). A message goes with
  Confirm (0) or Back (2).
- **After "Equipped."** the part is fitted (when the message is read, 0x29CC60) and the page is on the rows again, for the wheels on the icons; everything comes in anew [C].
- **TURBO KIT** asks with 3605 (it "will remove all currently equipped turbo parts") in place of "Equip?" [C].
- **BRAKE** asks the caliper's colour after the level: BLACK, RED, GOLD, WATER BLUE (strings 2485–2488, help 3582, record +0x26), on 19,495.
  Not for NORMAL, nor for a car with drums on both axles (car database +0x114 and +0x124 both 0); the colour is then the first [C].
- The spec row shows the car with the part under the cursor, and marks what it changes (§12.5).

### 17.6 A muffler's design

- Picking a muffler (categories 10, 11) asks its design before "Equip?", on the same picker: rows "TYPE n" (string
  3593 with n), help 3581 "Select the design of the muffler." [C: screenshots]. Back returns to the mufflers.
- The design is **record +0x1C + 3 × record +0x1D** (0–8, TYPE 1–9): the list's code (0x2AF5B0) tags row *i* "Equip"
  when record +0x1B (the muffler's level) isn't 0 and +0x1C + 3 × +0x1D equals *i* [C]. The player's EVO IV has
  2 / 2 there: TYPE 9, tagged in ours. Nine rows: a list length of 9 set at 0x2A9C84 [I: that this is the design
  list's]; the screenshots scroll past TYPE 7 with more below [C by eye].
- YES writes the muffler (kind +0x1A, level +0x1B) and the design (+0x1C = n mod 3, +0x1D = n div 3) [I: the
  inverse of the read]. The fitted muffler may be picked again to change its design.
- The help line is empty while a window is up [C by eye].

### 17.7 TAKE OFF PARTS [C: matches the real game's screenshot unless tagged]

- 355 = 19,574 (the grey-band variant of EQUIPMENT's backdrop), the header **356 = 19,575**: nine icons (the ninth,
  a car, is **ALL**, string 3417), text 29 the category name, sprite 30 "REMOVE PARTS", group 33 the frames, 34 the
  tiles; the same sheets as EQUIPMENT (§17.3). Help 3598 "Select the part to remove." (3604 "Unequip all parts." on
  ALL).
- Confirm on a category goes into its rows as EQUIPMENT; confirm on a row with a part fitted asks "{part} {value}"
  + 3600 ("will be removed. Proceed?"); YES clears the row's record bytes (the part's level and maker / kind, the
  muffler's design too) and shows 3601 ("was removed."). A NORMAL row is refused. Confirm on ALL asks "{car name}"
  + 3602 ("Remove all parts from this?") and YES clears every row (3603 "had all parts removed.").
- **WHEEL** has its own sheet here, 358 = 19,577: three rows, text 0 FRONT & REAR WHEEL, then 1–3 the front's name, wheel and size and 4–6
  the rear's [C: 0x29E370, 0x2A1730].
- FRONT & REAR asks and answers with the row's name only ("FRONT & REAR TIRE") [C: 0x2A2740].
- FULL AERO and WINKER TUNE warn first: name + 3599 ("removal will render the part unusable."); it is a message: Confirm goes on to the question,
  Back returns to the rows [C]. TURBO KIT
  asks with 3607 (its three parts go too) [C].
- After "was removed." the parts go and the page is on the rows; with nothing left on the car (NORMALs and category 4 don't count) it says 3559 and leaves
  for TUNE UP. After ALL it leaves at once [C: 0x29CC60, 0x29C0EC].
- What comes back to the inventory: parts.md §5.

### 17.8 The 3D picture beside the list [C: code and four captures unless tagged]

- **S-MUFFLER** (states 0x10–0x13): one still muffler on the right, over the backdrop and under the title and the list. The
  parts list shows TYPE 1 whatever the car wears, in titanium for a level 4 or 5 row; the design list shows the cursor's
  TYPE. After YES the design list and its muffler stay behind "Equipped."; closing it returns to the rows (§17.5). Models,
  camera and light: car_model.md §11.
- **BRAKE, the wheels and the dress-up parts**: the car itself, wearing the part under the cursor, with a camera move for each
  category that starts when the list opens (car_model.md §12). LIGHT and WINKER TUNE switch lamps on (§10 there).
  Ours: all but WINKER TUNE and FULL AERO, which the library doesn't offer.
- **Backdrops** (0x2A0D30): 133 = 19,404 for the lists; 148 = 19,496, the dots without the blue band, for the parts without a list [C: also
  the RALLY KIT capture]; 350 = 19,569 for the wheels [C: code].
- **EYE-LINE KIT and RALLY KIT** have no list: the car alone, turning, with an empty help line [C: capture; state 10 of the page]. Confirm asks
  "Equip?" [I: the next state]. The capture is RALLY KIT's; nothing
  shows EYE-LINE's view yet. Ours goes back to the rows after "Equipped." [I].
- **CANARD** goes straight to its style: TYPE 1–3 (string 3593), record +0x36 [C: three captures; I: the write]. The Equip tag on
  the fitted style as the muffler's [I].
- **Helps** [C: code; the captures agree]: 3586 for the carbon bonnet and trunk lid, 3587 MUDFLAP, 3588 CANARD, GT WING's type and
  LIGHT, 3589 the light's colour.
- **GT WING** asks, after its type, INSTALL POINT 1–2 (string 3592, help 3583, record +0x3A), STAY TYPE 1–4 (3590, 3584, +0x3B) and
  END PLATE 1–3 (3591, 3585, +0x3C), each "{name} {n}" [C: 0x298350, 0x2A3FB0]. The car wears the answers so far and the row under the
  cursor. Back returns to the step before.
- **LIGHT** asks its colour after the level: YELLOW, BLUE, WHITE (strings 2489–2491, help 3589, record +0x3E) [C: the same]. The
  headlamps are on, with the glow of the level and colour (car_model.md §10); the number plate is lit with them.
- NORMAL has no steps: it goes straight to "Equip?" [C].
- **The library's DRESS UP rows are eight**: the ten of the sheet less FULL AERO and WINKER TUNE, which only the shop fits; TAKE OFF
  PARTS has all ten [C: the row counts and 0x29BC80]. Five show; the cursor goes to the edge, then the rows slide (§17.10).

### 17.9 Tyres and wheels [C: code 0x29C510, 0x29EF20, 0x2A0D30, 0x2A4E3C; no capture yet]

- **TIRE**: the sheet's row is the axle (help 3570 + row). Then the **kinds** on 19,495: SPORTS, RACING, WET, SPIKE TIRE (strings 2431–2434); one with
  nothing to offer is dimmed to 0.3 and refused. Then the kind's levels, and "Equip?". The help stays 3577 on the kinds [I]. The pill has TIRE, then the
  kind. 351 = 19,570 has the axle beside it (text 3, strings 795–797), and 136 = 19,484 at the bottom, in place of the spec row, the
  fitted tyres: kind (text 0 front, 2 rear; none for NORMAL) and level (1, 3; palette 4).
- **WHEEL** goes from the header straight to its lists; the sheet's rows are never chosen. The pill has WHEEL. 140 = 19,488 at the bottom shows the fitted
  wheels' names (texts 0 and 1), and "R1 CHANGE VIEW" (sprite 8) but on the first list:
  1. the **axle**, 145 = 19,493: texts 24 + r = FRONT & REAR, FRONT, REAR, row bars 21 + r, cursor bars group 27, help 3578;
  2. the **design**, 143 = 19,491: tiles 13–21 side by side (eight show, the ninth is for the slide), each on a frame 22 + r that shows with it, the cursor's glows group 32 [C: 0x2A5C3C, 0x2B6478], picture = wheel number
     − 1, NORMAL 169; the name in text 31; the Equip tag 8 with 9 (front) and 10 (rear) for the wheel under the cursor; arrows 11, 12; help
     3579. Left and right move;
  3. the **size**, 19,493 again: NORMAL SIZE (913 + 2403), then "+n INCH UP" (2405 + 2404); how many: parts.md §5. NORMAL wheels ask it too. Help 3580.
- The Equip tag for front and rear: on either axle.
- The car wears the wheel under the cursor in its stock size, then the size under the cursor. **R1** on lists 2 and 3 goes round the views: both wheels,
  the front, the rear (car_model.md §12); the first list goes back to both. It has no sound [C: 0x29BE10].

### 17.10 Animations, slides and R1 HELP [C: code; no capture of anything moving]

As PARTS SHOP's (§24.6): keys wait for the ways in and out, screens come in without texts, a list slides by one when the cursor leaves its edge.

| Screen | in | out | besides |
|---|---|---|---|
| 19,566 / 19,574 / 19,572 backdrops | 452 / 466 / 462 | | loops 453 / 467 / 463 |
| 19,468 / 19,575 headers; 19,571 title | 312 / 468; 461 | | |
| 19,469, 19,471–19,474, 19,576, 19,476, 19,577, 19,477 sheets | 313, 317, 319–321, 469, 323, 470, 324 | | the sign R1 HELP: 314 (19,469) and 318 (19,471) |
| 19,568 title and 19,482 picture | 458, 492 | | from the rows only |
| 19,570 / 19,484 tyres, 19,488 wheels | 459 / 497, 504 | | |
| 19,567 list with makers | 454 | 455 | slides 457 down, 456 up |
| 19,495 list | 500 | 501 | slides 502 down, 503 up |
| 19,494 GT wing | 511 | 512 | |
| 19,493 axle and size | 509 | 510 | |
| 19,491 tiles | 505 | 506 | slides 507 right, 508 left |
| 19,573 how many | 464 | 465 | |

- Sheets and backdrops have no way out: the page changes over. A list goes out when another list takes its place; its Equip tags (groups 89, 59, 40) and
  arrows are hidden at once, its texts too [C: 0x2A2ED0]. Going back to the rows, everything comes in again.
- On the icons a new category's sheet comes in while the keys work, but Confirm and Back do nothing (and are silent) until it is there [C: 0x29D6E0].
- **The drawing of the part**, 19,482 (picture by category), stands beside the lists that show no 3D picture (§17.8).
- CRITICAL!! and MODERATE! show once the sheet is in [C: 0x29DF20].
- DRESS UP's rows slide with 326 down and 325 up, on its sheet.
- **R1 HELP** on EQUIPMENT's rows of ENGINE and TURBO: the shop's pages (§24.7), the sign included. Not in TAKE OFF PARTS.

### 17.4 Open

- [I] TURBO TUNE of a car without a turbo is refused in ours. The game goes into its rows without a check (0x29C598); what can be chosen there isn't traced.
- Whether the shared list's cursor pulses.

## 18. Page 21: NUMBER PLATE ("LICENSE PLATE EDIT") [first pass, 2026-12-20; C unless tagged]

Factory case 0x20F1F4 → constructor 0x349330 (method table 0x3E4780). The page copies the current car's 7-byte plate
block (record +0xBC) into its own copy and writes it back on YES.

### 18.1 Screens
- 288 = 19,680 backdrop; 290 = 19,682 the "LICENSE PLATE EDIT" title (not on the keyboard step [C by eye]).
- 289 = 19,681 the designs: groups 10–13 each a "SAMPLE" sprite (picture 1) then a plate (208×112); group 15 holds
  them (y 136), group 14 the two arrows. On the backlighting and keyboard steps only the middle plate shows, moved up
  (y ≈ 74 [C by eye]). Pictures: 3 green, 4 black, 5 white, 6 yellow, 7 white red-rim, 8 crossed-out, 9/10 Korean
  green (경기 / 서울), 11–18 US states (Arizona, Hawaii, Alabama, California, New York, Florida, Washington D.C.).
- 0x34A440 / 0x34A4D0, by plate type 0–17: "SAMPLE"'s palette {–,3,0,1,2,1,2,2,2,0,0,0,2,2,2,0,0,2} and the plate's
  slot {–,5,4,6,7,6,7,8,9,10,11,12,13,14,15,16,17,18}. Types 3/5 share white and 4/6 share yellow: 5 and 6 are the
  backlit forms (the model description 0x362BE0 maps 5→3 and 6→4 when unlit) [C: code; type 5's two forms seen in the
  garage and race dumps of 2026-12-21, car_model.md §10].
- 292 = 19,684 BACKLIGHTING (left, text 5, string 3548) / NO BACKLIGHTING (right, text 4, 3549): items 0/1 the
  circles, gold (picture 1) when chosen and white (picture 0) otherwise; 2/3 the chosen circle's ring.
- 291 = 19,683 keyboard: item 0 the keys (slot 49); 2–51 the gold key cursors in rows A–M, N–Z, 0–9 - + /,
  × ¥ @ # $ · ? & % space Bs; 1 the End pill, 52 End under the cursor, 57 [?]; 53–56 row overlays [?]; 58–63 the
  underline cursor; 64–69 the plate's characters (picture = glyph index, palette as "SAMPLE" [I]).
- 293 = 19,685 the page's own YES/NO window ("Is this ok?", 3547) — ours uses the shared window [placeholder].
- Help lines: 3543 design, 3544 / 3545 backlit / normal lighting, 3546 input.

### 18.2 Flow and record
- Design: left/right through the designs offered; confirm → backlighting (white/yellow) else keyboard [I].
  Offered designs: green, white, yellow as in the screenshot [I: the carousel showed nothing beyond them]; a car whose
  plate is another type also gets its own.
- Backlighting: left/right, confirm → keyboard; back → design.
- Keyboard: the underline starts on the first character [C: tu37]; a key writes there and moves right, Bs clears
  (stepping back when on a blank), End asks "Is this ok?"; YES writes +0xBC type and +0xBD…+0xC2 the six character
  codes (code = glyph index + 2 for letters, digits 0–9 as themselves, 10 blank [I]) and returns to TUNE UP.
- Open: the original's key repeat/wrap, the carousel's slide animation, which designs unlock when [?].

## 19. Page 38: SETTINGS [2026-12-21, keys and GEAR RATIO 2026-12-22; C unless tagged]

Factory case 0x20F7CC → constructor 0x2EFB10. The page keeps a copy of the current car's record at its +0x200 (so
its +0x252 is record +0x52); the sheets edit slider objects (+0xAF4…, 12 bytes each) and OK writes them back
(0x2E4F60, which reads and writes every byte below).

### 19.1 Screens (page list 0x3C7230, after the shared 21)
- 19,693 backdrop; 19,694 the category bar (text 14 the name 2895 + n, groups 17–19 the icons, the cursor's gold
  tiles and the white tiles, which all four icons always have [C: captures]); help 2899 + n. 19,695 POWERTRAIN's items (texts 0–2 = 2903–2905, group 28 the cursor pills, 29 the white ones; help 2906 + n);
  the bar's icons shrink away as it opens (animation 801).
- Sheets: 19,696 GEAR RATIO (0x2EC5C0), 19,699 INITIAL TORQUE (0x2EBD70), 19,700 SUSPENSION (0x2E9F90),
  19,701 ALIGNMENT (0x2E91E0), 19,702 OTHERS (0x2E7C60), 19,703 LSD RATIO (0x2EB570); 19,697 the "R1 HELP"
  badge and 19,698 the help page (§19.5); 19,704 / 19,705 TRACTION CONTROL / ABS alone [?: not seen]; 19,709–19,711 the shortcut and BASIC
  SETTINGS menus [?].
- Each sheet: row titles (palette 3), FRONT / REAR (796 / 797, palette 4), a value text per row, three marker sprites per row
  — the current value, the saved one, and a bar of **where the row may go** — the cursor's group (a child per row, then the
  buttons), and OK / CANCEL / DEFAULT (792–794, palette 1, help 2918–2920).
- Marker x = 360 · (v − min) / (max − min) − 4, min and max being the row's widest range; GEAR RATIO 356 · ratio / 8 − 4. The
  bar starts at the lowest value the car allows and is scaled by 1 + (its width in px) / 8. It shows only while its row is
  being changed.
- A **locked row** has its texts at opacity 0.3 (a child of the text group per row: SUSPENSION 180, ALIGNMENT 101, OTHERS 198,
  INITIAL TORQUE 71, LSD 69, GEAR 130; on INITIAL TORQUE and LSD the saved markers' group 23 too).
- SUSPENSION has two pages (rows 0–3, 4–7) and OTHERS three (0–3, 4–6, 7–8), the buttons on the last. The arrows (185 / 203)
  point to the pages there are, pulse (584) and are hidden while a row is being changed.
- The texts are written only while nothing opens or closes.

### 19.2 The record bytes (signed)
| offset | setting | range | shown |
|---|---|---|---|
| +0x52 / +0x53 | INITIAL TORQUE front / rear | 0…10 | n |
| +0x54 / +0x55 | LSD RATIO front / rear | 0…10 | n |
| +0x56 | TRACT. CONTROL | 0…10 | n |
| +0x57 | ABS | 0…10 | n |
| +0x58 / +0x59 | TOE front / rear | −10…+10 | n mm (790) |
| +0x5A / +0x5B | CAMBER front / rear | −10…0 (quarter degrees) | D°MM' (791, "-" form 2993) |
| +0x5C…+0x5F | SPRING RATE, DAMPER front / rear | −5…+5 | n |
| +0x60…+0x63 | STABILIZER, RIDE HEIGHT front / rear | −5…+5 | n; ride 6n mm |
| +0x64 / +0x65 | BRAKE EFFECT front / rear | 0…10 | n [C: 0x2E4F60 loads +0x65 into the rear slider; the sheet's saved-marker code reads +0x64 for both] |
| +0x66 | HAND BRAKE WORK | −5…+5 | 100 + 10n % (789) |
| +0x67 | STEERING ANGLE | −5…+5 | n |
| +0x68 | TORQUE BALANCE on (1) / off (0) | | ON / OFF (798 / 799) [C: 0x2E4F60 sets the switch to 1 − byte, ON on the left; car 47 has 0 and the screenshot shows OFF] |
| +0x69 | TORQUE BALANCE ratio | 0…20 | (100 − 5n):5n (2965) |
| +0x6A | WING ANGLE | 0…10 | n |
| +0x40…+0x4D (seven 16-bit) | GEAR RATIO: FINAL, then gears 1–6, as differences from the stock ratio in thousandths | §19.4 | 2957, three decimals |

A new car's values are the ones DEFAULT sets (§12.3a).

### 19.2a Slider limits and locked rows [C: the constructor 0x2EFB10; implemented 2026-12-21]
Each row has a slider object (+0xA80 … +0xBD4, 12 bytes: value, upper bound + 1, lower bound). The constructor sets
the bounds and clamps the value into them (0x2F0EC0 …), and keeps a row mask per sheet (+0xA98, +0xA9C, +0xAA0,
+0xAA4, +0xAC0, +0xD8, +0xE0; bit n = row n can be chosen):
- SUSPENSION (spring, damper, stabilizer, ride height): −L … +L, L = record +0x24 (the SUSPENSION part's level).
  ALIGNMENT: toe −2L … +2L, camber −2L … 0. With L = 0 the masks are 0 / 0x10 (no row, only the buttons).
- INITIAL TORQUE and LSD RATIO: by record +0x23 (the LSD's level) 1 → 0…5, 2 → 0…7, 3 → 0…10; level 0 holds the
  value at 2 and clears both rows. Rows by drive layout (0x31DE90 = car database +0x2F6): FF front only, FR / MR /
  RR rear only, 4WD both — the R1 HELP notes 2989–2992 say the same.
- OTHERS (+0xD8): brakes and hand brake always (7); WING ANGLE only with a GT WING (record +0x39 > 0, bit 8).
  Bounds: brakes 0…10, hand brake −5…+5, wing 0…10. Cars whose database +0x2E0 is 2 get the same mask (7).
  +0xDC: STEERING always (1); TORQUE BALANCE switch and ratio (6) only when the record's state (+0xC4) isn't 3,
  database +0x2E0 isn't 2 and database +0x164 (the 4WD system: 3 on 50 4WD cars, 2/4/5 on others) is 3.
  +0xE0: TCS and ABS (3) unless the state is 3. With state 3 every OTHERS row but STEERING is locked and the
  constructor sets brakes 5 / 0, TCS 5, ABS 5.
- **DEFAULT** (0x2E4F60): GEAR RATIO the stock ratios; SUSPENSION and ALIGNMENT rows 0; INITIAL TORQUE and LSD 2; OTHERS only its
  unlocked rows: brakes 5 / 5, hand brake 0, wing 0, steering 0, torque balance ON (switch slider 0; the record keeps 1 − slider)
  and 10, TCS 3, ABS 7.

Not done in ours: the values a car of state 3 (a rival's) is given.

### 19.3 Keys

- Bar: left / right, confirm → POWERTRAIN's items or the category's sheet; back → TUNE UP.
- Sheet, on a row: up / down move, over locked rows too; left / right do nothing. **Confirm on an unlocked row starts changing
  it**, on a locked one it is only refused. Then left / right change the value within its bounds, confirm keeps it, back takes the
  old one again. The current marker pulses (583) meanwhile and the cursor's frame is hidden; the ON / OFF switch pulses its circle
  (group 61, 585).
- The buttons are one row: left / right choose. It starts at OK for each sheet and keeps its place. OK writes and closes, CANCEL
  closes, DEFAULT resets and stays.
- **Back on a sheet goes to CANCEL** and never closes it; from an earlier page the pages turn on to the last one.
- Up / down go round on GEAR RATIO, INITIAL TORQUE, LSD RATIO and ALIGNMENT. On SUSPENSION and OTHERS they turn the page and are
  refused at the very ends. GEAR RATIO passes over the gears a car hasn't got.
- R1 on a row opens its help (§19.5); its sound is [I].

### 19.4 GEAR RATIO (19,696; values 0x2E7580, fill 0x2EC5C0)

In thousandths, base = int(0.5 + 1000 · ratio) from the car database (car_db.md: +0x170 gears, +0x174 final, +0x184… the gears).
Rows 0–5 are gears 1–6 and row 6 FINAL; the record holds value − base (row i at +0x42 + 2i, FINAL at +0x40). Each row's reach, each
end again int(0.5 + x):

| row | up | down |
|---|---|---|
| first gear | an eighth of itself | a third of the way to the second |
| between | a third of the way to the gear below | a third of the way to the gear above |
| last gear | a third of the way to the gear below | an eighth of itself |
| FINAL | to 8.000 | to 2.000 (2.001 after the rounding) |

Three cars (8, 37, 102) have a continuously variable gearbox: one gear, and a second ratio at database +0x1A0, which its reach
down goes a third of the way to (0x31DE30 tells them by it). Without a TRANSMISSION part (record +0x20) no row moves.

Left / right step a sixteenth of the reach. While changing a row R1 / L1 add ±10 and R2 / L2 ±1, silently; they are only refused
at or past the end, so they can overshoot it by less than their step.

Texts: names 2958–2964, values 2957, and beside each gear the **speed at the rev limit**, 1030 with palettes, whole mph:
2π · rev limit / FINAL / ratio / 60 · front tyre radius, in miles per hour (1.6093 km). It is red (palette 3) when it is more than the
car's reachable speed (parts.md §6.2). That figure is in km/h, and the game compares the two numbers as they are.

`src/game/gearing.cpp`; bases, reaches and the reachable speed equal the game's own routines on 2,200 cars and part sets.

### 19.5 R1 HELP (0x2E6780 which text, 0x2E6CD0 the page)

The badge 19,697 shows on a sheet whenever its row has a help. The page has a title (text 7, palette 4) and a body (text 6):

| rows | title | body |
|---|---|---|
| GEAR RATIO | 2903 | 2967 |
| INITIAL TORQUE front / rear | 2904 | 2968 (FR, MR, RR: 3003–3005) / 2969 (FF: 2998) |
| LSD RATIO front / rear | 2905 | 2970 (FR, MR, RR: 3003–3005) / 2971–2973 by the LSD's kind (FF: 3002) |
| SUSPENSION's pairs | 2921–2924 | 2974–2977 |
| ALIGNMENT's pairs | 2927, 2928 | 2978, 2979 |
| brakes, hand brake, wing | 2937–2939 | 2980–2982 |
| steering, torque balance | 2940, 2942 | 2983, 2984 |
| TCS, ABS | 2943, 2944 | 2985, 2986 |

INITIAL TORQUE's front row on a rear-driven car does use the LSD's sentences. A car of state 3 has 2997 (Rival Car) on every row but
the steering; a car whose database +0x2E0 is 2 has 2996 (Special Car) on the rows of the parts it can't take (not the brakes, hand
brake, steering, TCS and ABS). In the game those two also answer on the buttons of some sheets, with the last title; ours doesn't.

With the part missing the body is 2987 (the title written into it), the part's name and value, and 2988: TRANSMISSION (519) for
GEAR RATIO, the LSD of its kind (531, 535, 539), SUSPENSION (543) for SUSPENSION and ALIGNMENT, and the GT WING's name with 2995
for the wing. Torque balance on a car whose 4WD system isn't 3: 2994. Confirm or back return to the row.

### 19.6 Animations (0x2EE830 loads them, 0x2ED420 closes)

Backdrop 797, loop 798; bar in 799, out 801 (800 and 802 are loaded, not seen played); items 803 / 804; GEAR RATIO 805 / 806; INITIAL
TORQUE 813 / 814; SUSPENSION 815 / 816, page on 817 and back 818 (344 px); ALIGNMENT 819 / 820; OTHERS 821 / 822, pages 823–826 (320 and
304 px); LSD RATIO 828 / 829; badge 807 / 808, loop 809; help page 810 / 811, loop 812. The sheet is drawn with the help page only while
that opens or closes. The message bar is blank (814) meanwhile.

Open: the ON / OFF circles' look, and none of the changed parts has a capture beside it yet.

### 19.7 The port's own: the car beside the rows, WHEEL OFFSET (2026-12-26; not with `--no-extras`)

- SUSPENSION and ALIGNMENT show one pair of rows at a time, over the buttons, and the current car above them with the sheet's values on it,
  saved or not. A front row looks at the car from the front, a rear row from behind. The pairs are the sheets' own items, moved
  (`Pair` in settings_page.cpp); SUSPENSION's arrows are used on both. Up and down go round on both; back goes to CANCEL and keeps the pair.
  Without the extras both sheets are the game's (19.1 to 19.6).
- WHEEL OFFSET, ALIGNMENT's third pair: -50 ... +50 mm in steps of 2, IN ... OUT, front and rear, 0 by DEFAULT, for every car and
  without a SUSPENSION part. It is kept in the garage record's +0xC6 / +0xC7 as signed steps. Those bytes lie between the state (+0xC4)
  and the wear (+0xC8) and are 0 in all 47 cars of the real save; no byte or half access to them in the disassembly was tied to a record
  [I: free]. Values out of range are held (`car_tuning`).
- Only the drawing knows of it: the wheel and its brake stand further out, in menus, lots and races, on rivals' and friends' cars too. The
  handling, tyre marks and smoke stay where the physics has the wheel; `VersusLobby::kBuild` is unchanged.

## 20. Page 37: ROM SETTINGS [2026-12-22; C unless tagged]

Constructor 0x2E36F0, method table 0x3E41D0 (update 0x2DE9C0, draw 0x2E2D70), the switch of its screens 0x2E2370. Ours:
`src/game/rom_settings_page.cpp`; the curve is parts.md §6.1. It has no top bar [C: captures of 2026-12-20].

The bar's two items: ROM SETTINGS moves the torque's peak, CUSTOM PARTS tries parts on without fitting them.

### 20.1 Data and screens

Five **curves**, each with a car record of its own: 0 Now (the car), 1 After, 2–4 Emulation 1–3. Each has a "shown" flag, an
emulation also a "saved" one, and one curve is **active**. Besides them: a working record W (the parts tried on and kept), the car's own
record O, and After's peak, which its curve uses in place of its record's +0x6B. A new page shows Now only, active, at graph scale 2.

Screens: 19,693 backdrop; 19,528 graph, in every state; then by state (§20.2) 19,527 bar (0), 19,529 icon menu (3, 4, 5, 11–14),
19,530 the three rows (4, 5) over the menu, 19,531 part list (6, 15, 16), 19,533 emulation rows (7–10), and the
windows of §7. 19,532 is loaded and animated but never drawn.

### 20.2 States

| State | What | Keys | CONFIRM | BACK |
|---|---|---|---|---|
| 0 | bar | LEFT / RIGHT | item 0: After shown and active, Now, After and the peak from the car → 1; item 1: W and After from the car, After shown and active, cursors to 0 → 3 | page 44 |
| 1 | the peak | LEFT / RIGHT, stops at the ends | → 2, cursor on YES | After hidden, Now active → 0 |
| 2 | "save?" | UP / DOWN | YES: After hidden, Now active, the peak into the car's +0x6B → 0; NO → 1 | cursor to NO |
| 3 | icon menu | LEFT / RIGHT, over what is off | 0 ENGINE PARTS → 4; 1 mufflers, 2 TURBO KIT, 4 COOLING MODULE → 6; 3 turbo parts → 5; 5 SAVE → 7; 6 PUT → 10; 7 ERASE → 9; 8 apply → 11, cursor on NO, or 13 with Now active | → 14, cursor on NO |
| 4, 5 | engine parts A–C; INTER COOLER, TURBINE, AIR CLEANER | UP / DOWN | → 6 | → 3 |
| 6 | part list | UP / DOWN, stops at the ends | a TURBO KIT → 16, cursor on NO; one of the three turbo parts above the kit's level in W → 15; else W = After → 3 | After = W → where it came from |
| 7 | SAVE | UP / DOWN | a saved one → 8, cursor on NO; else After's record into it, saved and shown → 3 | → 3 |
| 8 | "overwrite?" | UP / DOWN | YES: as 7 → 3; NO → 7 | cursor to NO |
| 9 | ERASE | UP / DOWN, over what is off | hides it; if it was active, the shown curve before it becomes active → 3 | → 3 |
| 10 | PUT | UP / DOWN, over what is off | shows it → 3 | → 3 |
| 11 | "apply?" | UP / DOWN | YES: §20.6 → 12; NO → 3 | cursor to NO |
| 12, 13 | applied; already on the car | | → 3 | → 3 |
| 14 | "end?" | UP / DOWN | YES: all but Now hidden and forgotten, Now active → 0; NO → 3 | cursor to NO |
| 15 | the kit's level is too low | | → 6 | → 6 |
| 16 | the kit changes the other three | UP / DOWN | YES: After gets NORMAL ones, W = After → 3; NO → 6 | cursor to NO |

- Cursors wrap round the ends but for states 1 and 6. A move sounds 3, a key that moves nothing 4, CONFIRM 0, BACK 2.
- L1 / R1: the graph's scale one down / up, 0–4, in every state; sounds (3, or 4 at an end) only in state 0.
- L2 / R2: the shown curve before / after becomes active, round the ends; not in states 11–14; silent.
- Icon menu: 2 and 3 are off on a car without a turbo (stock or bolted on); 6 is on when a saved emulation isn't shown, 7 when one is shown.
  ERASE offers the shown ones, PUT the saved ones that aren't shown. What is off has opacity 0.3.
- **The peak's range** hangs on ROM's level (record +0x1F), in steps of 100 rpm: level 0 none, 1 ±2, 2 ±4, 3 ±8, 4 ±10, 5 ±20.
- After's peak isn't set again when CUSTOM PARTS opens; state 14's YES does set it.
- **The list** holds, in id order, the category's parts that are owned, NORMAL, or worn in O; engine parts and mufflers (both kinds) only of
  the car's layout (+0x0A). It opens on the part W wears, else on the first, the cursor's row at most the fifth. After wears the part under the
  cursor at once, so its curve follows. Entering 3, 4 or 5 sets After back to W.

### 20.3 Texts

| Screen | Items |
|---|---|
| 19,527 | text 8: 2852 + cursor; group 11 icons, 12 frames; help 2854 + cursor |
| state 1 / 2 | help 2874 / question 2875 |
| 19,529 | text 29: 2856 + cursor (in 4 and 5 that of its item); group 32 icons, 33 frames; help 2865 + cursor. Windows: 11 2892, 12 2894 (both with the curve's name 2887 + n), 13 2893, 14 2887 |
| 19,530 | texts 0–2: 2407–2409 or 2412–2414; group 28 frames, 29 tiles; help 2876 / 2884 |
| 19,531 | text 96 the part's name; row r 0–4: text 4 + r its value, tile r of group 102; tags in group 46 + r: 10 + 6r + n shown when curve n is shown and wears the part (After: W); sixth row only for the slide; group 101 frames; group 98 arrows, only in a settled state 6: 2 up, 3 down; help 2877; 15 2886, 16 2885 |
| 19,533 | sprite 27 picture 0 SAVE, 1 PUT, 2 ERASE; group 28 texts 0–2: 2883 with 1–3; group 29 frames, 30 tiles; help 2878 / 2881 / 2880 with the number; 8 2879 with it |

Help in a window's state is 814. The hints lit on the help bar: as on SETTINGS [I].

### 20.4 The graph

Ten steps of 32 px each way. rpm runs right from x 264; torque up from y 304, 16 px per unit; power up from y 368, 32 px per unit. One unit is:

- **rpm**: (2,500 + rev limit) / 10; at scale 3 1,300.
- **power**: scales 1–3 floor((100 + PS) / 50) × 50 × z / 10 with Now's PS and z 0.5, 1, 2; scales 0 and 4 floor((50 + PS) / 50) × 50 / 10.
- **torque** (kg·m): scales 1–3 floor((10 + T) / 5) × 5 × z / 10; scales 0 and 4 floor((5 + T) / 5) × 5 / 10.

Scales 0 and 4 take the shown curve with the lowest and the highest peak torque; in states 1 and 2 equal ones go by their power.

A curve is a line of as many pieces as it has points, read at even steps of the spline (parts.md §6.1), once for torque and once for power, cut
to x from 800 rpm to its rev limit (584 at most) and y 24–408. Lines are 1 px wide. Colours: Now 192 0 0, After 0 128 0, Emulations
0 0 160, 192 96 0, 176 176 0; the active one opaque and last, the others alpha 0x35 of 0x80. Its lines are one pixel thick across
their longer direction, in a picture 224 rows high: two of our 448 rows for the flatter parts, one unit wide for the steep ones [C: captures]. That the curves lie over
the whole graph screen is [I].

Items of 19,528, i from 0 to 5, numbers with string 806: texts 10 + i the rpm of step 2i in hundreds, 21 − i the torque 2i units, 10 − i (i 1–10) the power i units;
sprite 78 picture 30 − scale; 60 + n shown for the active curve; polygon 72 + n in curve n's colour; sprites 47 + n and 52 + n the
matching badge of its engine and turbo parts (§15.10): picture 23 CRITICAL, 24 MODERATE, hidden for neither or a hidden curve.
In state 1 only: item 33 at After's torque peak (x = 32 × units − 2), and item 42 from the lowest to the highest peak Now's car can have
(x = 32 × units, x scale = 2 × the width in units).

### 20.5 Animations

Entering the page: 19,693 797, then 798 looped; 19,528 535, with 536 and 537 looped. The frames pulse with 583 (§5), the list's arrows with 584.

| Screen | In | Out |
|---|---|---|
| 19,527 | 533 | 534 |
| 19,529 | 538 with 539; from 4 or 5 538 with 543 | 540 with 541; to 4 or 5 540 with 542; none for its windows |
| 19,530, 19,533 | 544 | 545; none for 8 |
| 19,531 | 546 | 547; none for 15 and 16; a scroll 548 / 549 |

### 20.6 Applying

The parts that differ between Now and the active curve's record go to and from the inventory. If the muffler changes, the record's +0x1C and
+0x1D become 0. The record then becomes the car's, Now's and O.

**Not done:** the list's rows jump instead of sliding.

## 21. Page 42: TEST RUN [2026-12-22; C unless tagged]

Constructor 0x34EA60, method table 0x3E47C0. Entered from TUNE UP (44), and from 31, 45 and 46 [not followed]; back on the bar
returns there. No capture has been compared yet.

### 21.1 Screens

After the shared 21, in drawing order per state. The course's movie or still (§21.4) goes between the backdrop and the rest: the
backdrop 19,714 has a blue edge that ends where the picture starts, and the sheets' bars are see-through over it [I: from the
pieces' places].

| Entry | Id | What |
|---|---|---|
| 19,712 | 373 | backdrop of the bar, the test course and gymkhana |
| 19,713 | 374 | the bar: title, pill, four icons |
| 19,714 | 375 | backdrop of the course list and the course sheet |
| 19,647 | 169 | map of Japan: items 0–18 a spot per course, 21 the pulsing part |
| 19,645 | 167 | the course's name, length and height, plate, arrows |
| 19,715 | 376 | course sheet |
| 19,716 | 377 | test course sheet |
| 19,717 | 378 | gymkhana sheet |

### 21.2 States

| State | What | Confirm | Help |
|---|---|---|---|
| 0 | the bar: TEST COURSE, LONG COURSE, SHORT COURSE, GYMKHANA (names 3006 +, item 14) | 1, 2, 3, 6 | 3010 + cursor |
| 1 | test course sheet | 7 | its row's |
| 2, 3 | the long / short courses | 4 / 5 | 3713 |
| 4, 5 | long / short course sheet | 8 | its row's |
| 6 | gymkhana sheet | 9 | its row's |
| 7, 8, 9 | "Enable shift assist?" (835, the YES/NO window of §7) over 1, 4 or 5, and 6 | the race: page 52, CAR_RUN (dev/APP.md "Driving") | as before |

Back goes the way it came. Confirm on the bar sets direction, weather and time to their first value; the course and the row cursors
stay. The short-cut hint is lit only on the bar and only when entered from 44.

### 21.3 Choices

- **Open courses**: save word +0x49C4, bit n for course n: 0–10 long, 11–18 short [C: a real save from day 195 has all 19]. The
  Conquest event list opens them (archive entry 3135: 955 records of a count of conditions, a count of rewards, how many conditions must
  hold, then (kind, value) pairs; reward 27 opens a course). Courses 0 and 1 come with event 6, which has no condition, so they are
  open from the start; 2–4, 5–7, 8–9, 10 and each short one have events with conditions, not ported. SHORT COURSE is dimmed and
  skipped on the bar until a short course is open.
- Left / right on the bar and in the lists goes round over what is allowed, with the refusal sound when nothing else is. In the sheets up / down
  changes the row and left / right its value, both round.
- **Weather** ids: 0 FINE (825), 1 RAIN (826), 2 SNOW (829), 3 CLOUDY (827), 4 STORM (828), 5 SNOWSTORM (830). The six icons are 0, 3, 1,
  2, 4, 5. A mountain course has four: fine, cloudy, rain, storm, or on courses 8 and 9 fine, cloudy, snow, snowstorm (0x22AE80 their
  internal ids 5 and 6).
- Short courses are fine and by day only; gymkhana by day only. The other values are at opacity 0.3.
- **Shift assist** starts from GAME OPTION's MISSION (YES for AT). A car with a continuously variable gearbox (database +0x1A0 above 0)
  is always YES.
- What the race gets (0x34E5D0): the course, 19 for the test course, 20 for gymkhana; the direction (always the second for gymkhana); weather
  id, time, shift assist and the car's record.

| Sheet | Row | Label, value items | Strings | Marks | Bar | Frames | Icons | Help |
|---|---|---|---|---|---|---|---|---|
| 19,716 | direction | 0, 1 | 1000; 3014, 3015 | 26 + | 50 | 24 | | 3016 |
| | weather | 2, 3 | 999 | 28 + | 51 | 25 | | 3017 |
| 19,715 | direction | 0, 1 | 1000; 819, 820 | 31 + | 59 | 28 | | 961 |
| | weather | 2, 3 | 999 | 33 + | 60 | 29 | 18 | 963 |
| | time | 4, 5 | 933; 831, 832 | 37 + | 61 | 30 | 19 | 964 |
| 19,717 | weather | 0, 1 | 999 | 26 + | 48 | 24 | | 963 |
| | time | 2, 3 | 933; 831, 832 | 30 + | 49 | 25 | 15 | 964 |

Labels use palette 4. On 19,717 the time's marks are also the weather's fifth and sixth, so STORM and SNOWSTORM have none: the game's
own slip, kept. 19,715: item 71 picture = the course (its title), 13 picture 25 or on snow courses 26, 14 picture 28 or 27. Two items show
only while a sheet is settled: 64 and 62 (19,716), 77 and 75 (19,715), 62 and 60 (19,717).

19,645: items 4 and 5 the name (picture = course), 2 and 3 length and height (19 + course), 6 and 7 the plate (40 + course, long courses
only); the first of each pair is the course slid away from. 8 the arrows, hidden while sliding or with a single short course.

### 21.4 The course's picture

At (353, 0), 288 × 400: a looping silent movie from `MOV/MV2`, and until it runs a still from archive entry 3099 (day, 19 pictures) or 3100
(night, 11). Time NIGHTTIME shows the night one. Both sets have their own order (0x20FCB0): courses 0–18 use picture 0, 4, 2, 1, 9, 7,
8, 6, 10, 3, 5, 11, 12, 13, 14, 15, 16, 18, 17.

| | Movie entries by picture |
|---|---|
| day | 3072, 3068, 3075, 3070, 3077, 3079, 3081, 3089, 3084, 3092, 3096, 3091, 3094, 3086, 3074, 3095, 3087, 3088, 3083 |
| night (0–10) | 3073, 3069, 3076, 3071, 3078, 3080, 3082, 3090, 3085, 3093, 3097 |

Ours reads a movie once the course has stood still for 12 ticks; the game's own delay is its disc's [I].

### 21.5 Animations

| Screen | In | Out | Looped |
|---|---|---|---|
| 19,712 | 846 | | 847 |
| 19,713 | 848 | 849, only to 1 and 6 | |
| 19,714 | 850, only from the bar | | 851 |
| 19,647 | 562 | | 564, restarted with each course |
| 19,645 | 556, only from the bar | | 583 on item 8 |
| 19,716 | 854 | 855 | 202 on the row's bar |
| 19,715 | 852 | 853 | 202 |
| 19,717 | 856 | 857 | 202 |

A sheet has no way out when the question opens and no way in when it closes. A new course slides with 558 (right) or 559 (left).

### 21.6 Open

- **Not done:** the race. Ours keeps the settings and returns to the sheet.
- The look, and the layer of the movie, against a capture.

## 22. Page 45: TUNED CAR DEALER [2026-12-22; C unless tagged]

Factory 0x20FA34, constructor 0x3033A0, method table's update 0x2FF920, state change 0x300250, open 0x301C10, closing animations
0x301230, confirm 0x2FEDD0, back 0x2FEC20, right on a sheet 0x2FEB30, draw 0x303070 (the choice of layout), 0x300C10 (buying),
0x300620 (trading), 0x300340 (the sheets). Reached from SHOP; back leaves to it. No real-game capture yet.

### 22.1 Screens

| Screen | Page's number | Content |
|---|---|---|
| 19,335 | 369 | backdrop of the first step |
| 19,334 | 370 | CUSTOMIZABLE CAR DEALER: four tiles FF, FR, MR, 4WD, name in text 15; frames group 18 |
| 19,336 | 371 | the showroom behind the car and the sheets |
| 19,337 | 372 | BUY, DEMONSTRATION, STATE CAR; name in text 11; frames group 14 |
| 19,338 | 111 | the way to pay: message 44, answers 0–2; frames group 46 |
| 19,339 | 112 | the way to trade in; frames group 64 |
| 19,340 | 113 | the trade's question: message 33, answers 34, 35; frames group 36 |
| 19,342 | 115 | the price panel |
| 19,590 | 10 | the cars' arrows and dots |
| 19,591 | 11 | the colours |
| 19,709, 19,536, 19,538, 19,419 | 37, 236, 238, 75 | STATE CAR: backdrop, SPEC, EQUIPMENT, the two tabs |
| 19,724 | 14 | the car's logo |

### 22.2 The cars

0x2386B0 fills four records at save **+0x4270** at a new game and at each change of day: ready-made cars (car_db.md §4) 507 + 4 · tier +
layout. The tier goes by the furthest long course open (§21.3): 0–1, 2–4, 5–7, 8–9, 10. The cars, FF, FR, MR, 4WD:

| Tier | Cars |
|---|---|
| 0 | 12, 69, 6, 102 |
| 1 | 19, 165, 161, 59 |
| 2 | 53, 20, 162, 45 |
| 3 | 16, 90, 0, 114 |
| 4 | 188, 173, 21, 51 |

Our records equal the real save's four, byte for byte. Ours makes them when the page opens. They are never used up.
Their price is mode 4 (§12.2).

### 22.3 States and keys

| State | What shows | Keys |
|---|---|---|
| 0 | the four layouts | left / right; confirm → 1; back → SHOP |
| 1 | the layout's one car | confirm → 2 |
| 2 | its body colours (the database's dealer colours) | left / right; confirm → 3 |
| 3 | BUY, DEMONSTRATION, STATE CAR | → 4, page 42 (§21), 13 |
| 4 | CASH, TRADE, CANCEL | up / down; CASH → 11, or 5 without the money, or 6 with a full garage; TRADE → 7; CANCEL is back |
| 5, 6, 10 | "Insufficient funds.", "There is no room …", too little even with the trade-in | any of the two keys goes back |
| 7 | the garage's cars, with what the dealer gives | left / right; R1 → page 25's list (§15.12); confirm → 8 |
| 8 | TRADE ALL, TRADE CAR ONLY, STATE CAR | up / down; the first two → 9, or 10 when money and value don't reach the price; the third → 13 |
| 9 | the trade's question | YES → 12 when the car in use is traded in, else 11; NO goes back |
| 11 | "Switch to this car?" | either answer → 12 |
| 12 | "Input a license plate number?" | YES → page 21, NO → page 39 |
| 13 | SPEC | right → 14; confirm or back → 3 or 8 |
| 14–17 | EQUIPMENT's pages 1–4 | up / down the pages; left → 13; confirm or back → 3 or 8 |

- The garage holds as many cars as save word +0x3878 says (50 in the real save).
- The car changes hands on the way from 9 or 11 to 12: the car traded in leaves the garage (§12.3), then the new one comes in, and is
  made the current one after YES in 11 or when the car in use went. The money is taken when 12 closes.
- Right on SPEC is refused for a trade-in whose record's state (+0xC4) isn't 0; the EQUIPMENT tab is then at opacity 0.3.
- The game doesn't look for an empty garage before TRADE; ours refuses it.

### 22.4 Texts

- Names and helps: layouts 3531 + n, 3535 + n; state 1 3484; state 2 3485; the three choices 3512 + n, 3539 + n; paying 3486 + n,
  3489 + n; state 7 3503; the way to trade in 3497 + n, 3500 + n. The messages, the questions and the trade's question keep
  the last help line. The sheets have the plain bar (§5, argument −1): their tabs stand where the line would be.
- Messages 3492, 3493, 3506; questions 3494 (paying), 3495, 3496, 3505 (the trade; the garage's car first, then the dealer's).
- 19,339: 0 = 3504; 1 = 3542 in palette 4; 2 the price in palette 3; 6 and 7 the two values; 8 and 9 what is left to pay, at least
  0, in palette 3.
- 19,342: text 2 the price, or the trade-in's value with everything. Item 3's picture is 3 PRICE when buying, 2 PURCHASE PRICE when
  trading; item 0 marks the car in use; item 4 (R1 CAR LIST) shows in state 7 only.
- 19,591: one swatch of two halves per colour (group 64; property 25 takes the first two of the dealer colour's HSVs as RGB), frames
  group 63; the arrows (group 62) are hidden.
- 19,590: the arrows (group 46) show only with two cars or more; the page arrows (group 47) never.

### 22.5 STATE CAR

The sheets of §15.7 and §15.9. For the dealer's car SPEC has eleven rows (its panel is polygon 33), for a trade-in thirteen (34): the
days with 3631 and the distance with 756. A RIVAL car has 878 "-" in both.

### 22.6 Animations

| Screen | In | Out | Looped |
|---|---|---|---|
| 19,335 | 77 | | 78 |
| 19,334 | 81 | | |
| 19,337 | 82 | 83, not to STATE CAR or page 42 | |
| 19,338 | 84 | 85 | |
| 19,339 | 86 | 87, not to STATE CAR | |
| 19,340 | 88 | 89 | |
| 19,342 | | | 92 in state 7 |
| 19,590 | 592 | 593 | |
| 19,591 | 596 | 597 | |
| 19,709 | 835 | 836 | |
| 19,536 | 363 | 364; to and from EQUIPMENT 365 / 366 | |
| 19,538 | 369 | 372; between pages 374–379 | 584, the arrows |

The frame cursors pulse with 583 and stand still in the closing.

### 22.7 Coming back and what is not done

- From page 42 the page opens in state 3, and from page 25 in state 7, with the layout and colour it had.
- **Not done:** the sheets change without sliding (365 / 366, 369, 372, 374–379).

## 23. Page 11: GO PASS, the course selection [2026-12-22; C unless tagged]

Factory 0x20EE84, constructor 0x278680, method table 0x3E3C80: update 0x27A540, confirm 0x279110, back 0x278F50, state change
0x27A100, open 0x277820, opening 0x2772A0, closing 0x276E40, draw 0x278300. Reached from the Kaido World hub, item GO PASS (§10.4).
Ported in `src/game/go_pass_page.cpp`, with the limits of §23.5; no real-game capture yet.

### 23.1 Screens

| Screen | Page's number | Content |
|---|---|---|
| 19,645 | 167 | the course's name, length and height, plate (as §21.3) |
| 19,646 | 168 | backdrop and title |
| 19,647 | 169 | the 19 course outlines, one shown; name plate group 21 |
| 19,648 | 170 | the bar of four; name in text 14, items group 17, frames group 18 |
| 19,343 | 171 | the category race bar of four; name in text 14, frames group 18 |
| 19,687 | 310 | the kind of practice, two lines; frames group 19 |
| 19,719, 19,720, 19,721 | 402, 403, 404 | tyres: where, the list, what the car has |
| 19,708, 19,649, 19,664 | 107, 172, 297 | a rival's challenge: portrait and message |
| 19,588, 19,589, 19,617 | 6, 7, 8 | the shared windows and parts list (§17.4) |

The day pictures and movies of §21.4 are behind it, or the night ones when it is night (save +0xD14).

Every state draws the backdrop (19,646; 19,720 in 7 and 8), the course's picture, its own sheets and the HUD's header. The sheets: 19,645 in all
but 7 and 8; 19,647 in 0; 19,648 in 1 and 3; 19,343 in 2; 19,687 in 3; 19,719 in 6; 19,721 and the list in 7 and 8, with the message
window in 8. 19,645 has a data picture for the long courses only. The arrows (item 8), the map's outline and its name plate show only while
state 0 is at rest. Items that can't be chosen now are drawn at 0.3 opacity (0x222580).

### 23.2 States

| State | What | Confirm | Help |
|---|---|---|---|
| 0 | the course | 1, or the course's movie first (§23.3) | 3713 |
| 1 | the bar: CATEGORY RACE, ENTER PARKING, PRACTICE, TIRE EXCHANGE (3714 +) | 2 (or 4 with a challenge waiting), page 9, 3, 6 | 3718 + cursor |
| 2 | NORMAL RACE, GYMKHANA, ADVANCE RACE, MASTER RACE (3797 +) | page 2 | 3802 + cursor |
| 3 | TA ATTACK, CA ATTACK (931, 873, with 865) | page 26 | as state 1 |
| 4 | the challenge's message | 5 | |
| 5 | 3792 "Accept this rival's challenge?" YES / NO | 2 either way | |
| 6 | FRONT & REAR, FRONT, REAR (795–797) | 7 | as state 1 |
| 7 | the tyre list | 8 | |
| 8 | "(name) was switched out." (3722, 3723) | 1 | |

- Back: 0 leaves to page 12, or 13 at night. 1, 3, 6 and 7 go to the state before, 2 always to 1. Refused in 4, 5 and 8 (sound 4).
- Left / right: states 0, 1 and 2. Up / down: 3, 6 and 7. In 7, L2 and R2 move by a page (0x2216D0), refused at the ends.
- First state by the page come from: none or 9 → 1 (on ENTER PARKING after 9), 2 → 2 with course and cursor as left, 26 → 3, others 0. From
  9 and 26 the bar's cursor is on the item that led there. The history is filled in, so Back works as if one had come through the states.

### 23.3 Choices

- **Courses**: the open ones (save +0x49C4). At night (+0xD14) or when save byte +0xCD8 isn't 0, only the long ones (0–10). [I: +0xCD8 is
  the day's weather with 0 fine; the messages say the short courses open on clear days only.]
- **First visit**: long courses have a bit each in save word +0x49C8. When it is clear, it is set and the page asks for page 53 with
  movie **3 + course** (archive 3031 + course) and return page 11, which then starts in state 1. Short courses have none.
- **The bar**: ENTER PARKING and PRACTICE always; CATEGORY RACE on long courses by day; TIRE EXCHANGE unless the current car's state
  (record +0xC4) isn't 0.
- **Category races** (+0x1FC): GYMKHANA always. The other three when a race of that kind is held here now (0x2315F0): its kind (0, 1, 2
  for NORMAL, ADVANCE, MASTER) has 33, 30 and 10 races, records of 88 bytes in the table at the pointer 0x502EC0 (0x320B10), with the
  course in byte +0x14; 0x232690 decides if one is on (formats/race_table.md §1).
- **A challenge**: an event (§10.2) of type 2 with word +8 = 1; word +0x10 is the rival. Its message depends on the rival's kind (0x328F90:
  0–356, 357–436, 447–507, 527–528). YES adds an event of type 3 for the rival; both answers drop the type 2 event.
- **Tyres**: parts 567–589 the player owns, of categories 25–28, that fit the car. For FRONT & REAR a part must be there twice, a fitted one
  counting too. The old tyres go back to the inventory and the new ones leave it, one per axle (0x239C80, 0x239BF0); part 566, the plain
  tyre, isn't counted. A tyre on one axle only is offered whenever the player owns one. The message joins 3722 with the axle (795 +), the part's
  name, 814, its level and 3723; the game's strings leave no space before "was". String 3724 ("no tires that can be exchanged") was not found
  in use here.

### 23.4 Animations

| Screen | In | Out | Looped |
|---|---|---|---|
| 19,646 | 560 | | 561 |
| 19,645 | 556 | 557 | 583 on item 8; a new course slides with 558, 559 |
| 19,647 | 562 | 563 | 564 |
| 19,648 | 565, from tyres also 570 | 567, to tyres also 569 | 583 on the frame |
| 19,343 | 93 | 94 | 583 |
| 19,687 | 783 | 784 | 583 |
| 19,719 | 863 | 864 | 583 |
| 19,720 | 865 | 866 | |
| 19,721 | 867 | | |
| 19,708 / 19,649 / 19,664 | 833 / 571 / 698 | | 834 / – / – |

19,645 and 19,646 play theirs only when the page opens, or when state 0 is entered from another state than 1. When the page opens in state 1, 562 plays too; in state 3, 19,646 stands
at the end of 560. The bar's 567 doesn't play when leaving for page 9, nor 94 when leaving for page 2; nothing plays out of state 7.

### 23.5 Open

- PLACEHOLDER: at night, Back asks for page 13, which isn't ported.
- Ours: confirming an empty tyre list is refused, and TIRE EXCHANGE needs a car in the garage.

## 24. Page 24: PARTS SHOP [2026-12-23; C unless tagged]

What is on sale, what a purchase checks and what it does to the car, the inventory and the money: parts.md §7. The page works on the current
car. Screens numbered up to 132 are entries 19,349 + number, most above are 19,348 + number (150 = 19,498, 153 = 19,499, 159 = 19,403).

### 24.1 The menu

- Backdrop 19,466, HUD header, 19,465: text 8 = 955 BUY / 956 SELL, icon frames group 12 (left and right), help 3398 + cursor,
  the car's spec row 19,586. The short cut menu can be opened here only. Back: page 39.
- BUY is refused with 3483 while record +0xC4 ≠ 0.
- SELL: the icons leave (306) and 19,500 comes: texts 16 / 17 = 3449 EQUIPMENT PARTS / 3450 PARTS TABLE, cursor group 18, help 3451 / 3452.
  EQUIPMENT PARTS is refused with 3470 (record +0xC4 ≠ 0) or 3471 (nothing fitted), PARTS TABLE with 3472 (nothing owned).

### 24.2 The categories and their rows

- Backdrop 19,467, header 19,468 (title picture 2, tile palette 7, text 26 = 3409 + category), the category's sheet, spec row. Left and right on
  the eight icons, Confirm goes to the rows. Help 3400 for ENGINE, 3401 + category for the others.
- Sheets are PARTS LIBRARY's (§17) but for:
  - **TURBO** on a car without one: 19,470, name and row 0 "BOLT ON TURBO" (3418), text 1 the price of part 361, help 3401. Confirm asks
    3426, then says 3428.
  - **TURBO** otherwise: 19,471 with a fifth row (group 59, texts 8 and 9): 3434 TAKE AWAY TURBO and 150,000 CP, at opacity 0.3 unless the
    turbo is a bolt-on one. Confirm asks 3427, then says 3429.
  - **TIRE**: 19,475. Heads 56 / 57 = 1002 FRONT, 1003 REAR (palette 3). Row k: texts 3k = 2431 + k (the kind), 3k + 1 and 3k + 2 the level on
    each axle that wears this kind, else "----".
  - **DRESS UP**: all ten rows, five at a time; a row is at opacity 0.3 and refused when the car can't take the part, FULL AERO and WINKER
    also when fitted already.
- Cursor groups: ENGINE 36, TURBO 61, POWER 36, POWER TRAIN 60, BODY 24, TIRE 62, DRESS UP 74; hidden while the cursor is on the icons.

### 24.3 The lists

| screen | what it is |
|---|---|
| 19,404 / 19,496 / 19,492 / 19,489 | backdrops: lists, a single look, wheels, the rims' makers |
| 19,481 | text 3 the name in the pill |
| 19,482 | the drawing; picture by category: 1–3 → 3–5 (rotary engines 6–8), 5 → 17, 6 → 9, 7 → 16, 12 → 2, 13 → 12, 14 → 15, 15 → 1, 16–19 → 10, 20 → 13, 22 → 11, 23 → 18, tyres 14, others 0 |
| 19,478 | texts 4 / 5 the row's name and what the car wears there (makers and their lists) |
| 19,480 | makers: texts 45 + r, "Equip" tags 0 + r (group 50), white bars group 52, cursor group 51 |
| 19,479 | text 3 the chosen maker |
| 19,495 | the list (§17.5) |
| 19,483 | text 2 = 957 PRICE, text 3 the price |
| 19,484 / 19,488 | the tyres / wheels on the car |
| 19,485 | text 3 the tyre's level, while its axle is asked |

- ENGINE's rows and TURBO's INTER COOLER, TURBINE and AIR CLEANER ask the **maker** first: names 2469 + m or 2474 + m, then 3482 " Co."; help 3423.
- **Lists**: engine, turbo and tyre rows show the level alone, the others their value (parts.md §2). Help 3424; 3479 for bonnet and trunk lid, 3480
  for the mud flap, 3588 for the GT wing. The spec row compares the car with the part under the cursor against the car as it is (not for tyres).
  RALLY KIT, CANARD, EYE-LINE, FULL AERO (with the logo 19,498) and WINKER have no list, only the car wearing them.
- **WHEEL**: nine makers (2335 + number, logo 19,499, help 3466), the maker's rims as tiles (19,491, help 3467), the size (19,493, help 3468). R1
  changes the view as in §17.9, without a sound [C: 0x2AB90C].
- Two of the eleven rim makers, 8 and 10, aren't in the shop's list although their rims are marked as on sale.

### 24.4 Buying

1. Confirm on a part (for wheels: on the size) checks it (parts.md §7.2): 1011 no money; name + 3464 too many; 3478 above the turbo kit's level;
   3461 same level, 3462 lower level; else name + 1012 "Purchase?". The answer starts on YES, for 3461 and 3462 on NO.
2. YES: name + 1013 "Purchased.", but for tyres and wheels. FULL AERO and WINKER are then fitted. A part above the turbo kit goes to the
   inventory. A turbo kit asks 3476 in a window of its own (19,403: text 35, answers 0 and 1, cursor group 37).
3. Else name + 1014 "Equip?". NO puts it in the inventory (tyres and wheels say "Purchased." now).
4. YES asks what the part needs: the axle of tyres and wheels (1004 both, 1002, 1003; helps 1016 + r for tyres, 3469 for wheels; the price shown doubles
   for both; 1011 when the money isn't enough for two, else 3446 asks again), the muffler's design (help 3440), the caliper's colour (3441, a car with
   discs only), the GT wing's three steps, the canard's type and the light's colour (3481). Back goes a step back, from the first to "Equip?".
5. The money goes and the part comes only now. Name + 1015 "Equipped.", back to the rows (wheels: the icons).

The name is followed by its value, but for the five parts without a list.

### 24.5 Selling

- The list is 19,617 (§15.11) on the grey backdrop with 19,501: text 3 = 3473 "Purchase price", text 4 what the shop pays for one. EQUIPMENT PARTS lists each
  fitted part once, all with "Equip" tags and without numbers (a capture). The help bar is empty, and the spec row is the lower
  one, 19,587 (24 px down), without the part under the cursor (tyres and wheels: as it is). PARTS TABLE has help 3453 and no spec row.
- **PARTS TABLE** asks how many (19,502: left and right, arrows group 32 only with more than one; text 1 = 809 "n/all", 30 the sum).
- **EQUIPMENT PARTS**: tyres and wheels with the same part on both axles ask which (19,504: text 51 = 3474 wheels / 3475 tyres, answers 54–56 = 795–797, cursor
  group 59). Otherwise the axle that wears it.
- The question: 19,503 with 3454, or the taller 19,505 with 3477 for a turbo kit, 3457 + name + 3458 for a ROM, 3455 + name + 3456 for the other parts with
  settings. Texts 43 the question, 44 / 45 the price, 46 / 47 = 711 / 712, 0 the part, 1 the number, cursor group 50. Then 19,506: text 27 = name + 3459. The
  original puts no space between a name and these strings.
- Back to the list where it was, or to the SELL menu when nothing is left.

### 24.6 Animations and slides [C: 0x2B47A0 what each state starts, 0x2B3070 and 0x2B3B00 their ways out]

| Screen | in | out | besides |
|---|---|---|---|
| 19,465 menu | 305 | 306 | 307 with 305, not back from the sell menu |
| 19,466 / 19,467 backdrops | 308 / 310 | | loops 309 / 311 |
| 19,468 header; 19,469–19,477 sheets | 312; 313, 315, 317, 319–324 | | the sign R1 HELP: 314 (19,469) and 318 (19,471) |
| 19,480 makers | 330 | 331, not to the rows | |
| 19,482 picture | 492 | | from the rows only |
| 19,495 list | 500 | 501, only back to the makers, and from the rims' makers to the rims | slides 502 down, 503 up |
| 19,491 tiles | 505 | 506 | slides 507 right, 508 left |
| 19,493 size, wheel's axle | 509 | 510, from the size back to the rims | |
| 19,494 GT wing | 511 | 512, between its own steps | |
| 19,488 / 19,489 / 19,499 / 19,498 | 504 / 359 / 332 / 328 | | 332 from the icons only |
| 19,500 sell menu; 19,501 price | 334; 336 | 335; none | |
| 19,617 the shared list | 600 | 601, to the sell menu | slides 604 down, 605 up |
| 19,502 / 19,504 / 19,403 | 337 / 341 / 188 | 338 / 342 / 189 | |
| 19,503 / 19,505 / 19,506 | 339 / 343 / 345 | 340 / 344 / none | |

- Nothing can be pressed until the state's screens are in, and the next state starts when the old one's screens are out. On the icons a new
  category's sheet comes in while the keys work, but Confirm does nothing (and is silent) before it is there (0x2A8A80).
- On the rows only the chosen category's icon is lit (§17.3) [C: 0x2B56A0].
- NO to the selling question goes one step back, so how many or which axle comes in again.
- **Texts** are written every tick and only when a state is settled; so a screen comes in empty. While going out they stay, but for the sell menu, 19,502–19,505
  and 19,493. Coming from a neighbour that has the same screens (the list from its makers, the menu from the sell menu) they are there at once. The
  header's category name is always there. The cursors (set up hidden, 0x222350; shown by 0x221C10, which only the routines that write the texts call, from 0x2B73F0 [C]), the arrows (groups 58, 34, 32, 71) and the shared list's icons, tags and page labels show in
  a settled state only.
- The arrows blink with 584 (586 on 19,617), from the start again after a slide.
- **Slides** (0x221C10): when the cursor goes down from the last row shown, or up from the first, the list's animation runs, seven ticks with the last
  one back in place. Until it ends the rows show what they did, and the item after the last row (19,617's eleventh, DRESS UP's sixth, the tiles'
  ninth) the entry that comes in; the cursor's frame stands still. DRESS UP: 326 down, 325 up. On 19,617 the bar's thumb moves along with
  the rows, and L2 / R2 slide by one row too when the cursor was on the edge row.

### 24.7 R1 HELP [C: 0x2A80B0 who opens it, 0x2AC110 / 0x2AC290 the texts, 0x2B6A38 on the animations]

- On the rows of ENGINE and TURBO only (the sign is hidden on the icons and fades in on the rows), sound 0. It covers the page over the sheet; the help bar stays.
- ENGINE: 19,508, nine pages of nine lines, string 3317 + 9 × page. TURBO: 19,507, seven pages of ten lines, 3247 + 10 × page.
- **Confirm** turns the page (sound 0) and after the last one goes back to the rows. **Back** is refused (sound 4); there is no way back a page either.
- Texts 0… show the page, 13… the next one while it turns; at rest the page is on 13…. In: 353 (347 on 19,507), loop 354 (348); a page turns with 190 (513), 20
  ticks; out: 357 (352), ten ticks. The drawing, item 34, belongs to ENGINE's first page and leaves with 356; on TURBO it comes with the second page (350) and leaves
  with the third (351).
- The game also has four pages for a car without a turbo (states 75–78: 19,507, nine lines from 3215), but nothing was found that opens them, and the sheet of the
  bolt-on turbo has no sign.

### 24.8 Open

- [I] A row with nothing on sale is refused.
- No capture yet of the makers and the windows, nor of anything moving.

## 25. Page 2: the race entry [2026-12-23; C unless tagged]

Reached from GO PASS's category races (§23.2), and again after a race. Ported in `src/game/race_entry_page.cpp`; the races themselves are in
formats/race_table.md, what they pay in race_rewards.md. No real-game capture yet.

### 25.1 Screens

| Screen | Page's number | Content |
|---|---|---|
| 19,344 | 243 | backdrop; its layers 13–15 lie behind the pictures, the others before them |
| 19,345 | 244 | the organised race: name, points, prizes, places, the player's level |
| 19,346 | 245 | the trial: two rows, five places |
| 19,347 | 246 | the trial's picture |
| 19,348 / 19,349 | 247 / 248 | the bar of a race (three) / of a trial (two); name in text 12 / 9 |
| 19,350, 19,351 | 249, 250 | CATEGORY HELP: backdrop, sheet |
| 19,353 + course | 252 + | the race's plate |
| 19,364 + course | 263 + | the race's picture |
| 19,650, 19,652, 19,651 | | news: frame, sticker, level |
| 19,585 | 3 | the car's spec row (§12.5) |

Plate and picture are counted from the rank's first race on the course: from 0 ADVANCE, 4 MASTER, 5 NORMAL.

### 25.2 States

| State | What | Confirm |
|---|---|---|
| 0 | the races of this kind held here today, left and right | 1, or 7, 8, 9 when something is in the way |
| 1 | ENTRY, PADDOCK, COURSE DATA (3808 +, help 3813 +) | 6, 10, page 4 |
| 2 | CATEGORY HELP: the regulation and the player's cars that may take part, three at a time; up and down | back to 0 |
| 3 | the trials, ten with left and right, gymkhana or drifting with up and down | 4 |
| 4 | ENTRY, COURSE DATA (3811 +, help 3818 +) | 6, page 4 |
| 5 | CATEGORY HELP of a trial | refused silently |
| 6 | "Enable shift assist?" (835), up and down | the race |
| 7 | the car doesn't fit: 3820, 3816 a car of maker 17, 3817 a rival's car | back |
| 8 | the garage is full and the race gives a car: 3822 | back |
| 9 | the level is too low: 3821 | back |
| 10 | the paddock (§25.7), left and right | 11, or nothing where nobody stands |
| 11 | what the driver says | back |
| 12 | a sticker won, which is a medal, shield or trophy: in 3D (formats/prize_model.md) | the next news, else 0 or 3 |
| 13, 14 | a car won: its picture, then 3874 | the same |
| 15 | a part won: 3875 | the same |
| 16 | a new level: 3872, 3873 | the same |

Checks run in the order 7, 8, 9. R1 opens and closes the help in 0, 2, 3 and 5. Back leaves 0 and 3 to page 11, and isn't taken in 12 to 16. After a race the
page opens on that race, with its news first; when no race of the kind is held here any more it goes on to page 11.

### 25.3 What it hands to the race

Course, way, gates and kind of the row; the weather of the save as the race's (0x254240: 1 → 3, 2 → 1 or 2, 3 → 4 or 5, the second on courses 8 and
9); day or night; the time limit and the points of the first place. The race's terms are 1 (race_rules.md §2).

### 25.4 Texts

Names: 676 + n NORMAL, 646 + n ADVANCE, 636 + n MASTER, 626 + n trials. 19,345: 0 and 1 the name (two for the slide), 4 the points, 5 the sticker,
6 the part or car, 7–11 prizes, 13–17 times or 19–23 points, 12 and 18 for a race against a rival, 51–54 level and points for the next. The first
prize shows 881 "------" while the first win gives a thing instead. The regulation is 3823 (kind 1), 3824 (2), 3825 (5) for NORMAL, 3826 + n
ADVANCE, 3856 + n MASTER, 3866 and 3867 the trials.

### 25.5 Animations

First, last, loop: 19,344 95, –, 96; 19,345 97 (from the bar 99), 98, shine 102; 19,346 103 (105), 104, 108; 19,347 109; 19,348 111, 112; 19,349 113, 114; 19,350 115, 116;
19,351 117, 118; plates 124, pictures 127, news 573, 574, 575. Slides forward and back: 100 and 101 names, 125 and 126 plates, 106 and 107 trials, 119 and 120 cars; pictures fade
with 128, the trials' with 110. The arrows loop with 584, the frames with 583.

### 25.7 The paddock (states 10 and 11)

Built, but not compared with a picture of the original. A garage in 3D (formats/parking_lot.md, area 5) with the cars of the seven who are there today (progress.md §4b): the row's own car, the team's from its record. The camera goes from place to
place as in a parking area. Left and right stop at the ends, where the move is refused; the place is kept for as long as the page is open. No help line.

- 19,352 (121 in, 122 and 123 to the next and back): group 9 the driver looked at, name 1087 + row in text 4 and nickname 1728 + row in 3, palette 4; group 8 the one before, texts 0 and 1. Item 6, TALK, and the group are hidden
  where nobody stands. Item 7 the parking area's name, picture 2 + course.
- State 11 adds 19,649 (571 in, 572 out): the figure, item 2, 1 + the row's; the words, text 0, 5406 + row, or the team's line of the day (team.md §6). They come once the bubble stands.

## 26. Page 26: PRACTICE [2026-12-23; C unless tagged]

Factory 0x20F3AC, constructor 0x2C4EC0, method table 0x3E4090: update 0x2C2010, confirm 0x2C1E00, draw 0x2C4860 (long course 0x2C2EA0, short
0x2C27C0), opening 0x2C3D00, its wait 0x2C3A60, closing 0x2C37F0, start of the run 0x2C4A00. Reached from GO PASS, state 3 (§23.2). Ported in
`src/game/practice_page.cpp`; no real-game capture yet.

### 26.1 Screens

| Screen | Page's number | Content |
|---|---|---|
| 19,688 | 311 | backdrop and title; item 14 the course's name |
| 19,689 | 312 | long course: outline 10 with its nine sections 0–8, height 11, length 12, the slope 15 and 16 |
| 19,690 | 313 | short course: outline 0, height 1, length 2, the slope 5 and 6 |
| 19,686 | 314 | the ten places P0 to P9: START marker 32, GOAL marker 33, cursor's frames group 30 |
| 19,691 | 315 | the two ends of a short course: markers 16 and 17, frames group 14 |
| 19,692 | 316 | the menu: texts 0 and 1, frames group 36 |
| 19,589 | 7 | YES / NO |

The course is GO PASS's (0x31DF30), and so are the header and the help bar.

### 26.2 States

| State | What | Confirm | Back | Help |
|---|---|---|---|---|
| 0 | the start, long course | 1 | page 11 | 961 |
| 1 | the goal, long course | 3 | 0 | 962 |
| 2 | the end to start from, short course | 3 | page 11 | 961 |
| 3 | START PRACTICE, COURSE DATA (3042, 3043) | 4, or page 4 | 1 or 2 | 3044 + cursor |
| 4 | 835 "Enable shift assist?" | the run | 3 | 814, blank |

- The first state is 0, or 2 on a short course. From page 4 it is 3, with everything as it was left.
- At first the start is P0 and the goal P9. The question starts on YES when GAME CONFIG's MISSION says so, and a car with a continuously
  variable gearbox can't say NO (§21.3).
- Leaving 0 with the start on the goal, the goal goes to the next place, from P5 on to the one before.

### 26.3 Keys and the run

Left and right move a marker, round the ends, up and down the menus; the usual sounds. While a marker slides nothing else is taken. The marker
of place n stands at x = 24 + 56 n (0 and 9 on a short course). It slides by 56 to the left when the new place has the smaller number, else to the
right, and then jumps to where it belongs, so round an end it slides the wrong way a bit. A short course's markers change places at once.

The goal can't rest on the start. When it has slid there, it goes on by one: to the right when the start is P0, to the left when it is P9, else the way it was moving.

The run (race row): the course, weather and night of the day, as a race has them (0x254240); gates by the numbers of the two places, the way up
when the start has the smaller one; kind 2 for TA ATTACK, 1 for CA ATTACK; terms 4, so no limit and no points asked for (race_rules.md §2);
tyres as in a race. It is of sort 6: the panels in race_hud.md §4.1, the pause menu with RETRY in its §5, the results in race_results.md §5a.
Nothing is paid and no day passes. Then the front end opens page 11, on its bar.

### 26.4 What it shows

- 19,689's outline has picture 2 × course, each section 2 × course + 1; those between the two places show. 19,690's has course − 11.
- Lengths and heights are tables of metres: 0x3DE640 and 0x3DE9A0, 18 for each long course, nine for the way down and nine for the way up (they
  differ in HAKONE and one other), and a pair for each short one after them, from 0x3DE960 and 0x3DECC0 (0x31B660, 0x31B230). A long
  course shows the way down's, cut to whole metres and turned into yards (÷ 0.9144). A short course shows whole metres, also without a unit.
- The slope is a triangle each: 16 (5 and 6) from x = 3 to 263, 15 from 3 + 260 a to 3 + 260 b, at heights 63 − 60 a and 63 − 60 b, with a and b
  the shares of the way (the way up's lengths) at the two places. So it isn't the course's true profile.

| Screen | In | Looped |
|---|---|---|
| 19,688 | 785 | 786 |
| 19,689, 19,690 | 787, 791 | |
| 19,686, 19,691 | 788, 792 | the marker's bar, items 1 and 4: 789, 793; the frame: 790, 794; a slide is 781, 782 |
| 19,692 | 795, out 796 | 583 on the frame |

The first four come in with the first state only.

## 27. Page 13: the Conquest at night [2026-12-23; C unless tagged]

Constructor 0x248A50, method table 0x3E3840 (+0x14 state switch 0x2460B0, update 0x246270, draw 0x248830, open 0x248100, opening 0x247E70, close 0x247BF0); confirm 0x245860, back 0x245740. Reached from page 12's
GO NIGHT TIME, which makes it night on the way (progress.md §4). It has page 12's screens, with 84 (19,621) and 85 (19,622) for the results. Ours is the same class as page 12's.

### 27.1 The menu (state 0)

| Cursor (8 icons) | (7 icons) | Name | Help | Goes to | Picture |
|---|---|---|---|---|---|
| 0 | 0 | 974 GARAGE | 2542 | page 10 | 2 |
| 1 | 1 | 980 MYSTERIOUS SHOP | 2549 "???" | page 16 (weather_dolls.md) | 10 |
| 2 | 2 | 976 GO PASS | 2544 | page 11 | 4 |
| 3 | 3 | 977 TIE-UP SPONSOR | 2545 | never: always dimmed | 5 |
| 4 | 4 | 979 GO DAY TIME | 2550 | state 1 | 6 |
| 5 | 5 | 997 OPTION | 2547 | page 22 | 7 |
| 6 | – | 981 KAIDO THEATER | 2548 | page 14 | 9 |
| 7 | 6 | 982 END GAME | 2552 | state 2 | 8 |

The start by the page before is page 12's, with 16 → 1. The keys, sounds and help hints are too. The bar and the panel come in anew after state 1, not after a question or a message. States 2 and 3 are the questions "End Conquest Mode?" and "Save?", 4 and 5 a message.

### 27.2 TODAY'S BATTLE (state 1)

- 19,621 plays 730 (slot 0) and 731 (slot 1), once each; 19,622 plays 732 (slot 0). They stand alone, and the help bar has no text.
- Text 113 the titles; 72 and 73 TODAY and TOTAL (2553, 2554, palette 4); won, lost and the share won: 74, 76, 78 today, 75, 77, 79 all told. The share is 100 · won / all with one decimal (string 1034), or 786 "-----" without a battle.
- **Rows**: whom the player met today, in that order: text 2 + 3r the name (1728 + driver), 3 + 3r won, 4 + 3r lost. Five are seen. With six or more, up and down move by one (sound 3, at an end sound 4) and the arrows of group 109 show, pulsing with 584
  (slot 2): sprite 0 but at the top, 1 but at the end. Moving down plays 733 (slot 12), up 734 (slot 11), both 6 frames with the old rows; a sixth row is what comes in, below them or above. Then the rows change and the lists stand where they were.
- Confirm ends the night: the next day begins and page 12 opens, with the timer. Back plays its sound and does nothing.

## 28. Page 41: PLAYER STATS [2026-12-26; C unless tagged]

Constructor 0x2F7970, method table 0x3E43B0. One state; OK and Back both lead to page 10, at once. The help bar has no text. Ours is `src/game/player_stats_page.cpp`.
Screen 19,709 is behind (in 835), 19,542 has the texts (in 390). Items 15 to 29 are the labels, strings 3650 to 3664 in palette 4; items 0 to 14 beside them show, only while the page stands still:

| Item | String | From the save |
|---|---|---|
| 0 | – | the player's name |
| 1 | 862 | the two titles, 1616 + byte +0x17 and 1672 + byte +0x18 |
| 2 | 3666 | month and week of the day |
| 3 | 3670 | won +0x24, lost +0x26, at most 9,999 |
| 4 | 3667 | top speed +0xC80 (float, km/h), in mph (÷ 1.6093), at most 999 |
| 5 | 945 | most corner points +0xC74, at most 99,999 |
| 6, 7, 8 | money | +0xD70, earned in races +0xC78, lost in them +0xC7C: shops don't count |
| 9 | 756 | distance +0xC84 (float, km), in miles, at most 999,999 |
| 10 | 3671 | time played +0x21E24, in hours (at most 999) and minutes |
| 11, 12 | 3665 | cars in the garage, and how many it holds |
| 13 | 3669 | fans +0xD6C |
| 14 | 3668 | prizes won |

- The time played counts frames, 60 a second: the menus add one each frame (0x20B2E8), and so do races (0x1DACC0). A new system save starts at 0. In ours it alone is no reason to save by itself (dev/APP.md "Autosave").
- Ours shows km/h and km with metric units (dev/APP.md "Metric units").

## 29. Page 27: PRIZE INFO [2026-12-26; C unless tagged]

Constructor 0x2C68E0, method table 0x3E40D0 (update 0x2C5500, draw 0x2C6710, open 0x2C6490, opening 0x2C6360, close 0x2C61B0). Ours is `src/game/prize_info_page.cpp`. The forty prizes are what race_rewards.md §3 keeps: a bit at +0xD03C, and 12 bytes at +0xCE5C: how it was won
(1 a race, 0 a rival), the race or the rival, and the day.

**State 0, the list** (19,544; in 392, out 393). Nine rows: 7 + 2r the name, 2502 + prize, or 1008 "???" for one not won, 8 + 2r the number (1009, palette 4). Up and down stop at the ends; L2 and R2 move by nine rows. The rows slide with 394 and 395; frames in group 118 (583), arrows in 115 (584),
"page up" 114 and "page down" 113 while there is something above or below the cursor, the bar's thumb 2 and 3 on 5. OK opens state 1, Back page 10.

**State 1, one prize** (19,545; in 396, out 397). Left and right go to the next, round the ends (398, 399). OK and Back both return to the list, where the cursor is on the prize seen last.
- 7 the number (1010), 6 the name. Won: 5 the day (3692), and 4 the race, 646 + its number, or 3 the rival's nickname, 1728 + the number, both in palette 3. Not won: "???" for 6 and 4, 3693 for the day, and 19,546 with the text 3691.
- A won prize shows in 3D (formats/prize_model.md). After a key it is gone; ten frames later the texts and the prize are the next one's.
- The backdrop 19,543 doesn't move.
