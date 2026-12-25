// Where a car stands in a race and how a rival drives (docs/specs/race_place.md, docs/specs/rival_driver.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "formats/course.hpp"
#include "formats/rival_course.hpp"
#include "game/car_record.hpp"
#include "game/car_setup.hpp"
#include "game/course_cars.hpp"
#include "game/race_car.hpp"
#include "game/rival_driver.hpp"
#include "physics/car.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace txrd2r;

namespace {

// 200 segments of 2.5 m along x, 10 m wide, the centre in the middle.
DrivingLine straight_line()
{
    DrivingLine line;
    LineArea area;
    area.min = {-10, -10, -20};
    area.max = {510, 10, 20};
    for (int i = 0; i < 200; ++i) {
        LineSegment s;
        const float x = 2.5F * static_cast<float>(i);
        s.centre = {x, 0, 0};
        s.edge_a = {x, 0, -5};
        s.edge_b = {x, 0, 5};
        area.segments.push_back(s);
    }
    line.areas.push_back(area);
    return line;
}

struct Disc {
    std::unique_ptr<IsoImage> iso;
    std::optional<ExeImage> exe;
    std::unique_ptr<BuildArchive> archive;
    bool us = false;
};
Disc open_disc()
{
    std::string error;
    Disc d;
    d.iso = IsoImage::open(test::disc_path(), &error);
    if (!d.iso) return d;
    const auto disc = identify_disc(*d.iso, &error);
    if (!disc || !disc->release) return d;
    d.us = std::string(disc->release->id) == "us";
    d.exe = ExeImage::load(*d.iso, *disc, &error);
    d.archive = BuildArchive::open(*d.iso, &error);
    return d;
}

} // namespace

TXRD2R_TEST(rival_angles)
{
    CHECK(within_half_turn(190.0F).v == -170.0F && within_half_turn(-190.0F).v == 170.0F && within_half_turn(180.0F).v == 180.0F);
    const physics::Vec3 x{1.0F, 0.0F, 0.0F}, z{0.0F, 0.0F, 3.0F};
    CHECK(std::fabs(angle_between(x, z).v - 90.0F) < 1e-3F);
    CHECK(angle_between(x, {}).v == 0.0F);
}

TXRD2R_TEST(rival_race_line_both_ways)
{
    const CourseLine line(straight_line());
    StartOrder up;
    const RaceLine there(line, up, {0, 20}, {0, 120});
    CHECK(!there.down() && std::fabs(there.length().v - 250.0F) < 0.01F);
    CHECK(std::fabs(there.share({0, 50}, {126.0F, 0.0F, 1.0F}).v - 0.4F) < 1e-3F);
    const RaceLine back(line, up, {0, 120}, {0, 20});
    CHECK(back.down() && back.step() == -1 && std::fabs(back.length().v - 250.0F) < 0.01F);
}

TXRD2R_TEST(rival_before_the_start)
{
    const CourseLine line(straight_line());
    const RaceLine race(line, {}, {0, 20}, {0, 120});
    physics::Car car;
    car.spec.engine.limit_rpm = 8000.0F;
    RaceCar me;
    me.car = &car;
    // Without a habit it waits 151 frames, then holds the throttle down.
    RivalDriver plain(race, nullptr, {});
    for (int i = 0; i < 160; ++i) CHECK(plain.before_start(me).throttle.v == (i < 151 ? 0.0F : 1.0F));
    // Or it revs up to nine tenths and lets go until the engine has slowed down.
    RivalDriver revs(race, nullptr, {}, RivalDriver::kLaunchBurst);
    car.rpm_mean = 7000.0F;
    CHECK(revs.before_start(me).throttle.v == 1.0F);
    car.rpm_mean = 7300.0F;
    CHECK(revs.before_start(me).throttle.v == 1.0F);
    CHECK(revs.before_start(me).throttle.v == 0.0F);
    car.rpm_mean = 3000.0F;
    CHECK(revs.before_start(me).throttle.v == 0.0F);
    CHECK(revs.before_start(me).throttle.v == 1.0F);
}

TXRD2R_TEST(rival_steering_is_the_wheels_own)
{
    physics::Car pad, rival;
    pad.spec.steer_top = rival.spec.steer_top = 0.6F;
    pad.spec.steer_rate = rival.spec.steer_rate = 1.5F;
    DrivingControls c;
    c.steer = 0.5F;
    drive(pad, c);
    c.direct = true;
    drive(rival, c);
    CHECK(pad.easy_steering && std::fabs(pad.in.steer.v - 0.025F) < 1e-4F);
    CHECK(!rival.easy_steering && std::fabs(rival.in.steer.v - std::sin(0.3F) / std::sin(0.6F)) < 1e-4F);
}

TXRD2R_DISC_TEST(rival_courses_decode)
{
    Disc disc = open_disc();
    REQUIRE(disc.exe && disc.archive);
    if (!disc.us) return;
    std::string error;
    int read = 0, other = 0;
    for (int course = 0; course < kCourseCount; ++course) {
        for (int direction = 0; direction < 2; ++direction) {
            const int entry = rival_course_entry(*disc.exe, course, direction);
            if (entry < 0) continue;
            const auto file = disc.archive->read(static_cast<std::size_t>(entry), &error);
            REQUIRE(file);
            const auto c = decode_rival_course(*file, &error);
            if (!c) { // an older version, which the game passes over too
                ++other;
                CHECK(course == 7);
                continue;
            }
            ++read;
            CHECK(c->steady > 0 && !c->sections.empty() && c->sections.front().first == 0);
            for (std::size_t i = 1; i < c->sections.size(); ++i) CHECK(c->sections[i].first == c->sections[i - 1].last);
            CHECK(std::abs(c->sections.back().last + 3 - 2 * static_cast<int>(c->points.size())) <= 1);
            for (const RivalSection& s : c->sections) {
                CHECK(s.kind >= 1 && s.kind <= 3);
                if (s.kind == 3) continue;
                CHECK(s.first <= s.middle && s.middle <= s.last);
            }
            for (const RivalPoint& p : c->points) CHECK(p.across < 1000 && p.speed < 200 && p.hold >= 500);
        }
    }
    std::printf("  %d files, %d of an older version\n", read, other);
    CHECK(read == 38 && other == 2);
}

// Two rivals race on a course, each way.
TXRD2R_DISC_TEST(rival_drives_a_course)
{
    Disc disc = open_disc();
    REQUIRE(disc.exe && disc.archive);
    if (!disc.us) return;
    std::string error;
    const auto cars = disc.archive->read(2870, &error);
    REQUIRE(cars);
    const auto db = CarDatabase::decode(*cars, &error);
    const auto v = load_course_variant(*disc.exe, 0, 0, &error);
    REQUIRE(db && v);
    const auto road_file = disc.archive->read(static_cast<std::size_t>(v->road), &error);
    const auto line_file = disc.archive->read(static_cast<std::size_t>(v->line), &error);
    REQUIRE(road_file && line_file);
    const auto road = decode_road(*road_file, &error);
    const auto line = decode_driving_line(*line_file, &error);
    REQUIRE(road && line);
    const CourseGround ground(*road);
    const CourseLine course(*line);

    for (int direction = 0; direction < 2; ++direction) {
        const auto file = disc.archive->read(static_cast<std::size_t>(rival_course_entry(*disc.exe, 0, direction)), &error);
        REQUIRE(file);
        const auto knows = decode_rival_course(*file, &error);
        REQUIRE(knows);
        const std::size_t at = direction == 1 ? 0 : 2;
        StartOrder order;
        order.direction = direction;
        order.cars = 2;
        CoursePlace start, goal; // the longest way there is
        float longest = 0;
        for (const CourseGate& s : v->gates[at])
            for (const CourseGate& g : v->gates[at + 1])
                if (const RaceLine way(course, order, s.place, g.place); way.down() == (direction == 0) && way.length().v > longest) {
                    longest = way.length().v;
                    start = s.place;
                    goal = g.place;
                }
        RivalRace rules;
        rules.direction = direction;
        rules.cars = 2;
        const RaceLine race(course, order, start, goal);
        const std::vector<StartPlace> grid = start_grid(course, order, start, goal);
        REQUIRE(grid.size() == 2);

        std::array<physics::Car, 2> car;
        std::array<RaceCar, 2> racer;
        std::vector<std::unique_ptr<CourseCar>> on;
        std::vector<RivalDriver> driver;
        CourseCars all;
        const auto record = new_car_record(*db, 78);
        for (std::size_t i = 0; i < 2; ++i) {
            car[i].probe = [](const physics::Vec3&, std::uint32_t) { return physics::Ground{}; };
            car[i].set_up(physics_spec(*db->car(78), record), true);
            on.push_back(std::make_unique<CourseCar>(ground, car[i], &course));
            on[i]->footing.fit_tyres(car[i], record, 0);
            on[i]->start(grid[i]);
            all.add(*on[i]);
            racer[i].car = &car[i];
            racer[i].on = on[i].get();
            racer[i].layout = db->car(78)->drive;
            race.put(racer[i]);
            race.follow(racer[i]);
            driver.emplace_back(race, &*knows, rules);
        }
        int off = 0;
        for (int f = 0; f < 3600; ++f) {
            std::array<DrivingControls, 2> c;
            for (std::size_t i = 0; i < 2; ++i) c[i] = driver[i].drive(racer[i], &racer[1 - i]);
            for (std::size_t i = 0; i < 2; ++i) drive(car[i], c[i]);
            all.step();
            for (std::size_t i = 0; i < 2; ++i) {
                race.follow(racer[i]);
                racer[i].obey(c[i], false, 0);
                off += racer[i].place.across.v > 1.0F ? 1 : 0;
            }
            all.contacts();
            for (RaceCar& r : racer) r.feel_touches();
        }
        const float a = racer[0].place.gone.v, b = racer[1].place.gone.v;
        std::printf("  %s: %.0f and %.0f m of %.0f in a minute, %d frames off the road\n", race.down() ? "down" : "up", double(a), double(b),
                    double(race.length().v), off);
        CHECK(a > 500.0F && b > 500.0F && off < 360); // a push can cost one of them the road
    }
}
