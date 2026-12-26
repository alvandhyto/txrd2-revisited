// Day and night in the Conquest and what comes with them (docs/specs/progress.md). Every number here was the game's own
// routines' result too.
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "formats/race_table.hpp"
#include "game/new_day.hpp"
#include "game/progress.hpp"
#include "game/race_calendar.hpp"
#include "game/sponsor_team.hpp"
#include "game/sponsors.hpp"
#include "game/used_stock.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <string>

using namespace txrd2r;

namespace {

constexpr u32 kDrivers = 0x49CC;

int waiting_drivers(const SaveState& s)
{
    int n = 0;
    for (u32 i = 0; i < 457; ++i) n += s.bytes()[kDrivers + 6 * i + 4] != 0;
    return n;
}

} // namespace

TXRD2R_DISC_TEST(conquest_days_and_nights)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    const auto tables = RaceTables::load(vfs, &error);
    const auto progress = Progress::load(vfs, &error);
    const auto used = UsedCarCalendar::load(vfs, &error);
    const auto team = SponsorTeam::load(vfs, &error);
    REQUIRE(db && tables && progress && used && team);
    const NewDayData data{*db, *tables, *progress, *used, *team};

    SaveState s;
    s.start_conquest("TEST");
    CHECK(!Progress::begun(s) && s.titles() == (std::array<int, 2>{20, 20}));
    u32 seed = 7;
    NewDay::first(s, data, seed);
    CHECK(Progress::begun(s) && !s.used_cars().empty() && (s.unlocked_courses() & 3u) == 3u);
    const int at_first = waiting_drivers(s);
    CHECK(s.bytes()[kDrivers + 6 * 13 + 4] == 1 && s.bytes()[kDrivers + 6 * 14 + 4] == 1);

    // the guide says each thing once: first of all how to get a car
    progress->tell(s);
    const auto welcome = s.first_event(SaveState::kEventMessage);
    CHECK(welcome && welcome->first == 0 && s.message_shown(0));
    s.remove_first_event(SaveState::kEventMessage);
    progress->tell(s);
    CHECK(!s.has_event(SaveState::kEventMessage));

    // a night is the same day's; the morning after it is another
    std::array<int, 4> weather{};
    for (int step = 0; step < 112; ++step) {
        const bool was_night = s.night();
        const int day = s.day();
        NewDay::step(s, data, seed);
        CHECK(s.night() == !was_night && s.day() == day + (was_night ? 1 : 0));
        CHECK(s.weather() >= 0 && s.weather() <= 3);
        ++weather[static_cast<std::size_t>(s.weather())];
        // nobody raced for a week: ranks far down, but for the first days
        if (s.day() > 8) CHECK(s.titles()[0] >= 11 && s.titles()[0] <= 53);
    }
    CHECK(weather[0] > 60 && s.day() == 57);
    CHECK(waiting_drivers(s) >= at_first);

    // the same seed gives the same weather
    u32 a = 99, b = 99;
    for (int day = 1; day < 400; ++day) CHECK(NewDay::weather(day, a) == NewDay::weather(day, b));

    // an old save of the port, without anything of the kind, gets what a new game has; and only once
    SaveState old;
    std::vector<u8> bytes = old.bytes();
    bytes[0] = 1;
    bytes[SaveState::kDayOffset] = 4;
    REQUIRE(old.assign(bytes));
    bring_up_to_date(old, vfs, *db);
    CHECK(Progress::begun(old) && old.day() == 4 && !old.weather_is_set() && old.titles()[0] == 20);
    const std::vector<u8> once = old.bytes();
    bring_up_to_date(old, vfs, *db);
    CHECK(old.bytes() == once);
}

TXRD2R_DISC_TEST(morning_news)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    const auto tables = RaceTables::load(vfs, &error);
    const auto progress = Progress::load(vfs, &error);
    const auto used = UsedCarCalendar::load(vfs, &error);
    const auto team = SponsorTeam::load(vfs, &error);
    REQUIRE(db && tables && progress && used && team);
    const NewDayData data{*db, *tables, *progress, *used, *team};

    SaveState s;
    s.start_conquest("TEST");
    u32 seed = 3;
    NewDay::first(s, data, seed);
    std::vector<u8> bytes = s.bytes();
    for (u32 i = 0; i < 4; ++i) bytes[SaveState::kUnlockedCourses + i] = static_cast<u8>(0x1FFFFF >> 8 * i); // every course
    REQUIRE(s.assign(bytes));
    SponsorBook(s).sign(2);
    SponsorBook(s).sign(7);
    const int funds = tables->sponsors[2].funds + tables->sponsors[7].funds;
    REQUIRE(funds > 0);

    int cars = 0, races = 0, pays = 0, guests = 0;
    for (int step = 0; step < 120; ++step) {
        const u32 money = s.money();
        NewDay::step(s, data, seed);
        const auto events = s.events();
        if (s.night()) continue;
        const RaceCalendar calendar(s, *tables);
        for (const auto& e : events) {
            if (e.type == SaveState::kEventUsedCar) { // a car worth telling, found by its place
                ++cars;
                CHECK(*e.first != 0 && *e.first != 4 && *e.first != 6);
                CHECK(s.used_record(*e.second)[SaveState::kUsedKind] == *e.first && s.used_record(*e.second)[SaveState::kUsedPlace] == *e.second);
            } else if (e.type == SaveState::kEventRace) {
                ++races;
                CHECK((*e.first == 1 || *e.first == 2) && calendar.held(*e.first, *e.second) && !tables->race(*e.first, *e.second)->always);
            } else if (e.type == SaveState::kEventMessage && e.first == 11) {
                ++pays;
                CHECK(s.day() % 15 == 0 && e.second == funds && s.money() == money + static_cast<u32>(funds));
            }
        }
        for (int course = 0; course < SaveState::kPaddockCourses; ++course) {
            for (int rank = 0; rank < SaveState::kPaddockRanks; ++rank) {
                const auto seen = s.paddock(course, rank);
                const bool race = rank > 0 && !calendar.held_on(course, rank).empty();
                for (std::size_t i = 0; i < seen.size(); ++i) {
                    if (seen[i] < 0) continue;
                    const DriverEntry& d = tables->drivers[static_cast<std::size_t>(seen[i])];
                    guests += (d.ways & 0x40) == 0;
                    CHECK(i < 5 && d.course == course && std::ranges::count(seen, seen[i]) == 1);
                    CHECK((d.ways & 0x40) != 0 || (race && (d.ways & (rank == 1 ? 0x80 : 0x100)) != 0));
                }
                CHECK(seen[0] >= 0 && seen[4] >= 0);
            }
        }
        CHECK(s.day() % 15 == 0 || s.money() == money);
    }
    CHECK(s.day() == 61 && pays == 4 && races > 0 && cars > 0 && guests > 0);
}
