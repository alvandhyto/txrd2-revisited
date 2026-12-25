// What a car sounds like besides its engine: wind, tyres, turbo, backfire, walls (docs/specs/race_sound.md §5).
#pragma once

#include "game/engine_sound.hpp"
#include "game/race_car.hpp"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class ExeImage;

struct CarNote : SoundNote {
    enum class Bank : u8 { Road, Body, BlowOff, Ground };
    Bank bank = Bank::Road;
    bool struck = false; // starts now and ends by itself; the others sound for as long as every frame has them
};

// The banks a car's sounds come from, by the view: from behind and from the driver's place.
struct SoundBankFiles {
    std::size_t header = 0, body = 0; // archive entries
};
SoundBankFiles car_sound_bank(CarNote::Bank bank, bool from_driver, int weather); // 0x1CCC90

class CarSounds {
public:
    // `player`: the car of who plays; another's is heard differently off the road.
    static std::optional<CarSounds> load(const ExeImage& exe, int weather, std::string* error, bool player = true);
    CarSounds(EngineSound::Set on_ground, int weather, bool player = true);

    // Once a frame, after RaceCar::feel_touches: the notes of this frame.
    std::vector<CarNote> frame(const RaceCar& racer, bool from_driver);
    void stop();                             // 0x1CC790: what still has a reason starts anew
    // Of the cars that touch each other only one is heard.
    void share_bangs(const CarSounds& other) { banged_ = other.banged_; }

private:
    // A tyre sound: it goes on a little after what made it, with its pitch rising. 0x1D05B0
    struct Squeal {
        bool sounds = false, was_made = false;
        u8 count = 0, fading = 0, fade_length = 0;
    };
    void breathe(const physics::Car& car);                      // 0x1D2730
    void roll(const physics::Car& car);                         // 0x1D1C60
    void cross_joints(const physics::Car& car);                 // 0x1D1600
    void slide(const physics::Car& car, bool from_driver);      // 0x1D0D40
    void bend_squeal(physics::Real slip);                       // 0x1D0090
    void squeal(Squeal& s, bool made, physics::Real loud, CarNote note);
    void hit(const RaceCar& racer);                             // 0x1CFDA0
    void blow_off(const physics::Car& car, bool from_driver);   // 0x1CEA60
    void backfire(const physics::Car& car);                     // 0x1CE6B0
    void sound(CarNote::Bank bank, int program, int volume, int bend = kMiddle, int note = 60) { add(bank, program, volume, bend, note, false); }
    void strike(CarNote::Bank bank, int program, int volume, int note = 60) { add(bank, program, volume, kMiddle, note, true); }
    void add(CarNote::Bank bank, int program, int volume, int bend, int note, bool struck);

    static constexpr int kMiddle = 8192;
    static constexpr int kGroundWait = 8;

    EngineSound::Set on_ground_;
    int slow_bend_, fast_bend_;             // of the wind
    bool player_;
    bool from_driver_ = false;
    std::vector<CarNote> notes_;            // of this frame

    bool turbo_ = false;
    int turbo_wait_ = 0, turbo_bend_ = 0;
    physics::Real last_boost_;
    bool ground_ = false;
    int ground_wait_ = kGroundWait;
    physics::Real ground_level_;
    std::array<bool, 2> on_joint_{};        // by axle
    std::array<Squeal, 3> squeal_;
    int squeal_frames_ = 0, squeal_bend_ = 0, squeal_volume_ = 0;
    bool scrape_ = false;
    int scrape_volume_ = 0, scrape_end_ = 0, hit_wait_ = 0;
    std::shared_ptr<bool> banged_ = std::make_shared<bool>(false); // the other car's turn to keep still
    int blow_off_wait_ = 0;
};

} // namespace txrd2r
