// The walls of a course (docs/specs/course_walls.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "formats/course.hpp"
#include "game/car_record.hpp"
#include "game/car_setup.hpp"
#include "game/course_walls.hpp"
#include "game/wall_fit.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <string>

using namespace txrd2r;

namespace {

// 20 m by 20 m of level road with something of the given id along z = 10 from x = `from` to `to`.
CourseGround road_with(u16 id, float from, float to)
{
    RoadArea a;
    a.reach = 20;
    a.max_x = a.max_z = 20;
    a.outline = {{0, 0}, {0, 20}, {20, 20}, {20, 0}};
    a.vertices = {{0, 0, 0}, {0, 0, 20}, {20, 0, 20}, {20, 0, 0}, {from, 0, 10}, {to, 0, 10}};
    a.colours.assign(a.vertices.size(), 0x7FFF);
    a.faces = {{{0, 3, 2, 1}, 0, 0xFFFF}};
    a.walls = {{4, 5, id}};
    a.blocks = {{1, 0, 1, 0, {0, 3, 2, 1}, 0}};
    return CourseGround({a});
}

// A box of 4 by 1 by 2 m on that road, going along z.
struct Slider {
    physics::RigidBody body;
    physics::Hull hull;
    std::array<RoadTracker, 5> tracker;

    Slider(float x, float z, float speed)
    {
        for (RoadTracker& t : tracker) t.area = t.block = 0;
        body.set_mass(1000.0f);
        body.set_inertia({400.0f, 2000.0f, 1800.0f});
        body.set_gravity({});
        body.set_position({x, 0.5f, z});
        body.set_velocity({0.0f, 0.0f, speed});
        hull.low = {-2.0f, -0.5f, -1.0f};
        hull.high = {2.0f, 0.5f, 1.0f};
        hull.friction = 0.75f;
        hull.place(body);
    }
    std::vector<physics::Contact> frame(const CourseGround& ground)
    {
        body.step(1.0f / 60.0f);
        hull.advance(body, 0.0f);
        auto met = wall_contacts(ground, hull, tracker);
        if (!met.empty()) hull.answer(body, met);
        return met;
    }
};

} // namespace

TXRD2R_TEST(walls_stop_a_box)
{
    const CourseGround ground = road_with(0, 20, 0); // that way round it faces the box
    Slider s(10, 5, 10);
    int hits = 0;
    for (int i = 0; i < 60; ++i) {
        const auto met = s.frame(ground);
        for (const auto& c : met) CHECK(!c.post && std::fabs(c.normal.z.v + 1.0F) < 1e-4F && c.depth.v >= 0.01F);
        hits += met.empty() ? 0 : 1;
        CHECK(s.body.position.z.v < 9.3F);
    }
    CHECK(hits > 0 && s.body.velocity.z.v < 0.0F && s.body.velocity.z.v > -1.0F);
}

TXRD2R_TEST(walls_that_do_not_count)
{
    const CourseGround other = road_with(3, 20, 0);
    Slider s(10, 8.8F, 10);
    CHECK(s.frame(other).empty()); // only id 0 and the posts, 17 to 26
    const CourseGround wall = road_with(0, 20, 0);
    Slider away(10, 5, 10);
    CHECK(away.frame(wall).empty());
    Slider lost(10, 8.95F, 10);
    for (RoadTracker& t : lost.tracker) t.area = -1;
    CHECK(lost.frame(wall).empty());
}

TXRD2R_TEST(walls_posts)
{
    const CourseGround ground = road_with(17, 9.5F, 10.5F); // half a metre round (10, 10)
    Slider s(10, 8.45F, 10);
    const auto met = s.frame(ground);
    REQUIRE(met.size() == 1);
    CHECK(met[0].post && std::fabs(met[0].normal.z.v + 1.0F) < 0.05F);
    REQUIRE(s.hull.touches.size() == 1);
    CHECK(s.hull.touches[0].of == physics::Touch::Of::Post && s.hull.touches[0].blow.v > 0.0F && s.body.velocity.z.v < 5.0F);
    Slider past(5, 8.45F, 10);
    CHECK(past.frame(ground).empty());
}

// The port's own outline (§7) in place of the box: the same head on, but a corner that is cut off isn't there.
TXRD2R_TEST(walls_meet_the_outline)
{
    const CourseGround ground = road_with(0, 20, 0);
    physics::BodyOutline outline;
    outline.points = {{2.0f, 0.5f}, {1.5f, 1.0f}, {-1.5f, 1.0f}, {-2.0f, 0.5f}, {-2.0f, -0.5f}, {-1.5f, -1.0f}, {1.5f, -1.0f}, {2.0f, -0.5f}};
    outline.height = 0.0f;
    const auto first_met = [&](float turn, const physics::BodyOutline* shape) {
        Slider s(10, 5, 6);
        s.body.set_turn(physics::turn_about({0.0f, 1.0f, 0.0f}, turn));
        s.body.set_velocity({0.0f, -0.001f, 6.0f}); // never quite level, or the box's own test divides by a zero with a sign
        s.hull.place(s.body);
        s.hull.outline = shape;
        for (int i = 0; i < 120; ++i) {
            const float z = s.body.position.z.v;
            const auto met = s.frame(ground);
            if (met.empty()) continue;
            CHECK(met.size() == 1 && !met[0].post && std::fabs(met[0].normal.z.v + 1.0F) < 1e-4F && met[0].depth.v >= 0.01F);
            CHECK(std::fabs(met[0].point.z.v - 10.0F) < 1e-3F);
            return z;
        }
        return 0.0F;
    };
    CHECK(first_met(0, nullptr) > 8.8F && first_met(0, nullptr) == first_met(0, &outline));
    const float box = first_met(0.7854F, nullptr), fitted = first_met(0.7854F, &outline); // half a length and half a width, times 0.707
    CHECK(box > 7.7F && box < 7.95F && fitted > box + 0.2F && fitted < box + 0.5F);
    CHECK(first_met(-0.7854F, &outline) > box + 0.2F);

    const CourseGround post = road_with(17, 9.5F, 10.5F);
    Slider s(10, 8.45F, 10);
    s.hull.outline = &outline;
    const auto met = s.frame(post);
    REQUIRE(met.size() == 1);
    CHECK(met[0].post && std::fabs(met[0].normal.z.v + 1.0F) < 0.05F);
}

TXRD2R_TEST(walls_moved_out_to_the_scenery)
{
    // A rail 0.3 m behind the wall, over road that ends at z = 20.
    CourseScene scene;
    const auto corner = [&](float x, float y, float z) {
        CourseVertex v;
        v.pos = {x, y, z};
        scene.vertices.push_back(v);
    };
    const auto rail = [&](float z) {
        scene.vertices.clear();
        for (const auto& [x, y] : {std::pair{-5, 0}, {25, 0}, {25, 1}, {-5, 0}, {25, 1}, {-5, 1}}) corner(static_cast<float>(x), 1.1F * static_cast<float>(y), z);
    };
    rail(10.3F);
    CourseDraw draw;
    draw.count = 6;
    scene.groups.resize(1);
    scene.groups[0].early = {draw};
    CourseGround ground = road_with(0, 20, 0);
    let_walls_out(ground, scene);
    for (const u16 i : {u16{4}, u16{5}}) {
        const Vec3& end = ground.wall_end(0, i);
        CHECK(std::fabs(end[2] - 10.28F) < 0.003F && end[0] == ground.road()[0].vertices[i][0]);
    }
    CHECK(ground.wall_end(0, 1) == ground.road()[0].vertices[1]);
    Slider s(10, 9.1F, 0.6F); // 10.1 at its front: past the old wall, not yet at the new one
    CHECK(s.frame(ground).empty());

    rail(9.9F); // before the wall already
    CourseGround near = road_with(0, 20, 0);
    let_walls_out(near, scene);
    CHECK(near.wall_end(0, 4)[2] == 10.0F);
    rail(13.0F); // too far to be what the wall stands for
    CourseGround open = road_with(0, 20, 0);
    let_walls_out(open, scene);
    CHECK(open.wall_end(0, 4)[2] == 10.0F);

    rail(10.5F);
    std::vector<RoadArea> narrow = road_with(0, 20, 0).road();
    narrow[0].vertices[1][2] = narrow[0].vertices[2][2] = 10; // the road ends at the wall
    CourseGround edge(narrow);
    let_walls_out(edge, scene);
    CHECK(edge.wall_end(0, 4)[2] > 10.05F && edge.wall_end(0, 4)[2] < 10.1F);
}

// Stock cars driven straight off the driving line are stopped by a wall or keep to the road's height, with the game's box
// and walls and with the port's own.
TXRD2R_DISC_TEST(walls_hold_cars)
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
    const auto cars = archive->read(2870, &error);
    REQUIRE(cars);
    const auto db = CarDatabase::decode(*cars, &error);
    REQUIRE(db);
    const Vfs vfs(*archive);
    const auto model = build_car_scene(vfs, *db, 78, 0, &error, -1, nullptr, kGarageStudioEntry, CarUse::Driven);
    REQUIRE(model);
    const physics::BodyOutline outline = body_outline(*model);
    REQUIRE(outline.points.size() >= 6 && outline.points.size() <= 12);
    for (const auto& p : outline.points) CHECK(std::fabs(p.x.v) < 2.8F && std::fabs(p.z.v) < 1.1F);
    for (const bool fitted : {false, true}) {
        int touched = 0, thrown = 0, kept = 0;
        for (int c = 0; c < kCourseCount; c += 4) {
            const auto v = load_course_variant(*exe, c, 0, &error);
            REQUIRE(v);
            const auto road_file = archive->read(static_cast<std::size_t>(v->road), &error);
            const auto line_file = archive->read(static_cast<std::size_t>(v->line), &error);
            REQUIRE(road_file && line_file);
            const auto road = decode_road(*road_file, &error);
            const auto line = decode_driving_line(*line_file, &error);
            REQUIRE(road && line);
            CourseGround ground(*road);
            if (fitted) {
                const auto scene = build_course_scene(vfs, *exe, c, 0, {}, &error);
                REQUIRE(scene);
                let_walls_out(ground, *scene);
            }
            const auto& a = *std::ranges::max_element(line->areas, {}, [](const LineArea& l) { return l.segments.size(); });
            for (std::size_t i = 20; i + 20 < a.segments.size(); i += a.segments.size() / 4) {
                const LineSegment& s = a.segments[i];
                if (s.road_area == 0xFFFF) continue;
                const auto record = new_car_record(*db, 78);
                physics::Car car;
                car.probe = [](const physics::Vec3&, std::uint32_t) { return physics::Ground{}; }; // until it is on the course
                car.set_up(physics_spec(*db->car(78), record), true);
                car.body.set_position({s.centre[0], s.centre[1] + 0.5F, s.centre[2]});
                car.body.set_velocity({s.edge_a[0] - s.centre[0], 0.0f, s.edge_a[2] - s.centre[2]});
                car.body.set_velocity(car.body.heading * ee::Real(30.0f));
                const physics::Vec3 way = car.body.heading;
                car.body.set_turn(physics::turn_about({0.0f, 1.0f, 0.0f}, std::atan2(-way.z.v, way.x.v)));
                CourseCar on(ground, car);
                on.footing.fit_tyres(car, record, 0);
                on.start(s.road_area);
                if (fitted) on.hull.outline = &outline;
                bool met = false;
                for (int f = 0; f < 480; ++f) {
                    car.in = {};
                    car.in.throttle = 1.0f;
                    on.frame();
                    met = met || !car.touches.empty();
                }
                ++thrown;
                touched += met ? 1 : 0;
                kept += car.body.position.y.v > s.centre[1] - 15.0F ? 1 : 0;
            }
        }
        std::printf("  %d cars, %d met a wall, %d still on the road\n", thrown, touched, kept);
        CHECK(thrown > 15 && touched > 5 && kept == thrown);
    }
}
