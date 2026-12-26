// RECORD CHALLENGE: what its menu has chosen, and the run made of it (docs/specs/record_challenge.md).
#pragma once

#include "base/bytes.hpp"

#include <vector>

namespace txrd2r {

struct RaceSession;
struct RecordTables;
class RecordBook;

struct RecordChoice {
    enum Attack : u8 { Time = 0, Points = 1, Gymkhana = 2 };       // by the menu's icons
    enum Category : u8 { NormalCar = 0, PlayersCar = 1, CustomCar = 2 };
    enum Ghost : u8 { LoadGhost = 0, PriorRun = 1, NoGhost = 2 };
    static constexpr int kCourses = 19, kLevels = 10, kSkies = 6, kLongCourses = 11;

    int attack = Time;
    int course = 0;          // a course's number (course.md §1.1); of Gymkhana it is the park
    int way = 0;             // 0 down, 1 up; of Gymkhana the level from 0
    int weather = 0;         // fine, cloudy, rain, storm; of Gymkhana one of six skies
    bool night = false;
    bool for_points = false; // of Gymkhana: its points instead of its time
    int ghost = NoGhost;
    int category = NormalCar;
    std::vector<u8> car;     // the record of the chosen car; empty for none
    bool shift_assist = true;

    // Another attack: its first course, and no car. (0x2C6BE0)
    void start(int of, bool assist);
    int kind() const;         // of race
    int race_course() const;  // `course`, or the park
    int race_weather() const; // the race's weather number
    bool by_time() const { return kind() == 2 || kind() == 7; }
};

// The race of a choice that has a car. `time_limit`: of Gymkhana's points. (0x2CE040)
RaceSession record_run(const RecordChoice& choice, const RecordTables& tables, const RecordBook& book, int time_limit);

} // namespace txrd2r
