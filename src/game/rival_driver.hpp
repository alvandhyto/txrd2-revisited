// How a rival drives (docs/specs/rival_driver.md).
#pragma once

#include "formats/rival_course.hpp"
#include "game/race_car.hpp"

namespace txrd2r {

// What a race tells its rivals, besides where it goes.
struct RivalRace {
    int course = 0;         // row of the course table
    int direction = 1;      // 1 A, 0 B
    bool night = false;
    int cars = 1;
    int kind = 0;           // the race row's +0xED0
    physics::Real pace = 1.0f; // +0xEFC: how fast the rival goes for its car; under 1 slower
    bool even = false;      // +0xF38: no extra torque and grip for catching up
};

class RivalDriver {
public:
    enum Trait : u32 { // what sets one rival apart from another; the race row's +0xEF4
        kLaunchBurst = 0x2, kLaunchHold = 0x4, // before the start
        kNeverDrifts = 0x8, kDriftsClose = 0x20,
        // For a second after being flashed at
        kSpeedsUpWhenFlashed = 0x40, kFleesWhenFlashed = 0x80, kLiftsWhenFlashed = 0x100, kSlowsWhenFlashed = 0x200,
        kWeavesWhenFlashed = 0x4000,
        // With a car just ahead
        kFlashesThrice = 0x400, kFlashes = 0x800, kStumbles = 0x1000, kPushes = 0x2000,
        kWeaves = 0x8000, kBlocks = 0x10000, kHidesInTheDark = 0x20000,
    };

    // `course` may be null: then it only follows the road. `rival` is the rival's number.
    RivalDriver(const RaceLine& line, const RivalCourse* course, const RivalRace& race, u32 traits = 0, int rival = 0);

    // Once a frame, before the step of its car. `other` is the other car of a race of two. Sets how much help the car's
    // engine and tyres get.
    DrivingControls before_start(const RaceCar& me);                 // 0x1C4EE0
    DrivingControls drive(RaceCar& me, const RaceCar* other);        // 0x1C42E0
    DrivingControls after_goal(const RaceCar& me) const;             // 0x1C3CD0

private:
    using Real = physics::Real;
    using Vec3 = physics::Vec3;

    enum Lane : u8 { kOff, kReturning, kOn }; // +0xA8: how it stands to its line; off it only until the first section ends
    enum Flag : u32 { // +0x10
        kRevving = 0x1, kStuckOnCar = 0x2, kStuckAtA = 0x4, kStuckAtB = 0x8, kStuck = 0xE, kFellBack = 0x10,
        kPassing = 0x40, kWeavingToB = 0x100, kDriftA = 0x200, kDriftB = 0x400, kFarBack = 0x800,
        kHasTouched = 0x1000, kDriftDone = 0x2000,
    };
    enum class Where : u8 { Behind, Ahead, CloseBehind, CloseAhead, None }; // the rival, seen from the other car

    struct Sight { // the other car, 0x1C70B0
        Where where = Where::None;
        Real gap;              // metres the rival is ahead
        const CarPlace* place = nullptr;
        bool flashes = false;  // it flashes its lamps at the rival
        bool in_front = false; // it is straight ahead of the rival
    };
    struct Now { // what the frame works from, 0x1C5350
        Real dodge;            // +0x00
        Real front_slip;       // +0x04
        Real share, half_share; // +0x2C of a segment, +0x30 of a pair of segments, both the way of the race
        Real speed;            // +0x34: how much of the file's speeds the car can hold
        Real aimed;            // +0x3C, km/h
        bool brakes_early = false; // +0x58: the next section isn't close yet
        bool drifts = false;   // +0x5C
        Real pace = 1.0f;      // +0x60
    };

    Real throttle_for_nothing(const RaceCar& me) const; // the throttle that neither pulls nor brakes
    int find_section(int section, int number) const;               // 0x1C8330
    Vec3 line_point(int number) const;
    Sight look_at(const RaceCar& me, const RaceCar& other) const;
    Now judge(const RaceCar& me, const Sight& sight) const;
    Real speed_factor(const RaceCar& me, Real hold) const;         // 0x1C5F10
    bool wants_to_drift(const Sight& sight) const;                 // 0x1C9180
    Vec3 aim_ahead(const RaceCar& me, const Now& now) const;       // 0x1C7850
    Vec3 aim_on_line(const RaceCar& me, const Now& now) const;     // 0x1C74E0
    int pass(Vec3& aim, const CarPlace& me, const Sight& sight);   // 0x1C60A0
    Real dodge_walls(const RaceCar& me) const;                     // 0x1C83D0
    int wall_ahead(const Vec3& from, const Vec3& to, int first, int last, Vec3& meets) const; // 0x1C8810
    Real mean_speed(int number) const;
    Real pedals(DrivingControls& c, const RaceCar& me, const Now& now);          // 0x1C0CA0
    void drift(DrivingControls& c, const RaceCar& me, const Now& now);           // 0x1C03A0
    void pull_side_brake(DrivingControls& c, const RaceCar& me) const;           // 0x1C0750
    void behave(DrivingControls& c, RaceCar& me, const Sight& sight, Real pace, bool straight); // 0x1C15D0
    void weave(DrivingControls& c, const CarPlace& place);
    bool get_free(DrivingControls& c, const RaceCar& me);          // 0x1C3990
    void race(DrivingControls& c, RaceCar& me, const RaceCar* other); // 0x1C1DE0
    void mind_the_course(DrivingControls& c, const RaceCar& me) const; // 0x1C59F0 and the end of 0x1C1DE0
    void keep_off_edges(DrivingControls& c, const CarPlace& place) const;
    const RivalSection& section() const { return course_->sections[static_cast<std::size_t>(section_)]; }
    int kind() const { return section().kind_seen(line_->down()); }
    bool has(Trait t) const { return (traits_ & t) != 0; }

    const RaceLine* line_;
    const RivalCourse* course_;
    RivalRace race_;
    u32 traits_;

    int section_ = 0, other_section_ = 0;  // +0x04, +0x08
    u32 flags_ = 0;
    DrivingControls last_;                 // +0x20
    Vec3 aim_;                             // +0x40
    bool aimed_ = false;                   // +0x4C
    int stuck_ = 0, freeing_ = 0;          // +0x60, +0x64
    int stumble_ = 0;                      // +0x68, frames
    int pass_hold_ = 0;                    // +0x6C, frames
    int on_a_ = 0, on_b_ = 0;              // +0x70, +0x74: frames it has passed on that side without room
    int clear_ = 0;                        // +0x78, frames
    int flashed_ = 0, flashes_ = 0, flash_wait_ = 0; // +0x84, +0x88, +0x8C
    Real dodge_, gain_ = 1.0f;             // +0x90, +0x94
    int waited_ = 0;                       // +0xA4
    u8 lane_ = kOff;
    int side_ = 0;                         // +0xB0: 0 nothing, 2 at edge a, 3 at edge b
};

} // namespace txrd2r
