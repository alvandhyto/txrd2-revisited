// The organised races of the Conquest, the sponsors, and what the game knows of its drivers (docs/formats/race_table.md).
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class Vfs;

struct RaceEntry { // entry 3102
    struct Condition {            // what the car has to be; race_table.md §2.2
        int type = 0, value = 0;
    };
    bool always = false;          // +0x00: held on every day
    u32 days = 0;                 // +0x04: else on these days and in this weather
    int level = 0;                // +0x08: the player's, to take part
    bool both = false;            // +0x0C: both conditions have to hold, not just one
    std::array<Condition, 2> conditions{}; // +0x10
    int course = 0;               // +0x14: the game's number
    int start_gate = 0, goal_gate = 0; // +0x18, +0x1A: the way round too, clockwise (1) when the start is the lower
    int rival = -1;               // +0x1C: of kinds 3 and 4, −1 for none
    int kind = 0;                 // +0x1E: a kind of race_rules.md §2
    int frames = 0;               // +0x20: the time limit of kind 1
    std::array<int, 5> goals{};   // +0x24: for places 1 to 5, frames or points
    std::array<int, 5> prizes{};  // +0x38, thousands of CP
    int points = 0;               // +0x4C
    int reward = 0;               // +0x50: a sticker, part or car
    int reward_kind = 0;          // +0x52: 0 none, 1 sticker, 2 part, 3 car
    int rank = 0;                 // +0x54: 0, 1 or 2
};

inline int race_direction(const RaceEntry& r) { return r.start_gate < r.goal_gate ? 1 : 0; }

struct TrialEntry { // entries 3103 and 3104: five levels of ten
    int frames = 0;
    std::array<int, 5> goals{};
    std::array<int, 5> prizes{};
    int points = 0;
};

struct Sponsor { // entry 3126
    int funds = 0;            // +0x04: thousands of CP, all of it every 15 days while the contract lasts (progress.md §4a)
    std::array<int, 6> pay{}; // +0x08, by the kind of place on the car
    int car = -1;             // +0x20: driven in their test, of the 40 ready-made cars from row 357
    int driver = -1;          // +0x22: who waits with the test, of the 40 rows from 397
    int sticker = -1;         // +0x24
};

struct DriverEntry { // entry 3101: the first 76 bytes of a ready-made car's row, and the last ones
    int stake = 0;     // +0x00: the first thing won from this driver, by `stake_kind`
    int money = 0;     // +0x04: what is won after that
    int sticker = -1;  // +0x08
    int stake_kind = 0; // +0x0C: 1 part, 2 and 3 car, 4 and 5 money
    float pace = 1;     // +0x10: how fast it goes for its car in the dry
    float wet_pace = 1; // +0x14: and otherwise
    int limit = 0;        // +0x18: frames; of race_rules.md §2's kind 6 the row of the points asked for
    int easy_limit = 0;   // +0x1C: the same after a race lost to this driver
    int score = 0;        // +0x20: the points asked for; of kind 7 the way through the posts, from 1
    int easy_score = 0;   // +0x24
    int start_gate = 0, goal_gate = 0; // +0x2C, +0x2E
    int race_kind = 0;    // +0x30: a kind of race_rules.md §2
    u32 days = 0;      // +0x34: when they are about, a bit each: weekdays, weeks, months, weathers, day and night
    u32 ways = 0;      // +0x38: how they come to a parking area, a bit each
    int standing = 0;  // +0x3C: what the player's must be
    std::array<int, 5> for_cars{-1, -1, -1, -1, -1}; // +0x3E: the cars they come for, none for any
    int course = 0;    // +0x48
    int team = -1;     // +0x174
    int group = -1;    // +0x178: of the event list's
    int portrait = 0;  // +0x17C
    int kind = 0;      // +0x17D
    u32 traits = 0;    // +0x180: its habits (specs/rival_driver.md §7)
};

inline int race_direction(const DriverEntry& d) { return (d.days >> 29 & 1u) != 0 ? 1 : 0; }

struct RaceTables {
    static constexpr int kRankTwo = 33, kRankThree = 63, kRaces = 73; // rows 0-32, 33-62, 63-72
    static constexpr int kTrialLevels = 5, kTrials = 10;
    static constexpr int kDrivers = 357; // those who race for the player's money

    std::vector<RaceEntry> races;
    std::vector<TrialEntry> gymkhanas;   // kind 7
    std::vector<TrialEntry> drift_trials; // kind 8
    std::vector<Sponsor> sponsors;
    std::vector<DriverEntry> drivers;

    static std::optional<RaceTables> load(const Vfs& vfs, std::string* error);
    // Entries 3102, 3103, 3104, 3126 and 3101 as they are on the disc.
    static std::optional<RaceTables> decode(ByteSpan races, ByteSpan gymkhanas, ByteSpan drift_trials, ByteSpan sponsors,
                                            ByteSpan drivers, std::string* error);

    static int races_of(int rank); // how many a rank has
    // The race `index` of a rank. Null if there is none. (0x320B10)
    const RaceEntry* race(int rank, int index) const;
    const TrialEntry* trial(int kind, int level, int index) const; // 0x320AD0, 0x320AA0
    // The driver who leads a team, −1 for none. (0x32D930)
    int leader(int team) const;
};

} // namespace txrd2r
