// The flames at a car's muffler tips when it backfires (docs/specs/race_effects.md).
#pragma once

#include "render/car_scene.hpp"

#include <array>

namespace txrd2r {

class CarFlames {
public:
    explicit CarFlames(u32 seed = 1) : seed_(seed) {}

    // Once a frame, after the car has moved; the two values are physics::Car's gauge_paid and gauge_gain. (0x373640)
    void frame(bool backfires, float gain);
    // What to draw now, for place_flames().
    FlameSquares squares() const;
    // How strong each of the two pictures is; both 0 when nothing burns.
    void light(LampLevels& levels) const;

private:
    struct Particle {
        std::array<float, 3> moved{}, step{}; // from the tip, in the car's axes, m; a frame's part of it
        float turn = 0;                       // radians
    };
    float share(); // 0 to 1, by chance

    u32 seed_;
    int age_ = -1; // frames; −1 before the first
    float strength_ = 0;
    std::array<std::array<Particle, kMufflerTips>, kFlameLayers> particles_{};
};

} // namespace txrd2r
