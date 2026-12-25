// Plays the notes of a race's sounds, which are given anew every frame (docs/specs/race_sound.md §4).
#pragma once

#include "audio/audio_out.hpp"
#include "formats/sound_bank.hpp"
#include "game/car_hearing.hpp"
#include "game/engine_sound.hpp"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace txrd2r {

class Vfs;

struct LoadedBank {
    SoundBank bank;
    std::vector<std::shared_ptr<const LoopedSound>> sounds; // by VAG

    static std::optional<LoadedBank> load(const Vfs& vfs, std::size_t header, std::size_t body, std::string* error);
};

class NotePlayer {
public:
    explicit NotePlayer(AudioOutput& out) : out_(out) {}
    ~NotePlayer() { stop(); }
    NotePlayer(const NotePlayer&) = delete;
    NotePlayer& operator=(const NotePlayer&) = delete;

    // How the notes given from now on are heard.
    void hear(const Hearing& hearing) { hearing_ = hearing; }
    // The note sounds in this frame: it starts, or goes on as it is told now. `port`: the level of the sound channels.
    void hold(const LoadedBank& bank, const SoundNote& note, int port);
    void end_frame();  // ends the notes that weren't held in this one
    // The note starts now, whether it sounds already or not, and ends with its recording.
    void strike(const LoadedBank& bank, const SoundNote& note, int port);
    void stop();

private:
    using Key = std::tuple<const LoadedBank*, u8, u8, std::size_t>; // bank, program, note, split
    struct Playing {
        int id = 0;
        int velocity = 127; // stays as it was when the note started
        float release = 0; // s
    };
    using Notes = std::map<Key, Playing>;
    void sound(const LoadedBank& bank, const SoundNote& note, int port, Notes* before, Notes& now);
    void release(Notes& notes);

    AudioOutput& out_;
    Hearing hearing_;
    Notes held_, now_, struck_;
};

} // namespace txrd2r
