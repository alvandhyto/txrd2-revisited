// Plays a car's engine: its notes (game/engine_sound.hpp) with the two sound banks of its engine.
#pragma once

#include "audio/note_player.hpp"

namespace txrd2r {

class EnginePlayer {
public:
    static std::unique_ptr<EnginePlayer> load(const Vfs& vfs, EngineSound sound, AudioOutput& out, std::string* error);

    // Once a frame, as EngineVoice::frame. `port`: the level of the sound channels (sound_port).
    void frame(float rpm, float limit_rpm, float pedal, bool from_driver, int port);
    void hear(const Hearing& hearing) { notes_.hear(hearing); }
    void stop() { notes_.stop(); }

private:
    EnginePlayer(EngineSound sound, AudioOutput& out) : voice_(std::move(sound)), notes_(out) {}

    EngineVoice voice_;
    LoadedBank behind_, driver_;
    bool from_driver_ = false;
    NotePlayer notes_;
};

} // namespace txrd2r
