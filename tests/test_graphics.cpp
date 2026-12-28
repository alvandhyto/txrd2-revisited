// The port's settings of the drawing, and GAME OPTION's page for them (docs/dev/APP.md "Graphics settings"). Unit tests only.

#include "test.hpp"

#include "game/system_config.hpp"
#include "menu/option_menu.hpp"
#include "menu/option_pictures.hpp"
#include "render/graphics.hpp"
#include "render/picture_clock.hpp"
#include "render/smaller_pictures.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

using namespace txrd2r;

namespace {

Graphics from_text(const std::string& text)
{
    Graphics g;
    std::istringstream lines(text);
    std::string name, sign, value;
    while (lines >> name >> sign >> value) g.read(name, value);
    return g;
}

void press(OptionMenu& m, MenuCode code)
{
    m.input(code);
    if (m.switch_pending()) m.complete_switch();
}

} // namespace

TXRD2R_TEST(graphics_begin_as_the_game)
{
    const Graphics g;
    CHECK(!g.full_screen && !g.wide && g.frame_rate == 60 && g.resolution == 100 && g.filter == 0 && g.distance == 100 && g.reflection == 128 && g.smoke == 100);
    CHECK(g.shadow == 1); // but for the cars' shadows
    CHECK(g.value(Graphics::kQuality) == Graphics::kStandard);
}

TXRD2R_TEST(graphics_quality_sets_the_rows_under_it)
{
    for (const int q : Graphics::choices(Graphics::kQuality)) {
        Graphics g;
        g.wide = true;
        g.frame_rate = 120;
        g.smoke = 250;
        g.set(Graphics::kQuality, q);
        CHECK(g.frame_rate == 120 && g.smoke == 250 && g.value(Graphics::kQuality) == q && g.wide && !g.full_screen);
    }
    Graphics g;
    g.set(Graphics::kDistance, 200);
    CHECK(g.value(Graphics::kQuality) == Graphics::kCustom);
    g.set(Graphics::kQuality, Graphics::kCustom); // not one to choose
    CHECK(g.distance == 200);
    g.step(Graphics::kQuality, 1);
    CHECK(g.value(Graphics::kQuality) == Graphics::kLow);
    g.step(Graphics::kQuality, -1);
    CHECK(g.value(Graphics::kQuality) == Graphics::kUltra);
}

TXRD2R_TEST(graphics_steps_go_round_within_what_the_card_can)
{
    Graphics g;
    g.step(Graphics::kSmoothing, 1, 4);
    CHECK(g.samples == 1);
    g.step(Graphics::kSmoothing, -1, 4);
    CHECK(g.samples == 4);
    g.step(Graphics::kSmoothing, 1, 8);
    CHECK(g.samples == 8);
    g.step(Graphics::kSmoothing, -1, 2); // from another machine's settings
    CHECK(g.samples == 1);
    for (int r = Graphics::kScreen; r < Graphics::kRows; ++r) {
        const auto row = static_cast<Graphics::Row>(r);
        const Graphics before = g;
        for (std::size_t i = 0; i < Graphics::choices(row).size(); ++i) g.step(row, 1);
        CHECK(g == before);
    }
}

TXRD2R_TEST(graphics_are_kept_as_text)
{
    Graphics g;
    g.set(Graphics::kQuality, Graphics::kUltra);
    g.wide = g.full_screen = true;
    g.set(Graphics::kFrameRate, 120);
    g.set(Graphics::kShadows, 0);
    g.set(Graphics::kSmoke, 450);
    CHECK(from_text(g.to_text()) == g);
    CHECK(from_text(Graphics{}.to_text()) == Graphics{});
    CHECK(from_text("resolution = 9999 distance = far samples = 3 wide = 1x") == Graphics{});
    Graphics other;
    CHECK(!other.read("units", "metric") && other == Graphics{});
}

TXRD2R_TEST(picture_clock_evens_out)
{
    constexpr u64 kTick = 1000000000 / 60, kRefresh = 1000000000 / 120;
    // Pictures 1/120 s apart that the program gets to up to 1.5 ms late.
    PictureClock clock;
    double last = 0, most = 0, least = 1;
    for (u64 n = 0; n < 600; ++n) {
        const u64 now = 5 * kTick + kTick / 4 + n * kRefresh + n * 7919 % 1500000;
        const double at = static_cast<double>(now / kTick) + static_cast<double>(clock.share(now, now % kTick, kTick, kRefresh));
        if (n > 100) {
            most = std::max(most, at - last);
            least = std::min(least, at - last);
        }
        last = at;
    }
    CHECK(least > 0.47 && most < 0.53); // half a tick each; by the program's own time they'd be 0.41 to 0.59

    PictureClock unknown; // no word of the screen: the time as it is
    CHECK(unknown.share(kTick, 0, kTick, 0) == 0 && std::fabs(unknown.share(kTick + kTick / 2, kTick / 2, kTick, 0) - 0.5F) < 1e-4F);
    PictureClock held; // after a stop it goes by the real time again
    held.share(kTick, 0, kTick, kRefresh);
    const float after = held.share(100 * kTick + kTick / 2, kTick / 2, kTick, kRefresh);
    CHECK(after >= 0.4F && after <= 0.6F);
}

TXRD2R_TEST(option_pictures_graphics)
{
    const std::vector<u8> icon = draw_graphics_icon(64);
    CHECK(icon.size() == 4 * 64 * 64);
    CHECK(icon[3] == 0 && icon[4 * (45 * 64 + 32) + 3] == 255); // clear at the corner, the screen's frame below
    CHECK(draw_graphics_icon(0).empty());

    // The tab: the old words go, and nothing beside or under them changes.
    std::vector<u8> tab(4 * 256 * 32, 100);
    for (std::size_t y = 5; y < 18; ++y)
        for (std::size_t x = 92; x < 230; ++x) tab[4 * (y * 256 + x)] = 250;
    const std::vector<u8> old = tab;
    write_graphics_tab(256, 32, tab);
    CHECK(tab[4 * (10 * 256 + 220)] == 100);
    CHECK(tab != old && std::equal(tab.begin() + 4 * 256 * 20, tab.end(), old.begin() + 4 * 256 * 20));
    std::vector<u8> small(16, 1);
    write_graphics_tab(2, 2, small);
    CHECK(small == std::vector<u8>(16, 1));
}

TXRD2R_TEST(retry_icon)
{
    const std::vector<u8> icon = draw_retry_icon(64);
    REQUIRE(icon.size() == 4 * 64 * 64);
    const auto at = [&](int x, int y) { return &icon[4 * static_cast<std::size_t>(y * 64 + x)]; };
    CHECK(at(0, 0)[3] == 0 && at(32, 32)[3] == 0);              // clear at the corner and inside the round
    CHECK(at(26, 13)[0] == 181 && at(26, 13)[3] == 255);        // gold above
    CHECK(at(37, 50)[0] == 134 && at(37, 50)[2] == 134);        // grey below
}

TXRD2R_TEST(option_menu_graphics)
{
    SystemConfig c;
    bool metric = false;
    Graphics g;
    OptionMenu m(c, 15, nullptr, &metric, &g, 4);
    // The icons go round with GRAPHICS after VIEW CONFIG, and as they were without it.
    for (const int icon : {1, 2, 3, 7, 4, 5, 6, 0}) {
        m.input(MenuCode::Right);
        CHECK(m.icon() == icon);
    }
    OptionMenu original(c, 15);
    for (const int icon : {6, 5, 4, 3}) {
        original.input(MenuCode::Left);
        CHECK(original.icon() == icon);
    }
    for (int i = 0; i < 4; ++i) m.input(MenuCode::Left);
    CHECK(m.icon() == OptionMenu::kGraphicsIcon);
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Graphics && m.graphics_row() == 0);

    m.input(MenuCode::Down);
    m.input(MenuCode::Down);
    m.input(MenuCode::Right);
    CHECK(g.wide); // at once
    m.input(MenuCode::Down);
    m.input(MenuCode::Right);
    CHECK(g.frame_rate == 120 && Graphics::text(Graphics::kFrameRate, g.frame_rate) == "120 FPS");
    m.input(MenuCode::Down);
    m.input(MenuCode::Down);
    m.input(MenuCode::Right);
    CHECK(g.samples == 1); // round: the card has no more than four
    press(m, MenuCode::Back);
    CHECK(m.state() == OptionState::Icons && m.icon() == OptionMenu::kGraphicsIcon && g.wide);

    press(m, MenuCode::Confirm);
    m.input(MenuCode::R1);
    CHECK(g == Graphics{});
    press(m, MenuCode::Confirm); // back as well
    CHECK(m.state() == OptionState::Icons);

    g.distance = 200;
    for (int i = 0; i < 3; ++i) m.input(MenuCode::Right); // ALL DEFAULT
    for (int i = 0; i < 3; ++i) press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Icons && g == Graphics{});
}

TXRD2R_TEST(smaller_pictures_keep_shapes)
{
    const auto drawn = [](const PlainPicture& p) {
        std::size_t n = 0;
        for (std::size_t i = 3; i < p.rgba.size(); i += 4) n += p.rgba[i] > 127;
        return static_cast<double>(n) / static_cast<double>(p.rgba.size() / 4);
    };
    const auto picture = [](auto solid) {
        PlainPicture p{32, 32, std::vector<u8>(std::size_t{4} * 32 * 32, 200)};
        for (u32 y = 0; y < 32; ++y)
            for (u32 x = 0; x < 32; ++x) p.rgba[4 * (y * 32 + x) + 3] = solid(x, y) ? 255 : 0;
        return p;
    };
    const auto rail = smaller_pictures(picture([](u32, u32 y) { return y < 12; }), 2, true); // a guardrail over clear ground
    CHECK(rail.size() == 2 && rail[0].w == 16 && rail[1].h == 8);
    for (const PlainPicture& p : rail)
        for (std::size_t i = 3; i < p.rgba.size(); i += 4) CHECK(p.rgba[i] == (i / 4 / p.w < p.h * 12 / 32 ? 255 : 0)); // solid all through
    const PlainPicture wires = picture([](u32 x, u32 y) { return x % 7 == 0 || y % 9 == 0; });
    for (const PlainPicture& p : smaller_pictures(wires, 2, true)) CHECK(drawn(p) >= drawn(wires) * 0.9);
    CHECK(drawn(smaller_pictures(wires, 2, false)[1]) < drawn(wires) * 0.5); // what it is for
}
