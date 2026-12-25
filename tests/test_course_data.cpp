// The model and the lengths of COURSE INFORMATION (docs/specs/course_data.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "game/course_map.hpp"
#include "vfs/vfs.hpp"

#include <cmath>
#include <set>

using namespace txrd2r;

namespace {
bool is(Rgba c, int r, int g, int b) { return c.r == r && c.g == g && c.b == b; }
} // namespace

TXRD2R_TEST(course_map_colours_the_run)
{
    // Downhill from P4 to P1: sections 1, 2 and 3 from the bottom, counted from 0
    CourseMap::Marks marks{4, 1, false, 0};
    for (int section = 0; section < 9; ++section) {
        const bool run = section >= 1 && section < 4;
        CHECK(is(CourseMap::colour(1 + section, marks), run ? 255 : 63, run ? 255 : 63, run ? 255 : 63));
        CHECK(is(CourseMap::colour(10 + section, marks), run ? 255 : 63, run ? 255 : 63, run ? 255 : 63));
    }
    marks.corners = true;
    CHECK(is(CourseMap::colour(11, marks), 0, 100, 201));
    CHECK(is(CourseMap::colour(10, marks), 63, 63, 63));
    CHECK(is(CourseMap::colour(2, marks), 255, 255, 255)); // the road itself stays
    CHECK(is(CourseMap::colour(0, marks), 255, 0, 0) && is(CourseMap::colour(26, marks), 201, 100, 0));
}

TXRD2R_TEST(course_map_marks_corners_at_night)
{
    CourseMap::Marks marks{0, 9, true, 1u << 1 | 1u << 7};
    for (int n = 1; n <= 7; ++n) {
        const Rgba c = CourseMap::colour(18 + n, marks);
        CHECK(n == 1 || n == 7 ? is(c, 201, 100, 0) : is(c, 255, 255, 255));
    }
    marks.to = 5; // section 7 isn't in the run any more
    CHECK(is(CourseMap::colour(25, marks), 63, 63, 63) && is(CourseMap::colour(19, marks), 201, 100, 0));
}

TXRD2R_DISC_TEST(course_maps_are_all_there)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc);
    const auto exe = ExeImage::load(*iso, *disc, &error);
    REQUIRE(exe);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);

    std::set<float> lengths;
    for (int course = 0; course < 19; ++course) {
        const auto map = CourseMap::load(vfs, *exe, course, &error);
        REQUIRE(map);
        const std::size_t places = course < kLongCourses ? 10 : 2;
        CHECK(map->places().size() == places && map->parts() > 0);
        CHECK(map->looks().size() >= (places == 10 ? 10u : 1u));
        for (const auto& [eye, target] : map->looks())
            CHECK(eye[1] > target[1] && std::fabs(eye[0] - target[0]) < 0.01f && std::fabs(eye[2] - target[2]) < 0.01f);

        const int top = static_cast<int>(places) - 1;
        const float down = way_length(*exe, course, top, 0), up = way_length(*exe, course, 0, top);
        CHECK(down > 1000 && down < 12000 && std::fabs(down - up) < 0.02f * down);
        CHECK(way_climb(*exe, course, top, 0) > 10 && way_climb(*exe, course, 0, top) > 10);
        CHECK(way_length(*exe, course, 0, 0) == 0);
        if (places == 10) {
            float sum = 0;
            for (int i = top; i > 0; --i) sum += way_length(*exe, course, i, i - 1);
            CHECK(std::fabs(sum - down) < 1);
        }
        lengths.insert(down);
    }
    CHECK(lengths.size() == 19);
    for (const int none : {19, 20, 21, -1}) CHECK(!CourseMap::load(vfs, *exe, none, &error));
}
