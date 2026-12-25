// The arrows of the next bends, the course bar and REVERSE (docs/specs/race_hud.md §8 to §10).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "formats/course.hpp"
#include "game/car_record.hpp"
#include "game/corner_arrows.hpp"
#include "game/race_hud.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace txrd2r;

namespace {
constexpr i32 kX = 2, kY = 3, kScaleY = 13, kOpacity = 15;
bool close(float a, float b) { return std::fabs(a - b) < 0.01f; }
} // namespace

TXRD2R_TEST(corners_come_in_sight_by_the_speed)
{
    // At up to 100 km/h 512 places ahead, 16 segments; at 200 four times that.
    const std::vector<CornerCall> calls{{1000, 2000, 1}, {2100, 2200, 5}};
    CornersAhead near{calls};
    CHECK(near.look(487, 50, true).empty());
    REQUIRE(near.look(488, 50, true).size() == 1);
    CHECK(near.look(489, 50, true)[0].share == 0.01f);
    CornersAhead fast{calls};
    CHECK(fast.look(-1048, 200, true).size() == 1);

    // One that was seen stays until it is behind, a second one joins it.
    CHECK(near.look(100, 0, true).size() == 1);
    const auto& two = near.look(1600, 100, true);
    REQUIRE(two.size() == 2);
    CHECK(close(two[0].share, 0.6f) && two[0].index == 0 && two[1].kind == 5);
    CHECK(near.look(2000, 100, true).size() == 1);
    CHECK(near.look(2200, 100, true).empty());

    // Down the line the list runs the other way; a car that is turned round sees none of it.
    CornersAhead down{{{2000, 1000, 3}}};
    CHECK(down.look(2513, 100, false).empty());
    CHECK(down.look(2512, 100, false).size() == 1);
    CHECK(down.look(1500, 100, false)[0].share == 0.5f);
    CHECK(down.look(1000, 100, false).empty());
    CHECK(down.look(1500, 100, true).empty());
    CHECK(corner_place(10, 0.5f) == 336);
}

TXRD2R_DISC_TEST(corner_arrows_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc);
    const auto exe = ExeImage::load(*iso, *disc, &error);
    REQUIRE(exe);
    for (int course = 0; course < kCourseCount; ++course)
        for (int direction = 0; direction < 2; ++direction) {
            const auto calls = load_corner_calls(*exe, course, direction, &error);
            REQUIRE(calls);
            // All but a slip or two run the way of the race.
            const auto right = std::count_if(calls->begin(), calls->end(), [&](const CornerCall& c) { return (c.from < c.to) == (direction == 1); });
            CHECK(static_cast<std::size_t>(right) + 1 >= calls->size());
        }

    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    auto arrows = CornerArrows::load(vfs, &error);
    REQUIRE(arrows);
    const auto now = [&](i32 item, i32 property) { return arrows->screen().property(arrows->screen().item_by_id(item), property); };
    CHECK(now(0, kOpacity) == 0);

    // It comes in from above within eleven frames and rests; the one after it stands behind it, smaller.
    std::vector<CornersAhead::Corner> ahead{{1, 0.01f, 0}};
    arrows->frame(ahead, false);
    CHECK(close(now(0, kY), 93) && now(0, kOpacity) == 0);
    for (int f = 0; f < 11; ++f) arrows->frame(ahead, false);
    CHECK(now(0, kY) == 144 && now(0, kX) == 320 && now(0, kOpacity) == 1);
    ahead.push_back({5, 0.01f, 1});
    for (int f = 0; f < 12; ++f) arrows->frame(ahead, false);
    CHECK(now(1, kY) == 96 && now(1, kX) < 320 && close(now(1, kOpacity), 1.0f / 3 + 3.0f / 51));

    // The first one goes down, then the other takes its place.
    ahead.erase(ahead.begin());
    for (int f = 0; f < 5; ++f) arrows->frame(ahead, false);
    CHECK(now(0, kY) > 144 && now(0, kOpacity) > 0 && now(0, kOpacity) < 0.34f);
    for (int f = 0; f < 8; ++f) arrows->frame(ahead, false);
    CHECK(now(0, kY) == 144 && now(1, kOpacity) == 0);
    arrows->clear();
    arrows->frame({}, false);
    CHECK(now(0, kOpacity) == 0);
}

TXRD2R_DISC_TEST(course_bar_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db);
    const auto record = new_car_record(*db, 0);
    RaceHud::Setup setup;
    setup.car = db->car(0);
    setup.record = &record;
    setup.kind = 3;
    setup.course_bar = setup.rival = true;
    auto hud = RaceHud::load(vfs, setup, &error);
    REQUIRE(hud);
    const auto item = [&](i32 id) { return hud->meters().item_by_id(id); };
    RaceHud::Values v;
    v.share = 0.5f;
    v.rival_share = 0.25f;
    hud->frame(v, false);
    for (const i32 id : {40, 41, 42, 43, 44}) CHECK(hud->meters().visible(item(id)));
    CHECK(hud->meters().property(item(41), kY) == 307.5f && hud->meters().property(item(41), kX) == 24);
    CHECK(hud->meters().property(item(40), kY) == 356.25f);
    CHECK(hud->meters().property(item(43), kScaleY) == 3);
    CHECK(hud->meters().property(item(42), kScaleY) == 3 && hud->meters().property(item(42), kY) == 359.25f);

    // By oneself there is one mark, in the middle; without the bar nothing.
    setup.rival = false;
    hud = RaceHud::load(vfs, setup, &error);
    REQUIRE(hud);
    hud->frame(v, false);
    CHECK(!hud->meters().visible(item(40)) && !hud->meters().visible(item(42)) && hud->meters().property(item(41), kX) == 28);
    setup.course_bar = false;
    hud = RaceHud::load(vfs, setup, &error);
    REQUIRE(hud);
    CHECK(!hud->meters().visible(item(44)) && !hud->meters().visible(item(41)));
}
