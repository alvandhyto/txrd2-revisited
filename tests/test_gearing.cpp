// GEAR RATIO's ratios and the speeds beside them (docs/specs/frontend.md §19.4).
#include "game/gearing.hpp"

#include "formats/car_db.hpp"
#include "game/tuned_spec.hpp"
#include "test.hpp"

#include <vector>

using namespace txrd2r;

namespace {

CarSpec four_speed()
{
    CarSpec c;
    c.gears = 4;
    c.final_ratio = 4.0f;
    c.gear_ratios = {3.0f, 2.0f, 1.25f, 1.0f, 0.0f, 0.0f};
    c.front.radius = 0.3f;
    return c;
}

} // namespace

TXRD2R_TEST(gearing_ranges)
{
    const Gearing g = gearing(four_speed(), true);
    CHECK(g.gears == 4 && g.has(3) && !g.has(4) && g.has(kFinalRow));
    // an eighth beyond at both ends, a third of the way to the neighbours between
    CHECK(g.rows[0].stock == 3000 && g.rows[0].hi == 3375 && g.rows[0].lo == 2668);
    CHECK(g.rows[1].stock == 2000 && g.rows[1].hi == 2333 && g.rows[1].lo == 1751);
    CHECK(g.rows[3].stock == 1000 && g.rows[3].hi == 1083 && g.rows[3].lo == 876);
    CHECK(g.rows[6].stock == 4000 && g.rows[6].hi == 8000 && g.rows[6].lo == 2001);

    const Gearing locked = gearing(four_speed(), false);
    for (int i = 0; i < 4; ++i)
        CHECK(locked.rows[static_cast<std::size_t>(i)].lo == g.rows[static_cast<std::size_t>(i)].stock &&
              locked.rows[static_cast<std::size_t>(i)].hi == g.rows[static_cast<std::size_t>(i)].stock);
}

TXRD2R_TEST(gearing_continuously_variable)
{
    CarSpec c = four_speed();
    c.gears = 1;
    c.gear_ratios = {2.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    c.lowest_ratio = 0.3f;
    const Gearing g = gearing(c, true);
    CHECK(g.has(0) && !g.has(1));
    CHECK(g.rows[0].stock == 2400 && g.rows[0].hi == 2700 && g.rows[0].lo == 1701);
}

TXRD2R_TEST(gearing_record_and_speed)
{
    CHECK(gear_record_offset(kFinalRow) == 0x40 && gear_record_offset(0) == 0x42 && gear_record_offset(5) == 0x4C);
    // 6,000 rpm through 1.0 × 4.0 on 0.3 m wheels: 25 turns a second, 47.12 m/s, 105.4 mph
    const float mph = gear_speed(four_speed(), 6000.0f, 1000, 4000);
    CHECK(mph > 105.3f && mph < 105.5f);
    CHECK(gear_speed(four_speed(), 6000.0f, 2000, 4000) < mph);
}

TXRD2R_TEST(gearing_reachable_speed)
{
    CarSpec c = four_speed();
    c.weight = 1000;
    c.body_weight = 900;
    c.power = 100;
    c.height = 1.3f;
    c.body_width = 1.7f;
    c.drag = 0.33f;
    c.engines[0].torque = 150;
    std::vector<u8> record(216, 0);
    record[0xC4] = 2; // the database's own values
    const float plain = reachable_speed(c, record);
    record[0x39] = 1; // a GT WING cuts the drag
    CHECK(reachable_speed(c, record) >= plain);
    c.drag = 0;
    CHECK(reachable_speed(c, record) == 0.0f);
}
