// ScreenView run-time tests: properties, hide flag, animation evaluation (docs/formats/anim.md §4). Synthetic data.

#include "test.hpp"

#include "menu/screen_view.hpp"
#include "menu/slide.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace txrd2r;

namespace {

void put32(std::vector<u8>& v, u32 x)
{
    for (int i = 0; i < 4; ++i) v.push_back(static_cast<u8>(x >> (8 * i)));
}
void putf(std::vector<u8>& v, float f)
{
    u32 x;
    std::memcpy(&x, &f, 4);
    put32(v, x);
}

// Two sprites in the root list, no texture.
std::vector<u8> two_sprites()
{
    std::vector<u8> f;
    put32(f, 12); put32(f, 0); put32(f, 0);
    put32(f, 0); put32(f, 2); put32(f, 0); put32(f, 0); put32(f, 0);
    put32(f, 0); put32(f, 0); put32(f, 0); // items: (0, sprite, 0), (1, sprite, 1)
    put32(f, 1); put32(f, 0); put32(f, 1);
    for (int s = 0; s < 2; ++s) {
        put32(f, 0); put32(f, 0); putf(f, 10.0f * s); putf(f, 0);
        for (int i = 0; i < 4; ++i) put32(f, 0);
        put32(f, 16); put32(f, 16); putf(f, 0); putf(f, 0); putf(f, 1); putf(f, 1); putf(f, 0); putf(f, 1);
        put32(f, 0); put32(f, 0);
        put32(f, 1); put32(f, 16); put32(f, 16); put32(f, 16); put32(f, 16); put32(f, 0); put32(f, 2); put32(f, 0x808080);
    }
    put32(f, 0xFFFFFFFFu); put32(f, 0); put32(f, 2); put32(f, 640); put32(f, 448);
    const u32 end = static_cast<u32>(f.size());
    const u32 layout = ((end - 4) & ~15u) + 4;
    std::memcpy(&f[4], &layout, 4);
    while (f.size() % 16) f.push_back(0);
    return f;
}

AnimKey key(i32 item, i32 prop, AnimShape shape, i32 frame, float value)
{
    AnimKey k;
    k.item = item;
    k.property = prop;
    k.shape = shape;
    k.frame = frame;
    k.value = value;
    std::memcpy(&k.value_bits, &value, 4);
    return k;
}

bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

} // namespace

TXRD2R_TEST(screen_view_properties_and_flags)
{
    std::string err;
    auto v = ScreenView::from_data(1, two_sprites(), &err);
    REQUIRE(v.has_value());
    CHECK(near(v->property(1, 2), 10.0f)); // x
    v->set_property(1, 2, 25.5f);
    CHECK(near(v->property(1, 2), 25.5f));
    v->set_property(0, 0, 7.9f); // picture: an int field, truncated
    CHECK(near(v->property(0, 0), 7.0f));
    CHECK(v->visible(0));
    v->set_visible(0, false);
    CHECK(!v->visible(0));
    CHECK(near(v->property(0, 17), 8.0f)); // the flags word carries bit 3
    v->set_visible(0, true);
    CHECK(v->visible(0));
}

TXRD2R_TEST(screen_view_animation_evaluation)
{
    std::string err;
    auto v = ScreenView::from_data(1, two_sprites(), &err);
    REQUIRE(v.has_value());
    Anim a;
    a.length = 10;
    a.keys = {key(0, 15, AnimShape::Linear, 0, 0.0f), key(0, 15, AnimShape::Linear, 10, 1.0f),
              key(1, 2, AnimShape::Hold, 0, 3.0f), key(1, 2, AnimShape::Hold, 4, 9.0f)};
    v->play(0, &a, false);
    CHECK(v->advance(0)); // t = 0: both first keys apply
    CHECK(near(v->property(0, 15), 0.0f));
    CHECK(near(v->property(1, 2), 3.0f));
    for (int t = 1; t <= 3; ++t) CHECK(v->advance(0));
    CHECK(near(v->property(0, 15), 0.3f)); // linear at t = 3
    CHECK(near(v->property(1, 2), 3.0f));  // held until the key
    CHECK(v->advance(0));                  // t = 4
    CHECK(near(v->property(1, 2), 9.0f));
    for (int t = 5; t <= 10; ++t) CHECK(v->advance(0));
    // anim.md §4: the frame equal to the length is evaluated, then the animation stops.
    CHECK(near(v->property(0, 15), 1.0f));
    CHECK(!v->playing(0));
    CHECK(!v->advance(0));
}

TXRD2R_TEST(screen_view_animation_curve_and_loop)
{
    std::string err;
    auto v = ScreenView::from_data(1, two_sprites(), &err);
    REQUIRE(v.has_value());
    Anim a;
    a.length = 20;
    a.keys = {key(0, 3, AnimShape::Curve, 0, 0.0f), key(0, 3, AnimShape::Curve, 20, 100.0f)};
    v->play(2, &a, true, 1); // base item 1: the keys' item 0 is item 1
    for (int t = 0; t <= 10; ++t) v->advance(2);
    // Zero tangents: an ease-in-out, about half way at the middle (the feedback term of anim.md §4 moves it a
    // little), and slower than linear near the start.
    const float mid = v->property(1, 3);
    std::fprintf(stderr, "    curve at t = 10: %.4f\n", static_cast<double>(mid));
    CHECK(std::fabs(mid - 50.0f) < 1.0f);
    CHECK(near(v->property(0, 3), 0.0f)); // item 0 untouched
    for (int t = 11; t <= 20; ++t) v->advance(2);
    CHECK(near(v->property(1, 3), 100.0f));
    CHECK(v->playing(2)); // looping: back to t = 0
    v->advance(2);
    CHECK(near(v->property(1, 3), 0.0f));
}

TXRD2R_TEST(slide_goes_by_the_number_or_the_key)
{
    std::string err;
    auto view = ScreenView::from_data(1, two_sprites(), &err);
    REQUIRE(view.has_value());
    Slide s;
    s.screen = &*view;
    s.place(2);
    s.go(3);
    CHECK(s.moving() && s.moving_forward());
    s.advance(); // nothing to play: it is there at once
    CHECK(!s.moving() && s.shown == 3);
    s.go(1);
    CHECK(s.moving() && !s.moving_forward());
    s.advance();
    s.go(9, -1); // round the end, backwards
    CHECK(s.moving() && !s.moving_forward());
}
