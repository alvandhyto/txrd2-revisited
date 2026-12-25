#include "game/race_calendar.hpp"

#include "formats/car_db.hpp"
#include "game/tuned_spec.hpp"

#include <algorithm>
#include <array>

namespace txrd2r {

namespace {

// Offsets in the save state, by rank
constexpr std::array<u32, 3> kOpened{0, 0xD044, 0xD048}, kWon{0xD04C, 0xD054, 0xD058};
constexpr u32 kWonTrials = 0xD05C, kWonGymkhanas = 0xD088, kPoints = 0xD0B4;

constexpr int kRivalCar = 3, kNoMaker = 17, kRotary = 7; // a record's state; the database's maker and cylinders
constexpr std::size_t kStateByte = 0xC4, kBoltOnTurbo = 0x11;

template <std::size_t N> bool one_of(const std::array<int, N>& ids, int id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }

// The lists of cars a race can ask for
bool in_group(int group, int id)
{
    constexpr std::array kFirst{154, 152, 150, 149, 148, 147, 142}, kSecond{153, 151, 146, 145, 144, 143, 141};
    switch (group) {
    case 0: return one_of(kFirst, id);
    case 1: return one_of(kSecond, id);
    case 2: return id >= 82 && id <= 93;
    case 3: return id >= 96 && id <= 100;
    default: return false;
    }
}

bool has_cylinders(int wanted, int layout)
{
    switch (wanted) {
    case 0: return layout <= 2;
    case 1: return layout == 5 || layout == 6;
    case 2: return layout == 3 || layout == 4;
    case 3: return layout == kRotary;
    default: return false;
    }
}

bool in_class(int wanted, int value, int first, int second) // below the first, between them, from the second on
{
    return wanted == 0 ? value < first : wanted == 1 ? value >= first && value < second : wanted == 2 && value >= second;
}

bool fits(RaceEntry::Condition c, const CarSpec& car, const std::vector<u8>& record) // 0x231FB0
{
    const int state = record[kStateByte], id = record[8] | record[9] << 8;
    if (c.type == 0) return true;
    if (c.type == 4) return state != kRivalCar && car.maker == c.value;
    if (c.type == 7) return state == kRivalCar;
    if (state == kRivalCar || car.maker == kNoMaker) return false;
    switch (c.type) {
    case 1: return static_cast<int>(record[kBoltOnTurbo] == 1 || car.aspiration != 0) == c.value;
    case 2: return car.drive == c.value;
    case 3: return has_cylinders(c.value, car.cylinder_layout);
    case 5: return in_class(c.value, static_cast<int>(tuned_spec(car, record).weight), 1000, 1500);
    case 6: return in_group(c.value, id);
    case 8: // a rotary engine counts as one of the middle, whatever its size
        return car.cylinder_layout == kRotary ? c.value == 1 : in_class(c.value, car.displacement, 1000, 3000);
    case 9: return c.value <= 1 && static_cast<int>(tuned_spec(car, record).power) >= (c.value == 0 ? 350 : 500);
    case 10: return c.value <= 1 && static_cast<int>(tuned_spec(car, record).torque_tenths) / 10 >= (c.value == 0 ? 45 : 50);
    case 11: return car.maker >= 9 && car.maker <= 16;
    default: return false;
    }
}

} // namespace

bool RaceCalendar::held(int rank, int index) const
{
    const RaceEntry* race = tables_.race(rank, index);
    if (!race || (rank > 0 && !bit(kOpened[static_cast<std::size_t>(rank)], index))) return false;
    if (race->always) return true;
    constexpr int kWeek = 7, kMonth = 28;
    const int day = s_.day() - 1, weather = s_.weather();
    const auto on = [&](int n) { return (race->days >> n & 1u) != 0; };
    return on(day % kWeek) && on(7 + day / kWeek % 4) && on(11 + day / kMonth % 12) && weather < 4 && on(23 + weather);
}

std::vector<int> RaceCalendar::held_on(int course, int rank) const
{
    std::vector<int> out;
    for (int i = 0; i < RaceTables::races_of(rank); ++i)
        if (tables_.race(rank, i)->course == course && held(rank, i)) out.push_back(i);
    return out;
}

bool RaceCalendar::won(int rank, int index) const
{
    return index >= 0 && index < RaceTables::races_of(rank) && bit(kWon[static_cast<std::size_t>(rank)], index);
}

bool RaceCalendar::trial_won(int kind, int course, int index) const
{
    return index >= 0 && bit((kind == 7 ? kWonGymkhanas : kWonTrials) + 4u * static_cast<u32>(course), index);
}

int RaceCalendar::points() const { return static_cast<int>(s_.word(kPoints)); }

int RaceCalendar::first_on(int course, int rank) const
{
    for (int i = 0; i < RaceTables::races_of(rank); ++i)
        if (tables_.race(rank, i)->course == course) return i;
    return -1;
}

bool car_may_enter(const RaceEntry& race, const CarSpec& car, const std::vector<u8>& record)
{
    if (record.size() <= kStateByte) return false;
    const bool first = fits(race.conditions[0], car, record), second = fits(race.conditions[1], car, record);
    return race.both ? first && second : first || second;
}

int trial_level(int course)
{
    constexpr std::array kLevelOf{0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 4};
    return course >= 0 && course < static_cast<int>(kLevelOf.size()) ? kLevelOf[static_cast<std::size_t>(course)] : 0;
}

int race_weather(int save_weather, int course)
{
    const bool snows = course == 8 || course == 9;
    switch (save_weather) {
    case 1: return 3;
    case 2: return snows ? 2 : 1;
    case 3: return snows ? 5 : 4;
    default: return 0;
    }
}

} // namespace txrd2r
