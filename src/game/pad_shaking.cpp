#include "game/pad_shaking.hpp"

#include <algorithm>
#include <cmath>

namespace txrd2r {

namespace {

constexpr float kMost = 255;
constexpr float kGroundMost = 178.5f, kGroundLeast = 8;

// How rough a kind of ground is; 0 for smooth ones.
float roughness(int surface)
{
    switch (surface) {
    case 3:
    case 7: return 0.7f;
    case 4: return 1.5f;
    case 8: return 0.6f;
    default: return 0;
    }
}

} // namespace

u8 shaking_of(const RaceCar& racer, const std::array<int, 4>& ground)
{
    // The first of these that applies counts, however weak it is.
    if (racer.landed) return racer.air_frames < 20 ? 127 : 255;
    const physics::Car& car = *racer.car;
    if (racer.touched_car || racer.touched_wall) {
        float blow = 0; // of the first that the car touched
        for (const physics::Touch& t : car.touches)
            if (t.blow.v > 0) blow = t.blow.v;
        return static_cast<u8>(std::min(0.4f * blow, kMost));
    }
    float rough = 0; // of the last wheel that stands on something rough
    bool grounded = false;
    for (std::size_t i = 0; i < car.wheel.size(); ++i) {
        if (const float r = roughness(ground[i]); r > 0) rough = r;
        grounded = grounded || car.wheel[i].grounded;
    }
    if (rough == 0 || !grounded) return 0;
    const float speed = 3.6f * car.speed.v;
    float shaking = rough * kGroundMost * std::min(speed, 100.0f) / 100;
    if (speed > 100) shaking *= 1 - 0.4f * (std::min(speed, 120.0f) - 100) / 20;
    if (static_cast<int>(shaking) % 2 != 0 || shaking <= kGroundLeast) return 0; // so it comes and goes as the speed changes
    return static_cast<u8>(std::min(shaking, kGroundMost));
}

} // namespace txrd2r
