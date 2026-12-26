// From the pad and the keyboard to a car's steering and pedals (docs/specs/driving_controls.md).
#pragma once

#include <array>

#include "base/ee_float.hpp"
#include "game/system_config.hpp"
#include "input/pad.hpp"

namespace txrd2r {

namespace physics {
class Car;
}

// What one player asks of the car this frame; the game's own 0x14-byte record.
struct DrivingControls {
    enum Bit : u16 { // +0x10
        kShiftUp = 0x1, kShiftDown = 0x2, kThrottle = 0x4, kBrake = 0x8, kSteerLeft = 0x10, kSteerRight = 0x20,
        kViewChange = 0x40, kBackView = 0x80, kPassing = 0x100, kBack = 0x200, kHazards = 0x400, kPause = 0x1000, kClutch = 0x2000,
        kLight = 0x4000, kSideBrake = 0x8000,
    }; // kHazards is ours: the game has the bit, but nothing sets it (race_place.md §4)
    ee::Real throttle, brake, steer, side_brake; // +0x00 … +0x0C; steer −1 (left) to 1, the others 0 to 1
    u16 buttons = 0;
    bool direct = false; // +0x12, 2 in the game: the steering is the wheels' own, as a rival's is, not a pad's

    bool has(Bit b) const { return (buttons & b) != 0; }
    // As the game stores a frame for its replays, one byte a value. Every frame goes through this, recorded or not, so
    // the car never gets anything finer. 0x1BBE20, 0x1BE200
    std::array<u8, 6> pack() const; // `direct` is left out
    static DrivingControls unpack(const std::array<u8, 6>& frame);
};

// One player's controls while driving.
class DrivingInput {
public:
    // Once a frame, before the car's step. `car` is the player's: it brakes by itself after standing for a second.
    DrivingControls frame(const PadState& pad, const PlayerControls& settings, const physics::Car& car); // 0x1BBE20

private:
    // The mean of the last so many frames. 0x22A4C0
    template <int N> struct Smoother {
        std::array<ee::Real, N> last{};
        ee::Real next(ee::Real value);
    };
    Smoother<15> throttle_;
    Smoother<4> brake_;
    std::array<u32, 4> held_{};  // the logical buttons down in the last four frames
    u32 steady_ = 0;             // down in all of them
    u32 keys_ = 0;               // the keyboard's part of the last frame
    int still_ = 60;             // frames
    // The brake key's second tap (ours, driving_controls.md §6).
    bool brakes_or_reverses(bool down, const physics::Car& car); // true: it reverses
    bool brake_key_ = false, asks_back_ = false;
    int since_tap_ = 1000;       // frames
};

// 0x1713B0: gives the car the frame's controls. Its step comes next.
void drive(physics::Car& car, const DrivingControls& controls);

} // namespace txrd2r
