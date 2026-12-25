// The port's settings of the drawing, and GAME OPTION's page for them (docs/dev/APP.md "Graphics settings"). Unit tests only.

#include "test.hpp"

#include "game/system_config.hpp"
#include "menu/option_menu.hpp"
#include "render/graphics.hpp"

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
    CHECK(!g.full_screen && !g.wide && g.resolution == 100 && g.filter == 0 && g.distance == 100 && g.reflection == 128);
    CHECK(g.value(Graphics::kQuality) == Graphics::kStandard);
}

TXRD2R_TEST(graphics_quality_sets_the_rows_under_it)
{
    for (const int q : Graphics::choices(Graphics::kQuality)) {
        Graphics g;
        g.wide = true;
        g.set(Graphics::kQuality, q);
        CHECK(g.value(Graphics::kQuality) == q && g.wide && !g.full_screen);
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
    CHECK(from_text(g.to_text()) == g);
    CHECK(from_text(Graphics{}.to_text()) == Graphics{});
    CHECK(from_text("resolution = 9999 distance = far samples = 3 wide = 1x") == Graphics{});
    Graphics other;
    CHECK(!other.read("units", "metric") && other == Graphics{});
}

TXRD2R_TEST(option_menu_graphics)
{
    SystemConfig c;
    bool metric = false;
    Graphics g;
    OptionMenu m(c, 15, nullptr, &metric, &g, 4);
    CHECK(m.view_rows() == 4);
    for (int i = 0; i < 3; ++i) m.input(MenuCode::Right);
    press(m, MenuCode::Confirm);
    m.input(MenuCode::Down);
    m.input(MenuCode::Right); // the view point
    m.input(MenuCode::Down);
    m.input(MenuCode::Down);
    CHECK(m.view_row() == OptionMenu::kGraphicsRow);
    m.input(MenuCode::Right); // nothing to choose there
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Graphics && m.graphics_row() == 0 && c.view_point == 3);

    m.input(MenuCode::Down);
    m.input(MenuCode::Down);
    m.input(MenuCode::Right);
    CHECK(g.wide); // at once
    m.input(MenuCode::Down);
    m.input(MenuCode::Down);
    m.input(MenuCode::Right);
    CHECK(g.samples == 1); // round: the card has no more than four
    press(m, MenuCode::Back);
    CHECK(m.state() == OptionState::View && m.view_row() == OptionMenu::kGraphicsRow && g.wide);

    press(m, MenuCode::Confirm);
    m.input(MenuCode::R1);
    CHECK(g == Graphics{});
    press(m, MenuCode::Confirm); // back as well
    CHECK(m.state() == OptionState::View);

    g.distance = 200;
    press(m, MenuCode::Back);
    for (int i = 0; i < 3; ++i) m.input(MenuCode::Right); // ALL DEFAULT
    for (int i = 0; i < 3; ++i) press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Icons && g == Graphics{});
}
