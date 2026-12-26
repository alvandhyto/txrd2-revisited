// Pictures between two ticks (docs/dev/APP.md "More pictures than ticks"). Unit tests only.
#include "test.hpp"

#include "game/race_sight.hpp"
#include "game/tyre_effects.hpp"

#include <cmath>

using namespace txrd2r;

namespace {

bool near(float a, float b, float by = 1e-4F) { return std::fabs(a - b) < by; }

std::array<Vec3, 3> about_y(float angle)
{
    const float c = std::cos(angle), s = std::sin(angle);
    return {{{c, 0, -s}, {0, 1, 0}, {s, 0, c}}};
}

RaceSight seen(float x, float angle)
{
    RaceSight s;
    s.camera.eye = {x - 5, 2, 0};
    const auto axes = about_y(angle);
    s.camera.forward = axes[0];
    s.camera.right = axes[2];
    s.centre = {x, 0, 0};
    RaceSight::Car car;
    for (PartPlace& p : car.parts) p = {axes, {x, 0, 0}};
    s.cars.push_back(car);
    return s;
}

} // namespace

TXRD2R_TEST(race_sight_between_two_ticks)
{
    const RaceSight a = seen(10, 0), b = seen(11, 0.4F);
    const RaceSight half = part_way(a, b, 0.5F), quarter = part_way(a, b, 0.25F);
    CHECK(near(half.camera.eye[0], 5.5F) && near(half.centre[0], 10.5F) && near(half.cars[0].parts[kBodyPart].at[0], 10.5F));
    CHECK(near(quarter.cars[0].parts[kWheelPart].at[0], 10.25F));
    // Turned half as far, and nothing stretched.
    const auto want = about_y(0.2F);
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t k = 0; k < 3; ++k) CHECK(near(half.cars[0].parts[kBodyPart].axes[i][k], want[i][k]));
    CHECK(near(half.camera.forward[0], want[0][0]) && near(half.camera.right[2], want[2][2]) && near(std::fabs(half.camera.up[1]), 1));
    // The ends are the ticks themselves.
    CHECK(part_way(a, b, 1).cars[0].parts[kBodyPart].at == b.cars[0].parts[kBodyPart].at);
    CHECK(near(part_way(a, b, 0).cars[0].parts[kBodyPart].at[0], 10));
}

TXRD2R_TEST(race_sight_does_not_slide_through_a_cut)
{
    const RaceSight a = seen(10, 0);
    RaceSight b = seen(11, 0);
    b.view = 1; // the camera cuts, the car goes on
    const RaceSight cut = part_way(a, b, 0.5F);
    CHECK(cut.camera.eye == b.camera.eye && cut.centre == b.centre && near(cut.cars[0].parts[kBodyPart].at[0], 10.5F));
    const RaceSight far = part_way(a, seen(100, 0), 0.5F); // put somewhere else
    CHECK(far.camera.eye[0] == 95 && far.cars[0].parts[kBodyPart].at[0] == 100);
}

TXRD2R_TEST(race_sight_shadows_stay_flat)
{
    RaceSight a = seen(10, 0), b = seen(11, 0);
    a.cars[0].parts[kShadowPart].axes[1] = b.cars[0].parts[kShadowPart].axes[1] = {0.2F, 0, 0};
    CHECK(near(part_way(a, b, 0.5F).cars[0].parts[kShadowPart].axes[1][0], 0.2F));
}

TXRD2R_TEST(tyre_effects_between_two_frames)
{
    TyreEffects smoke;
    const TyreEffects::Setting dry;
    const TyreEffects::Tyre sliding{true, 0, 30};
    smoke.frame({sliding, sliding, sliding, sliding}, dry);
    smoke.frame({sliding, sliding, sliding, sliding}, dry);
    REQUIRE(smoke.puffs()[0].size() == 1);
    CHECK(smoke.puffs(0.5F).empty()); // half a frame ago it wasn't there
    const Vec3 was = smoke.puffs()[0][0].at;
    smoke.frame({}, dry);
    REQUIRE(smoke.puffs(0.5F)[0].size() == 1);
    const Vec3 is = smoke.puffs()[0][0].at, half = smoke.puffs(0.5F)[0][0].at;
    for (std::size_t k = 0; k < 3; ++k) CHECK(near(half[k], (was[k] + is[k]) / 2, 1e-6F));
}
