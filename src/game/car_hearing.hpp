// How a car is heard from where the camera is: how loud, from which side, how much higher or lower
// (docs/specs/race_sound.md §6). In plain floats: nothing of it goes back into the race.
#pragma once

#include <array>

namespace txrd2r {

struct SoundNote;

// What a car's place does to each of its notes.
struct Hearing {
    int volume = 127; // 0 … 127
    int pan = 0;      // −64 … 63, above 0 to the right
    int bend = 0;     // −8,192 … 8,191

    int loud(int v) const;          // `v`, 0 … 127, as loud as it is heard
    SoundNote of(SoundNote note) const;
};

struct Listener {
    using Vec3 = std::array<float, 3>;
    Vec3 eye{}, forward{0, 0, 1}, up{0, 1, 0}; // the axes have length 1
    Vec3 eye_before{};                         // a frame ago
};

// 0x1CC590, of a car at `place` that goes at `velocity` m/s.
Hearing hear_car(const Listener& from, const Listener::Vec3& place, const Listener::Vec3& velocity);

} // namespace txrd2r
