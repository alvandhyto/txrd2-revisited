// A race of the Conquest from its entry sheet to the course and back: what it is, how it ended, and what that left to tell
// (docs/specs/frontend.md §25).
#pragma once

#include "formats/race_table.hpp"
#include "game/career.hpp"
#include "game/modes.hpp"
#include "game/race_records.hpp"
#include "game/race_rules.hpp"
#include "game/record_challenge.hpp"

#include <optional>
#include <vector>

namespace txrd2r {

struct RaceSession {
    static constexpr int kBendsKind = 1, kClockKind = 2;    // practice's
    static constexpr int kGymkhanaKind = 7, kDriftKind = 8; // the trials' kinds of race
    static constexpr int kGymkhanaLot = 20;                 // the course they are driven on

    TestRun run;                        // where it is driven, and how
    int start_gate = 0, goal_gate = 0;  // of the gates in this direction
    int kind = 0;                       // race_rules.md §2
    int time_limit = 0, score_wanted = 0; // thousandths of a second; points
    int rival = -1;                     // a row of the ready-made cars
    Purse purse;
    bool practice = false;              // over some sections: nothing to win, nothing to lose (frontend.md §26)

    // Against a driver of the parking areas (parking.md §5)
    int driver = -1;                    // a row of the ready-made cars, as `rival` is for the kinds with two cars
    std::vector<u8> rival_record;       // the car's, where it isn't that row's
    int rival_kind = 0;                 // DriverEntry::kind
    bool easier = false;                // the driver goes slower after a race that was lost
    bool early_end = false;
    int section_table = 0;
    int life = kFullSpirit;
    int movie = -1;                     // shown before it
    std::vector<u8> own_record;         // the car driven, where it isn't the player's
    bool versus = false;                // against another player: GameContext::versus says the rest (docs/dev/ONLINE.md)
    int back_page = -1;                 // of the front end, where it isn't the one of its kind
    std::vector<RaceSession> after;     // the races that follow when this one is won
    std::vector<RaceReport> earlier;    // and what came of those before it

    std::optional<RecordChoice> record;  // of the RECORD CHALLENGE: a run for the lists of best ones
    RecordTables::Course record_goals;
    struct RecordOutcome {
        RecordList::Parts best, own; // the best run's before this one, without any if there was none; and this one's
        int points = 0;              // earned
    };
    RecordOutcome record_outcome;

    static constexpr int kPracticeTerms = 4; // no limits (race_rules.md §2)
    int terms() const                        // +0xEE4, RaceReport::Terms or the above
    {
        constexpr int kSponsors = 1;
        if (practice || record) return kPracticeTerms;
        if (driver < 0) return RaceReport::Organised;
        return Career::driver_class(driver) == kSponsors ? RaceReport::Invitation : RaceReport::Rival;
    }

    std::optional<RaceReport> report;   // once it is over
    std::vector<CareerNews> news;       // once it is paid
};

struct RaceSetting { // what is the same for every race of a day
    int save_weather = 0, sponsors = 0;
    bool night = false, shift_assist = true;
    int course = 0; // of the parking areas
};

// 0x254240 and 0x2534E0
RaceSession organised_race(const RaceEntry& race, int index, bool won_before, const RaceSetting& day);
RaceSession trial_race(const TrialEntry& trial, int kind, int index, int course, const RaceSetting& day);
// Between two of the places of a course; the first of them is the lowest. (0x2C4A00)
RaceSession practice_run(int course, int start, int goal, int kind, const RaceSetting& day);

// Against a driver who was never beaten the rest of the team races first, or a friend afterwards. (0x272450, 0x271340)
RaceSession rival_race(const RaceTables& tables, const SaveState& save, int driver, const RaceSetting& day);
// The test of the sponsor whose driver's row this is, in the car they give. (0x2FD740, docs/specs/sponsors.md §4)
RaceSession sponsor_test(const RaceTables& tables, const SaveState& save, int driver, std::vector<u8> car, const RaceSetting& day);
// The race that comes straight after a finished one, if any.
std::optional<RaceSession> next_race(const RaceSession& race);
// What to go to for a race: the course, or a movie first.
ModeId begin_race(GameContext& ctx, const RaceSession& race);

// What the race changes in the save, and what is to be told; for the front end when it comes back. (0x2119A0)
void settle_race(GameContext& ctx, RaceSession& race);
// After the first win over the driver a course is known for: movies, and the day or the night is over. True if so. (0x2119A0)
bool tell_of_boss(GameContext& ctx, RaceSession& race);

} // namespace txrd2r
