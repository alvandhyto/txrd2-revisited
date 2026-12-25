#include "game/parking.hpp"

#include "base/c_random.hpp"

#include <algorithm>
#include <bit>

namespace txrd2r {

namespace {

constexpr u32 kDayBit = 1u << 27, kNightBit = 1u << 28;
constexpr int kFirstInvitation = 397, kInvitations = 40; // the sponsors' test drivers

int nth_place(u32 set, int n)
{
    for (; n > 0; --n) set &= set - 1;
    return std::countr_zero(set);
}

} // namespace

bool ParkingBoard::about(const SaveState& save, const DriverEntry& driver)
{
    const int day = save.day() - 1;
    if ((driver.days & (save.night() ? kNightBit : kDayBit)) == 0) return false;
    if ((driver.days >> (day % 7) & 1u) == 0) return false;
    if ((driver.days >> (7 + day / 7 % 4) & 1u) == 0) return false;
    if ((driver.days >> (11 + day / 28 % 12) & 1u) == 0) return false;
    if (save.weather() <= 3 && (driver.days >> (23 + save.weather()) & 1u) == 0) return false;
    if (save.fans() < driver.standing) return false;
    constexpr u32 kLoanCar = 0x3880, kCarOfRecord = 8; // the record that stands in for a garage car
    const int car = save.current_car() < 0 ? save.half(kLoanCar + kCarOfRecord) : save.garage_car(save.current_car()).car;
    return std::ranges::any_of(driver.for_cars, [&](int c) { return c == -1 || c == car; });
}

int ParkingBoard::members(int team) const
{
    return static_cast<int>(std::count_if(tables_.drivers.begin(), tables_.drivers.begin() + RaceTables::kDrivers,
                                          [&](const DriverEntry& d) { return d.team == team; }));
}

void ParkingBoard::add(Group group, int driver)
{
    auto& set = groups_[group];
    const auto at = static_cast<std::size_t>(driver);
    const int kind = driver < RaceTables::kDrivers ? row(driver).kind : 0;
    if (kind != 1 && kind != 2) {
        set.set(at);
        return;
    }
    // A team stands together until its head is beaten; it comes with the head, not with a member
    const int team = row(driver).team;
    if (beaten(tables_.leader(team))) {
        set.set(at);
    } else if (kind == 2) {
        for (int d = 0; d < RaceTables::kDrivers; ++d)
            if (row(d).team == team) set.set(static_cast<std::size_t>(d));
    }
}

bool ParkingBoard::ask(int driver)
{
    const auto entry = [](int i) { return kAsked + 4u * static_cast<u32>(i); };
    const int count = static_cast<i32>(s_.word(entry(kMostAsked)));
    for (int i = 0; i < std::min(count, kMostAsked); ++i)
        if (static_cast<i32>(s_.word(entry(i))) == driver) return true;
    if (count >= kMostAsked) return false;
    s_.set_word(entry(count), static_cast<u32>(driver));
    s_.set_word(entry(kMostAsked), static_cast<u32>(count + 1));
    return true;
}

void ParkingBoard::gather(int course)
{
    constexpr u32 kChances = 0xCD4, kStrangerCourse = 0x5835, kStrangerCount = 0x5838, kStrangerMet = 0x5840;
    constexpr u32 kInvited = 0xCE44, kSigned = 0xCE4C;

    if ((s_.word(kChances) & 7u) != 0 && s_.bytes_[kStrangerCourse] == course && s_.word(kStrangerMet) == 0)
        add(Sure, static_cast<i32>(s_.word(kStrangerCount)) % 21 == 20 ? kStranger + 1 : kStranger);

    for (int i = 0; i < kInvitations; ++i) {
        const int driver = kFirstInvitation + i;
        if (row(driver).course == course && marked(kInvited, i) && !marked(kSigned, i) && about(s_, row(driver)))
            add(Rivals, driver);
    }

    for (const SaveState::Event& e : s_.events())
        if (e.type == SaveState::kEventChallenge && e.first == course && e.second == static_cast<int>(s_.night()) && e.third)
            add(row(*e.third).kind == 2 ? Teams : Sure, *e.third);

    for (int driver = RaceTables::kDrivers - 1; driver >= 0; --driver) {
        if (row(driver).course != course) continue;
        const SaveState::Tally today = s_.battles_today(driver);
        if (today.won > 0) continue;
        // Some don't come twice in a day
        constexpr std::array<int, 5> kOnceADay{3, 4, 6, 14, 15};
        if (today.lost > 0 && !beaten(driver) && std::ranges::find(kOnceADay, row(driver).kind) != kOnceADay.end()) continue;

        // Of a team, it is the head who decides
        const int kind = row(driver).kind;
        const int asking = kind == 1 ? tables_.leader(row(driver).team) : driver;
        const DriverEntry& who = row(asking);
        if (beaten(asking)) {
            if ((who.days & (s_.night() ? kNightBit : kDayBit)) != 0) add(Beaten, driver);
            continue;
        }
        if (!about(s_, who) || s_.bytes_[state(asking) + 4] == 0) continue;
        if ((who.ways & 0x20u) != 0) add(who.kind == 2 ? Teams : Sure, driver);
        else if ((who.ways & 1u) != 0 && ask(asking)) add(kind == 1 || kind == 2 ? Teams : Rivals, asking);
    }
}

void ParkingBoard::place(u32& seed)
{
    // The three places a lot has, one of ten sets; and the four of a team of four
    constexpr std::array<u32, 10> kSets{0x13, 0x15, 0x19, 0x23, 0x25, 0x26, 0x29, 0x2A, 0x31, 0x32};
    constexpr u32 kFourPlaces = 0x33;
    std::array<u32, kLots> free;
    for (u32& f : free) f = kSets[static_cast<std::size_t>(next_random(seed)) % kSets.size()];
    const auto at = [](int lot, int place) { return kBoard + 4u * static_cast<u32>(kPlaces * lot + place); };
    for (int i = 0; i < kLots * kPlaces; ++i) s_.set_word(at(0, i), ~0u);

    const auto empty = [&](int lot) {
        return std::ranges::all_of(ParkingBoard::lot(s_, lot), [](int d) { return d == -1; });
    };
    const auto full = [](u32 places) { return places == 0; };

    // Ours: the original looks for a place forever when there is none for somebody who has to stand somewhere. Here
    // whoever finds none stays away.
    int left = kDrawn, lot = 0;
    for (int g = Sure; g < Groups; ++g) {
        auto& group = groups_[static_cast<std::size_t>(g)];
        if (g > Sure) lot = 0;
        while (group.any()) {
            const int count = static_cast<int>(group.count());
            int n = g == Teams ? count - 1 : next_random(seed) % count; // a team's head is its last row
            int driver = 0;
            while (!group.test(static_cast<std::size_t>(driver)) || n-- > 0) ++driver;

            if (g == Teams && row(driver).kind == 2) {
                bool any = false;
                for (int l = 0; l < kLots; ++l) any = any || empty(l);
                if (!any) break;
                lot = next_random(seed) % kLots;
                if (!empty(lot)) continue;
                if (members(row(driver).team) == 4) free[static_cast<std::size_t>(lot)] = kFourPlaces;
            } else if (g != Teams) {
                if (std::ranges::all_of(free, full)) break;
                lot = next_random(seed) % kLots;
            }
            u32& places = free[static_cast<std::size_t>(lot)];
            if (full(places)) {
                if (g == Teams) break;
                continue;
            }
            const int place = nth_place(places, next_random(seed) % std::popcount(places));
            s_.set_word(at(lot, place), static_cast<u32>(driver));
            places &= ~(1u << place);
            group.reset(static_cast<std::size_t>(driver));
            if (--left <= 0 && g >= Rivals) return;
        }
    }
}

void ParkingBoard::fill(SaveState& save, const RaceTables& tables, int course, u32& seed)
{
    if (tables.drivers.size() < static_cast<std::size_t>(kStranger)) return;
    ParkingBoard board(save, tables);
    board.gather(course);
    board.place(seed);
}

ParkingBoard::Lot ParkingBoard::lot(const SaveState& save, int lot)
{
    Lot out;
    for (int i = 0; i < kPlaces; ++i)
        out[static_cast<std::size_t>(i)] = static_cast<i32>(save.word(kBoard + 4u * static_cast<u32>(kPlaces * lot + i)));
    return out;
}

void ParkingBoard::remove(SaveState& save, int driver)
{
    for (u32 i = 0; i < kLots * kPlaces; ++i) {
        if (static_cast<i32>(save.word(kBoard + 4 * i)) != driver) continue;
        save.set_word(kBoard + 4 * i, ~0u);
        return;
    }
}

ParkingBoard::Past ParkingBoard::past(const SaveState& save, int driver)
{
    if (driver < 0 || driver >= RaceTables::kDrivers) return {};
    constexpr u32 kLostTo = 0xCA0;
    const u32 at = state(driver);
    return {save.half(at), save.half(at + 2), save.bytes_[at + 4], (save.word(kLostTo + 4u * static_cast<u32>(driver >> 5)) >> (driver & 31) & 1u) != 0};
}

void ParkingBoard::look(SaveState& save, int driver)
{
    // 0x269790
    constexpr u32 kSponsorSeen = 0xCE4C, kUnknownSeen = 0x5840;
    if (driver >= 0 && driver < RaceTables::kDrivers) {
        u8& known = save.bytes_[state(driver) + 4];
        known = std::max<u8>(known, 2);
    } else if (driver >= kFirstInvitation && driver < kFirstInvitation + kInvitations) {
        const int n = driver - kFirstInvitation;
        const u32 at = kSponsorSeen + 4u * static_cast<u32>(n >> 5);
        save.set_word(at, save.word(at) | 1u << (n & 31));
    } else if (driver >= kStranger) {
        save.set_word(kUnknownSeen, 1);
    }
}

ParkingBoard::Unknown ParkingBoard::unknown(const SaveState& save)
{
    constexpr u32 kRecord = 0x575C, kRaceKind = 0x5837, kNumber = 0x5838;
    const auto from = save.bytes_.begin() + kRecord;
    return {static_cast<i32>(save.word(kNumber)), save.bytes_[kRaceKind], {from, from + SaveState::kCarRecordBytes}};
}

int ParkingBoard::sponsors(const SaveState& save)
{
    constexpr u32 kWon = 0xCE54;
    return std::popcount(save.word(kWon)) + std::popcount(save.word(kWon + 4) & 0xFFu);
}

} // namespace txrd2r
