// The board of the parking areas and the races that start there (docs/specs/parking.md §1, §5), on made-up drivers.
// Also the lots as they are drawn (docs/formats/parking_lot.md).
#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "formats/parking_lot.hpp"
#include "game/parking.hpp"
#include "game/race_session.hpp"
#include "render/car_scene.hpp"
#include "render/course_scene.hpp"
#include "test.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>

using namespace txrd2r;

namespace {

constexpr u32 kAlways = 0x1FFFFFFF;

RaceTables drivers_of(int course)
{
    RaceTables t;
    t.drivers.resize(529);
    for (DriverEntry& d : t.drivers) {
        d.days = kAlways;
        d.ways = 1;
        d.course = course + 1;
    }
    return t;
}

SaveState save_where(const std::vector<int>& known)
{
    SaveState s;
    s.reset_conquest();
    s.start_conquest("TEST");
    std::vector<u8> b = s.bytes();
    for (int d : known) b[0x49CCu + 6u * static_cast<u32>(d) + 4] = 1;
    s.assign(b);
    return s;
}

std::vector<int> all_on(const SaveState& s)
{
    std::vector<int> out;
    for (int l = 0; l < ParkingBoard::kLots; ++l)
        for (int d : ParkingBoard::lot(s, l))
            if (d >= 0) out.push_back(d);
    return out;
}

} // namespace

TXRD2R_TEST(parking_takes_ten_of_many)
{
    RaceTables t = drivers_of(3);
    std::vector<int> known;
    for (int d = 20; d < 50; ++d) {
        t.drivers[static_cast<std::size_t>(d)].course = 3;
        known.push_back(d);
    }
    SaveState s = save_where(known);
    u32 seed = 1;
    ParkingBoard::fill(s, t, 3, seed);
    const std::vector<int> who = all_on(s);
    // only ten a day are asked, from the last on
    CHECK(who.size() == 10);
    CHECK(std::set<int>(who.begin(), who.end()).size() == who.size());
    CHECK(std::ranges::all_of(who, [](int d) { return d >= 40 && d < 50; }));
    ParkingBoard::remove(s, who.front());
    CHECK(all_on(s).size() == 9);
}

TXRD2R_TEST(parking_keeps_a_team_together)
{
    RaceTables t = drivers_of(0);
    for (std::size_t d = 10; d < 14; ++d) {
        t.drivers[d].course = 0;
        t.drivers[d].team = 5;
        t.drivers[d].kind = d == 13 ? 2 : 1;
    }
    for (u32 seed = 1; seed < 40; ++seed) {
        SaveState s = save_where({13});
        u32 r = seed;
        ParkingBoard::fill(s, t, 0, r);
        CHECK(all_on(s).size() == 4);
        int lots = 0;
        for (int l = 0; l < ParkingBoard::kLots; ++l) {
            const auto lot = ParkingBoard::lot(s, l);
            if (std::ranges::count(lot, -1) == ParkingBoard::kPlaces) continue;
            ++lots;
            CHECK(lot[2] == -1 && lot[3] == -1);
        }
        CHECK(lots == 1);
    }
}

TXRD2R_TEST(parking_asks_the_hour_the_fans_and_the_car)
{
    SaveState s = save_where({});
    DriverEntry d;
    d.days = kAlways;
    CHECK(ParkingBoard::about(s, d));
    d.days = kAlways & ~(1u << 27); // not by day
    CHECK(!ParkingBoard::about(s, d));
    d.days = kAlways;
    d.standing = 100;
    CHECK(!ParkingBoard::about(s, d));
    d.standing = 0;
    d.for_cars = {40, 40, 40, 40, 40};
    CHECK(!ParkingBoard::about(s, d));
}

TXRD2R_TEST(parking_races_a_team_in_a_row)
{
    RaceTables t = drivers_of(0);
    for (std::size_t d = 30; d < 33; ++d) {
        t.drivers[d].team = 4;
        t.drivers[d].kind = d == 32 ? 2 : 1;
        t.drivers[d].start_gate = 9;
        t.drivers[d].goal_gate = static_cast<int>(d) - 30;
    }
    const SaveState s = save_where({30, 31, 32});
    RaceSession r = rival_race(t, s, 32, {});
    CHECK(r.driver == 30 && r.after.size() == 2 && r.start_gate == 9 && r.goal_gate == 0 && !r.early_end);
    CHECK(!next_race(r)); // not run yet
    r.report.emplace().winner = 2;
    CHECK(!next_race(r));
    r.report->winner = 1;
    r.report->life = 5000;
    auto next = next_race(r);
    REQUIRE(next);
    CHECK(next->driver == 31 && next->life == 9000 && next->after.size() == 1 && next->earlier.size() == 1);
    next->report.emplace().winner = 1;
    next->report->life = 11000;
    next = next_race(*next);
    REQUIRE(next);
    CHECK(next->driver == 32 && next->life == 12000 && next->after.empty() && next->earlier.size() == 2);

    std::vector<u8> beaten = s.bytes();
    beaten[0x49CCu + 6u * 32u + 2] = 1;
    SaveState later;
    later.assign(beaten);
    r = rival_race(t, later, 32, {});
    CHECK(r.driver == 32 && r.after.empty());
}

TXRD2R_TEST(parking_races_a_friend_afterwards)
{
    RaceTables t = drivers_of(0);
    t.drivers[41].ways = 0x10;
    const RaceSession r = rival_race(t, save_where({40}), 40, {});
    REQUIRE(r.after.size() == 1);
    CHECK(r.driver == 40 && r.early_end && r.after[0].driver == 41 && !r.after[0].early_end);
}

TXRD2R_TEST(parking_race_is_easier_after_a_loss)
{
    RaceTables t = drivers_of(0);
    DriverEntry& d = t.drivers[50];
    d.race_kind = 5;
    d.limit = 6000;
    d.easy_limit = 7200;
    const SaveState s = save_where({50});
    const RaceSession first = rival_race(t, s, 50, {});
    CHECK(!first.easier && first.kind == 5 && first.time_limit == 100000);
    std::vector<u8> b = s.bytes();
    b[0xCA0 + 4 + 2] |= 1u << 2; // driver 50 of the bits of those lost to
    SaveState lost;
    lost.assign(b);
    const RaceSession again = rival_race(t, lost, 50, {});
    CHECK(again.easier && again.time_limit == 120000);
}

TXRD2R_TEST(parking_strangers_race_the_whole_course)
{
    const RaceTables t = drivers_of(0);
    const RaceSession r = rival_race(t, save_where({}), 450, {});
    CHECK(r.kind == 4 && r.run.direction == 0 && r.start_gate == 9 && r.goal_gate == 0 && r.rival == 450 && r.after.empty());
}

TXRD2R_TEST(parking_boss_is_introduced_once)
{
    RaceTables t = drivers_of(2);
    t.drivers[31].kind = 9;
    RaceSetting day;
    day.course = 2;
    const SaveState s = save_where({31});
    CHECK(rival_race(t, s, 31, day).movie == 27);
    std::vector<u8> b = s.bytes();
    b[0x49CCu + 6u * 31u] = 1; // met and lost to
    SaveState met;
    met.assign(b);
    CHECK(rival_race(t, met, 31, day).movie == -1);
}

TXRD2R_TEST(parking_lot_files)
{
    CHECK(LotSetting::of_course(0, false, 0, 0).entry() == 18735);
    CHECK(LotSetting::of_course(1, false, 3, 4).entry() == 18744);
    CHECK(LotSetting::of_course(8, true, 5, 1).entry() == 18811);
    CHECK(LotSetting::of_course(12, true, 5, 1).entry() == 18816);
    const LotSetting garage{5, false, 0, 0};
    CHECK(garage.entry() == 18820);
}

// Every lot there is, by all times of day and weathers: light from above, a camera before every place, and something to draw.
TXRD2R_DISC_TEST(parking_lots_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc && disc->release);
    if (std::string(disc->release->id) != "us") return;
    const auto exe = ExeImage::load(*iso, *disc, &error);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(exe && archive);
    const Vfs vfs(*archive);
    std::set<int> built, sunny;
    for (int area = 0; area < 6; ++area)
        for (int n = 0; n < (area < 4 ? 60 : area == 4 ? 5 : 1); ++n) {
            const LotSetting s{area, n >= 30, n / 5 % 6, n % 5};
            const auto lot = load_parking_lot(vfs, *exe, s, &error);
            REQUIRE(lot);
            CHECK(lot->places.size() == (area == 5 ? 7u : 6u));
            CHECK(lot->cameras.size() == (area < 3 ? 6u : 7u));
            CHECK(lot->air.to_sun()[1] > 0.4F);
            const float far = lot->air.fog[CourseAtmosphere::MainView].draw_distance;
            CHECK(far == 300 || (area == 2 && far == 150));
            for (std::size_t i = 0; i < 6; ++i) {
                const Vec3 &eye = lot->cameras[i].eye, &at = lot->places[i].at;
                CHECK(eye[2] - at[2] > 4 && eye[2] - at[2] < 9 && std::abs(eye[0] - at[0]) < 8); // the cars face +z
                CHECK(std::abs(lot->cameras[i].across() * 57.29578F - (area == 1 ? 49.17F : 50.36F)) < 0.05F);
            }
            if (lot->sun) sunny.insert(s.entry());
            if (!built.insert(s.entry()).second) continue;
            const auto scene = build_lot_scene(vfs, *lot, &error);
            REQUIRE(scene);
            REQUIRE(scene->groups.size() == 1);
            CHECK(!scene->groups[0].early.empty() || !scene->groups[0].late.empty());
            CHECK(!scene->groups[0].reflected.meshes.empty());
            CHECK((scene->sun.sprite >= 0) == lot->sun);
        }
    CHECK(built.size() == 86u);
    CHECK((sunny == std::set<int>{18735, 18736, 18737, 18738, 18739}));

    // A parked car stands on the ground with its middle between its wheels.
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    const auto car = build_car_scene(vfs, *db, 45, 0, &error, -1, nullptr, kGarageStudioEntry, CarUse::Parked);
    REQUIRE(car.has_value());
    CHECK(std::abs(car->bbox_min[1]) < 0.02F);
    CHECK(!car->road_glows.empty());
    CHECK(std::abs(car->bbox_max[0] + car->bbox_min[0]) < 0.6F);
}
