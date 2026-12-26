// How the controller shakes in a race (docs/specs/driving_controls.md §7).
#pragma once

#include "game/race_car.hpp"

#include <array>

namespace txrd2r {

// What the car does to the large motor at present, 0 to 255. The small one is never used. (0x1BB720)
// `ground`: the kind under each wheel (docs/specs/course_ground.md §3).
u8 shaking_of(const RaceCar& racer, const std::array<int, 4>& ground);

// Looks at the car every other frame and passes on what it saw the time before.
class PadShaking {
public:
    u8 frame(const RaceCar& racer, const std::array<int, 4>& ground)
    {
        if (odd_ = !odd_; odd_) {
            given_ = seen_;
            seen_ = shaking_of(racer, ground);
        }
        return given_;
    }

private:
    bool odd_ = false;
    u8 seen_ = 0, given_ = 0;
};

} // namespace txrd2r
