// The small map of the race's display (docs/specs/race_hud.md §11).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/course.hpp"
#include "game/course_guide.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace txrd2r;

namespace {
// From a place on the map to the edge a-b, seen from above.
float from_edge(const Vec3& a, const Vec3& b, float x, float z)
{
    const float ex = b[0] - a[0], ez = b[2] - a[2], length = ex * ex + ez * ez;
    const float along = length > 0 ? std::clamp(((x - a[0]) * ex + (z - a[2]) * ez) / length, 0.0f, 1.0f) : 0.0f;
    return std::hypot(a[0] + along * ex - x, a[2] + along * ez - z);
}
} // namespace

TXRD2R_TEST(guide_tells_the_miles_that_are_left)
{
    constexpr int P = kGuidePoint;
    CHECK((guide_places(0) == std::array{0, 0, P, 0}));
    CHECK((guide_places(1609.9f) == std::array{9, 9, P, 0})); // whole metres, and nothing is rounded up
    CHECK((guide_places(5000) == std::array{0, 1, P, 3}));
    CHECK((guide_places(20000) == std::array{4, P, 2, 1}));
}

TXRD2R_TEST(guide_has_the_car_in_the_middle_and_its_way_up)
{
    // A car that points along +x has +z at its right.
    const CourseGuide::Car car{{500, 20, -300}, {0, 0, 1}};
    const auto at = [&](float x, float y, float z) { return on_guide({x, y, z}, car).value_or(std::array{1e6f, 1e6f}); };
    CHECK(std::hypot(at(5, 0.2f, -3)[0], at(5, 0.2f, -3)[1]) < 0.01f);
    const auto ahead = at(6, 0.2f, -3), right = at(5, 0.2f, -2);
    CHECK(std::fabs(ahead[0]) < 0.01f && std::fabs(ahead[1] + 35.05f) < 0.05f);
    CHECK(std::fabs(right[1]) < 0.01f && std::fabs(right[0] - 38.42f) < 0.05f);
    CHECK(at(6, 8.2f, -3)[1] < -70); // what lies higher is nearer
    CHECK(!on_guide({5, 16.2f, -3}, car));
}

TXRD2R_DISC_TEST(guide_maps_lie_on_their_courses)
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
    for (int course = 0; course < kCourseCount; ++course) {
        const auto entry = CourseGuide::map_entry(*exe, course, &error);
        REQUIRE(entry);
        CHECK((*entry == -1) == (course == 8));
        if (*entry < 0) continue;
        const auto guide = CourseGuide::load(vfs, *exe, course, &error);
        REQUIRE(guide);
        const auto files = load_course_variant(*exe, course, 0, &error);
        REQUIRE(files);
        const auto file = vfs.load(static_cast<std::size_t>(files->line), &error);
        REQUIRE(file);
        const auto line = decode_driving_line(*file, &error);
        REQUIRE(line);

        // Most of the driving line has the map's strip within 10 m.
        std::size_t all = 0, near = 0;
        for (const auto& area : line->areas)
            for (std::size_t i = 0; i < area.segments.size(); i += 8, ++all) {
                const Vec3 c = area.segments[i].centre;
                near += std::any_of(guide->course().begin(), guide->course().end(), [&](const CourseGuide::Triangle& t) {
                    return from_edge(t[0], t[1], c[0] / 100, c[2] / 100) < 0.1f || from_edge(t[1], t[2], c[0] / 100, c[2] / 100) < 0.1f;
                });
            }
        CHECK(all > 0 && near * 5 > all * 4);
    }
}
