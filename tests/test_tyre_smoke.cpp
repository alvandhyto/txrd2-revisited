// The smoke of sliding tyres (docs/specs/race_effects.md §3).
#include "test.hpp"

#include "game/tyre_smoke.hpp"

#include <algorithm>
#include <cmath>

using namespace txrd2r;

namespace {

std::array<TyreSmoke::Tyre, 4> sliding(float slide, bool on_ground = true)
{
    std::array<TyreSmoke::Tyre, 4> tyres;
    tyres[2] = {on_ground, slide, {10, 1, 20}};
    return tyres;
}

} // namespace

TXRD2R_TEST(tyre_smoke_needs_a_fast_slide)
{
    CHECK(TyreSmoke::smokes_in(0) && TyreSmoke::smokes_in(3) && !TyreSmoke::smokes_in(1) && !TyreSmoke::smokes_in(5));
    CHECK(TyreSmoke::smokes_on(0) && TyreSmoke::smokes_on(4) && !TyreSmoke::smokes_on(1) && !TyreSmoke::smokes_on(8));
    TyreSmoke smoke;
    for (int i = 0; i < 100; ++i) {
        smoke.frame(sliding(11.1F));
        smoke.frame(sliding(30, false));
    }
    for (const auto& wheel : smoke.puffs()) CHECK(wheel.empty());
}

TXRD2R_TEST(tyre_smoke_comes_and_goes)
{
    TyreSmoke smoke;
    for (int i = 0; i < 31; ++i) smoke.frame(sliding(30)); // two in three frames; none has gone yet
    CHECK(smoke.puffs()[2].size() == 20 && smoke.puffs()[0].empty());
    for (int i = 31; i < 600; ++i) smoke.frame(sliding(30));
    const std::size_t most = smoke.puffs()[2].size();
    CHECK(most > 30 && most < 54);
    for (int i = 0; i < 39; ++i) smoke.frame(sliding(0));
    CHECK(!smoke.puffs()[2].empty());
    for (int i = 0; i < 41; ++i) smoke.frame(sliding(0));
    CHECK(smoke.puffs()[2].empty());
}

TXRD2R_TEST(tyre_smoke_puff_grows_and_rises)
{
    TyreSmoke smoke;
    smoke.frame(sliding(30));
    smoke.frame(sliding(30));
    REQUIRE(smoke.puffs()[2].size() == 1);
    const auto first = smoke.puffs()[2][0];
    CHECK(std::fabs(first.half - 0.39F) < 1e-5F && std::fabs(first.alpha - 38 / 128.0F) < 1e-5F);
    for (int i = 0; i < 30; ++i) smoke.frame(sliding(0));
    REQUIRE(smoke.puffs()[2].size() == 1);
    const auto later = smoke.puffs()[2][0];
    CHECK(std::fabs(later.half - 1.3F * 0.4F) < 1e-5F && later.alpha > first.alpha && later.turn == first.turn);
    const float up = later.at[1] - first.at[1], aside = std::hypot(later.at[0] - first.at[0], later.at[2] - first.at[2]);
    CHECK(std::hypot(up, aside) > 0.149F && std::hypot(up, aside) < 0.351F); // half a second at 0.3 to 0.7 m/s
    CHECK(aside <= up * std::tan(46.01F * 3.14159265F / 180));
}

TXRD2R_TEST(tyre_smoke_squares_face_the_camera)
{
    TyreSmoke near_one, far_one;
    std::array<TyreSmoke::Tyre, 4> tyres;
    tyres[0] = {true, 30, {0, 0, 5}};
    for (int i = 0; i < 2; ++i) near_one.frame(tyres);
    tyres[0].at = {0, 0, 50};
    for (int i = 0; i < 2; ++i) far_one.frame(tyres);
    CourseCamera camera;
    const std::array<const TyreSmoke*, 2> cars{&near_one, &far_one};
    const auto made = smoke_triangles(cars, camera);
    REQUIRE(made.size() == 12);
    CHECK(made[0].pos[2] > 49 && made[6].pos[2] < 6);
    for (std::size_t i = 0; i < 6; ++i) CHECK(made[i].pos[2] == made[0].pos[2] && made[i].rgba[3] == 38);
    const float across = std::hypot(made[0].pos[0] - made[1].pos[0], made[0].pos[1] - made[1].pos[1]);
    CHECK(std::fabs(across - 0.78F) < 1e-4F);
    camera.eye = {0, 0, 100};
    camera.forward = {0, 0, -1};
    CHECK(smoke_triangles(cars, camera)[0].pos[2] < 6);
}
