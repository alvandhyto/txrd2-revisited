// Plays what a car sounds like besides its engine: the notes of game/car_sounds.hpp with their banks.
#pragma once

#include "audio/note_player.hpp"
#include "game/car_sounds.hpp"

namespace txrd2r {

class CarSoundPlayer {
public:
    static std::unique_ptr<CarSoundPlayer> load(const Vfs& vfs, CarSounds sounds, int weather, AudioOutput& out, std::string* error);

    // Once a frame, as CarSounds::frame. `port`: the level of the sound channels (sound_port).
    void frame(const RaceCar& racer, bool from_driver, int port);
    void hear(const Hearing& hearing) { notes_.hear(hearing); }
    void stop();

private:
    static constexpr std::size_t kBanks = 4;
    CarSoundPlayer(CarSounds sounds, AudioOutput& out) : sounds_(std::move(sounds)), notes_(out) {}

    CarSounds sounds_;
    std::array<std::array<std::shared_ptr<const LoadedBank>, kBanks>, 2> banks_; // from behind, from the driver's place
    bool from_driver_ = false;
    NotePlayer notes_;
};

} // namespace txrd2r
