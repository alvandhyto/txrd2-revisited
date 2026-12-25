// Day and night in the Conquest and what comes with them (docs/specs/progress.md). Every number here was the game's own
// routines' result too.
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "formats/race_table.hpp"
#include "game/new_day.hpp"
#include "game/progress.hpp"
#include "game/used_stock.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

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
    REQUIRE(db && tables && progress && used);
    const NewDayData data{*db, *tables, *progress, *used};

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
