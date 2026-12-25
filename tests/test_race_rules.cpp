// The rules of a race (docs/specs/race_rules.md) and the posts of the lots (docs/formats/post_course.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/post_course.hpp"
#include "game/race_rules.hpp"
#include "physics/car.hpp"

#include <memory>
#include <string>
#include <vector>

using namespace txrd2r;

namespace {

// 200 segments of 2.5 m along x, 10 m wide.
DrivingLine straight_line()
{
    DrivingLine line;
    LineArea area;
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

struct Driver { // a car that is moved by hand
    physics::Car car;
    CourseCar on;
    RaceCar racer;

    explicit Driver(const CourseGround& ground) : on(ground, car)
    {
        racer.car = &car;
        racer.on = &on;
        car.spec.mass = 1000.0F;
    }
    void at(int segment, float share, float gone = 0)
    {
        CarPlace& p = racer.place;
        p.last_number = p.number;
        p.last_share = p.share;
        p.number = segment;
        p.share = share;
        p.gone = gone;
        on.footing.tracker[4].line = {0, segment};
        car.body.origin = {2.5F * (static_cast<float>(segment) + share), 0.0F, 0.0F};
    }
};

struct Race {
    CourseLine line{straight_line()};
    CourseGround ground{std::vector<RoadArea>{}};
    RaceLine way{line, StartOrder{}, {0, 10}, {0, 100}};
    Driver one{ground}, two{ground};
};

} // namespace

TXRD2R_TEST(race_time_is_cut_to_a_thousandth)
{
    CHECK(time_of_frames(1) == 16);
    CHECK(time_of_frames(59) == 983);
    CHECK(time_of_frames(3600 + 61) == 61016);
}

TXRD2R_TEST(race_goal_time_is_set_back_to_the_line)
{
    Race r;
    RaceRules rules;
    rules.sort = RaceRules::Conquest;
    rules.kind = 2;
    RaceReferee referee(rules, r.way, {&r.one.racer});
    r.one.at(98, 0.5F);
    for (int i = 0; i < 59; ++i) CHECK(!referee.judge());
    r.one.at(101, 0.5F); // three segments, half of the way beyond the goal
    const auto end = referee.judge();
    REQUIRE(end);
    CHECK(end->reason == RaceResult::Goal && end->winner == 1);
    referee.settle(*end);
    CHECK(referee.tally(0).time == 991 || referee.tally(0).time == 992); // 1000 − half a frame
}

TXRD2R_TEST(race_time_limit_beats_a_lone_driver)
{
    Race r;
    RaceRules rules;
    rules.sort = RaceRules::Conquest;
    rules.kind = 2;
    rules.terms = 2;
    rules.time_limit = 100;
    RaceReferee referee(rules, r.way, {&r.one.racer});
    r.one.at(20, 0);
    std::optional<RaceResult> end;
    int frames = 0;
    while (!end && frames < 100) { end = referee.judge(); ++frames; }
    REQUIRE(end);
    CHECK(frames == 7);
    CHECK(end->reason == RaceResult::Beaten && end->winner == 2);
    CHECK(referee.tally(0).time == 100);
}

TXRD2R_TEST(race_spirit_falls_behind_by_distance)
{
    Race r;
    RaceRules rules;
    rules.sort = RaceRules::Conquest;
    RaceReferee referee(rules, r.way, {&r.one.racer, &r.two.racer});
    r.one.at(60, 0, 125);
    r.two.at(20, 0, 0); // 75 m beyond the first 50: half of the most
    CHECK(!referee.judge());
    CHECK(referee.tally(0).life == 12000);
    CHECK(referee.tally(1).life == 12000 - 12); // 2 + 14 × 1.5 × 0.5
    int frames = 1;
    std::optional<RaceResult> end;
    while (!end && frames < 2000) { end = referee.judge(); ++frames; }
    REQUIRE(end);
    CHECK(frames == 1000 && end->winner == 1);
}

TXRD2R_TEST(race_distance_decides)
{
    Race r;
    RaceRules rules;
    rules.sort = RaceRules::Conquest;
    rules.kind = 3;
    RaceReferee referee(rules, r.way, {&r.one.racer, &r.two.racer});
    r.two.at(50, 0, 99);
    r.one.at(20, 0, 0);
    CHECK(!referee.judge());
    r.two.at(50, 0, 100);
    const auto end = referee.judge();
    REQUIRE(end);
    CHECK(end->reason == RaceResult::Beaten && end->winner == 2);
}

TXRD2R_TEST(race_walls_cost_time_after_a_second)
{
    Race r;
    RaceRules rules;
    rules.kind = 2; // alone
    rules.goals.assign(3, CourseGate{{0, 199}, 0, 0});
    RaceReferee referee(rules, r.way, {&r.one.racer});
    r.one.at(20, 0);
    r.one.racer.touched_wall = true;
    r.one.racer.wall_blow = 6000.0F;
    CHECK(!referee.judge());
    r.one.racer.touched_wall = false;
    for (int i = 0; i < 58; ++i) CHECK(!referee.judge());
    CHECK(referee.tally(0).penalties == 0);
    CHECK(!referee.judge());
    CHECK(referee.tally(0).penalties == 1);
    CHECK(referee.tally(0).penalty_time == 1500);
}

TXRD2R_TEST(race_posts_are_passed_one_way)
{
    Race r;
    RaceRules rules;
    rules.sort = RaceRules::Conquest;
    rules.kind = 7;
    rules.time_limit = 60000;
    rules.posts = {{100, 0, -3}, {100, 0, 3}};
    rules.post_run = {{0, 1}};
    for (const bool right : {true, false}) {
        if (!right) rules.post_run = {{1, 0}};
        r.one.at(30, 0);
        RaceReferee referee(rules, r.way, {&r.one.racer});
        bool ended = false;
        for (int i = 0; i < 20 && !ended; ++i) {
            r.one.at(35 + i, 0.5F);
            ended = referee.judge().has_value();
        }
        CHECK(ended == right);
    }
}

TXRD2R_TEST(drift_points_need_speed_and_angle)
{
    physics::Car car;
    car.drift = 0.5F;
    car.body.speed = 8.0F;
    CHECK(drift_points(car) == 0);
    car.body.speed = 20.0F;
    const int plain = drift_points(car);
    CHECK(plain == 16);
    car.steer = -0.1F;
    CHECK(drift_points(car) == 24);
    car.drift = 0.17F;
    CHECK(drift_points(car) == 0);
}

TXRD2R_DISC_TEST(post_runs_name_posts_that_stand)
{
    std::string error;
    const auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    const auto id = identify_disc(*iso, &error);
    REQUIRE(archive && id);
    const auto file = archive->read(kPostRunsEntry, &error);
    REQUIRE(file);
    const auto runs = decode_post_runs(*file, &error);
    if (!runs || runs->size() != 10) return; // another region's archive
    const auto fixed = archive->read(5886, &error);
    REQUIRE(fixed);
    const auto posts = course_posts(*fixed);
    CHECK(posts.size() == 25);
    for (const PostRun& run : *runs) {
        CHECK(run.size() >= 10 && run.size() <= 30);
        for (const PostGate& g : run) CHECK(g.from >= 0 && g.to >= 0 && g.from < 25 && g.to < 25);
    }
}
