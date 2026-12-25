// A car's backfire (docs/specs/race_effects.md §2).
#include "test.hpp"

#include "game/car_flames.hpp"

#include <cmath>

using namespace txrd2r;

namespace {

bool near(float a, float b) { return std::fabs(a - b) < 1e-4F; }

LampLevels lit(const CarFlames& f)
{
    LampLevels levels{};
    levels[kFlame] = levels[kFlash] = 9; // must be overwritten
    f.light(levels);
    return levels;
}

} // namespace

TXRD2R_TEST(backfire_flash_then_flame)
{
    CarFlames flames;
    flames.frame(false, 0);
    CHECK(lit(flames)[kFlame] == 0 && lit(flames)[kFlash] == 0);

    flames.frame(true, 0.6F); // strength 1.2
    CHECK(lit(flames)[kFlame] == 0 && near(lit(flames)[kFlash], 178 / 128.0F));
    CHECK(near(flames.squares()[1][0].half, 0.08F * 1.8F));
    flames.frame(false, 0);
    CHECK(lit(flames)[kFlame] == 0 && near(lit(flames)[kFlash], 178 / 128.0F * 0.875F));
    flames.frame(false, 0);
    CHECK(near(lit(flames)[kFlame], 127 / 128.0F * 0.992F) && lit(flames)[kFlash] == 0);
    CHECK(near(flames.squares()[0][3].half, 0.045F * 1.2F) && flames.squares()[1][0].half == 0);
    for (int age = 3; age < 10; ++age) {
        flames.frame(false, 0);
        CHECK(lit(flames)[kFlame] > 0);
    }
    flames.frame(false, 0);
    CHECK(lit(flames)[kFlame] == 0 && flames.squares()[0][0].half == 0);
}

TXRD2R_TEST(backfire_goes_backwards)
{
    CarFlames flames;
    for (int run = 0; run < 50; ++run) {
        flames.frame(true, 0);
        flames.frame(false, 0);
        const FlameSquares now = flames.squares();
        for (const FlameSquare& s : now[0]) {
            CHECK(s.moved[0] < -0.0498F && s.moved[0] > -0.0501F); // two frames at 1.5 m/s
            CHECK(s.moved[1] == 0 && std::fabs(s.moved[2]) < 0.0044F);
        }
    }
}

TXRD2R_TEST(backfire_squares_face_the_camera)
{
    CarScene scene;
    const GlowView from_behind{{-5, 0, 0}, {0, 0, 1}, {0, 1, 0}, {1, 0, 0}};
    FlameSquares squares{};
    CHECK(!place_flames(scene, squares, from_behind));
    scene.tris.resize(1 + 2 * kFlameLayers * kMufflerTips);
    scene.flame_first = 1;
    scene.muffler_tips[2] = {-2, 0.1F, 0.5F};
    squares[1][2] = {{-0.1F, 0, 0}, 0.5F, 0};
    squares[1][3] = {{}, 0.5F, 0}; // no such tip
    REQUIRE(place_flames(scene, squares, from_behind));
    const SceneTri& t = scene.tris[1 + 2 * (kMufflerTips + 2)];
    CHECK(near(t.pos[0][0], -2.1F) && near(t.pos[0][1], -0.4F) && near(t.pos[0][2], 1.0F));
    CHECK(near(t.pos[1][2], 0.0F) && near(t.pos[1][1], -0.4F));
    CHECK(near(t.pos[2][2], 1.0F) && near(t.pos[2][1], 0.6F));
    const SceneTri& none = scene.tris[1 + 2 * (kMufflerTips + 3)];
    CHECK(none.pos[0][0] == none.pos[1][0] && none.pos[1][1] == none.pos[2][1]);
}
