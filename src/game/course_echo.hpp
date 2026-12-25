// Where on a course the cars' sounds echo, and how far the echo has come in (docs/specs/race_sound.md §8).
#pragma once

#include "formats/course.hpp"

#include <optional>
#include <vector>

namespace txrd2r {

class ExeImage;

struct EchoStretch {
    CoursePlace from, to; // both are in it
};

// Of a row of the course table; most have none. Read from the player's disc. (0x1CE4F0)
std::vector<EchoStretch> echo_stretches(const ExeImage& exe, int row);

// One car's. All cars share the echo itself: what one of them returns is its new level.
class CarEcho {
public:
    static constexpr int kRoom = 4;          // of the sound library's: a big studio
    static constexpr int kMostLevel = 0x3FFF; // 0x8000 would be all of it

    std::optional<int> frame(bool inside); // 0x1CE300
    std::optional<int> stop();             // 0x1CE2B0

private:
    int level_ = 0;
};

} // namespace txrd2r
