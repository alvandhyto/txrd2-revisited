// What tyres throw up and leave behind (docs/specs/race_effects.md §3 to §5).
#include "test.hpp"

#include "game/tyre_effects.hpp"

#include <algorithm>
#include <cmath>

using namespace txrd2r;

namespace {

using Kind = TyreEffects::Kind;

std::array<TyreEffects::Tyre, 4> tyres(int surface, float slide, float spin = 150, bool on_ground = true)
{
    std::array<TyreEffects::Tyre, 4> all;
    all.fill({on_ground, surface, slide, spin, {10, 1, 20}});
    return all;
}
// Only the third tyre slides.
std::array<TyreEffects::Tyre, 4> sliding(float slide)
{
    auto all = tyres(0, 0);
    all[2].slide = slide;
    return all;
}

std::vector<TyreEffects::Puff> of(const TyreEffects& e, Kind kind)
{
    std::vector<TyreEffects::Puff> out;
    for (const auto& cloud : e.puffs())
        if (cloud.front().kind == kind) out.insert(out.end(), cloud.begin(), cloud.end());
    return out;
}

std::vector<Kind> kinds(const TyreEffects& e)
{
    std::vector<Kind> out;
    for (const auto& cloud : e.puffs())
        if (std::ranges::find(out, cloud.front().kind) == out.end()) out.push_back(cloud.front().kind);
    std::ranges::sort(out);
    return out;
}

std::vector<Kind> after(int frames, const std::array<TyreEffects::Tyre, 4>& all, const TyreEffects::Setting& setting)
{
    TyreEffects e;
    for (int i = 0; i < frames; ++i) e.frame(all, setting);
    return kinds(e);
}

} // namespace

TXRD2R_TEST(tyre_effects_smoke_needs_a_fast_slide)
{
    CHECK(after(100, tyres(0, 11.1F), {}).empty() && after(100, tyres(0, 30, 150, false), {}).empty());
    CHECK((after(100, tyres(4, 11.2F), {}) == std::vector{Kind::Smoke}));
}

TXRD2R_TEST(tyre_effects_smoke_comes_and_goes)
{
    TyreEffects e;
    for (int i = 0; i < 31; ++i) e.frame(sliding(30), {}); // two in three frames; none has gone yet
    CHECK(e.puffs().size() == 1 && e.puffs()[0].size() == 20);
    for (int i = 31; i < 600; ++i) e.frame(sliding(30), {});
    const std::size_t most = e.puffs()[0].size();
    CHECK(most > 30 && most < 54);
    for (int i = 0; i < 39; ++i) e.frame(sliding(0), {});
    CHECK(!e.puffs().empty());
    for (int i = 0; i < 41; ++i) e.frame(sliding(0), {});
    CHECK(e.puffs().empty());
}

TXRD2R_TEST(tyre_effects_as_much_smoke_as_wished)
{
    const auto left_after = [](float smoke) {
        TyreEffects e;
        TyreEffects::Setting setting;
        setting.smoke = smoke;
        for (int i = 0; i < 31; ++i) e.frame(sliding(30), setting);
        return of(e, Kind::Smoke);
    };
    const auto original = left_after(1), thin = left_after(0.5F);
    const std::size_t thick = left_after(3).size();
    CHECK(left_after(0).empty() && thick >= 3 * original.size() && thick <= 3 * original.size() + 3); // the parts of a puff add up
    CHECK(thin.size() == original.size());
    for (std::size_t i = 0; i < thin.size() && i < original.size(); ++i)
        CHECK(thin[i].at == original[i].at && std::fabs(thin[i].alpha - original[i].alpha / 2) < 1e-5F);
}

TXRD2R_TEST(tyre_effects_puff_grows_and_rises)
{
    TyreEffects e;
    e.frame(sliding(30), {});
    e.frame(sliding(30), {});
    REQUIRE(e.puffs().size() == 1 && e.puffs()[0].size() == 1);
    const auto first = e.puffs()[0][0];
    CHECK(std::fabs(first.half - 0.39F) < 1e-5F && std::fabs(first.alpha - 38 / 128.0F) < 1e-5F);
    for (int i = 0; i < 30; ++i) e.frame(sliding(0), {});
    REQUIRE(e.puffs()[0].size() == 1);
    const auto later = e.puffs()[0][0];
    CHECK(std::fabs(later.half - 1.3F * 0.4F) < 1e-5F && later.alpha > first.alpha && later.turn == first.turn);
    const float up = later.at[1] - first.at[1], aside = std::hypot(later.at[0] - first.at[0], later.at[2] - first.at[2]);
    CHECK(std::hypot(up, aside) > 0.149F && std::hypot(up, aside) < 0.351F); // half a second at 0.3 to 0.7 m/s
    CHECK(aside <= up * std::tan(46.01F * 3.14159265F / 180));
}

TXRD2R_TEST(tyre_effects_by_ground_and_weather)
{
    CHECK((after(60, tyres(1, 20), {}) == std::vector{Kind::Dust}));
    CHECK((after(60, tyres(8, 20), {.course = 7}) == std::vector{Kind::LooseDust, Kind::RearDust}));
    CHECK((after(60, tyres(8, 20), {.course = 3}) == std::vector{Kind::OtherLooseDust, Kind::OtherRearDust}));
    CHECK((after(60, tyres(8, 20), {.course = 3, .ghost = true}) == std::vector{Kind::OtherLooseDust}));
    CHECK((after(60, tyres(6, 0), {}) == std::vector{Kind::Leaf}) && after(60, tyres(6, 0, 15), {}).empty());
    CHECK((after(60, tyres(5, 0), {}) == std::vector{Kind::Petal}) && after(60, tyres(5, 0), {.weather = 3}).empty());
    CHECK((after(60, tyres(0, 5), {.weather = 1}) == std::vector{Kind::Spray}) && after(60, tyres(0, 1.3F), {.weather = 1}).empty());
    CHECK((after(60, tyres(1, 5), {.weather = 4}) == std::vector{Kind::MuddySpray}));
    CHECK((after(60, tyres(8, 5), {.weather = 4}) == std::vector{Kind::OtherMuddySpray}));
}

TXRD2R_TEST(tyre_effects_mudflaps_keep_some_down)
{
    const auto thrown = [](bool mudflaps) {
        TyreEffects e;
        for (int i = 0; i < 20; ++i) e.frame(tyres(1, 20), {.mudflaps = mudflaps});
        return of(e, Kind::Dust).size();
    };
    CHECK(thrown(false) == 4 * 13 && thrown(true) == 4 * 9);
}

TXRD2R_TEST(tyre_effects_dirt_comes_off_on_the_road)
{
    TyreEffects e;
    for (int i = 0; i < 25; ++i) e.frame(tyres(8, 0), {}); // rolls: takes some up, throws none
    CHECK(e.puffs().empty());
    int frames = 0;
    std::size_t most = 0;
    for (; frames < 60; ++frames) {
        e.frame(tyres(0, 20), {});
        most = std::max(most, of(e, Kind::OtherLooseDust).size());
    }
    CHECK(most == 4 * 3); // 25 = the frames and what is thrown in them: one in six
}

TXRD2R_TEST(tyre_effects_marks)
{
    TyreEffects e;
    auto all = tyres(0, 10);
    const auto drive = [&](int frames, float slide) {
        for (int i = 0; i < frames; ++i) {
            for (auto& t : all) {
                t.slide = slide;
                t.place[0] += 0.5F;
            }
            e.frame(all, {});
        }
    };
    drive(16, 10); // the first fifteen frames leave none, and one print is no mark yet
    CHECK(e.marks().empty());
    drive(4, 10);
    REQUIRE(e.marks().size() == 4 * 4);
    CHECK(e.marks()[0].alpha_from == 0.5F && std::fabs(e.marks()[0].to[0] - e.marks()[0].from[0] - 0.5F) < 1e-4F);
    drive(1, 0);
    drive(20, 10);
    CHECK(e.marks().size() == 4 * 8); // a second one, not tied to the first
    drive(700, 10);
    CHECK(e.marks().size() < 4 * 250); // too long a slide leaves no more
    drive(600, 0);
    CHECK(e.marks().empty());
    for (int i = 0; i < 50; ++i) e.frame(tyres(0, 10), {.ghost = true});
    CHECK(e.marks().empty());
}

TXRD2R_TEST(tyre_effects_as_the_camera_sees_them)
{
    TyreEffects near_one, far_one;
    std::array<TyreEffects::Tyre, 4> all;
    all[0] = {true, 0, 30, 150, {0, 0, 5}};
    for (int i = 0; i < 2; ++i) near_one.frame(all, {});
    all[0].place = {0, 0, 50};
    for (int i = 0; i < 2; ++i) far_one.frame(all, {});
    CourseCamera camera;
    const std::array<const TyreEffects*, 2> cars{&near_one, &far_one};
    const auto made = effects_seen(cars, camera);
    REQUIRE(made.vertices.size() == 12 && made.batches.size() == 2);
    CHECK(made.batches[0].picture == 13 && made.batches[0].blend == CourseBlend::Mix && made.batches[1].first == 6);
    const auto& v = made.vertices;
    CHECK(v[0].pos[2] > 49 && v[6].pos[2] < 6);
    for (std::size_t i = 0; i < 6; ++i) CHECK(v[i].pos[2] == v[0].pos[2] && v[i].rgba[3] == 38);
    CHECK(std::fabs(std::hypot(v[0].pos[0] - v[1].pos[0], v[0].pos[1] - v[1].pos[1]) - 0.78F) < 1e-4F);
    camera.eye = {0, 0, 100};
    camera.forward = {0, 0, -1};
    CHECK(effects_seen(cars, camera).vertices[0].pos[2] < 6);

    TyreEffects marked;
    all[0].place = {0, 0, 80};
    for (int i = 0; i < 40; ++i) {
        all[0].place[2] -= 0.5F;
        marked.frame(all, {});
    }
    const std::array<const TyreEffects*, 1> one{&marked};
    const auto seen = effects_seen(one, camera);
    REQUIRE(!seen.batches.empty() && seen.batches[0].picture == -1);
    CHECK(seen.batches[0].count == 24 * 6);
    CHECK(std::fabs(std::fabs(seen.vertices[0].pos[0] - seen.vertices[1].pos[0]) - 0.2F) < 1e-5F);
    camera.eye = {0, 0, 200};
    CHECK(effects_seen(one, camera).batches[0].picture != -1); // too far away
}
