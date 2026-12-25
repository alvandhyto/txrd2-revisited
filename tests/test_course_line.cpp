// The driving line of a course and the start of a race (docs/specs/course_line.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "game/car_record.hpp"
#include "game/car_setup.hpp"
#include "game/course_walls.hpp"

#include <cmath>
#include <string>

using namespace txrd2r;

namespace {

// Two areas of a straight road along x, 10 segments of 5 m each, 8 m wide.
CourseLine straight()
{
    DrivingLine line;
    for (int a = 0; a < 2; ++a) {
        LineArea area;
        area.type = 0x50;
        area.min = {50.0F * static_cast<float>(a), 0, -4};
        area.max = {50.0F * static_cast<float>(a) + 50, 0, 4};
        for (int i = 0; i < 10; ++i) {
            const float x = 50.0F * static_cast<float>(a) + 5.0F * static_cast<float>(i);
            area.segments.push_back({{x, 0, 0}, {x, 0, -4}, {x, 0, 4}, 0, 0});
        }
        if (a == 0) area.next.push_back({1, 0});
        else area.previous.push_back({0, 9});
        line.areas.push_back(std::move(area));
    }
    return CourseLine(std::move(line));
}

bool same(CoursePlace p, int area, int segment) { return p.area == area && p.segment == segment; }

} // namespace

TXRD2R_TEST(line_places)
{
    const CourseLine line = straight();
    CHECK(line.segments() == 20 && line.number_of({1, 3}) == 13);
    CHECK(same(line.place_of(13), 1, 3) && same(line.place_of(-5), 0, 0) && same(line.place_of(99), 1, 9));
    CHECK(same(line.within({0, 12}), 1, 2) && same(line.within({1, -1}), 0, 9));
    const auto z = [&](Across where) { return line.point({0, 2}, where).z.v; };
    CHECK(z(Across::Centre) == 0.0F && z(Across::EdgeA) == -4.0F && z(Across::A3) == -1.0F && z(Across::CentreB15) == 1.5F);
    CHECK(line.point_from_end(20.0F, Across::Centre).x.v == 75.0F);
}

TXRD2R_TEST(line_following)
{
    const CourseLine line = straight();
    CoursePlace at{0, 0};
    for (float x = 1.0F; x < 94.0F; x += 1.0F) {
        line.follow(at, {x, 0.5F, 1.0F}, at);
        CHECK(line.number_of(at) == static_cast<int>(x / 5.0F) || std::fmod(x, 5.0F) == 0.0F);
    }
    line.follow(at, {12.0F, 0.0F, 0.0F}, at); // far away: looked for
    CHECK(same(at, 0, 2));
    line.follow(at, {12.0F, 500.0F, 0.0F}, at); // nowhere near it: stays in the area
    CHECK(at.area == 0);
}

TXRD2R_TEST(line_start_grid)
{
    const CourseLine line = straight();
    StartOrder order;
    order.cars = 2;
    auto cars = start_grid(line, order, {1, 0}, {1, 8}); // the last car is in front, 3 segments behind the gate
    REQUIRE(cars.size() == 2);
    CHECK(line.number_of(cars[0].at) == 5 && cars[0].spot == 8 && cars[0].up_line);
    CHECK(line.number_of(cars[1].at) == 7 && cars[1].spot == 7);
    order.kind = 3;
    cars = start_grid(line, order, {1, 0}, {0, 1}); // down the line, the first car in front
    CHECK(line.number_of(cars[0].at) == 13 && line.number_of(cars[1].at) == 17 && cars[0].spot == 0 && !cars[0].up_line);
}

// Two cars on the grid of a start of every course, with the ground of the disc: they stand still on the road, level with
// each other and facing along it, and then drive off along the line.
TXRD2R_DISC_TEST(line_of_every_course)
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
    const auto db_file = archive->read(2870, &error);
    REQUIRE(db_file);
    const auto db = CarDatabase::decode(*db_file, &error);
    REQUIRE(db);
    int cars = 0, still = 0, on_line = 0, drove = 0;
    for (int c = 0; c < kCourseCount; ++c) {
        const auto v = load_course_variant(*exe, c, 0, &error);
        REQUIRE(v);
        const auto road_file = archive->read(static_cast<std::size_t>(v->road), &error);
        const auto line_file = archive->read(static_cast<std::size_t>(v->line), &error);
        REQUIRE(road_file && line_file);
        auto road = decode_road(*road_file, &error);
        auto decoded = decode_driving_line(*line_file, &error);
        REQUIRE(road && decoded);
        const LineArea& first = decoded->areas.front();
        for (std::size_t i = 1; i < first.segments.size(); ++i) // 2.5 m apart, but for a few
            CHECK(std::hypot(first.segments[i].centre[0] - first.segments[i - 1].centre[0],
                             first.segments[i].centre[2] - first.segments[i - 1].centre[2]) < 4.5F);
        const CourseGround ground(std::move(*road));
        const CourseLine line(std::move(*decoded));
        for (int direction = 0; direction < 2; ++direction) {
            const auto &starts = v->gates[direction == 1 ? 0 : 2], &goals = v->gates[direction == 1 ? 1 : 3];
            if (starts.empty() || goals.empty()) continue;
            // The other end of each list is a place at 0.0 that isn't used.
            const CoursePlace start = direction == 1 ? starts.front().place : starts.back().place;
            const CoursePlace goal = direction == 1 ? goals.back().place : goals.front().place;
            StartOrder order;
            order.course = c;
            order.direction = direction;
            order.cars = 2;
            CHECK(runs_down_line(order, start, goal) == (direction == 0 && c != 8));
            for (const StartPlace& place : start_grid(line, order, start, goal)) {
                const auto record = new_car_record(*db, 78);
                physics::Car car;
                car.probe = [](const physics::Vec3&, std::uint32_t) { return physics::Ground{}; };
                car.set_up(physics_spec(*db->car(78), record), true);
                car.held = true;
                CourseCar on(ground, car, &line);
                on.footing.fit_tyres(car, record, 0);
                on.start(place);
                ++cars;
                still += car.body.speed.v < 0.25F && car.wheels_down >= 3 ? 1 : 0;
                on_line += std::abs(line.number_of(on.footing.tracker[4].line) - line.number_of(place.at)) <= 1 ? 1 : 0;
                car.held = false;
                const int from = line.number_of(place.at);
                for (int f = 0; f < 180; ++f) {
                    car.in = {};
                    car.in.throttle = 1.0F;
                    on.frame();
                }
                const int gone = line.number_of(on.footing.tracker[4].line) - from;
                drove += (place.up_line ? gone : -gone) > 1 ? 1 : 0;
            }
        }
    }
    std::printf("  %d cars, %d at rest, %d beside their segment, %d drove off\n", cars, still, on_line, drove);
    CHECK(cars > 60 && still == cars && on_line == cars && drove > cars * 9 / 10);
}
