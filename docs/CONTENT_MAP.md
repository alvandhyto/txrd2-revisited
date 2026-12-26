# BUILD.DAT content map (NTSC-U)

What lives where in the archive, by entry index. This comes from classifying every entry by its shape
(`txrd2rtool toc --magic`, `pack`, `tex`), not yet from the game's loaders. Ranges are facts; their meanings are
mostly **[I]** until a loader confirms them. Update this page whenever a loader is understood.

Kinds: **pack** (pack.md), **xvi0** (`0IVX` magic, model data, format open), **tim2** (tim2.md), **iecs** (Sony
sound bank header), **data** (no recognised header).

| Indices | Count | Kind | What it probably is |
|---|---|---|---|
| 0–15 | 16 | data / tim2 | boot and system data. Entry 1 is the Genki logo screen [C] |
| 16, 17 | 2 | texture banks | 3,202 TIM2 files at 2048-byte steps after a first TIM2 (tim2.md §4). Entry 16: 386 sets of 256/128/64/32 px; entry 17: 415 sets of 512×256 down to 64×32 [C]. Possibly sky or background sets [?] |
| 19–41 | 23 | tim2 | front-end screens [I] |
| 42–2,866 | 2,825 | pack (`Xb` mostly) | car models and parts [I]; 2,856–2,866 the studios cars reflect [C] (formats/car_model.md §9f) |
| 2,872–2,942 | 71 | iecs | sound bank headers (formats/sound_bank.md) [C] |
| 2,943–3,013 | 71 | data | sound bank bodies, header + 71 (formats/sound_bank.md) [C] |
| 3,014–3,025 | 12 | iecs | the front end's four songs: 4 bank headers, 4 bodies, 4 sequences (formats/sequence.md) [C] |
| 3,026 | 1 | data | music track index (formats/music.md) [C] |
| 3,027 | 1 | data, 1.1 GB | music stream, stereo ADPCM (formats/music.md) [C] |
| 3,028–3,098 | 71 | external | the `.PSS` movies [C] (build_archive.md §2.4) |
| 3,101 | 1 | data | ready-made cars, 529 × 388 bytes (formats/car_db.md §4) [C] |
| 3,102–3,104 | 3 | data | the organised races and the trials (formats/race_table.md) [C] |
| 3,126 | 1 | data | the sponsors (formats/race_table.md §3) [C] |
| 3,127 | 1 | data | the used dealer's named cars and the days they stay (specs/frontend.md §13.3) [C] |
| 3,137–3,138 | 2 | data | what cars cost in RECORD CHALLENGE, and its courses' prices and goals (formats/race_table.md §5) [C] |
| 3,134 | 1 | data | the parts' prices (formats/car_db.md §5) [C] |
| 3,099–3,193 | ~95 | tim2 / data | loading screens [I]; 3,099 and 3,100: course pictures 288×400, 19 by day and 11 by night [C]; 3,135: the Conquest event list (specs/frontend.md §13.3, §21.3), 3,136: the used dealer's calendar (§13.3) [C] |
| 3,194–3,198 | 5 | pack / data | the first files of course row 4 (formats/course.md): common files, road, driving line, fixed scenery [C] |
| 3,199–3,234 | 36 | xvi0 | start and goal gates of course row 4 (formats/course.md §8.1) [C] |
| 3,235–18,734 | 15,500 | data / pack | courses (formats/course.md): per variant a road, a driving line, a fixed scenery file, then groups of an index file and its chunks. The gates of the other rows lie between them [C] |
| 18,735–18,820 | 86 | pack | parking lots in 3D (formats/parking_lot.md) [C] |
| 18,821–18,860 | 40 | pack | the medals, shields and trophies in 3D (formats/prize_model.md) [C] |
| 18,861–18,960 | 100 | data | ? [?] |
| 18,961–19,000 | 40 | pack | a pair for each course with a road: the odd entry its model for COURSE INFORMATION (specs/course_data.md §4), the even one COURSE GUIDE's map (specs/race_hud.md §11) [C] |
| 19,001–19,041 | 41 | tim2 | HUD and in-race graphics (course name plates, tachometer) [C for the ones viewed] |
| 19,042–19,066 | 25 | data / pack | small tables and packs, near the UI data (screen.md §4) [?] |
| 19,067–19,076 | 10 | tim2 / data | first remapped range (build_archive.md §3.3) [C]: fonts (19,068–19,071), glyph widths (19,073), text (19,074–19,076) [I] (screen.md §4) |
| 19,077–19,296 | 220 | data / tim2 (112 TIM2 at 19,185+) | second remapped range: localised graphics [I]; 19,184 is the runs through the posts (formats/post_course.md) [C] |
| 19,297–19,726 | 430 | screen files | third remapped range: menu and HUD screens, each a layout plus a TIM2 atlas (screen.md) [C]. The front end's page lists use 260 of them; 19,642–19,644 are the main menu (specs/frontend.md) [C] |
| 19,727 | 1 | TIM2 | the pictures of the effects (17): flames, smoke, petals and leaves (specs/race_effects.md) [C] |
| 19,737–19,751 | 15 | `AI` magic | AI data? [?] |
| 19,770–19,868 | 99 | data | ? [?] |

Notes:
- 622 entries are screen files (screen.md): menu and HUD layouts with a texture atlas, mostly at 19,077+ and
  19,297+. [C]
- 1,087 entries, scattered through the course blocks and the 19,000s, start with the word 12 followed by a header
  holding several floats of 1.0. 619 of them hold an embedded TIM2. It's another container or model format, not
  decoded yet. [?]
- 1,616 entries start with the XVI0 magic. 3,112 more XVI0 items sit inside packs.
- The executable never contains the XVI0 tag strings, so its loaders don't check them. They are found by
  following `archive_read` callers instead (next step).
