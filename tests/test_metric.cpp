// The switch to metric units, the port's own (docs/dev/APP.md "Metric units").
#include "test.hpp"

#include "formats/text.hpp"
#include "game/car_panels.hpp"
#include "game/course_guide.hpp"
#include "game/extras.hpp"
#include "menu/line_letters.hpp"
#include "menu/metric_pictures.hpp"

#include <algorithm>
#include <array>
#include <vector>

using namespace txrd2r;

namespace {
struct Size {
    u32 entry, picture, width, height;
};
// Every picture that is redrawn, one of each kind of sheet and dial.
constexpr Size kPictures[] = {{19077, 31, 208, 112}, {19077, 32, 112, 112}, {19081, 2, 48, 32},   {19086, 10, 32, 32}, {19086, 11, 32, 32},
                              {19087, 3, 16, 16},    {19413, 0, 160, 32},   {19645, 18, 160, 32}, {19663, 8, 160, 32}, {19187, 0, 112, 112},
                              {19194, 0, 112, 112}};
std::vector<u8> grey(u32 width, u32 height) { return std::vector<u8>(std::size_t{4} * width * height, 0x80); }
} // namespace

TXRD2R_TEST(metric_is_off_to_begin_with)
{
    CHECK(!Extras{}.metric);
    CHECK(!Extras::from_text("").metric);
    CHECK(!Extras::load("no such file").metric);
}

TXRD2R_TEST(metric_setting_is_kept_as_text)
{
    Extras on;
    on.metric = true;
    on.graphics.wide = true;
    on.fps = true;
    on.graphics.distance = 150;
    CHECK(Extras::from_text(on.to_text()) == on);
    CHECK(Extras::from_text(Extras{}.to_text()) == Extras{});
    CHECK(Extras::from_text("# a note\n\nsomething = else\nunits = metric\r\n").metric);
    CHECK(!Extras::from_text("units metric\nunits = furlongs\n").metric);
}

TXRD2R_TEST(metric_pictures_change_only_where_a_unit_is)
{
    for (const Size& p : kPictures) {
        std::vector<u8> rgba = grey(p.width, p.height);
        CHECK(make_metric(p.entry, p.picture, p.width, p.height, rgba));
        CHECK(rgba != grey(p.width, p.height));
    }
    // GOAL over the guide's sign, LENGTH and HEIGHT on the sheets
    std::vector<u8> sign = grey(48, 32), sheet = grey(160, 32);
    CHECK(make_metric(19081, 2, 48, 32, sign) && make_metric(19413, 3, 160, 32, sheet));
    CHECK(std::all_of(sign.begin(), sign.begin() + 4 * 48 * 14, [](u8 b) { return b == 0x80; }));
    for (std::size_t y = 0; y < 32; ++y) CHECK(std::all_of(&sheet[4 * 160 * y], &sheet[4 * (160 * y + 80)], [](u8 b) { return b == 0x80; }));

    std::vector<u8> other = grey(32, 32);
    CHECK(!make_metric(19086, 9, 32, 32, other) && !make_metric(19515, 10, 32, 32, other) && !make_metric(19413, 19, 32, 32, other));
    CHECK(!make_metric(19187, 0, 32, 32, other) && !make_metric(19077, 31, 32, 32, other)); // not the disc's picture
    CHECK(other == grey(32, 32));
}

TXRD2R_TEST(metric_dials_reach_as_far_as_the_miles_did)
{
    constexpr std::array<float, 4> kMiles{180, 210, 230, 250};
    for (std::size_t i = 0; i < kMiles.size(); ++i) CHECK(kMetricTopSpeeds[i] >= kMiles[i] * 1.6093f);
}

TXRD2R_TEST(metric_numbers)
{
    constexpr int P = kGuidePoint;
    CHECK((guide_places(1609.9f, true) == std::array{0, 6, P, 1}));
    CHECK((guide_places(11436, true) == std::array{4, P, 1, 1}));
    CHECK(shown_mileage(161, true) == 161 && shown_mileage(161, false) == 100);

    std::vector<u16> speed = ascii_to_glyphs("124mph");
    change_unit(speed, "mph", "km/h");
    CHECK(speed == ascii_to_glyphs("124km/h"));
    change_unit(speed, "yd", "m"); // it isn't there
    CHECK(speed == ascii_to_glyphs("124km/h"));
}

TXRD2R_TEST(line_letters_fill_their_grid)
{
    CHECK(text_across("") == 0 && text_across("8") == 4 && text_across("m") > text_across("k"));
    for (const char* text : {"km/h", "2.55", "SPACE"}) {
        const auto lines = text_lines(text, {10, 20}, 2, 3);
        CHECK(!lines.empty());
        for (const PictureLine& l : lines)
            for (const PicturePoint p : {l.a, l.b}) CHECK(p.x >= 10 && p.x <= 10 + 2 * text_across(text) + 1 && p.y >= 20 && p.y <= 20 + 3 * kLetterDown);
    }
    CHECK(distance_to(PictureLine{{0, 0}, {4, 0}}, {2, 3}) == 3);
}
