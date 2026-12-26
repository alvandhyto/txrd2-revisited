# Audio: how ours works

Menu sound effects, movie sound and music.

- `AudioOutput` (`src/audio/audio_out.cpp`) opens SDL's default playback device as one 48 kHz stereo float
  stream. The device thread pulls samples through a callback that mixes the active voices: each voice is a decoded
  mono sound played once, resampled with linear interpolation, with a left and a right gain. Voices end with their
  sound. No device (a VM, a CI machine) is logged and the game goes on silent.
- `play_live` starts a voice that can loop and whose rate and gains can be changed while it plays (`change`), until `release`
  fades it out. New values are reached over the next stretch mixed, so nothing clicks.
- `EnginePlayer` (`src/audio/engine_player.cpp`): the player's engine on a course, with its two banks (specs/race_sound.md).
- `CarSoundPlayer` (`src/audio/car_sound_player.cpp`): its wind, tyres, turbo, walls and so on. Both play through `NotePlayer`
  (`src/audio/note_player.cpp`), which is told every frame which notes sound.
- `voice_levels`, `voice_pitch` and `release_time` (`src/formats/sound_bank.cpp`) are the console synthesizer's sums.
- `SystemSounds` (`src/audio/system_sounds.cpp`) loads the slot-0 sound bank (header 2,872, body 2,943;
  docs/formats/sound_bank.md) and decodes every sound to 16-bit PCM once at start-up. `play(program, note,
  volume)` plays the splits of a program whose note range covers the note, at
  rate × 2^((note − base note) / 12).
- Menus call `play_menu_sound(n)` (`src/audio/menu_sound.cpp`, frontend.md §4.6); `main.cpp` installs a handler
  that plays system sound *id* at note 60 with the request volume 0x60 scaled by the SFX VOLUME option like the
  original, `0x60 × setting / 15` in integers (`scale_se_request`, `src/game/system_config.hpp`).
- The BGM VOLUME option sets the music's gain each tick, `0x3998 × setting / 15` of 0x3FFF (`bgm_gain`); SFX VOLUME the level of
  the sound channels, `0x180 × setting / 15` of 0x100 (`sound_port`). Both as in the original, so they keep its balance.
- The option settings (`SystemConfig`) live in `main.cpp` and reach the modes through `GameContext::config`. GAME
  OPTION's SOUND CONFIG writes the volumes while they move, so both are heard at once (frontend.md §6.3).
- Headless runs are muted unless `--sound` is given; `--mute` silences a windowed run.
- Movies (`src/game/movie_player.cpp`): the audio stream is demuxed with the video, turned into 48 kHz stereo
  PCM (pss.md §3) and played as one stereo voice from the first tick. While it plays, the video follows the
  sound's position instead of counting ticks, so the two can't drift apart; without sound it counts 60 ticks a
  second. Leaving the movie stops the voice. `txrd2rtool movie` prints the audio format and length.
- Music (`src/audio/music_player.cpp`): the track index is loaded once; each game tick tops the mixer's music
  queue up to half a second by reading whole blocks (2 × 0x2000 bytes) straight from the 1.1 GB stream entry
  (`Vfs::load_range`, `BuildArchive::read_range`) and decoding them. A track loops from its start. There are two
  players, each with a queue and a gain of its own (`AudioOutput::Stream`): the music, and a race's sounds of the place under it. The front end's
  pages start what `MenuMusic` chooses (formats/music.md §3), a race what `RaceMusic` chooses (specs/race_sound.md §7). `txrd2rtool music <iso>` lists the tracks; with a track and a file name it writes the start as
  WAV.
- Tracks 71 to 74 are songs of notes (formats/sequence.md). `MusicPlayer` loads the song and its bank when it is asked for and lets a `Sequencer` work it out into the
  music's queue, a tenth of a second at a time. It has an echo of its own.
- The echo (`src/audio/echo.cpp`; race_sound.md §8 says when): the sound chip's effect unit. Cars' sounds (the live voices) go into it as well as to the
  output, all others don't. It works on 16-bit whole numbers at 24,000 steps a second: two reflections a side (one crosses over), four taps, two
  all-pass stages, in a memory that turns by one place a step. The way it works and the 39-tap filter between the two rates are the
  hardware's, from public documentation of the chip [I]; both cores have the same room, so ours is one. The room's 32 numbers are read at start-up from the player's own
  disc: `IRX/LIBSD.IRX`, table at 0x4DE0, 0x44 bytes a mode, a word and then the numbers in the order of the chip's registers. The library
  multiplies the places by 4 [C]. Without that file there is no echo. A volume of 0x7FFF is one, so the game's 0x3FFF is half [I].
- `txrd2rtool wav <iso> <bank> <dir>` writes each program of a bank as a WAV, for listening checks.

Known gaps (placeholders, sound_bank.md §4):
- of the envelope in a race only the end of a note; no voice limit or priority,
- no save data: the settings start at their defaults every run,
- the banks 2,873 to 2,882 (tyres, walls and so on) aren't played yet,
- the whole movie is decoded to PCM up front (about 40 MB for the opening movie).
