// What a tick of a race leaves to be seen of the cars, and pictures between two ticks (docs/dev/APP.md "More pictures than ticks").
// Only for drawing: the race knows nothing of it.
#pragma once

#include "render/gpu_car.hpp"
#include "render/gpu_course.hpp"

#include <array>
#include <vector>

namespace txrd2r {

struct RaceSight {
    struct Car {
        std::array<PartPlace, kCarParts> parts;
        CarLight light;
    };
    int moment = 0;                // counts the ticks that moved anything
    CourseCamera camera;
    int view = 0;                  // from one of these to another there is nothing between
    std::array<float, 3> centre{}; // of the player's car, for what it reflects
    std::vector<Car> cars;
};

// So much of the way from one tick to the next, 0 to 1. What has jumped is where it is after the jump.
RaceSight part_way(const RaceSight& from, const RaceSight& to, float share);

} // namespace txrd2r
