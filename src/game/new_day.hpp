// Day and night in the Conquest: what the clock's step changes (docs/specs/progress.md §4).
#pragma once

#include "base/bytes.hpp"

#include <string>

namespace txrd2r {

class CarDatabase;
class Progress;
class SaveState;
class SponsorTeam;
class UsedCarCalendar;
class Vfs;
struct RaceTables;

struct NewDayData {
    const CarDatabase& cars;
    const RaceTables& tables;
    const Progress& progress;
    const UsedCarCalendar& used;
    const SponsorTeam& team;
};

class NewDay {
public:
    // From day to night, or from night to the next morning. `seed` is the C library's rand() state. (0x23A700)
    static void step(SaveState& save, const NewDayData& data, u32& seed);

    // What a new game begins with. (0x23B390)
    static void first(SaveState& save, const NewDayData& data, u32& seed);

    // The weather of a day by its month's chances: 0 fine, 1 to 3 the others. (0x329280)
    static int weather(int day, u32& seed);

    // Who is seen in the paddocks of the long courses' races today. (0x22F470)
    static void fill_paddocks(SaveState& save, const RaceTables& tables, u32& seed);

private:
    explicit NewDay(SaveState& save, u32& seed) : s_(save), seed_(seed) {}
    void night_courses();                      // 0x22F780
    void meet_rivals(const RaceTables& tables);            // in 0x22DD30
    void announce_races(const RaceTables& tables);         // 0x2313C0
    void sponsors_pay(const RaceTables& tables);           // in 0x22DD30
    void name_the_week(const RaceTables& tables); // 0x23B770
    int one_of(int first, int count);

    SaveState& s_;
    u32& seed_;
};

// The same with everything loaded from the disc. False with an error if something is missing.
bool step_clock(SaveState& save, const Vfs& vfs, const CarDatabase& cars, u32& seed, std::string* error);
bool open_conquest(SaveState& save, const Vfs& vfs, const CarDatabase& cars, u32& seed, std::string* error);
// A save from before the port had the event list gets what a new game begins with; any other is left alone. Ours.
void bring_up_to_date(SaveState& save, const Vfs& vfs, const CarDatabase& cars);

} // namespace txrd2r
