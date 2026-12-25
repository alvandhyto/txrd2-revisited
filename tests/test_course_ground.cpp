// The ground of a course (docs/specs/course_ground.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/course.hpp"
#include "game/course_ground.hpp"

#include <cmath>
#include <string>

using namespace txrd2r;

namespace {

// Two blocks of 10 m by 10 m along x, seen from above in the order the game's faces have, the second one rising by a
// metre, with a triangle of overlay (surface 4) in a corner of the first.
RoadArea small_road()
{
    RoadArea a;
    a.reach = 20;
    a.max_x = 20;
    a.max_z = 10;
    a.outline = {{0, 0}, {0, 10}, {10, 10}, {10, 0}, {20, 10}, {20, 0}};
    a.vertices = {{0, 0, 0}, {0, 0, 10}, {10, 0, 10}, {10, 0, 0}, {20, 1, 10}, {20, 1, 0}, {0, 0.5F, 0}, {0, 0.5F, 4}, {4, 0.5F, 0}};
    a.colours.assign(a.vertices.size(), 0x7FFF);
    a.faces = {{{6, 8, 7, 0xFFFF}, 4, 0xFFFF}, {{0, 3, 2, 1}, 0, 0xFFFF}, {{3, 5, 4, 2}, 16, 0xFFFF}};
    a.blocks = {{2, 0, 0, 0, {0, 3, 2, 1}, 0}, {1, 2, 0, 0, {3, 5, 4, 2}, 0}};
    return a;
}

bool near(ee::Real a, float b) { return std::fabs(a.v - b) < 1e-4F; }

} // namespace

TXRD2R_TEST(ground_kinds)
{
    const CourseGround plain({}), wet({}, 0x2);
    CHECK(plain.kind_of(7) == 7 && plain.kind_of(8) == 0 && plain.kind_of(15) == 8 && plain.kind_of(16) == 5);
    CHECK(plain.kind_of(29) == 6 && plain.kind_of(36) == 4 && plain.kind_of(37) == 0);
    CHECK(wet.kind_of(8) == 8 && wet.kind_of(9) == 0 && wet.kind_of(16) == 8 && wet.kind_of(30) == 8 && wet.kind_of(7) == 7);
}

TXRD2R_TEST(ground_small_road)
{
    const CourseGround ground({small_road()});
    RoadTracker t;
    t.place = {15.0f, 3.0f, 5.0f};
    ground.follow(t); // new: looked for everywhere
    CHECK(t.area == 0 && t.block == 1 && near(t.place.y, 0.55F));
    CHECK(t.normal.x.v < -0.09F && t.normal.y.v > 0.99F && near(t.colour.x, 1.0F));
    t.place = {5.0f, 1.0f, 8.0f};
    ground.follow(t);
    CHECK(t.block == 0 && near(t.place.y, 0.05F));

    physics::Ground g = ground.probe({15.0f, 2.0f, 5.0f}, &t); // one block further, without moving the tracker's
    CHECK(near(g.gap, 1.45F) && g.surface == 5 && t.block == 0);
    g = ground.probe({1.0f, 2.0f, 1.0f}, &t); // the overlay has the road's height
    CHECK(near(g.gap, 1.945F) && g.surface == 4);
    g = ground.probe({5.0f, 2.0f, 50.0f}, &t);
    CHECK(g.gap.v == 0.0F && g.surface == 0 && g.normal.y.v == 1.0F);
    g = ground.probe({5.0f, 200.0f, 5.0f}, &t); // too far above
    CHECK(g.gap.v == 0.0F);
}

TXRD2R_TEST(ground_tyres)
{
    const auto dry = tyre_surfaces(0, 5, 0, false), rain = tyre_surfaces(0, 5, 2, false), sure = tyre_surfaces(1, 5, 0, true);
    CHECK(near(dry[0].grip, 1.2F) && near(dry[0].wear, 1.44F) && near(dry[8].drag, 0.0002F));
    CHECK(rain[0].grip < dry[0].grip && dry[8].grip < dry[0].grip);
    CHECK(sure[7].grip.v == sure[0].grip.v && sure[8].grip < sure[0].grip);
}

// The middle of every course's driving line has road under it, in the area the line names.
TXRD2R_DISC_TEST(ground_of_every_course)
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
    int asked = 0, found = 0, searched = 0;
    for (int c = 0; c < kCourseCount; ++c) {
        const auto v = load_course_variant(*exe, c, 0, &error);
        REQUIRE(v);
        const auto road_file = archive->read(static_cast<std::size_t>(v->road), &error);
        const auto line_file = archive->read(static_cast<std::size_t>(v->line), &error);
        REQUIRE(road_file && line_file);
        auto road = decode_road(*road_file, &error);
        const auto line = decode_driving_line(*line_file, &error);
        REQUIRE(road && line);
        const CourseGround ground(std::move(*road));
        for (const auto& a : line->areas)
            for (std::size_t i = 0; i < a.segments.size(); i += 7) {
                const LineSegment& s = a.segments[i];
                if (s.road_area == 0xFFFF) continue;
                RoadTracker t;
                const physics::Vec3 at{s.centre[0], s.centre[1], s.centre[2]};
                t.area = s.road_area;
                t.block = ground.block_under(t.area, at);
                ++asked;
                const auto near_road = [&](RoadTracker from) {
                    const physics::Ground g = ground.probe({at.x + 0.1F, at.y, at.z}, &from);
                    return g.gap.v != 0.0F && std::fabs(g.gap.v) < 1.0F && g.normal.y.v > 0.7F ? 1 : 0;
                };
                RoadTracker anywhere;
                anywhere.place = at;
                ground.follow(anywhere);
                searched += near_road(anywhere);
                if (t.block == -1) t.area = -1;
                t.place = at;
                ground.follow(t);
                found += near_road(t);
            }
    }
    CHECK(found > asked * 4 / 5 && found >= searched); // some lines run on past the end of their road
    if (found != asked) std::printf("  ground under %d of %d places, %d by a search\n", found, asked, searched);
}
