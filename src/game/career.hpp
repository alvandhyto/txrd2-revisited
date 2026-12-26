// What a race leaves behind in the Conquest: money, standing, prizes, and the counters (docs/specs/race_rewards.md).
#pragma once

#include "base/ee_float.hpp"
#include "formats/race_table.hpp"
#include "save/save_state.hpp"

#include <array>
#include <optional>
#include <vector>

namespace txrd2r {

class CarDatabase;
class PartPrices;

// What an organised race pays, by place. (0x1B1F10, 0x1B1DD0, 0x1B1BD0)
struct Purse {
    std::array<int, 5> goals{};  // for places 1 to 5: thousandths of a second or points
    std::array<int, 5> prizes{}; // thousands of CP
    int bonus = 0;               // the sponsors' pay for a win
    int index = 0;               // the race within its rank, or the trial
    int points = 0;              // for a win
    int course = 0;
    int rank = 0;                // 0 to 2 the ranks, 3 a trial
    int kind = 0;
    int limit = 0;               // thousandths of a second

    int place_by_time(int time) const;             // 0 the first, 5 none (0x1B19E0)
    int place_by_score(int time, int score) const; // 0x1B1AD0
    int prize(int place) const;                    // 0x1B19B0
};

// What the sponsors on a car pay for a win. (0x32DB90)
int sponsor_pay(const RaceTables& tables, const std::vector<u8>& car_record);
// `won_before`: a race that gives a thing pays no money for the first win.
Purse race_purse(const RaceEntry& race, int index, bool won_before, int sponsors);
Purse trial_purse(const TrialEntry& trial, int kind, int index, int course, int sponsors);

struct RaceReport { // what the row of a finished race holds
    enum Terms { Organised = 1, Rival = 2, Invitation = 3 }; // names inferred; +0xEE4
    int terms = Organised;
    int kind = 0;    // +0xED0
    int driver = -1; // +0xEF0: a row of the ready-made cars
    int reason = 1;  // +0xEC8, race_rules.md §7
    int winner = 1;  // +0xEC9
    ee::Real torque_lead; // +0xECC: the player's engine torque less the rival's, N·m

    int time = 0, score = 0, life = 0;
    int score_wanted = 0;
    int best_bend = 0;
    ee::Real mean_bend;
    int bends = 0;
    ee::Real mean_kmh;
    int seconds = 0;
    ee::Real top_kmh;
    bool fast_hit = false;
    int wall_hits = 0;
    ee::Real km;
    ee::Real wall_mark;
};

// An entry for the list of things to tell (frontend.md §10.2): three pairs of a mark and a number.
struct CareerNews {
    enum Type : u8 { Prize = 0, Level = 1, Invited = 4, Beaten = 5, Impressed = 8, TeamRace = 0x80 }; // names inferred; the last is ours
    enum PrizeKind { StickerWon = 0, CarWon = 1, PartWon = 2 };
    u8 type = Prize;
    std::optional<int> first, second, third;
    bool operator==(const CareerNews&) const = default;
};

class Career {
public:
    struct Stake { // what is at stake against a driver (0x235C50)
        int kind = 0;           // DriverEntry::stake_kind
        int gain = 0, loss = 0; // thousands of CP; `gain` also what the car or part is worth
        int value = 0;          // the car or part
    };
    struct Outcome {
        std::vector<CareerNews> news;
        bool next_stranger = false;   // 0x32C7E0 is due: another unknown driver
    };

    Career(SaveState& save, const CarDatabase& db, const PartPrices& parts, const RaceTables& tables, u32& seed)
        : s_(save), db_(db), parts_(parts), tables_(tables), seed_(seed)
    {
    }

    // Everything the end of a race changes. `purse` is for an organised race. (0x22D0B0)
    Outcome finish(const RaceReport& report, const Purse& purse = {});

    Stake stake(int driver) const;
    static int driver_class(int driver); // 0x328F90: 0 to 3, 4 none
    static int level(int points);        // 1 to 20, by the points of won races
    static int points_for(int level);    // where a level starts; 0 beyond 20
    static int stage_of(int course);     // 0x329220
    static int stage_of(const SaveState& save); // 1 to 5, by the last of the long courses that are open
    int stage() const { return stage_of(s_); }
    static bool may_be_met(const SaveState& save, int driver) { return (save.word(status(driver) + 4) & 0xFF) != 0; }
    static int times_beaten(const SaveState& save, int driver) { return save.half(status(driver) + 2); }

private:
    void add_figures(const RaceReport& r);
    void organised(const Purse& p, int place);     // 0x231700
    void beat_driver(int driver, ee::Real torque_lead);  // 0x234850
    void beat_stranger();                          // 0x234010
    void beat_for_part();                          // 0x234400
    void lost_to_driver(int driver);               // 0x2357C0
    void lost_to_stranger();                       // 0x235440
    void lost_for_part();                          // 0x235620
    void invitation(int driver, bool won);
    void note_win(int driver);                     // 0x353EE0
    void note_loss(int driver);                    // 0x353C40
    void met_today(int driver);
    void mark_stage(int bit, int driver);          // 0x23AC30
    void mark_if_mostly_lost();
    void next_stage();                             // 0x23AF70

    bool stage_marked() const;
    void standing(int by);
    void raise_standing(int by);
    void earn(int cp);
    void earn_from_driver(int cp);
    void lose(int cp);
    void win_part(int id, int told_id);
    void win_car(int id, int told_id);
    void win_sticker(int id, int kind, int from);

    static u32 status(int driver) { return 0x49CCu + 6u * static_cast<u32>(driver); } // halves lost, won; a byte
    bool bit(u32 at, int n) const { return (s_.word(at + 4u * static_cast<u32>(n >> 5)) >> (n & 31) & 1u) != 0; }
    void set_bit(u32 at, int n)
    {
        const u32 w = at + 4u * static_cast<u32>(n >> 5);
        s_.set_word(w, s_.word(w) | 1u << (n & 31));
    }
    void add(u32 at, int n) { s_.set_word(at, s_.word(at) + static_cast<u32>(n)); }
    void add_half(u32 at) { s_.set_half(at, static_cast<i16>(s_.half(at) + 1)); }
    ee::Real real_at(u32 at) const { return ee::from_bits(s_.word(at)); }
    void set_real(u32 at, ee::Real v) { s_.set_word(at, ee::bits(v.v)); }
    void into_mean(u32 mean, u32 count, ee::Real value, int n);
    void raise_half(u32 at);

    SaveState& s_;
    const CarDatabase& db_;
    const PartPrices& parts_;
    const RaceTables& tables_;
    u32& seed_;
    Outcome out_;
};

} // namespace txrd2r
