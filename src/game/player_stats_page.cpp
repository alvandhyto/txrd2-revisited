// PLAYER STATS (front-end page 41): the player's figures (docs/specs/frontend.md §28).
#include "game/net_page.hpp"

#include <algorithm>
#include <array>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kBack, kSheet };
constexpr i32 kRows = 15, kFirstLabel = 15;
constexpr u32 kLabelText = 3650, kLabelPalette = 4;
constexpr u32 kFirstTitle = 1616, kSecondTitle = 1672;
constexpr u32 kFramesASecond = 60, kFramesAnHour = 3600 * kFramesASecond, kFramesAMinute = 60 * kFramesASecond;
constexpr float kKmPerMile = 1.6093f;

class PlayerStatsPage final : public NetPage {
public:
    PlayerStatsPage() : NetPage({19542}, 19709) {}

private:
    void open(int) override
    {
        bring(kBack, 835);
        bring(kSheet, 390);
    }
    void close(int) override {} // at once
    void handle(MenuCode code) override
    {
        if (code != MenuCode::Confirm && code != MenuCode::Back) return;
        play_menu_sound(code == MenuCode::Confirm ? kMenuSoundConfirm : kMenuSoundBack);
        leave(kGaragePage);
    }
    std::vector<u16> help(const TextBank&) const override { return {}; }
    u32 hints() const override { return kQuestionHints; }

    void fill(const TextBank& bank) override // 0x2F70A0
    {
        for (i32 i = 0; i < kRows; ++i) put(kSheet, kFirstLabel + i, bank.string(kLabelText + static_cast<u32>(i)), kLabelPalette);
        if (!steady()) return;

        const auto text = [&](u32 string, std::vector<TextArg> args) { return format_text(bank.string(string), std::move(args)); };
        const auto number = [](u32 n) { return TextArg::num(static_cast<int>(n)); };
        const SaveState::Totals all = save_->totals();
        const bool metric = fe_->metric();
        const auto distance = [&](float km) { return metric ? km : km / kKmPerMile; };
        const auto [first, second] = save_->titles();
        const int day = std::max(save_->day() - 1, 0);

        std::vector<u16> speed = text(3667, {TextArg::num(static_cast<int>(std::min(distance(all.top_speed), 999.0f)))});
        if (metric) change_unit(speed, "mph", "km/h");
        std::vector<u16> driven = text(756, {TextArg::num(static_cast<int>(std::min(distance(all.distance), 999999.0f))), TextArg::num(0)});
        if (metric) {
            driven.pop_back(); // the sign for miles
            const std::vector<u16> km = ascii_to_glyphs("km");
            driven.insert(driven.end(), km.begin(), km.end());
        }
        const std::array<std::vector<u16>, kRows> values{
            ascii_to_glyphs(save_->player_name()),
            text(862, {TextArg::str(bank.string(kFirstTitle + first)), TextArg::str(bank.string(kSecondTitle + second))}),
            text(3666, {TextArg::num(day / 28 % 12 + 1), TextArg::num(day / 7 % 4 + 1)}),
            text(3670, {TextArg::num(std::min(all.won, 9999)), TextArg::num(std::min(all.lost, 9999))}),
            speed,
            text(945, {TextArg::num(0), number(std::min(all.corner_points, 99999u)), TextArg::num(0)}),
            cp_text(bank, save_->money(), 0, 0),
            cp_text(bank, all.earned, 0, 0),
            cp_text(bank, all.spent, 0, 0),
            driven,
            text(3671, {number(std::min(all.play_frames / kFramesAnHour, 999u)), number(all.play_frames / kFramesAMinute % 60)}),
            text(3665, {TextArg::num(static_cast<int>(save_->garage().size()))}),
            text(3665, {TextArg::num(save_->garage_limit())}),
            text(3669, {number(all.fans)}),
            text(3668, {TextArg::num(save_->prizes_won())}),
        };
        for (i32 i = 0; i < kRows; ++i) put(kSheet, i, values[static_cast<std::size_t>(i)]);
    }
};

} // namespace

std::unique_ptr<FrontEndPage> make_player_stats_page() { return std::make_unique<PlayerStatsPage>(); }

} // namespace txrd2r
