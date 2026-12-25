// The days of the organised races, their regulations and what a race is started with (docs/formats/race_table.md §2).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "game/car_record.hpp"
#include "game/race_calendar.hpp"
#include "game/race_session.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>

using namespace txrd2r;

namespace {

RaceTables one_race_per_rank(const RaceEntry& race)
{
    RaceTables t;
    t.races.assign(RaceTables::kRaces, RaceEntry{});
    for (RaceEntry& r : t.races) r = race;
    return t;
}

void set(std::vector<u8>& bytes, u32 at, u8 value) { bytes[at] = value; }

CarSpec plain_car()
{
    CarSpec c;
    c.maker = 1;
    c.displacement = 1998;
    c.drive = 1;
    return c;
}

bool enters(int type, int value, const CarSpec& car, const std::vector<u8>& record)
{
    RaceEntry r;
    r.both = true;
    r.conditions[0] = {type, value};
    return car_may_enter(r, car, record);
}

} // namespace

TXRD2R_TEST(race_calendar_days_and_weather)
{
    RaceEntry race;
    race.course = 3;
    // the third day of a week, its second week, its first month, and only when the day is cloudy
    race.days = 1u << 2 | 1u << (7 + 1) | 1u << 11 | 1u << (23 + 1);
    const RaceTables tables = one_race_per_rank(race);
    SaveState save;
    std::vector<u8> bytes = save.bytes();
    set(bytes, SaveState::kDayOffset, 1 + 7 + 2);
    set(bytes, 0xCD8, 1);
    CHECK(save.assign(bytes));
    CHECK(RaceCalendar(save, tables).held(0, 0));
    CHECK(!RaceCalendar(save, tables).held(1, 0)); // not opened yet
    set(bytes, 0xD044, 1);
    CHECK(save.assign(bytes));
    CHECK(RaceCalendar(save, tables).held(1, 0));
    CHECK(!RaceCalendar(save, tables).held(1, 1));
    CHECK(RaceCalendar(save, tables).held_on(3, 1) == std::vector<int>{0});
    CHECK(RaceCalendar(save, tables).held_on(4, 0).empty());
    set(bytes, 0xCD8, 0);
    CHECK(save.assign(bytes));
    CHECK(!RaceCalendar(save, tables).held(0, 0));
    set(bytes, 0xCD8, 1);
    set(bytes, SaveState::kDayOffset, 1 + 7 + 3);
    CHECK(save.assign(bytes));
    CHECK(!RaceCalendar(save, tables).held(0, 0));
}

TXRD2R_TEST(race_calendar_regulations)
{
    std::vector<u8> record = empty_car_record();
    record[0xC4] = 0;
    record[0x11] = 0;
    CarSpec car = plain_car();
    CHECK(enters(0, 0, car, record));
    CHECK(enters(1, 0, car, record) && !enters(1, 1, car, record));
    record[0x11] = 1; // a turbo bolted on
    CHECK(enters(1, 1, car, record));
    CHECK(enters(2, 1, car, record) && !enters(2, 4, car, record));
    CHECK(enters(4, 1, car, record) && !enters(4, 2, car, record));
    CHECK(enters(8, 1, car, record) && !enters(8, 0, car, record));
    car.cylinder_layout = 7;
    car.displacement = 654;
    CHECK(enters(8, 1, car, record) && !enters(8, 0, car, record));
    CHECK(enters(3, 3, car, record));
    CHECK(!enters(7, 0, car, record) && !enters(11, 0, car, record));
    record[0xC4] = 3; // a rival's car has races of its own
    CHECK(enters(7, 0, car, record) && enters(0, 0, car, record) && !enters(2, 1, car, record) && !enters(4, 1, car, record));

    RaceEntry either;
    either.conditions = {{{2, 4}, {8, 1}}};
    record[0xC4] = 0;
    CHECK(car_may_enter(either, car, record));
    either.both = true;
    CHECK(!car_may_enter(either, car, record));
}

TXRD2R_TEST(race_session_of_a_race_and_of_a_trial)
{
    RaceEntry r;
    r.course = 8;
    r.kind = 1;
    r.frames = 3600;
    r.goals = {5000, 4000, 3000, 2000, 1000};
    r.start_gate = 3;
    r.goal_gate = 1;
    const RaceSession race = organised_race(r, 4, false, {2, 10, true, false});
    CHECK(race.run.course == 8 && race.run.direction == 0 && race.run.weather == 2); // snow on this one
    CHECK(race.run.night && !race.run.shift_assist);
    CHECK(race.time_limit == 60000 && race.score_wanted == 5000 && race.rival == -1);
    CHECK(race.purse.index == 4 && race.purse.bonus == 10);

    TrialEntry t;
    t.frames = 1800;
    t.goals = {900, 800, 700, 600, 500};
    const RaceSession trial = trial_race(t, RaceSession::kDriftKind, 2, 5, {2, 10, false, true});
    CHECK(trial.run.course == RaceSession::kGymkhanaLot && trial.run.direction == 1 && trial.run.weather == 1);
    CHECK(trial.time_limit == 30000 && trial.score_wanted == 900 && trial.purse.course == 5);

    // practice: the way round is the order of its two places, and nothing is asked for
    const RaceSession practice = practice_run(3, 7, 2, RaceSession::kBendsKind, {2, 10, false, true});
    CHECK(practice.practice && practice.run.direction == 0 && practice.start_gate == 7 && practice.goal_gate == 2 && practice.kind == 1);
    CHECK(practice.time_limit == 0 && practice.score_wanted == 0 && practice_run(3, 2, 7, 2, {}).run.direction == 1);
}

TXRD2R_DISC_TEST(race_tables_can_be_driven)
{
    std::string error;
    const auto iso = IsoImage::open(test::disc_path(), &error);
    CHECK(iso);
    const auto archive = iso ? BuildArchive::open(*iso, &error) : nullptr;
    CHECK(archive);
    if (!archive) return;
    const auto tables = RaceTables::load(Vfs(*archive), &error);
    CHECK(tables);
    if (!tables) return;
    const SaveState save;
    const RaceCalendar calendar(save, *tables);
    for (int course = 0; course <= 10; ++course) CHECK(calendar.held_on(course, 0).size() == 3); // from the first day on
    for (const RaceEntry& r : tables->races) {
        CHECK(r.start_gate != r.goal_gate && r.start_gate >= 0 && r.goal_gate >= 0);
        CHECK(r.level >= 1 && r.level <= 20);
        CHECK((r.kind == 3 || r.kind == 4) == (r.rival >= 0));
    }
    // Every rival has a car, and a pace near 1 or none, which stands for 1.
    const auto db = CarDatabase::load(Vfs(*archive), &error);
    const auto cars = PresetCars::load(Vfs(*archive), &error);
    REQUIRE(db && cars);
    for (const RaceEntry& r : tables->races) {
        const RaceSession race = organised_race(r, 0, false, {});
        CHECK((race.rival >= 0) == (r.rival >= 0));
        if (race.rival < 0) continue;
        const auto record = cars->record(*db, race.rival);
        REQUIRE(record.size() > 9);
        CHECK(db->car(record[8] | record[9] << 8) != nullptr);
        const DriverEntry& d = tables->drivers[static_cast<std::size_t>(race.rival)];
        CHECK((d.pace == 0 || (d.pace >= 0.8f && d.pace <= 1.05f)) && d.wet_pace == d.pace);
    }
}
