// The rules of a race: times, points, the spirit gauges, what a wall costs, and who has won (docs/specs/race_rules.md).
#pragma once

#include "formats/post_course.hpp"
#include "game/race_car.hpp"

#include <array>
#include <optional>
#include <vector>

namespace txrd2r {

// Times are in thousandths of a second. The game packs them into a word of minutes, seconds and thousandths; the longest is
// 99'59"999.
int time_of_frames(int frames); // 0x315160

// All the points the bends of a kind 6 race ask for together, by the race's table.
int bend_points_asked(int table);

struct RaceRules { // the row of a race
    enum Sort : u8 { Alone = 0, Conquest = 1, Alone2 = 2, Alone3 = 3, TwoPlayers = 4 }; // names inferred; +0xED1
    int sort = Alone;
    int kind = 0;           // +0xED0; race_rules.md §2
    int terms = 0;          // +0xEE4: 1 a limit is only shown, 0 and 4 none, 2 and 3 it counts; 1 and 2 count walls hit
    int time_limit = 0;     // +0xED4
    int score_wanted = 0;   // +0xED8
    int section_table = 0;  // +0xF88: row of the points each bend asks for, kind 6
    bool early_end = false; // +0xF00: a race that is as good as won ends
    int life = 12000;       // the first car's spirit
    int start_gate = 0;     // +0x08: which of the gates it starts from
    std::vector<CourseGate> goals;     // of the course in this direction
    std::vector<CourseCorner> corners; // of the course
    std::vector<std::array<float, 3>> posts; // for kinds 7 and 8
    PostRun post_run;
};

inline constexpr int kFullSpirit = 12000;
// What a driver goes into the next race with. (0x1B4A10)
inline int rested(int life) { return life + 4000 < kFullSpirit ? life + 4000 : kFullSpirit; }

struct RaceTally { // of one car; the game's records of 0xA0 (P) and 0x90 bytes (C)
    int time = 0, frames = 0;                 // P +0x00, +0x04
    std::vector<int> times;                   // P +0x08: from gate to gate
    int penalty_time = 0, penalties = 0;      // P +0x34, +0x38: walls hit
    int time_limit = 0;                       // P +0x3C
    int life = kFullSpirit;                   // P +0x40
    int score = 0, section_score = 0;         // P +0x44, +0x48
    std::vector<int> scores;                  // P +0x4C: from gate to gate
    bool in_section = false, spoilt = false;  // P +0x78; +0x7C: the last drift was cut short
    int section = 0, sections_left = 0;       // P +0x80, +0x84: the bend that comes, −1 for none
    int streak = 0;                           // P +0x88: good bends in a row
    int score_wanted = 0, section_wanted = 0; // P +0x8C, +0x90
    int next_post = 0;                        // P +0x94

    int wall_wait = 0;                        // C +0x00, frames until a hit is judged
    physics::Real wall_blow;                  // C +0x04
    physics::Real wall_mark;                  // C +0x08
    int table = 0, table_at = 0, table_section = 0; // C +0x0C, +0x10, +0x14
    physics::Real wall_loss = 1.0f, touch_loss = 1.0f; // C +0x24, +0x28
    physics::Vec3 last_place;                 // C +0x48
    physics::Vec3 place;                      // C +0x50
    PostGate last_gate;                       // P +0x98
    int shown_gate = -1;                      // the number of that one; -1: none yet
    physics::Real mean_section;               // C +0x58
    int sections = 0;                         // C +0x5C
    physics::Real mean_kmh;                   // C +0x60
    int seconds = 0;                          // C +0x64
    physics::Real top_kmh;                    // C +0x68
    int raced = 0;                            // C +0x6C
    int best_section = 0, bettered = 0;       // C +0x70, +0x74
    bool fast_hit = false;                    // C +0x78: a wall at 230 km/h or more
    physics::Real km;                         // C +0x7C
    bool finished = false;                    // C +0x80
};

struct RaceResult {
    enum Reason : u8 { Goal = 1, Beaten = 2, Runaway = 6 }; // others come from outside the rules
    int reason = Goal;
    int winner = 1; // 1, 2, 3 neither. A lone driver that fails loses to car 2
};

class RaceReferee {
public:
    static constexpr int kCountdown = 210, kAfterwards = 90; // frames before the start and after the end

    // `cars` have to outlive this.
    RaceReferee(RaceRules rules, const RaceLine& line, std::vector<const RaceCar*> cars);

    // A frame of the race after the cars' contacts; the result once there is one. (0x1B24D0)
    std::optional<RaceResult> judge();
    // Brings the times to the thousandth. (0x1B4350)
    void settle(const RaceResult& result);

    const RaceTally& tally(std::size_t car) const { return tallies_[car]; }

    // What changes from frame to frame; for a race that goes back in time (dev/ONLINE.md).
    struct State {
        std::vector<RaceTally> tallies;
        physics::Real gap;
    };
    State state() const { return {tallies_, gap_}; }
    void restore(const State& s) { tallies_ = s.tallies, gap_ = s.gap; }
    physics::Real gap() const { return gap_; } // m, the first car before the second

private:
    enum Rule : u32 { // of a car; P +0x9C
        kTime = 0x1, kTimeLimit = 0x2, kGateTimes = 0x4, kShowLimit = 0x8, kGoal = 0x10, kPosts = 0x40, kDamage = 0x80,
        kBends = 0x100, kBendsWanted = 0x200, kScoreWanted = 0x400, kGateScores = 0x800, kDrift = 0x1000, kShowScore = 0x2000,
        kBestSection = 0x4000, kFigures = 0x8000, kWallTime = 0x10000, kWallCount = 0x20000, kWallMark = 0x40000
    };
    enum Between : u32 { kSpirit = 0x2, kGap = 0x4, kScores = 0x8, kEarly = 0x10 }; // the race's own; at 0x4CC000

    void choose_rules();
    void set_up_bends(RaceTally& t) const;
    bool reached(const RaceCar& car, CoursePlace gate) const;
    bool between_bend(const RaceCar& car, const CourseCorner& bend) const;
    void count(RaceTally& t, const RaceCar& car, u32 rules);
    void meet_gate(RaceTally& t, const RaceCar& car) const;        // 0x1B8B50
    void meet_gate_score(RaceTally& t, const RaceCar& car) const;  // 0x1B81A0
    void drift_bend(RaceTally& t, const RaceCar& car) const;       // 0x1B8450
    void end_bend(RaceTally& t) const;                             // 0x1B7E20
    void judge_wall(RaceTally& t, u32 rules) const;                // 0x1B7A80
    int time_at(int time, const RaceCar& car, CoursePlace gate) const; // 0x1B7700
    int time_at_posts(const RaceTally& t) const;                   // 0x1B7480
    std::optional<RaceResult> as_good_as_won() const;
    std::optional<RaceResult> spirits();                           // 0x1B6FC0
    std::optional<RaceResult> distance();
    std::optional<RaceResult> scores();                            // 0x1B6E80
    std::optional<RaceResult> goal(RaceTally& t, const RaceCar& car, u32 rules) const; // 0x1B8F20
    std::optional<RaceResult> own_end(RaceTally& t, const RaceCar& car, u32 rules) const;
    bool posts(RaceTally& t, const RaceCar& car) const;            // 0x1B7FD0
    int step() const { return line_->step(); }

    RaceRules rules_;
    const RaceLine* line_;
    std::vector<const RaceCar*> cars_;
    std::vector<RaceTally> tallies_;
    std::array<u32, 2> own_{};
    u32 between_ = 0;
    physics::Real weight_ = 1.0f;  // C +0x20 of the first car
    physics::Real gap_, ahead_, behind_; // M +0x840, +0x844
};

// Points of a frame of drifting. (0x1B71C0)
int drift_points(const physics::Car& car);

} // namespace txrd2r
