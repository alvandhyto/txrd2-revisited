// What a race leaves in the save (docs/specs/race_rewards.md, docs/formats/race_table.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "formats/race_table.hpp"
#include "game/car_record.hpp"
#include "game/career.hpp"
#include "game/race_records.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <memory>
#include <string>

using namespace txrd2r;

namespace {

struct NewGame { // the disc's tables and a new game with one car
    std::unique_ptr<IsoImage> iso;
    std::unique_ptr<BuildArchive> archive;
    std::optional<CarDatabase> cars;
    std::optional<PartPrices> parts;
    std::optional<RaceTables> tables;
    SaveState save;
    u32 seed = 1;

    bool load()
    {
        std::string error;
        iso = IsoImage::open(test::disc_path(), &error);
        if (!iso) return false;
        archive = BuildArchive::open(*iso, &error);
        if (!archive) return false;
        const Vfs vfs(*archive);
        cars = CarDatabase::load(vfs, &error);
        parts = PartPrices::load(vfs, &error);
        tables = RaceTables::load(vfs, &error);
        if (!cars || !parts || !tables) return false;
        return buy_record(save, *cars, new_car_record(*cars, 0), true);
    }
    Career career() { return Career(save, *cars, *parts, *tables, seed); }
    int first(auto&& wanted) const
    {
        const auto it = std::find_if(tables->drivers.begin(), tables->drivers.end(), wanted);
        return static_cast<int>(it - tables->drivers.begin());
    }
};

RaceReport against(int driver, bool won)
{
    RaceReport r;
    r.terms = RaceReport::Rival;
    r.kind = 3;
    r.driver = driver;
    r.winner = won ? 1 : 2;
    return r;
}

} // namespace

TXRD2R_TEST(purse_places_by_time_and_by_points)
{
    Purse p;
    p.goals = {1000, 2000, 3000, 4000, 5000};
    CHECK(p.place_by_time(1000) == 0);
    CHECK(p.place_by_time(1001) == 1);
    CHECK(p.place_by_time(5001) == 5);
    p.goals = {500, 400, 300, 200, 100};
    p.limit = 60000;
    CHECK(p.place_by_score(60000, 450) == 1);
    CHECK(p.place_by_score(60001, 900) == 5);
    CHECK(p.place_by_score(0, 99) == 5);
    p.prizes = {50, 40, 30, 20, 10};
    CHECK(p.prize(4) == 10);
    CHECK(p.prize(5) == 1);
    CHECK(p.prize(6) == 0);
}

TXRD2R_TEST(career_levels_and_driver_classes)
{
    CHECK(Career::level(0) == 1);
    CHECK(Career::level(3) == 1);
    CHECK(Career::level(4) == 2);
    CHECK(Career::level(9999) == 20);
    CHECK(Career::driver_class(356) == 0);
    CHECK(Career::driver_class(357) == 1);
    CHECK(Career::driver_class(447) == 2);
    CHECK(Career::driver_class(527) == 3);
    CHECK(Career::driver_class(510) == 4);
}

TXRD2R_TEST(record_list_keeps_ten_and_puts_equals_behind)
{
    SaveState save;
    RecordBook book(save);
    book.clear();
    TimeAttackRun run;
    run.kind = 2;
    run.course = 3;
    run.wall_hits = 1;
    run.times.count = 1;
    for (int i = 0; i < 12; ++i) {
        run.car = i;
        run.times.values[0] = 60000 + 1000 * (i % 6);
        book.finish(run);
    }
    const auto list = book.times(3, 0, 0);
    REQUIRE(list.has_value());
    const auto entries = list->entries();
    REQUIRE(entries.size() == 10);
    CHECK(entries[0].car == 0);
    CHECK(entries[1].car == 6);
    CHECK(entries[9].car == 10);
    CHECK(list->best_parts().values[0] == 60000);
    CHECK(book.times(3, 1, 0)->entries().empty());
    CHECK(book.scores(3, 0, 0)->entries().empty());
    CHECK(!book.times(19, 0, 0));
    CHECK(book.times(RecordBook::kPark, 9, 2));
}

TXRD2R_TEST(time_attack_points)
{
    SaveState save;
    RecordBook book(save);
    book.clear();
    TimeAttackRun run;
    run.kind = 8;
    run.course = 12;
    run.scores.count = 2;
    run.scores.values = {300, 200};
    run.goal_score = 500;
    run.goal_points = 7;
    CHECK(book.finish(run) == 1 + 5 + 7 + 5); // finished, the best, the goal, no wall
    CHECK(book.finish(run) == 1 + 7 + 5);     // equal is not better
    run.wall_hits = 2;
    run.scores.values = {100, 0};
    CHECK(book.finish(run) == 1);
    CHECK(book.points() == 32);
    run.wall_hits = 0;
    run.course = 0;
    CHECK(book.points_for(run) == 1 + 5 + 15);
    run.kind = 1;
    run.course = RecordBook::kPark;
    run.best_bend = 4321;
    run.times_bettered = 3;
    CHECK(book.finish(run) == 1 + 6 + 5 + 1);
    CHECK(book.best_bend() == 4321);
}

TXRD2R_DISC_TEST(race_tables_of_the_disc)
{
    NewGame g;
    REQUIRE(g.load());
    CHECK(g.tables->races.size() == 73);
    CHECK(g.tables->sponsors.size() == 40);
    CHECK(g.tables->race(0, 32) != nullptr);
    CHECK(g.tables->race(0, 33) == nullptr);
    CHECK(g.tables->race(2, 9) != nullptr);
    for (const DriverEntry& d : g.tables->drivers)
        if (d.kind == 1) CHECK(g.tables->leader(d.team) >= 0); // every member has a leader
}

TXRD2R_DISC_TEST(career_first_win_and_second_win_of_a_race)
{
    NewGame g;
    REQUIRE(g.load());
    const auto it = std::find_if(g.tables->races.begin(), g.tables->races.end(), [](const RaceEntry& r) { return r.reward_kind == 2; });
    REQUIRE(it != g.tables->races.end());
    constexpr std::array<int, 3> kFirst{0, RaceTables::kRankTwo, RaceTables::kRankThree};
    const int index = static_cast<int>(it - g.tables->races.begin()) - kFirst[static_cast<std::size_t>(it->rank)];
    RaceReport r;
    r.kind = 3;
    Purse p = race_purse(*it, index, false, 5);
    p.kind = 3; // won by coming first
    const u32 money = g.save.money(), sponsors = 5u * static_cast<u32>(it->rank + 1);
    auto out = g.career().finish(r, p);
    CHECK(g.save.money() == money + sponsors); // the part, and the sponsors' pay
    CHECK(g.save.part_count(it->reward) == 1);
    REQUIRE(!out.news.empty());
    CHECK(out.news[0] == (CareerNews{CareerNews::Prize, CareerNews::PartWon, it->reward, std::nullopt}));

    p.prizes[0] = 20;
    out = g.career().finish(r, p);
    CHECK(g.save.money() == money + 2 * sponsors + 20);
    CHECK(g.save.part_count(it->reward) == 1);
}

TXRD2R_DISC_TEST(career_a_driver_beaten_twice_and_a_stage_marked)
{
    NewGame g;
    REQUIRE(g.load());
    const int driver = g.first([](const DriverEntry& d) { return d.kind == 0 && d.stake_kind == 4 && d.course <= 1; });
    REQUIRE(driver < RaceTables::kDrivers);
    const DriverEntry& d = g.tables->drivers[static_cast<std::size_t>(driver)];
    const u32 money = g.save.money();
    CHECK(g.career().stake(driver).gain == d.stake);
    g.career().finish(against(driver, true));
    CHECK(g.save.money() == money + static_cast<u32>(d.stake));
    CHECK(g.career().stake(driver).gain == d.money);
    g.career().finish(against(driver, true));
    CHECK(g.save.money() == money + static_cast<u32>(d.stake + d.money));

    // Five losses to one who was never beaten mark the stage: money stakes are halved from there on.
    const int other = g.first([&](const DriverEntry& x) { return &x != &d && x.kind == 0 && x.stake_kind == 4 && x.course <= 1; });
    REQUIRE(other < RaceTables::kDrivers);
    const int full = g.career().stake(other).loss;
    for (int i = 0; i < 5; ++i) g.career().finish(against(other, false));
    CHECK(g.career().stake(other).loss == full / 2);
}
