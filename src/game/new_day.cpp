#include "game/new_day.hpp"

#include "base/c_random.hpp"
#include "base/ee_float.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/race_table.hpp"
#include "game/car_record.hpp"
#include "game/parking.hpp"
#include "game/progress.hpp"
#include "game/race_calendar.hpp"
#include "game/sponsor_team.hpp"
#include "game/sponsors.hpp"
#include "game/used_stock.hpp"
#include "save/save_state.hpp"

#include <algorithm>
#include <array>
#include <bit>

namespace txrd2r {

namespace {

using ee::Real;

constexpr u32 kDayFigures = 0x58, kDayFiguresBytes = 2872 + 48;  // cleared every morning (0x354270)
constexpr u32 kWeek = 0xBC0, kWeekBytes = 136;                   // on the first day of a week (0x3541E0)
constexpr u32 kTitle = 0x17, kTitleBefore = 0x19, kStageMarks = 0xC88;
constexpr u32 kNightCourses = 0xCE4, kCourseDays = 0xD18, kDrivers = 0x49CC;
constexpr u32 kCarDays = 0xD0, kStrangerMet = 0x5840, kDayWord = 0x5254;
constexpr int kLongCourses = 11, kCourses = 21;
constexpr int kPayDays = 15, kPayMessage = 11;

int nth_bit(u32 set, int n)
{
    for (; n > 0; --n) set &= set - 1;
    return std::countr_zero(set);
}

int stage_of(const SaveState& save) { return tuned_car_tier(save.unlocked_courses()) + 1; }

float number(int n) { return ee::toward_zero(static_cast<double>(n)); }

// 4 for the first bound a value reaches, and one less for each after it; 0 for none.
template <class T, class Reaches>
int grade(T value, const std::array<T, 4>& bounds, Reaches reaches)
{
    for (std::size_t i = 0; i < bounds.size(); ++i)
        if (reaches(value, bounds[i])) return 4 - static_cast<int>(i);
    return 0;
}

} // namespace

int NewDay::one_of(int first, int count) { return first + next_random(seed_) % count; }

int NewDay::weather(int day, u32& seed)
{
    // one day in so many has weather 3, else one in so many 2, else one in so many 1; for the twelve months of 28 days (0x3DF320)
    constexpr std::array<std::array<int, 3>, 12> kOneIn{{{30, 15, 25}, {25, 12, 15}, {35, 15, 20}, {35, 20, 30},
                                                        {40, 40, 25}, {12, 8, 3}, {12, 10, 15}, {12, 40, 40},
                                                        {6, 10, 8},   {30, 18, 30}, {35, 20, 30}, {25, 15, 20}}};
    const auto& month = kOneIn[static_cast<std::size_t>((day - 1) / 28 % 12)];
    for (std::size_t i = 0; i < 3; ++i)
        if (next_random(seed) % month[i] == 0) return 3 - static_cast<int>(i);
    return 0;
}

void NewDay::night_courses()
{
    // How many of the long courses are chosen, and how many of their seven marks: by the stage
    constexpr u32 kLong = (1u << kLongCourses) - 1, kHardest = 0x700;
    for (u32 i = 0; i < kLongCourses; ++i) s_.set_word(kNightCourses + 4 * i, 0);
    u32 open = s_.unlocked_courses() & kLong;
    if (s_.weather() == 2 || s_.weather() == 3) open &= ~kHardest;
    const int stage = stage_of(s_);
    int courses = 0;
    switch (stage) {
    case 1: courses = one_of(0, 3); break;
    case 2: courses = one_of(0, 6); break;
    case 3: courses = one_of(3, 6); break;
    case 4: courses = one_of(5, 4); break;
    default: courses = one_of(6, 6); break;
    }
    for (; open != 0 && courses > 0; --courses) {
        const int course = nth_bit(open, next_random(seed_) % std::popcount(open));
        open &= ~(1u << course);
        int marks = 2;
        if (stage <= 2) marks = one_of(0, stage + 1);
        if (stage == 3) marks = one_of(1, 2);
        u32 left = course == 8 ? 0x3F : 0x7F;
        for (; left != 0 && marks > 0; --marks) {
            const int mark = nth_bit(left, next_random(seed_) % std::popcount(left));
            left &= ~(1u << mark);
            const u32 at = kNightCourses + 4u * static_cast<u32>(course);
            s_.set_word(at, s_.word(at) | 2u << mark);
        }
    }
}

void NewDay::name_the_week(const RaceTables& tables)
{
    const auto word = [&](u32 at) { return static_cast<i32>(s_.word(kWeek + at)); };
    const auto real = [&](u32 at) { return Real(ee::from_bits(s_.word(at))); };
    const auto named = [&](int first, int count) {
        s_.bytes_[kTitle] = static_cast<u8>(one_of(first, count));
        s_.bytes_[kTitle + 1] = static_cast<u8>(one_of(first, count));
    };
    s_.bytes_[kTitleBefore] = s_.bytes_[kTitle];
    s_.bytes_[kTitleBefore + 1] = s_.bytes_[kTitle + 1];
    const int won = s_.half(kWeek + 8), lost = s_.half(kWeek + 10);
    int races = 0, races_won = 0; // the organised ones: three ranks, each with won and two kinds of lost
    for (u32 rank = 0; rank < 3; ++rank) {
        races_won += word(12 + 12 * rank);
        for (u32 k = 0; k < 3; ++k) races += word(12 + 12 * rank + 4 * k);
    }
    const u32 marks = s_.word(kStageMarks + 4u * static_cast<u32>(stage_of(s_)));
    if (marks & 1u) return named(51, 2);
    if (marks & 2u) return named(53, 2);
    if (word(116) == 0 && won + lost >= 14) return named(21, 3);
    if (races == races_won && races_won >= 15) return named(24, 3);
    if (real(kWeek + 60) >= Real(250.0f)) return named(27, 3);
    if (word(88) >= 12000) return named(30, 3);
    if (real(kWeek + 64) >= Real(150.0f)) return named(33, 3);
    if (word(84) == 0 && lost == 0 && won >= 14) return named(36, 3);
    if (word(96) >= 8) return named(39, 3);
    if (races >= 30) return named(42, 3);
    if (word(72) != 0) return named(45, 3);
    if (word(116) >= 250) return named(48, 3);

    // Otherwise by how good the player is: two sums of grades
    int chiefs = 0, masters = 0, met = 0;
    for (std::size_t i = 0; i < static_cast<std::size_t>(RaceTables::kDrivers) && i < tables.drivers.size(); ++i) {
        const u32 at = kDrivers + 6u * static_cast<u32>(i);
        met += s_.half(at) + s_.half(at + 2);
        if (s_.half(at + 2) == 0) continue;
        const int kind = tables.drivers[i].kind;
        chiefs += kind == 9;
        masters += kind == 14 || kind == 15;
    }
    const auto at_least = [](auto v, auto bound) { return v >= bound; };
    const auto over = [](Real v, Real bound) { return !(v <= bound); };
    const auto share = [](int part, int rest) { // a mean kept as it goes, so it is cut twice
        if (part + rest == 0) return Real(0.0f);
        const Real first = part != 0 ? Real(number(part)) / Real(number(part)) : Real(0.0f);
        return rest != 0 ? first * Real(number(part)) / Real(number(part + rest)) : first;
    };
    const auto near = [](Real v, Real bound) {
        const Real apart = v - bound;
        return Real(std::fabs(apart.v)) <= Real(ee::from_bits(897988541u)) || !(v <= bound); // a millionth
    };
    int skill = chiefs == 8 ? 4 : chiefs >= 5 ? 3 : chiefs >= 3 ? 2 : chiefs > 0 ? 1 : 0;
    skill += masters == 25 ? 4 : masters >= 20 ? 3 : masters >= 15 ? 2 : masters >= 10 ? 1 : 0;
    const Real lost_a_day = Real(number(lost)) / Real(7.0f);
    skill += grade<Real>(lost_a_day, {2.0f, 4.0f, 6.0f, 8.0f}, [](Real v, Real bound) { return v < bound; });
    const Real against = share(won, lost);
    skill += near(against, 1.0f) && !(against > Real(1.0f)) ? 4 : near(against, 0.9f) ? 3 : near(against, 0.8f) ? 2 : near(against, 0.7f) ? 1 : 0;
    skill += grade<Real>(share(races_won, races - races_won), {0.9f, 0.8f, 0.7f, 0.6f}, near);
    int practice = grade<int>(met, {251, 151, 101, 51}, at_least);
    practice += grade<Real>(real(0xC64), {100.0f, 80.0f, 70.0f, 60.0f}, at_least);
    practice += grade<Real>(real(0xC80), {230.0f, 200.0f, 180.0f, 170.0f}, at_least);
    practice += grade<Real>(real(0xC54), {3700.0f, 3500.0f, 3000.0f, 2500.0f}, over);
    practice += grade<Real>(real(0xC5C), {0.7f, 0.6f, 0.4f, 0.2f}, over);
    s_.bytes_[kTitle] = static_cast<u8>(20 - skill);
    s_.bytes_[kTitle + 1] = static_cast<u8>(20 - practice);
}

// Some rivals come to a shop or to the course selection by day to ask for a race
void NewDay::meet_rivals(const RaceTables& tables)
{
    constexpr std::array<std::pair<u32, int>, 3> kWays{{{2, SaveState::kMetAtDealer}, {8, SaveState::kMetAtGoPass}, {4, SaveState::kMetAtParts}}}; // 0x3D95D0
    constexpr int kMember = 1;
    for (int i = 0; i < std::min<int>(RaceTables::kDrivers, static_cast<int>(tables.drivers.size())); ++i) {
        const DriverEntry& d = tables.drivers[static_cast<std::size_t>(i)];
        const u32 at = kDrivers + 6u * static_cast<u32>(i);
        if ((d.ways & 0xE) == 0 || d.course < 0 || (s_.unlocked_courses() >> d.course & 1u) == 0 || !ParkingBoard::about(s_, d)) continue;
        if (s_.bytes_[at + 4] == 0 || s_.half(at + 2) > 0 || d.kind == kMember) continue;
        for (const auto& [way, place] : kWays)
            if ((d.ways & way) != 0) s_.add_event({SaveState::kEventMeeting, place, i, {}});
    }
}

// Up to five drivers of a course in the paddock of each rank: first those who only come to the two higher ranks' races, when
// there is one today, then the regular ones. The team's driver comes besides, in the place of one of the five.
void NewDay::fill_paddocks(SaveState& save, const RaceTables& tables, u32& seed)
{
    constexpr u32 kRegular = 0x40, kSecondRank = 0x80, kThirdRank = 0x100;
    constexpr int kCrowd = 5, kRegularRows = 357;
    constexpr std::size_t kTeamPlace = 6;
    const RaceCalendar calendar(save, tables);
    const int rows = std::min(kRegularRows, static_cast<int>(tables.drivers.size()));
    for (int course = 0; course < SaveState::kPaddockCourses; ++course) {
        const auto who = [&](u32 way) {
            std::vector<int> out;
            for (int i = 0; i < rows; ++i) {
                const DriverEntry& d = tables.drivers[static_cast<std::size_t>(i)];
                if (d.course == course && (d.ways & way) != 0) out.push_back(i);
            }
            return out;
        };
        for (int rank = 0; rank < SaveState::kPaddockRanks; ++rank) {
            SaveState::Paddock seen;
            seen.fill(-1);
            int left = kCrowd;
            std::vector<int> guests;
            if (rank > 0) {
                if (const int driver = SponsorTeam::in_paddock(save, course); driver >= 0) {
                    seen[kTeamPlace] = driver;
                    --left;
                }
                if (!calendar.held_on(course, rank).empty()) guests = who(rank == 2 ? kThirdRank : kSecondRank);
            }
            for (std::vector<int> from : {guests, who(kRegular)}) {
                while (left > 0 && !from.empty()) {
                    const auto one = from.begin() + next_random(seed) % static_cast<int>(from.size());
                    seen[static_cast<std::size_t>(--left)] = *one;
                    from.erase(one);
                }
            }
            save.set_paddock(course, rank, seen);
        }
    }
}

// What the news show tells of the races: those of the second and third rank that are only held on some days
void NewDay::announce_races(const RaceTables& tables)
{
    const RaceCalendar calendar(s_, tables);
    for (int rank = 1; rank < 3; ++rank) {
        for (int i = 0; i < RaceTables::races_of(rank); ++i) {
            const RaceEntry* race = tables.race(rank, i);
            if (!race || race->always || !(s_.unlocked_courses() >> race->course & 1u)) continue;
            if (!calendar.won(rank, i) && calendar.held(rank, i)) s_.add_event({SaveState::kEventRace, rank, i, {}});
        }
    }
}

void NewDay::sponsors_pay(const RaceTables& tables)
{
    if (s_.day() % kPayDays != 0) return;
    int funds = 0;
    for (const int sponsor : SponsorBook(s_).contracts())
        if (sponsor < static_cast<int>(tables.sponsors.size())) funds += tables.sponsors[static_cast<std::size_t>(sponsor)].funds;
    if (funds == 0) return;
    s_.add_money(static_cast<u32>(funds));
    s_.add_event({SaveState::kEventMessage, kPayMessage, funds, {}});
}

void NewDay::step(SaveState& s, const NewDayData& data, u32& seed)
{
    NewDay now(s, seed);
    const bool night = !s.night();
    s.bytes_[SaveState::kNight] = night ? 1 : 0;
    if (!night) s.set_word(SaveState::kDayOffset, s.word(SaveState::kDayOffset) + 1);
    const int setting = s.bytes_[SaveState::kWeatherSetting];
    if (setting < 4) s.bytes_[SaveState::kWeather] = static_cast<u8>(setting);
    if (setting == 4) s.bytes_[SaveState::kWeather] = static_cast<u8>(weather(static_cast<i32>(s.word(SaveState::kDayOffset)), seed));
    if (night) return now.night_courses();

    const auto one_more = [&](u32 at) { s.set_word(at, s.word(at) + 1); };
    for (int c = 0; c < kCourses; ++c)
        if (s.word(SaveState::kUnlockedCourses) >> c & 1u) one_more(kCourseDays + 4u * static_cast<u32>(c));
    for (const int slot : s.garage_slots())
        one_more(SaveState::kGarageRecords + SaveState::kCarRecordBytes * static_cast<u32>(slot) + kCarDays);
    s.set_word(kDayWord, 0);
    s.clear_events();
    data.progress.run(s, data.cars, data.tables);
    data.team.morning(s, seed);
    next_used_stock(s, data.cars, data.used, seed);
    fill_paddocks(s, data.tables, seed);
    SponsorTeam::meet(s);
    now.meet_rivals(data.tables);
    now.announce_races(data.tables);
    now.sponsors_pay(data.tables);
    s.set_word(kStrangerMet, 0);
    if ((static_cast<i32>(s.word(SaveState::kDayOffset)) - 1) % 7 == 0) {
        now.name_the_week(data.tables);
        std::fill_n(s.bytes_.begin() + kWeek, kWeekBytes, u8{0});
    }
    std::fill_n(s.bytes_.begin() + kDayFigures, kDayFiguresBytes, u8{0});
}

void NewDay::first(SaveState& s, const NewDayData& data, u32& seed)
{
    data.progress.run(s, data.cars, data.tables);
    next_used_stock(s, data.cars, data.used, seed);
    fill_paddocks(s, data.tables, seed);
    NewDay(s, seed).night_courses();
}

namespace {

bool with_data(SaveState& save, const Vfs& vfs, const CarDatabase& cars, u32& seed, std::string* error,
               void (*what)(SaveState&, const NewDayData&, u32&))
{
    const auto tables = RaceTables::load(vfs, error);
    const auto progress = tables ? Progress::load(vfs, error) : std::nullopt;
    const auto used = progress ? UsedCarCalendar::load(vfs, error) : std::nullopt;
    const auto team = used ? SponsorTeam::load(vfs, error) : std::nullopt;
    if (!team) return false;
    what(save, {cars, *tables, *progress, *used, *team}, seed);
    return true;
}

} // namespace

bool step_clock(SaveState& save, const Vfs& vfs, const CarDatabase& cars, u32& seed, std::string* error)
{
    return with_data(save, vfs, cars, seed, error, &NewDay::step);
}

bool open_conquest(SaveState& save, const Vfs& vfs, const CarDatabase& cars, u32& seed, std::string* error)
{
    return with_data(save, vfs, cars, seed, error, &NewDay::first);
}

void bring_up_to_date(SaveState& save, const Vfs& vfs, const CarDatabase& cars)
{
    if (!save.conquest_started()) return;
    std::string error;
    if (!Mailbox::mended(save)) {
        if (const auto letters = Mailbox::load(vfs, &error)) Mailbox::mend(save, *letters);
        else TXRD2R_LOG_ERROR("letters: %s", error.c_str());
    }
    u32 seed = 0x5EED0000u + static_cast<u32>(save.day());
    if (Progress::begun(save)) {
        // Nobody is there in the port's saves from before it had the paddocks. Five drivers always are, and never driver 0.
        if (save.paddock(0, 0)[4] <= 0)
            if (const auto tables = RaceTables::load(vfs, &error)) NewDay::fill_paddocks(save, *tables, seed);
        return;
    }
    save.mend_old_save();
    save.clear_used_cars();
    if (!open_conquest(save, vfs, cars, seed, &error)) TXRD2R_LOG_ERROR("the Conquest's events: %s", error.c_str());
}

} // namespace txrd2r
