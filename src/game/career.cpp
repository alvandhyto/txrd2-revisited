#include "game/career.hpp"

#include "base/c_random.hpp"
#include "formats/car_db.hpp"
#include "game/car_record.hpp"
#include "game/parking.hpp"
#include "game/race_rules.hpp"

#include <algorithm>
#include <bit>

namespace txrd2r {

namespace {

using ee::Real;

// Offsets in the save state (race_rewards.md §7)
enum : u32 {
    kLoser = 0x04, kPeriod = 0x1C, kDayBackup = 0x17, kInvitations = 0xC20, kStanding = 0xD6C, kStageMarks = 0xC88, kLostTo = 0xCA0,
    kBackup = 0xCD0, kSlashers = 0xCD4, kStageMarked = 0xC10, kStageFigures = 0xC48, kPending = 0x5680, kPoints = 0xD0B4,
    kWonRaces = 0xD04C, kWonTrials = 0xD05C, kWonGymkhanas = 0xD088, kInvited = 0xCE54, kStickers = 0xCE5C, kStickersWon = 0xD03C,
    kPartRival = 0x567A, kPartAtStake = 0x5678, kPartState = 0x566D, kPartDone = 0x5673, kStranger = 0x575C,
    kStrangerCount = 0x5838, kStrangerStake = 0x5834, kStrangerValue = 0x583C,
    kWon = 0xC24, kWonToday = 0xC28, kLost = 0xC2C, kWonStage = 0xC78, kLostStage = 0xC7C, kStandingWon = 0xC30,
    kPartsWon = 0xC38, kStickersWonCount = 0xC3C
};
constexpr int kNone = 5, kGaveUp = 6; // places
constexpr int kTrialRank = 3;
constexpr int kMostPoints = 9999, kMostMeetings = 999;
constexpr int kFirstInvited = 397, kInvitedDrivers = 40, kFirstPrizes = 16;
constexpr int kLongCourses = 0x7FF;
constexpr int kStrangerKinds = 21; // every 21st unknown driver is of kind 7, the others of kind 6

// Points of won races for levels 1 to 20 (0x3D9544)
constexpr std::array<int, 20> kLevels{0,   4,   15,  40,  70,  100, 150,  210,  290,  390,
                                      510, 640, 790, 970, 1170, 1390, 1640, 1930, 2280, 2680};
// The stage a course belongs to (0x329220)
constexpr std::array<int, 19> kStageOf{1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 5, 1, 2, 2, 3, 3, 4, 5, 5};
// Standing by the driver's kind: won (0x329170), lost (0x3290C0)
constexpr std::array<int, 16> kStandingWonBy{1, 1, 2, 3, 5, 3, 10, 40, 20, 2, 30, 30, 30, 30, 15, 10};
constexpr std::array<int, 16> kStandingLostBy{2, 2, 4, 6, 6, 6, 25, 50, 5, 10, 100, 100, 100, 100, 15, 10};
constexpr std::array<int, 4> kStandingByRank{1, 5, 10, 0}; // 0x329060, 0x329090
constexpr int kInvitationWon = 15, kInvitationLost = 3;    // 0x329050, 0x329040
// One in so many wins impresses the driver: with the stronger engine, and without (0x234850)
constexpr std::array<int, 16> kImpressedStronger{10, 10, 15, 35, 20, 20, 1, 1, 16, 50, 100, 100, 120, 255, 75, 75};
constexpr std::array<int, 16> kImpressed{40, 40, 45, 100, 70, 55, 1, 1, 50, 255, 400, 400, 1000, 300, 300, 1000};
// What a stage's end pays, and what a marked one's does: more (0x23A650)
constexpr std::array<int, 6> kStageBonus{0, 1500, 2500, 3500, 0, 0}, kStageBonusMarked{0, 3900, 6500, 9100, 0, 0};
// Which of a sponsor's six rates a place on the car earns (0x3DF310)
constexpr std::array<int, 16> kPlaceRate{4, 4, 0, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 1, 5, 5};
constexpr std::array<float, 10> kTrialPay{1.0f, 1.2f, 1.3f, 1.4f, 1.5f, 1.6f, 1.7f, 1.8f, 1.9f, 2.0f}; // 0x3B3530
// Wear a wall costs, by the level of stiffening and of weight reduction (0x3DF520)
constexpr std::array<float, 8> kWallWear{0.0f, 0.4f, 0.5f, 0.6f, 0.7f, 0.9f, 0.0f, 0.0f};

Real real(int v) { return static_cast<float>(v); }
int whole(Real v) { return static_cast<int>(v.v); }

template <typename Table> int by_kind(const Table& table, int kind, int other)
{
    return kind >= 0 && kind < static_cast<int>(table.size()) ? table[static_cast<std::size_t>(kind)] : other;
}

int stranger_kind(int number) { return number % kStrangerKinds == kStrangerKinds - 1 ? 7 : 6; }

} // namespace

int Purse::place_by_time(int time) const
{
    const auto it = std::find_if(goals.begin(), goals.end(), [time](int goal) { return goal >= time; });
    return static_cast<int>(it - goals.begin());
}

int Purse::place_by_score(int time, int score) const
{
    if (limit < time) return kNone;
    const auto it = std::find_if(goals.begin(), goals.end(), [score](int goal) { return score >= goal; });
    return static_cast<int>(it - goals.begin());
}

int Purse::prize(int place) const
{
    return place == kNone ? 1 : place >= 0 && place < kNone ? prizes[static_cast<std::size_t>(place)] : 0;
}

int sponsor_pay(const RaceTables& tables, const std::vector<u8>& record)
{
    constexpr std::size_t kPlacesOnCar = 0x6C;
    int pay = 0;
    for (std::size_t i = 0; i < kPlaceRate.size() && kPlacesOnCar + i < record.size(); ++i) {
        const int sticker = static_cast<std::int8_t>(record[kPlacesOnCar + i]);
        if (sticker == -1) continue;
        const auto s = std::find_if(tables.sponsors.begin(), tables.sponsors.end(),
                                    [sticker](const Sponsor& x) { return x.sticker == sticker; });
        if (s != tables.sponsors.end()) pay += s->pay[static_cast<std::size_t>(kPlaceRate[i])];
    }
    return pay;
}

Purse race_purse(const RaceEntry& r, int index, bool won_before, int sponsors)
{
    Purse p;
    p.index = index;
    p.course = r.course;
    p.points = r.points;
    p.rank = r.rank;
    p.kind = r.kind;
    p.bonus = sponsors * (r.rank == 1 ? 2 : r.rank == 2 ? 3 : 1);
    if (r.kind >= 1 && r.kind <= 5) p.prizes = r.prizes;
    if (r.kind == 2 || r.kind == 5) {
        std::transform(r.goals.begin(), r.goals.end(), p.goals.begin(), time_of_frames);
        p.limit = p.goals[0];
    } else if (r.kind == 1) {
        p.goals = r.goals;
        p.limit = time_of_frames(r.frames);
    }
    if (r.reward_kind >= 1 && r.reward_kind <= 3 && !won_before) p.prizes[0] = 0;
    return p;
}

Purse trial_purse(const TrialEntry& t, int kind, int index, int course, int sponsors)
{
    Purse p;
    p.index = index;
    p.course = course;
    p.points = t.points;
    p.rank = kTrialRank;
    p.kind = kind;
    p.bonus = whole(real(sponsors) * Real(kTrialPay[static_cast<std::size_t>(std::clamp(index, 0, 9))]));
    p.limit = time_of_frames(t.frames);
    p.prizes = t.prizes;
    p.goals = t.goals;
    if (kind == 7) std::transform(t.goals.begin(), t.goals.end(), p.goals.begin(), time_of_frames);
    return p;
}

int Career::driver_class(int driver)
{
    if (driver >= 0 && driver < 357) return 0;
    if (driver >= 357 && driver < 437) return 1;
    if (driver >= 447 && driver < 508) return 2;
    if (driver == 527 || driver == 528) return 3;
    return 4;
}

int Career::stage_of(int course) { return by_kind(kStageOf, course, 1); }

int Career::level(int points)
{
    int n = 0;
    while (n < static_cast<int>(kLevels.size()) && points >= kLevels[static_cast<std::size_t>(n)]) ++n;
    return n;
}

int Career::points_for(int level)
{
    return level >= 1 && level <= static_cast<int>(kLevels.size()) ? kLevels[static_cast<std::size_t>(level - 1)] : 0;
}

int Career::stage_of(const SaveState& save)
{
    const u32 open = save.word(SaveState::kUnlockedCourses) & kLongCourses;
    return stage_of(std::bit_width(open) - 1);
}

bool Career::stage_marked() const { return (s_.word(kStageMarks + 4u * static_cast<u32>(stage())) & 3u) != 0; }

void Career::standing(int by) { s_.set_word(kStanding, static_cast<u32>(std::max(0, static_cast<i32>(s_.word(kStanding)) + by))); }

void Career::raise_standing(int by)
{
    add(kStandingWon, by);
    add(kStanding, by);
}

void Career::earn_from_driver(int cp)
{
    add(kWonToday, cp);
    add(kWonStage, cp);
    s_.add_money(static_cast<u32>(cp));
}

void Career::earn(int cp)
{
    add(kWon, cp);
    add(kWonStage, cp); // and once more in what follows: the game's own slip
    earn_from_driver(cp);
}

void Career::lose(int cp)
{
    add(kLost, cp);
    add(kLostStage, cp);
    s_.spend_money(static_cast<u32>(cp));
}

void Career::win_part(int id, int told_id)
{
    add(kPartsWon, 1);
    s_.set_part_count(id, s_.part_count(id) + 1);
    out_.news.push_back({CareerNews::Prize, CareerNews::PartWon, told_id, std::nullopt});
}

void Career::win_car(int id, int told_id)
{
    add_record(s_, db_, new_car_record(db_, id));
    out_.news.push_back({CareerNews::Prize, CareerNews::CarWon, told_id, std::nullopt});
}

void Career::win_sticker(int id, int kind, int from)
{
    add(kStickersWonCount, 1);
    if (id < 0 || id >= kInvitedDrivers) return; // as many stickers as sponsors
    set_bit(kStickersWon, id);
    const u32 at = kStickers + 12u * static_cast<u32>(id);
    s_.bytes_[at] = static_cast<u8>(kind); // 1 from a race, 0 from a driver
    s_.set_word(at + 4, static_cast<u32>(from));
    s_.set_word(at + 8, s_.word(SaveState::kDayOffset));
    out_.news.push_back({CareerNews::Prize, CareerNews::StickerWon, id, std::nullopt});
}

void Career::into_mean(u32 mean, u32 count, Real value, int n)
{
    const int before = static_cast<i32>(s_.word(count));
    if (before + n == 0) return;
    set_real(mean, (value * real(n) + real_at(mean) * real(before)) / real(before + n));
    s_.set_word(count, static_cast<u32>(before + n));
}

void Career::raise_half(u32 at)
{
    const int n = s_.half(at) + 1;
    s_.set_half(at, static_cast<i16>(n < kMostMeetings ? n : kMostMeetings));
}

void Career::add_figures(const RaceReport& r)
{
    s_.set_word(0xC08, r.fast_hit);
    add(0xC34, r.wall_hits);
    for (const u32 at : {0xBFCu, 0xC80u})
        if (real_at(at) < r.top_kmh) set_real(at, r.top_kmh);
    into_mean(0xC00, 0xC04, r.mean_kmh, r.seconds);
    into_mean(0xC64, 0xC68, r.mean_kmh, r.seconds);
    set_real(0xC84, real_at(0xC84) + r.km);

    u32 car = SaveState::kCarRecordBytes; // the car driven; without a place in the garage one of its own
    if (const int position = s_.current_car(); position == -1) {
        car = 0x3880;
    } else {
        const std::vector<int> slots = s_.garage_slots();
        if (position < 0 || position >= static_cast<int>(slots.size())) car = 0;
        else car = SaveState::kGarageRecords + SaveState::kCarRecordBytes * static_cast<u32>(slots[static_cast<std::size_t>(position)]);
    }
    if (car != 0) {
        const auto wear_of = [&](u32 at) { return Real(kWallWear[std::min<std::size_t>(s_.bytes_[car + at], kWallWear.size() - 1)]); };
        set_real(car + 0xCC, real_at(car + 0xCC) + r.km);
        const Real wear = real_at(car + 0xC8) + r.wall_mark * ((Real(1.0f) - wear_of(0x27)) + wear_of(0x28));
        set_real(car + 0xC8, wear < Real(0.0f) ? Real(0.0f) : wear <= Real(100.0f) ? wear : Real(100.0f));
    }

    if (r.kind == 1 || r.kind == 6) {
        s_.set_word(0xC18, static_cast<u32>(std::max(static_cast<i32>(s_.word(0xC18)), r.best_bend)));
        if (static_cast<i32>(s_.word(0xC74)) < r.best_bend) {
            s_.set_word(0xC74, static_cast<u32>(r.best_bend));
            s_.set_word(0xC0C, 1);
        }
        into_mean(0xC54, 0xC58, r.mean_bend, r.bends);
    } else if (r.kind == 0) {
        into_mean(0xC5C, 0xC60, real(r.life) / Real(static_cast<float>(kFullSpirit)), 1);
    }
}

void Career::organised(const Purse& p, int place)
{
    if (place != kGaveUp) { // first, a prize, none: all told, a day's and a stage's
        const u32 column = place == 0 ? 0 : place < kNone ? 1 : 2;
        for (const u32 at : {0x28u, 0xBCCu, 0xB90u}) add(at + 12u * static_cast<u32>(p.rank) + 4u * column, 1);
    }
    const int by = by_kind(kStandingByRank, p.rank, 0);
    if (place == 0) {
        s_.set_word(kPoints, static_cast<u32>(std::min(kMostPoints, static_cast<int>(s_.word(kPoints)) + p.points)));
        raise_standing(stage_marked() ? 1 : by);
    } else {
        standing(-by);
    }

    const int money = p.prize(place) + (place == 0 ? p.bonus : 0);
    if (p.rank == kTrialRank) {
        earn(money);
        if (place == 0) set_bit((p.kind == 7 ? kWonGymkhanas : kWonTrials) + 4u * static_cast<u32>(p.course), p.index);
        return;
    }
    const RaceEntry* race = tables_.race(p.rank, p.index);
    constexpr std::array<u32, 3> kWonOf{kWonRaces, kWonRaces + 8, kWonRaces + 12};
    const u32 won = kWonOf[static_cast<std::size_t>(std::clamp(p.rank, 0, 2))];
    if (place != 0 || !race || bit(won, p.index)) {
        earn(money);
        return;
    }
    set_bit(won, p.index);
    switch (race->reward_kind) {
    case 0: earn(money); return;
    case 1: win_sticker(race->reward, 1, p.index); break;
    case 2: win_part(race->reward, race->reward); break;
    case 3: win_car(race->reward, race->reward); break;
    default: break;
    }
    earn(p.bonus);
}

Career::Stake Career::stake(int driver) const
{
    Stake s;
    bool lent = false; // the driver races for the head of the team
    switch (driver_class(driver)) {
    case 0: {
        const DriverEntry& own = tables_.drivers[static_cast<std::size_t>(driver)];
        const int head = own.kind == 1 ? tables_.leader(own.team) : driver;
        lent = own.kind == 1;
        if (head < 0) return s; // not on the disc
        if (s_.half(status(head) + 2) != 0) {
            s.kind = 4;
            s.value = own.money;
        } else {
            const DriverEntry& d = tables_.drivers[static_cast<std::size_t>(head)];
            s.kind = d.stake_kind;
            s.value = d.stake;
        }
        break;
    }
    case 2:
        s.kind = 1;
        s.value = static_cast<u16>(s_.half(kPartAtStake));
        break;
    case 3:
        s.kind = s_.bytes_[kStrangerStake];
        s.value = static_cast<i32>(s_.word(kStrangerValue));
        break;
    default: break;
    }
    int worth = 0;
    if (s.kind == 2 || s.kind == 3) {
        const CarSpec* car = db_.car(static_cast<u16>(s.value));
        worth = car ? static_cast<int>(car->price) : 0;
    } else if (s.kind == 1) {
        worth = parts_.of(static_cast<u16>(s.value));
    } else if (s.kind == 4 || s.kind == 5) {
        worth = driver_class(driver) == 0 && stage_marked() ? s.value / 2 : s.value;
        s.value = 0;
    }
    s.gain = lent ? 0 : worth;
    s.loss = worth;
    return s;
}

void Career::met_today(int driver)
{
    const u32 count = s_.word(0x5F8);
    for (u32 i = 0; i < count; ++i)
        if (static_cast<i32>(s_.word(0x64 + 4 * i)) == driver) return;
    s_.set_word(0x64 + 4 * count, static_cast<u32>(driver));
    s_.set_word(0x5F8, count + 1);
}

void Career::note_win(int driver)
{
    const int kind = tables_.drivers[static_cast<std::size_t>(driver)].kind;
    const bool first = s_.half(status(driver) + 2) == 0;
    const auto count = [&](u32 number, u32 kinds) {
        add_half(number);
        if (first) set_bit(kinds, kind);
    };
    count(0x24, 0x1C);
    if (kind == 15) s_.set_half(0xC6C, static_cast<i16>(driver));
    if (kind == 14) s_.set_half(0xC70, static_cast<i16>(driver));
    count(0xBC8, 0xBC0);
    if (kind == 3) add_half(0xC40);
    count(0x60, 0x58);
    raise_half(0x5FE + 4u * static_cast<u32>(driver));
    met_today(driver);
    count(0xC50, 0xC48);
}

void Career::note_loss(int driver)
{
    const int kind = tables_.drivers[static_cast<std::size_t>(driver)].kind;
    const bool first = s_.half(status(driver)) == 0;
    const auto count = [&](u32 number, u32 kinds) {
        add_half(number);
        if (first) set_bit(kinds, kind);
    };
    count(0x26, 0x20);
    if (kind == 15) s_.set_half(0xC6E, static_cast<i16>(driver));
    if (kind == 14) s_.set_half(0xC72, static_cast<i16>(driver));
    count(0xBCA, 0xBC4);
    if (kind == 10) add_half(0xC44);
    if (kind == 11) add_half(0xC42);
    if (kind == 12) add_half(0xC46);
    count(0x62, 0x5C);
    raise_half(0x5FC + 4u * static_cast<u32>(driver));
    met_today(driver);
    count(0xC52, 0xC4C);
}

void Career::mark_stage(int which, int driver)
{
    const int now = stage();
    if (now >= 4 || s_.word(kLoser) != 0) return;
    if (!stage_marked()) {
        s_.bytes_[kBackup] = s_.bytes_[kDayBackup];
        s_.bytes_[kBackup + 1] = s_.bytes_[kDayBackup + 1];
    }
    s_.set_word(kStageMarked, 1);
    set_bit(kStageMarks + 4u * static_cast<u32>(now), which);
    standing(-whole(Real(0.2f) * real(static_cast<i32>(s_.word(kStanding)))));
    if (which == 0) set_bit(kLostTo, driver);
}

// Ten races or more in this stage, and fewer than a fifth of them won
void Career::mark_if_mostly_lost()
{
    const int won = s_.half(0xC50), lost = s_.half(0xC52);
    if ((s_.word(kStageMarks + 4u * static_cast<u32>(stage())) & 2u) != 0 || won + lost < 10) return;
    if (real(won) / real(won + lost) < Real(0.2f)) mark_stage(1, 0);
}

void Career::next_stage()
{
    for (u32 i = 0; i < 3; ++i) s_.set_word(kStageFigures + 4 * i, 0);
    const bool marked = stage_marked();
    if (marked) {
        s_.bytes_[kDayBackup] = s_.bytes_[kBackup];
        s_.bytes_[kDayBackup + 1] = s_.bytes_[kBackup + 1];
    }
    s_.set_word(kPending, s_.word(kPending) | 0x10);
    for (u32 i = 0; i < 12; ++i) s_.set_word(kLostTo + 4 * i, 0);
    s_.add_money(static_cast<u32>(by_kind(marked ? kStageBonusMarked : kStageBonus, stage(), 0)));
}

void Career::beat_driver(int driver, Real torque_lead)
{
    const DriverEntry& d = tables_.drivers[static_cast<std::size_t>(driver)];
    const u32 own = status(driver);
    const bool beaten_before = s_.half(own + 2) != 0;
    const Stake won = stake(driver);
    s_.drop_challenges(driver);
    raise_standing(stage_marked() ? 1 : by_kind(kStandingWonBy, d.kind, 0));

    const int chance = by_kind(torque_lead <= Real(0.0f) ? kImpressed : kImpressedStronger, d.kind, 1);
    if (s_.bytes_[own + 4] < 3 && next_random(seed_) % chance == 0) {
        s_.bytes_[own + 4] = 3;
        out_.news.push_back({CareerNews::Impressed, driver, std::nullopt, std::nullopt});
    }
    note_win(driver);
    s_.bytes_[own + 4] = std::max<u8>(s_.bytes_[own + 4], 2);
    raise_half(own + 2);
    mark_if_mostly_lost();

    if (beaten_before) {
        earn_from_driver(won.gain);
        return;
    }
    switch (won.kind) {
    case 1: win_part(static_cast<u16>(won.value), d.stake); break;
    case 2:
    case 3: win_car(static_cast<u16>(won.value), d.stake); break;
    case 4:
    case 5: earn_from_driver(won.gain); break;
    default: break;
    }
    if (d.sticker >= 0) win_sticker(d.sticker, 0, driver);
    if (d.kind < 9 || d.kind > 12) return;
    if (d.kind == 9) {
        if (stage() == stage_of(d.course)) next_stage();
    } else {
        constexpr std::array<u32, 3> kBits{2, 1, 4};
        s_.set_word(kSlashers, s_.word(kSlashers) | kBits[static_cast<std::size_t>(d.kind - 10)]);
    }
    out_.news.push_back({CareerNews::Beaten, driver, std::nullopt, std::nullopt});
}

void Career::beat_stranger()
{
    const Stake won = stake(527);
    raise_standing(stage_marked() ? 1 : by_kind(kStandingWonBy, stranger_kind(static_cast<i32>(s_.word(kStrangerCount))), 0));
    if (won.kind == 1) win_part(static_cast<u16>(won.value), won.value);
    else if (won.kind == 2) win_car(static_cast<u16>(won.value), won.value);
    else if (won.kind == 4) earn_from_driver(won.gain);
    out_.next_stranger = true;
}

void Career::beat_for_part()
{
    out_.news.push_back({CareerNews::TeamRace, 1, std::nullopt, std::nullopt});
    s_.bytes_[kPartDone] = 6;
    const int part = static_cast<u16>(s_.half(kPartAtStake));
    s_.set_part_count(part, s_.part_count(part) + 1);
    out_.news.push_back({CareerNews::Prize, CareerNews::PartWon, part, std::nullopt});
    if (s_.bytes_[kPartState] == 5) {
        s_.bytes_[kPartState] = 2;
        s_.set_word(kPending, s_.word(kPending) | 4);
    } else {
        s_.bytes_[kPartState] = 8;
    }
    s_.drop_challenges(s_.half(kPartRival));
}

void Career::lost_for_part()
{
    out_.news.push_back({CareerNews::TeamRace, 0, std::nullopt, std::nullopt});
    const Stake lost = stake(s_.half(kPartRival));
    s_.bytes_[kPartDone] = 6;
    if (s_.bytes_[kPartState] == 5) {
        s_.bytes_[kPartState] = 2;
        s_.set_word(kPending, s_.word(kPending) | 4);
    } else {
        s_.bytes_[kPartState] = 8;
    }
    lose(lost.loss);
    s_.drop_challenges(s_.half(kPartRival));
}

void Career::lost_to_stranger()
{
    const Stake lost = stake(527);
    const int kind = stranger_kind(static_cast<i32>(s_.word(kStrangerCount)));
    if (kind == 6) next_random(seed_); // for another place, which the game then forgets
    standing(-by_kind(kStandingLostBy, kind, 0));
    lose(lost.loss);
}

void Career::lost_to_driver(int driver)
{
    const DriverEntry& d = tables_.drivers[static_cast<std::size_t>(driver)];
    const u32 own = status(driver);
    standing(-by_kind(kStandingLostBy, d.kind, 0));
    note_loss(driver);
    s_.bytes_[own + 4] = std::max<u8>(s_.bytes_[own + 4], 2);
    raise_half(own);
    mark_if_mostly_lost();
    lose(stake(driver).loss);
    if (stage() != stage_of(d.course) || s_.half(own + 2) != 0) return;
    const bool ordinary = d.kind <= 5 || d.kind == 8 || d.kind == 14 || d.kind == 15;
    if ((ordinary && s_.half(own) == 5) || (d.kind == 9 && s_.half(own) == 10)) mark_stage(0, driver);
}

void Career::invitation(int driver, bool won)
{
    const int which = driver - kFirstInvited;
    ParkingBoard::remove(s_, driver);
    if (won) raise_standing(stage_marked() ? 1 : kInvitationWon);
    else standing(-kInvitationLost);
    if (!won) {
        out_.news.push_back({CareerNews::Invited, 1, which, std::nullopt});
        return;
    }
    int had = 0;
    for (int i = 0; i < kInvitedDrivers; ++i) had += bit(kInvited, i);
    if (had >= kFirstPrizes) {
        out_.news.push_back({CareerNews::Invited, 2, which, std::nullopt});
        return;
    }
    if (which >= 0) set_bit(kInvited, which);
    add(kInvitations, 1);
    out_.news.push_back({CareerNews::Invited, 0, which, std::nullopt});
}

Career::Outcome Career::finish(const RaceReport& r, const Purse& purse)
{
    out_ = {};
    const bool won = r.winner == 1;
    if (r.terms == RaceReport::Organised || r.terms == RaceReport::Rival) add_figures(r);

    if (r.terms == RaceReport::Organised) {
        const int before = level(static_cast<i32>(s_.word(kPoints)));
        int place = kNone;
        if (r.reason == 3) place = kGaveUp;
        else if (won && (r.kind == 3 || r.kind == 4)) place = 0;
        else if (won && (r.kind == 2 || r.kind == 5 || r.kind == 7)) place = purse.place_by_time(r.time);
        else if (won && (r.kind == 1 || r.kind == 8)) place = purse.place_by_score(r.time, r.score);
        organised(purse, place);
        if (const int now = level(static_cast<i32>(s_.word(kPoints))); before < now)
            out_.news.push_back({CareerNews::Level, now, std::nullopt, std::nullopt});
    } else if (r.terms == RaceReport::Invitation) {
        invitation(r.driver, won);
    } else if (r.terms == RaceReport::Rival && r.driver >= 0 && r.driver < static_cast<int>(tables_.drivers.size())) {
        const DriverEntry& d = tables_.drivers[static_cast<std::size_t>(r.driver)];
        const int kind = driver_class(r.driver);
        bool done = won; // the challenge leaves the board
        if (won && kind == 0) {
            if (d.kind == 1) {
                const int head = tables_.leader(d.team);
                done = head >= 0 && s_.half(status(head) + 2) != 0;
            } else if (d.kind == 2 && s_.half(status(r.driver) + 2) == 0) {
                for (int i = RaceTables::kDrivers - 1; i >= 0; --i)
                    if (tables_.drivers[static_cast<std::size_t>(i)].team == d.team) ParkingBoard::remove(s_, i);
            }
            beat_driver(r.driver, r.torque_lead);
        } else if (won && kind == 2) {
            beat_for_part();
        } else if (won && kind == 3) {
            beat_stranger();
        } else if (!won) {
            if (kind == 0) {
                lost_to_driver(r.driver);
            } else if (kind == 2) {
                lost_for_part();
                done = true;
            } else if (kind == 3) {
                lost_to_stranger();
                done = stranger_kind(static_cast<i32>(s_.word(kStrangerCount))) == 6;
            }
            done = done || d.kind == 3 || d.kind == 4 || d.kind == 6 || d.kind == 14 || d.kind == 15;
        }
        if (done) ParkingBoard::remove(s_, r.driver);
    }
    return std::move(out_);
}

} // namespace txrd2r
