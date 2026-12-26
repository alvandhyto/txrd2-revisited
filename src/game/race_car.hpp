// A car in a race as its driver and the rules see it: where it stands along the course and how it points
// (docs/specs/race_place.md).
#pragma once

#include "game/course_walls.hpp"
#include "game/driving_controls.hpp"

#include <array>
#include <vector>

namespace txrd2r {

// Everything a frame says about where the car stands; the game's block at car +0x17B0. Angles are in degrees.
struct CarPlace {
    std::array<physics::Vec3, 4> corner; // +0x00: of the car's box at the height of its origin: front, rear on one side, then on the other
    physics::Vec3 front, rear;           // +0x40, +0x50: the middle of its ends
    physics::Vec3 origin, moved;         // +0x60, +0x70: and how far it came since the last frame
    physics::Vec3 going, pointing;       // +0x80: the way it slides along the ground, +0x90: and the way it points
    physics::Vec3 road;                  // +0xA0: the way of the race here
    physics::Real reach;                 // +0xC0: how far the front wheels turn
    physics::Real off_road;              // +0xC4: between its speed and `road`
    physics::Real going_angle, pointing_angle; // +0xC8, +0xCC: about the upright axis
    physics::Real turning, last_turning; // +0xD0, +0xD4: degrees a frame
    physics::Real drift, drift_angle;    // +0xD8 radians, +0xDC
    physics::Real width;                 // +0xE0: of the road, m
    physics::Real across, from_edge;     // +0xE4: 0 at edge a, 1 at edge b; +0xE8 the same in metres
    physics::Real centre, centre_from_edge; // +0xEC, +0xF0: where the driving line is
    physics::Real along;                 // +0xF4: metres past the segment
    physics::Real gone, last_gone;       // +0xF8, +0xFC: metres since the start gate, 0 before it
    physics::Real kmh, last_kmh;         // +0x100, +0x104
    int number = 0, last_number = 0;     // +0x110, +0x114: the segment, counted through all areas
    physics::Real share, last_share;     // +0x118, +0x11C: how far to the next one, up the line
};

struct RaceCar {
    physics::Car* car = nullptr;
    CourseCar* on = nullptr;
    int layout = 1;            // the car database's: 0 FF, 1 FR, 2 MR, 3 RR, 4 4WD
    bool sure_footed = false;  // bit 1 of its record's +0x6A0
    CarPlace place;
    // The game's flags +0x18F0 (bits 0, 2 and 5) and +0x18F1 (bits 0 to 2).
    bool lamps = false, passing = false, wrong_way = false;
    bool touched_car = false, touched_wall = false, landed = false;
    int air_frames = 0;        // +0x18D0: how long the car had been in the air when it last landed
    physics::Real wall_blow;   // +0x18D4: of the last wall or post it touched, N s

    // What is lit, +0x18F2.
    static constexpr u8 kHeadLit = 0x1, kHighLit = 0x2, kSideLit = 0x4, kTailLit = 0x8, kBrakeLit = 0x10, kReverseLit = 0x20, kWinkersLit = 0xC0;
    u8 lit = 0;
    bool hazards = false;      // the port's own: both winkers blink, whatever the other lamps do
    physics::Real raised;      // +0x1904: the headlamps, 1 when they are up; every car's take the time of pop-up ones

    void light_up(bool night, int weather);     // at the start of a race
    void obey(const DrivingControls& controls, bool night, int weather); // the lamps, after the step (0x13E430)
    void feel_touches();                        // after the contacts of a frame (0x32AAB0)

private:
    friend class RaceLine;
    int passing_ = 0;     // +0x1900: frames left, while above 0
    int blink_ = 0;       // frames since the hazards went on
    int in_air_ = 0;      // +0x18D8, frames so far
    int turning_back_ = 0; // +0x18DC, frames that speak for a change of `wrong_way`
};

// The way from a start to a goal.
class RaceLine {
public:
    RaceLine(const CourseLine& line, const StartOrder& order, CoursePlace start, CoursePlace goal);

    const CourseLine& line() const { return *line_; }
    bool down() const { return down_; }           // against the way the segments count
    int step() const { return down_ ? -1 : 1; }
    CoursePlace start_gate() const { return start_gate_; }
    CoursePlace goal_gate() const { return goal_gate_; }
    physics::Real length() const { return length_; } // of the race, m

    void put(RaceCar& car) const;    // a car that has just been put on the course (0x173620)
    void follow(RaceCar& car) const; // after every step of the car, before contacts (0x171E40)

    // How far `at` is from the line across the road at segment `p` to the one at the next, 0 to 1. (0x192CD0)
    physics::Real share(CoursePlace p, const physics::Vec3& at) const;
    // From centre to centre, m. (0x194CC0)
    physics::Real between(CoursePlace a, CoursePlace b) const;

private:
    physics::Real gone(CoursePlace p, physics::Real share) const;

    const CourseLine* line_;
    bool down_, one_way_;     // the lots have no wrong way
    CoursePlace start_gate_, goal_gate_;
    CoursePlace start_;
    physics::Real length_;
    std::vector<physics::Real> table_; // from the start to every eighth segment
};

physics::Real within_half_turn(physics::Real degrees);                              // 0x141240
physics::Real angle_between(const physics::Vec3& a, const physics::Vec3& b);        // degrees, 0x1412D0

} // namespace txrd2r
