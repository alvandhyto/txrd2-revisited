#include "game/save_editor.hpp"

#include "audio/menu_sound.hpp"
#include "menu/hud_header.hpp"
#include "menu/tap_targets.hpp"
#include "menu/text_draw.hpp"
#include "render/renderer2d.hpp"

#include <array>
#include <vector>

namespace txrd2r {

namespace {

struct RowText {
    const char* label;
    const char* help; // #: the buttons for large steps
};
constexpr std::array<RowText, SaveEdit::kRows> kText{{
    {"MONEY", "Steps of 100,000 CP. #: 10,000,000 CP."},
    {"FANS", "More fans, more rivals. #: steps of 1,000."},
    {"RACE LEVEL", "Decides which races are open. #: steps of 5."},
    {"CAR WEAR", "Of the car you drive now. #: steps of 10%."},
    {"WEATHER DOLLS", "RIGHT gives you all four."},
}};

constexpr int kLeft = 112, kRight = 528, kTop = 104, kTitle = 24, kFirst = 144, kPitch = 32, kRowHeight = 24, kMargin = 16, kArrow = 16;
constexpr int kBottom = kFirst + kPitch * SaveEdit::kRows + 32;
constexpr int kValueLeft = 304;
constexpr u32 kLabelPalette = 4, kChangedPalette = 3;
constexpr u32 kAtLeft = 0x21, kCentred = 0x22, kAtRight = 0x24;
constexpr Rgba kShade{0, 0, 0, 130}, kEdge{40, 40, 44, 255}, kPaper{226, 226, 220, 255}, kGold{232, 184, 48, 255}, kChosen{250, 222, 130, 255};

void fill(Renderer2D& r, int x0, int y0, int x1, int y1, Rgba c)
{
    r.fill(static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1 - x0), static_cast<float>(y1 - y0), c);
}

} // namespace

void SaveEditor::open(const SaveState& save)
{
    edit_.emplace(save);
    row_ = 0;
}

SaveEditor::Result SaveEditor::handle(MenuCode code)
{
    if (!edit_) return Result::Discard;
    if (TapTargets* const taps = tap_targets()) { // a tap on the chosen row is one step up
        std::vector<TapPlace> places;
        for (int i = 0; i < SaveEdit::kRows; ++i) {
            const auto y = static_cast<float>(kFirst + kPitch * i);
            places.push_back({kLeft, y, kRight, y + kRowHeight});
        }
        taps->offer(this, row_, std::move(places), true, false, kPadRight);
    }
    const auto step = [&](int by, bool large) {
        play_menu_sound(edit_->step(static_cast<SaveEdit::Row>(row_), by, large) ? kMenuSoundCursor : kMenuSoundRefused);
    };
    switch (code) {
    case MenuCode::Up:
    case MenuCode::Down:
        row_ = (row_ + (code == MenuCode::Down ? 1 : SaveEdit::kRows - 1)) % SaveEdit::kRows;
        play_menu_sound(kMenuSoundCursor);
        break;
    case MenuCode::Left: step(-1, false); break;
    case MenuCode::Right: step(1, false); break;
    case MenuCode::L1: step(-1, true); break;
    case MenuCode::R1: step(1, true); break;
    case MenuCode::Confirm: play_menu_sound(kMenuSoundConfirm); return Result::Save;
    case MenuCode::Back: play_menu_sound(kMenuSoundBack); return Result::Discard;
    default: break;
    }
    return Result::Open;
}

void SaveEditor::apply(SaveState& save) const
{
    if (edit_) edit_->apply(save);
}

std::string SaveEditor::help(const KeyBindings* keys) const
{
    std::string s = kText[static_cast<std::size_t>(row_)].help;
    const std::string buttons = keys ? key_name(keys->menu_key(kPadL1)) + " / " + key_name(keys->menu_key(kPadR1)) : "L1 / R1";
    if (const auto at = s.find('#'); at != std::string::npos) s.replace(at, 1, buttons);
    return s;
}

void SaveEditor::draw(Renderer2D& r, TextRenderer* text) const
{
    if (!edit_ || !text) return;
    r.fill(0, 0, kScreenWidth, kScreenHeight, kShade);
    fill(r, kLeft - 2, kTop - 2, kRight + 2, kBottom + 2, kEdge);
    fill(r, kLeft, kTop, kRight, kBottom, kPaper);
    fill(r, kLeft, kTop, kRight, kTop + kTitle, kGold);
    text->draw({kLeft, kTop, kRight, kTop + kTitle, 0, kCentred}, ascii_to_glyphs("SAVE EDITOR"));

    const TextBank* bank = text->bank();
    for (int i = 0; i < SaveEdit::kRows; ++i) {
        const auto row = static_cast<SaveEdit::Row>(i);
        const int y = kFirst + kPitch * i, value = edit_->value(row);
        if (i == row_) fill(r, kLeft + 4, y, kRight - 4, y + kRowHeight, kChosen);
        const float opacity = edit_->can_change(row) ? 1.0f : 0.3f;
        const u32 palette = edit_->changed(row) ? kChangedPalette : 0;
        text->draw({kLeft + kMargin, y, kValueLeft, y + kRowHeight, 0, kAtLeft, opacity, kLabelPalette}, ascii_to_glyphs(kText[static_cast<std::size_t>(i)].label));
        std::vector<u16> shown;
        switch (row) {
        case SaveEdit::kMoney:
            shown = bank ? cp_text(*bank, static_cast<u32>(value), palette, kLabelPalette) : ascii_to_glyphs(format_cp(static_cast<u64>(value)));
            break;
        case SaveEdit::kWear: shown = ascii_to_glyphs(edit_->can_change(row) ? std::to_string(value) + "%" : "NO CAR"); break;
        case SaveEdit::kDolls: shown = ascii_to_glyphs(std::to_string(value) + " / " + std::to_string(SaveState::kDollCount)); break;
        default: shown = ascii_to_glyphs(std::to_string(value)); break;
        }
        const int right = kRight - kMargin;
        text->draw({kValueLeft + kArrow, y, right - kArrow, y + kRowHeight, 0, kCentred, opacity, palette, true}, shown);
        if (i != row_ || !edit_->can_change(row)) continue;
        text->draw({kValueLeft, y, kValueLeft + kArrow, y + kRowHeight, 0, kAtLeft}, ascii_to_glyphs("<"));
        text->draw({right - kArrow, y, right, y + kRowHeight, 0, kAtRight}, ascii_to_glyphs(">"));
    }
    text->draw({kLeft + kMargin, kBottom - 28, kRight - kMargin, kBottom - 6, 0, kCentred, 1, kLabelPalette, true}, ascii_to_glyphs("OK: SAVE    CANCEL: CHANGE NOTHING"));
}

} // namespace txrd2r
