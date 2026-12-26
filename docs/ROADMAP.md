# Roadmap

The project starts from zero (2026-12-01). Nothing is ported yet, and nothing here should be read as more done
than it is. Each milestone ends with docs and tests (CLAUDE.md §3).

| | Milestone | Status |
|---|---|---|
| M0 | Disc and archive: ISO, disc ID, ELF header, BUILD.TOC/DAT, `txrd2rtool info / ls / toc / extract` | **done, except** CHD and raw `.bin` input |
| M1 | Analysis toolkit (`tools/re/`): function bounds, call graph, switch tables, string and data xrefs, SDK and kernel labels, query tool | **first version done**, SDK signature matching open |
| M2 | Formats, taken on in the order the boot path needs them | **in progress**: TIM2 (swizzled included), GS memory model, pack container, screen layouts, content map done |
| M3 | **Boot to the main menu** in the game's own sequence: app shell, 2D renderer, boot pictures, opening movie, title, main menu (needs fonts, text, layouts, `.PSS` video) | **in progress**: app shell, renderer, mode loop, boot pictures, opening movie, title movie done; main menu animated and navigable like the original: entrance, cursor frame, per-mode art, caption, menu codes, wrap, enabled masks, Conquest and Record Tour lists, animated switches between icon row and list; pages switch; GAME OPTION (page 22) with GAME, SOUND and VIEW CONFIG |
| M4 | First 3D: SDL_GPU renderer, a car and a course with a free camera | **in progress**: the car renderer (GPU, with the software reference) and most tuned parts; the course files, sky, fog and draw order are decoded (formats/course.md), and drawn (dev/RENDER3D.md); left: corner signs, which only the drift races have |
| M5 | Differential harness: R5900 + VU0 macro-mode interpreter running original routines from the player's disc against ours | **in progress** as a private analysis tool: it checked the menus' figures, the arithmetic and the rigid body; not in the repository |
| M6 | Systems from specs: physics, AI, race rules, HUD, cameras, replays, sound, saves | **in progress**: physics (specs/physics.md): arithmetic, rigid body and the whole car step done and equal to the game's in every bit, and so are the set-up of a car from its parts and settings and the ground of a course (specs/course_ground.md), its walls (specs/course_walls.md), its driving line and the start (specs/course_line.md); so are cars against cars (specs/car_contact.md) and the way from the pad to steering and pedals (specs/driving_controls.md), and a rival's driving (specs/rival_driver.md, specs/race_place.md) and the rules of a race (specs/race_rules.md) and what it pays (specs/race_rewards.md); TEST RUN drives in the app, with the game's two cameras (specs/race_camera.md), its lamps (specs/race_place.md), its meters, its countdown, its pause menu and its end at the goal (specs/race_hud.md); its mirror, reflections, sounds and music, rivals, what its tyres throw up and leave behind (specs/race_effects.md) and the shaking of the pad |
| M7 | Playable, then other regions, high refresh, wheels, mods | not started |

Order changed on 2026-12-01: follow the game's own boot sequence first, so there is always something runnable,
and decode formats as each screen needs them.

## M0 detail

Done (verified with disc tests on the NTSC-U disc, 13/13 passing):
- ISO9660 reader; release identified by executable name plus SHA-1
- ELF header and segment parsing
- BUILD.TOC parsing. Internal entries are checked to be contiguous. External entries are matched to `MOV/*.PSS`
  using the path list in the player's executable.
- UCL/NRV2B decoder. All 19,603 compressed entries unpack to their exact sizes.
- VFS with mod override directories
- `txrd2rtool`: `info`, `ls`, `toc [--magic]`, `extract [--stored]`, `extract-file`
- `tools/check_program_code.py` guard

Builds: g++ 11 (Linux arm64) with and without CMake, warning-free. Apple clang (macOS arm64) with CMake builds;
the test run there hasn't been reported yet. MSVC is untested.

Open: CHD and 2352-byte `.bin` images.

## M1 detail

Done (see docs/dev/RE_TOOLS.md):
- `analyze.py`: 5,222 functions, 459 switch tables, call graph, data and string references, kernel syscall
  wrappers named by number, SDK functions named by their own messages, Ghidra symbol export
- `query.py`: `func`, `xref`, `str`, `callers`, `callees`, `tree`, `find`
- `labels_us.tsv`: accumulated names (archive code so far)
- `test_re.py`: self-test on a synthetic executable

First result: the game's archive code. build_archive.md now covers the header stamp check, the tag field
(slot / condition bit / mode), how movie entries get their sectors, and index remapping.

Open:
- SDK signature matching, to label library code by its instructions rather than its messages
- Where the tag's flag word and the remap value *v* come from (build_archive.md §2.3, §3.3)

## M2 detail

Done:
- TIM2 decoder (all image and palette types on the disc, CSM1 palette order) and a dependency-free PNG writer.
  All 4,701 TIM2 files and 21,518 pictures in the archive decode (disc test). Visual spot check passed.
- `txrd2rtool tex` exports textures as PNG (`--list` shows them, `--opaque` ignores alpha).
- Swizzled TIM2 pictures (3,010: 2,255 4-bit, 755 8-bit), decoded through a GS memory model
  (`src/formats/gs_memory.cpp`, gs_memory.md). The rule comes from the game's own upload routine (tim2.md §6).
  Disc tests: all decode; none comes out rougher than the plain reading. Menu labels and HUD parts checked by eye.

- Pack container (`src/formats/pack.cpp`, `txrd2rtool pack`): 3,270 entries. Every embedded TIM2 lines up with an
  item start (disc test).
- Content map of all 19,869 entries by shape (docs/CONTENT_MAP.md).

- Screen files (screen.md): header, tables and item tree decoded from the game's loader and draw code. All 622
  decode (disc test). `ScreenView` draws sprites, groups and polygons with the 2D renderer.

Open for TIM2: lower mip levels of swizzled pictures (the upload loop halves sizes per level, not decoded yet), what alpha means per texture, palette choice with several palettes, mip levels, GS registers
(tim2.md §5–6).

## M3 detail

Done:
- `txrd2r <iso>`: refuses unknown discs; window with 4:3 presentation at native resolution; fixed 60 Hz ticks;
  keyboard and gamepad mapped onto a DualShock 2
- Mode loop mirroring the original (ids, names, request-then-switch, 6 = quit), from specs/boot.md
- The five boot pictures from the disc (Genki, Genki Racing Project, disclaimer, two trademark screens) with the
  original's per-picture durations, 30-step fades and reversing skip (specs/boot.md §2–3), shown in `MOVIE` like
  the original. Checked in a real window on macOS (Apple Silicon).
- Headless runs: `--headless --frames N --shot out.png --press F:button`. Checked in the dev VM: the screenshots
  show the pictures and fades, and the walk through the placeholder modes works.

- MPEG-2 video decoder and PSS demuxer written from the standard (pss.md). The opening movie plays after the boot
  pictures, and the title screen (itself a movie) loops until Start.

- `HOMEMENU` draws page 15, the main menu, from its screen files (specs/frontend.md §4): background, title art,
  the six mode icons, and the caption naming the mode under the cursor in the game's font. Checked with headless
  screenshots (`--mode homemenu`, `--press 3:right`).
- Menu input (specs/input.md, frontend.md §4.3–4.6): one menu code per frame in the original's priority order
  (Circle/Cross confirm, Triangle/Square back, d-pad or left stick), cursors that wrap and skip disabled items,
  VS BATTLE only with two controllers, the list for Conquest and Record Tour, back through the state history,
  menu sound requests. Unit tests for codes and cursors; headless screenshots of each case.
- State switches (frontend.md §4.7): close, switch, open, opening, with the exit animations 748 and 750 and no
  input meanwhile. Checked with a headless frame sequence.
- The help bar (frontend.md §5) drawn last with the hint bits; picture slots of screen files (screen.md §2.1a),
  which fixed the list's gold bar. Compared with a capture of the original.
- Audio output (SDL stream, software mixer) and sound banks (sound_bank.md): all 71 banks decode (disc test); the
  menu sounds play from the system bank. `txrd2rtool wav` exports a bank.
- Movie sound (pss.md §3): 48 kHz stereo PCM, played with the picture; the picture follows the sound.
- Music (music.md): the 71-track index and the ADPCM stream, read block by block; checked against the title
  movie's PCM (correlation 0.9997). Every page of the front end has its own (music.md §3), four of them songs of notes (sequence.md).
- Screen animations (anim.md): the bank of 873 animations, keys, properties, linear/curve/hold, played per
  screen slot like the original. The main menu runs its entrance, the pulsing cursor frame and the per-mode art
  change (frontend.md §4.2). Checked with headless screenshot sequences and unit tests of the evaluator.
- Fonts and text (font.md, text.md): four font slots, the glyph width table, both text banks addressed by the
  game's string ids. `TextRenderer` lays strings out in text boxes with the original's alignment rules.
- Pages (frontend.md §2): HOMEMENU makes one page object at a time and switches when a page asks; the main menu
  leads to GAME OPTION and back, with its cursor on the icon you came from.
- GAME OPTION, page 22 (frontend.md §6): the icon row, GAME CONFIG, SOUND CONFIG and VIEW CONFIG with their
  entrance and exit animations, frames, value markers, highlighted texts, sliders, help messages and R1 DEFAULT;
  confirm keeps the changes, back drops them. ALL DEFAULT's question and message, through the shared windows
  (frontend.md §7, `Dialog`), which any page can now use. BUTTON CONFIG for the controller: device list, the two switches,
  the button assignment with its redundancy check, kept as button maps (frontend.md §6.10). The settings (`SystemConfig`) drive the sound: SFX VOLUME scales the
  menu sounds' requests like the original (× setting / 15), BGM VOLUME the music. Unit tests of the logic
  (`tests/test_option_menu.cpp`); headless screenshot sequences of each section.

Placeholders, tracked in specs/boot.md: the skip button (§3.2), and the exact rules around the movies and title
(§4). Front-end placeholders, tracked in specs/frontend.md §4.4–4.7 and §6.9: leaving a page, destination pages,
save data, repeat timing, GAME OPTION's button config and system data.

## Next up

1. The front end (`HOMEMENU`): the main menu and GAME OPTION are in. Next:
   - leaving a page: the fade or timer (frontend.md §4.7)
   - GAME OPTION's remaining parts: skipped for now (see "Skipped for now")
   - saves in the PS2's own memory-card format, cards emulated as folders (decided 2026-12-06; formats/memcard.md).
     In: the data file with its CRC-16s, icon.sys built from the player's executable, the icon (archive entry 0),
     card 1 as `memcards/card1/` (`src/save/`), LOAD / SAVE SYSTEM DATA writing and checking the SYS save
     (2026-12-07). Page 1 (frontend.md §8) shows the original's window, questions, progress and messages for the
     SYS load and save, and GAME OPTION comes back on its icon. PLACEHOLDER: the card is always present, formatted
     and roomy (no missing-card, format or space messages); card operations take no time beyond the 0x2000-byte
     steps; page 1's sounds and help bar aren't traced; the save state is only modelled for the settings (zeros elsewhere for a fresh one); The
     autoload at boot (job 0, frontend.md §8.5) is in: `HOMEMENU`'s first visit opens page 1, which loads the
     system data or asks to start anyway, then hands over to MOVIE (boot.md §4, now with `CRAVE.PSS`). Next: the
     save kinds Conquest and Record Tour need (C, T), as their modes arrive
   - the pages into the game. Done: page 0 (name entry, frontend.md §9); page 12, the Conquest hub (§10: menu,
     the 7/8-icon bars, the "no car yet" mask, the tutorial messages, END GAME → Save?; 2026-12-08). Open on page
     12: nothing (the news show came 2026-12-26). Page 39, SHOP (§11, 2026-12-08). Next,
     what it leads to on the way to a race: page 20, NEW CAR DEALER, buys the first car (§12, car database
     formats/car_db.md; 2026-12-08; car shown as text until 3D), 10 (garage hub, §14, 2026-12-14; page 25 PLAYER'S CAR, §15, 2026-12-20: browse, change car, the car list and sort, STATE CAR's SPEC, EQUIPMENT and PARTS, and the tuned values, 2026-12-22; page 44 TUNE UP's bar, §16, 2026-12-20; page 23 PARTS LIBRARY §17 and page 21 NUMBER PLATE §18, 2026-12-20; page 38 SETTINGS §19, 2026-12-22 with GEAR RATIO and R1 HELP; page 37 ROM SETTINGS §20 and page 42 TEST RUN §21 up to the race, 2026-12-22; page 45 TUNED CAR DEALER §22 and page 46 USED CAR DEALER with SELL CAR §13, 2026-12-22 (none of the four seen next to the game); tuner-part models: wheels, rally kit, eye-line, canard, mudflap, full aero, carbon bonnet, GT wing 2026-12-21; trunk, plate, lights next), 11 (GO PASS, courses → race; the selection and tyres §23, 2026-12-22; pages 2, 9 and 26 next), 13 (results / night),
     43 (sponsor tests, sponsors.md, 2026-12-24); 16 and 5 (the weather dolls, weather_dolls.md, 2026-12-26); 3, 17, 18 and 19 (CONNECTION NET, connection_net.md, 2026-12-26); 36 (RIVAL INFO, rival_info.md, 2026-12-26); the sponsors' team and rivals' challenges in shops (team.md, 2026-12-26); the paddock (frontend.md §25.7, 2026-12-26); 41 (PLAYER STATS, frontend.md §28), 27 (PRIZE INFO, §29) and 40 (SPONSOR INFO, sponsors.md §6), 2026-12-26; 28 to 32 (RECORD CHALLENGE, record_challenge.md, 2026-12-26; without ghosts, replays and the password); 8, 7 and 6 (DRESS UP SHOP, dress_up_shop.md, 2026-12-26); then Record Tour (33), VS Battle (47); then CAR_RUN (page 52).
     Kaido Theater (page 14) goes on the skipped list.
   - text placeholders ({fb}, {fa}…: string and number arguments, text.md §3) for screens that need them
   - table A, probably the background animation (screen.md §2.1)
2. Audio: output, menu sound effects, movie sound and music are in (dev/AUDIO.md). A race's
   music is in (specs/race_sound.md §7, 2026-12-23). Every page has its music (music.md §3). Open: the envelopes and volume rules of the sound banks
   (sound_bank.md §4).
3. Boot: done (specs/boot.md §4). Left: 0x31E230 at the title skip.
4. Stream movies instead of loading whole files.

## Planned extras (CLAUDE.md §3, Phase 6)

Additions that aren't in the original. Each sits behind a setting; with them all off the game is the original.

1. **Keyboard in the controller settings.** Done 2026-12-22 (dev/APP.md "Keyboard"), not yet run in the app: BUTTON CONFIG's
   device list has a fourth entry, KEYBOARD, with one row per function.
2. **Keyboard key icons in the menus.** Done 2026-12-23 (dev/APP.md "Key pictures"), not yet run in the app: while the keyboard is
   the device in use, every menu picture with a pad button shows the key for it. A gamepad brings the buttons back. Left: the
   race's own screens, if they show buttons, once they are drawn.
3. **Metric units.** Done 2026-12-24 (dev/APP.md "Metric units").
4. **Graphics settings and widescreen.** Done 2026-12-24 (dev/APP.md "Graphics settings"), not yet run on Metal. Possible later: more than 60
   frames a second, menus drawn wide.
5. **VS BATTLE over a network.** Done 2026-12-25 for two players (dev/ONLINE.md), not yet run between two machines. Possible later: more
   players; finding each other without a private network or a forwarded port, which needs a server's help.

## Skipped for now (not on the path into the main gameplay; user's call, 2026-12-07)
Come back to these after the 3D game runs.
- GAME OPTION: Driving Force wheels (states 5, 7, the Pro's buttons), pad 2 in the button assignment
  (frontend.md §6.9). NOT skipped: the KEYBOARD entry and key icons ("Planned extras" 1-2), done 2026-12-23.
- REPLAY THEATER (page 35, ctor 0x311860) and page 29 (0x341E50) that leads to it; page 35's own job-0 resend.
- Replay / record save kinds (RCQ, RTA, RCA, REC) and their 20-slot list (status 12), except what Conquest and
  Record Tour need to save progress.
- Page 1 extras: missing / unformatted / full card messages (emulated card is always fine), real card I/O timing.
- Kaido Theater (page 14, from the Conquest hub).
- The attract / demo loop behind 0x2119A0's other branches, unless a gameplay page needs it.
