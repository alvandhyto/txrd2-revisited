// Which organised races stand on a course today, what the player has won there, and whether a car may take part
// (docs/formats/race_table.md §2, docs/specs/race_rewards.md §9).
#pragma once

#include "formats/race_table.hpp"
#include "save/save_state.hpp"

#include <vector>

namespace txrd2r {

struct CarSpec;

class RaceCalendar {
public:
    RaceCalendar(const SaveState& save, const RaceTables& tables) : s_(save), tables_(tables) {}

    bool held(int rank, int index) const; // 0x232690
    std::vector<int> held_on(int course, int rank) const;
    bool won(int rank, int index) const;  // 0x2329A0
    bool trial_won(int kind, int course, int index) const; // 0x232900, 0x232950
    int points() const; // of won races, all told
    // The first of a rank's races on a course, −1 for none: its pictures are counted from it. (0x252C90)
    int first_on(int course, int rank) const;

private:
    bool bit(u32 at, int n) const { return (s_.word(at + 4u * static_cast<u32>(n >> 5)) >> (n & 31) & 1u) != 0; }

    const SaveState& s_;
    const RaceTables& tables_;
};

// 0x2325D0, for a 216-byte record of that car.
bool car_may_enter(const RaceEntry& race, const CarSpec& car, const std::vector<u8>& record);

// The level, 0 to 4, of a course's trials. (0x254AC0)
int trial_level(int course);

// What a race tells of the weather and of the course. The save knows four kinds of weather, a course six. (0x254240)
int race_weather(int save_weather, int course);

} // namespace txrd2r
