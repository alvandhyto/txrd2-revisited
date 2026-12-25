#include "menu/hud_header.hpp"

#include "formats/text.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <string>

namespace txrd2r {

namespace {
constexpr u32 kHudEntry = 19582;
// Item ids of screen 19,582 (frontend.md §12.4).
constexpr i32 kDayDigits[4] = {0, 1, 2, 3};   // ones … thousands (x 30, 20, 10, 0)
constexpr i32 kMonthDigits[3] = {4, 5, 6};    // ones, tens, hundreds
constexpr i32 kWeekDigits[3] = {9, 8, 7};     // ones, tens, hundreds
constexpr i32 kWeatherBadge = 10, kMoneyText = 11, kHour = 12, kWeekday = 13, kWeatherIcon = 17, kFrame = 18, kSky = 20;
constexpr i32 kDayPicture = 18; // and the night's next
constexpr i32 kFirstWeekdaySlot = 32;
constexpr i32 kDigitSlot0 = 8;   // picture slots 8-17 are the digits 0-9
constexpr i32 kWeekdaySlots[7] = {1, 5, 6, 4, 0, 2, 3}; // MON … SUN: the pictures lie in the alphabet's order
constexpr i32 kPropertyParam = 0, kPropertyFrame = 23; // anim.md §3

std::string with_commas(u64 v)
{
    std::string s = std::to_string(v), out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (i && (s.size() - i) % 3 == 0) out += ", ";
        out += s[i];
    }
    return out;
}
} // namespace

std::string format_cp(u64 value_in_thousands) { return with_commas(value_in_thousands * 1000) + "CP"; }

bool HudHeader::load(const Vfs& vfs)
{
    std::string error;
    view_ = ScreenView::load(vfs, kHudEntry, &error);
    return view_.has_value();
}

std::vector<u16> cp_text(const TextBank& bank, u32 thousands, u32 digit_palette, u32 cp_palette)
{
    constexpr u32 kZero = 800, kOneGroup = 802;
    std::vector<TextArg> args{TextArg::num(static_cast<int>(digit_palette))};
    u32 fmt = kZero;
    if (thousands > 0) {
        std::vector<int> groups;
        for (u32 v = thousands; v > 0; v /= 1000) groups.insert(groups.begin(), static_cast<int>(v % 1000));
        groups.resize(std::min<std::size_t>(groups.size(), 3)); // 804 holds four groups at most
        for (const int g : groups) args.push_back(TextArg::num(g));
        args.push_back(TextArg::num(0)); // the last ",000"
        fmt = kOneGroup + static_cast<u32>(groups.size()) - 1;
    }
    args.push_back(TextArg::num(static_cast<int>(cp_palette)));
    return format_text(bank.string(fmt), args);
}

void show_date(ScreenView& v, int day, int first_weekday_slot, int most_days)
{
    if (day < 1) day = 1;
    // [I] A month is 28 days of four 7-day weeks (frontend.md §12.2); the screenshots' "195 DAYS, 7 M, 4 W, SAT"
    // fit with day 1 a Monday.
    const int month = (day - 1) / 28 % 12 + 1, week = (day - 1) % 28 / 7 + 1, weekday = (day - 1) % 7;
    auto digits = [&](const i32* ids, int n, int value) {
        for (int i = 0; i < n; ++i) {
            const std::size_t it = v.item_by_id(ids[i]);
            int pow = 1;
            for (int k = 0; k < i; ++k) pow *= 10;
            v.set_visible(it, i == 0 || value >= pow); // no leading zeros
            v.set_property(it, kPropertyParam, static_cast<float>(kDigitSlot0 + value / pow % 10));
        }
    };
    digits(kDayDigits, 4, std::min(day, most_days));
    digits(kMonthDigits, 3, month);
    digits(kWeekDigits, 3, week);
    v.set_property(v.item_by_id(kWeekday), kPropertyParam, static_cast<float>(first_weekday_slot + kWeekdaySlots[weekday]));
}

void HudHeader::set(const SaveState& save, const TextBank* bank, int course)
{
    if (!view_) return;
    ScreenView& v = *view_;
    show_date(v, save.day(), kFirstWeekdaySlot, 999);
    const int night = save.night() ? 1 : 0;
    // The weather's icon and its day sky, the night's coming next: fine, overcast, rain, snow, fog and snow with fog
    // (0x228C7C, 0x229420, 0x22AFC0) [I: what the last ones are]
    constexpr std::array<std::array<int, 2>, 6> kWeather{{{3, 22}, {2, 20}, {4, 24}, {5, 26}, {7, 30}, {6, 28}}};
    const bool snows = course == 8 || course == 9;
    const std::array<std::size_t, 4> look{0, 1, snows ? 3u : 2u, snows ? 5u : 4u};
    const auto& [icon, sky] = kWeather[look[static_cast<std::size_t>(std::clamp(save.weather(), 0, 3))]];
    v.set_property(v.item_by_id(kHour), kPropertyParam, static_cast<float>(kDayPicture + night));
    v.set_property(v.item_by_id(kFrame), kPropertyFrame, static_cast<float>(night));
    v.set_property(v.item_by_id(kWeatherIcon), kPropertyParam, static_cast<float>(icon));
    v.set_property(v.item_by_id(kSky), kPropertyParam, static_cast<float>(sky + night));
    v.set_visible(v.item_by_id(kWeatherBadge), save.weather_is_set());
    // 0x229300: string 804 (and the shorter forms) with black digits and a navy CP [C: screenshots]
    if (bank) v.set_text(v.item_by_id(kMoneyText), cp_text(*bank, save.money(), 0, 4));
    else v.set_text(v.item_by_id(kMoneyText), ascii_to_glyphs(format_cp(save.money())));
}

void HudHeader::draw(Renderer2D& r, TextRenderer* text)
{
    if (view_) view_->draw(r, text);
}

} // namespace txrd2r
