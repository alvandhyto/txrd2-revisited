// Several cars on one course, and a frame of theirs against each other (docs/specs/car_contact.md).
#pragma once

#include "game/course_walls.hpp"

#include <utility>
#include <vector>

namespace txrd2r {

class CourseCars {
public:
    CourseCars() = default;
    CourseCars(const CourseCars&) = delete; // the cars hold on to `touch_room_`
    CourseCars& operator=(const CourseCars&) = delete;

    void add(CourseCar& car); // in the order of the race's list; it has to outlive this
    void frame()              // of the game; a race looks at its cars between the two
    {
        step();
        contacts();
    }
    void step();
    void contacts();          // cars against cars (0x159080), then walls
    void pass_through(bool on) { through_ = on; } // the cars don't touch each other

    // What it remembers from frame to frame, apart from the cars themselves; for a race that goes back in time (dev/ONLINE.md).
    struct State {
        physics::Real clock;
        std::vector<std::pair<physics::Real, int>> pairs; // `next` and `side`
    };
    State state() const;
    void restore(const State& s);

private:
    struct Pair {
        CourseCar *a, *b;
        physics::Real next;   // the clock when they could meet at the earliest
        int side = 0;         // what kept them apart last time
    };

    void against_cars();
    bool due(Pair& pair) const;

    std::vector<CourseCar*> cars_;
    std::vector<Pair> pairs_;
    physics::Real clock_;     // seconds, 0 to 3600
    int touch_room_ = 0;      // filled up at the start of every frame's contacts
    bool through_ = false;
};

} // namespace txrd2r
