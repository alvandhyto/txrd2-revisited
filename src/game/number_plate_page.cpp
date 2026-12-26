// Page 21: TUNE UP's NUMBER PLATE, "LICENSE PLATE EDIT" (docs/specs/frontend.md §18): the plate's design, its
// backlighting, the six characters on a keyboard, "Is this ok?", then the current car's record +0xBC…+0xC2.
//
// PLACEHOLDERS, tracked in frontend.md §18: which designs are offered (ours: the three the screenshot shows, plus the
// car's own), the screens' animations, and the page's own question window (ours uses the shared YES/NO window).
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/text.hpp"
#include "game/front_end.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <vector>

namespace txrd2r {

namespace {

// §18.1 screens: 288 = 19,680 the backdrop, 289 = 19,681 the designs, 290 = 19,682 the title, 291 = 19,683 the
// keyboard and the plate's characters, 292 = 19,684 BACKLIGHTING / NO BACKLIGHTING.
constexpr u32 kBackdrop = 19680, kDesigns = 19681, kTitle = 19682, kKeyboard = 19683, kBacklight = 19684;
// §18.2 the record: +0xBC the plate type, +0xBD … +0xC2 the six characters
constexpr u32 kPlateType = 0xBC, kPlateChars = 0xBD;
constexpr int kChars = 6;
// 0x34A440 / 0x34A4D0 by plate type 0-17: the "SAMPLE" text's palette and the plate picture's slot on 19,681
constexpr int kTypePalette[18] = {1, 3, 0, 1, 2, 1, 2, 2, 2, 0, 0, 0, 2, 2, 2, 0, 0, 2};
constexpr int kTypeSlot[18] = {6, 5, 4, 6, 7, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18};
// the designs offered [I: the screenshot shows green, white and yellow with nothing past them]; 3 / 4 white /
// yellow, 5 / 6 the same backlit (0x362BE0 maps 5 → 4 and 6 → 3 when not lit [C], hence lit pairs)
constexpr int kGreen = 2, kWhite = 3, kYellow = 4, kWhiteLit = 5, kYellowLit = 6;
// 19,681: groups 10-13 the four plates (each a "SAMPLE" sprite, then the plate), group 15 all of them, 14 the arrows
constexpr i32 kPlateGroups[4] = {10, 11, 12, 13};
constexpr i32 kPlatesGroup = 15, kArrows = 14;
constexpr float kPlatesY = 136, kPlatesTopY = 74; // the plate moves up for the backlighting and the keyboard [C by eye]
// 19,683: keys 2-51 the gold cursor circles, 58-63 the underlines, 64-69 the plate's characters, 1 / 52 / 57 End
constexpr i32 kFirstKey = 2, kFirstUnderline = 58, kFirstChar = 64, kEndNormal = 1, kEndCursor = 52, kEndWide = 57;
constexpr int kKeys = 50, kEnd = 50; // key indices 0-49, 50 = End
// key → character code: A-M, N-Z (12-37), 0-9 (0-9), - + / and × ¥ @ # $ · ? & % (38-49), space (key 48: code 10), Bs
constexpr int kBackspaceKey = 49, kBlank = 10;
// 19,684: items 2 / 3 the gold circles, texts 5 BACKLIGHTING and 4 NO BACKLIGHTING (strings 3548, 3549)
constexpr u32 kBacklightYes = 3548, kBacklightNo = 3549;
constexpr u32 kDesignHelp = 3543, kLitHelp = 3544, kInputHelp = 3546, kQuestion = 3547;
constexpr i32 kPictureProperty = 0, kPaletteProperty = 23, kYProperty = 3;

enum class Stage { Design, Backlight, Input };

int code_for_key(int k)
{
    if (k < 26) return k + 12;      // letters
    if (k < 36) return k - 26;      // digits
    if (k < 48) return 38 + (k - 36); // symbols
    return kBlank;                  // space
}
// the glyph's slot in 19,683's character table: 0-9 digits, then A-Z, then the symbols [C: picture 0's order]
int glyph_slot(int code) { return code < 10 ? code : code - 2; }

class NumberPlatePage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        for (const u32 e : {kBackdrop, kDesigns, kTitle, kKeyboard, kBacklight}) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("number plate screen %u: %s", e, error.c_str());
                return;
            }
            screens_.push_back(std::move(*v));
        }
        hud_.load(ctx.vfs);
        yes_no_.load(ctx.vfs, Dialog::Kind::YesNo);
        // the car's plate: its type (0 reads as white [I]) and characters
        const std::vector<u8> rec = record();
        int type = rec.size() > kPlateChars + kChars ? rec[kPlateType] : kWhite;
        if (type <= 0 || type >= 18) type = kWhite;
        lit_ = type == kWhiteLit || type == kYellowLit;
        const int base = type == kWhiteLit ? kWhite : type == kYellowLit ? kYellow : type;
        designs_ = {kGreen, kWhite, kYellow};
        if (std::find(designs_.begin(), designs_.end(), base) == designs_.end()) designs_.push_back(base);
        design_ = static_cast<int>(std::find(designs_.begin(), designs_.end(), base) - designs_.begin());
        for (int i = 0; i < kChars; ++i)
            chars_[static_cast<std::size_t>(i)] = rec.size() > kPlateChars + kChars ? rec[kPlateChars + static_cast<u32>(i)] : kBlank;
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 5) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (closing_window_) {
            closing_window_ = yes_no_.close();
            if (!closing_window_ && answer_ == 0) save_plate();
        } else if (!leaving_ && !yes_no_.busy()) {
            if (yes_no_.shown()) handle_question(code);
            else handle(code);
        }
        yes_no_.frame(fe.text, answer_, static_cast<int>(kQuestion));
        fill(fe.text ? fe.text->bank() : nullptr);
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 5) return;
        Renderer2D& r = ctx.renderer;
        screens_[0].draw(r, fe.text);
        if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr);
        hud_.draw(r, fe.text);
        if (stage_ != Stage::Input) screens_[2].draw(r, fe.text); // the title isn't on the keyboard [C by eye]
        screens_[1].draw(r, fe.text);
        if (stage_ == Stage::Backlight) screens_[4].draw(r, fe.text);
        if (stage_ == Stage::Input) screens_[3].draw(r, fe.text);
        if (yes_no_.shown()) yes_no_.draw(r, fe.text);
        const int help = yes_no_.shown()             ? -1
                         : stage_ == Stage::Design    ? static_cast<int>(kDesignHelp)
                         : stage_ == Stage::Backlight ? static_cast<int>(kLitHelp) + (lit_ ? 0 : 1)
                                                      : static_cast<int>(kInputHelp);
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help, fe.help_hints);
    }

private:
    void set_byte(u32 offset, u8 value)
    {
        if (fe_->custom) fe_->set_tuned_byte(*save_, offset, value);
        else save_->set_garage_record_byte(save_->current_car(), offset, value);
    }
    std::vector<u8> record() const
    {
        if (fe_->custom) return fe_->custom->record;
        return save_ && save_->current_car() >= 0 ? save_->garage_record(save_->current_car()) : std::vector<u8>{};
    }
    int type() const
    {
        const int base = designs_[static_cast<std::size_t>(design_)];
        if (lit_ && base == kWhite) return kWhiteLit;
        if (lit_ && base == kYellow) return kYellowLit;
        return base;
    }
    bool can_light() const
    {
        const int base = designs_[static_cast<std::size_t>(design_)];
        return base == kWhite || base == kYellow; // [I] only the white and yellow plates have lit types
    }

    void handle(MenuCode code)
    {
        switch (stage_) {
        case Stage::Design: {
            const int step = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
            const int n = static_cast<int>(designs_.size());
            if (step != 0) {
                const int to = design_ + step;
                play_menu_sound(to < 0 || to >= n ? kMenuSoundRefused : kMenuSoundCursor);
                if (to >= 0 && to < n) design_ = to;
            } else if (code == MenuCode::Confirm) {
                play_menu_sound(kMenuSoundConfirm);
                if (can_light()) {
                    stage_ = Stage::Backlight;
                } else {
                    lit_ = false;
                    open_input();
                }
            } else if (code == MenuCode::Back) {
                play_menu_sound(kMenuSoundBack);
                fe_->request_page(fe_->tuning_page(), true);
                leaving_ = true;
            }
            break;
        }
        case Stage::Backlight:
            if (code == MenuCode::Left || code == MenuCode::Right) {
                const bool to = code == MenuCode::Left;
                play_menu_sound(to == lit_ ? kMenuSoundRefused : kMenuSoundCursor);
                lit_ = to;
            } else if (code == MenuCode::Confirm) {
                play_menu_sound(kMenuSoundConfirm);
                open_input();
            } else if (code == MenuCode::Back) {
                play_menu_sound(kMenuSoundBack);
                stage_ = Stage::Design;
            }
            break;
        case Stage::Input: handle_input(code); break;
        }
    }

    void open_input()
    {
        stage_ = Stage::Input;
        key_ = 0;
        position_ = 0; // on the first character [C: tu37]
    }

    // the keyboard: rows of 13, 13, 13 and 11 keys, End under them [C: 19,683's layout]
    void handle_input(MenuCode code)
    {
        const auto row_of = [](int k) { return k == kEnd ? 4 : k / 13; };
        const auto row_len = [](int row) { return row < 3 ? 13 : row == 3 ? 11 : 1; };
        int row = row_of(key_), col = key_ == kEnd ? 0 : key_ % 13;
        int to = key_;
        if (code == MenuCode::Left || code == MenuCode::Right) {
            if (row == 4) return;
            col = (col + (code == MenuCode::Left ? -1 : 1) + row_len(row)) % row_len(row);
            to = row * 13 + col;
        } else if (code == MenuCode::Up || code == MenuCode::Down) {
            row = std::clamp(row + (code == MenuCode::Up ? -1 : 1), 0, 4);
            to = row == 4 ? kEnd : row * 13 + std::min(col, row_len(row) - 1);
            if (row_of(key_) == 4 && code == MenuCode::Up) to = 3 * 13 + 5; // from End to the bottom row's middle [I]
        } else if (code == MenuCode::Confirm) {
            if (key_ == kEnd) {
                play_menu_sound(kMenuSoundConfirm);
                answer_ = 0;
                yes_no_.open(fe_->anims);
            } else if (key_ == kBackspaceKey) {
                play_menu_sound(kMenuSoundBack);
                if (chars_[static_cast<std::size_t>(position_)] == kBlank && position_ > 0) --position_;
                chars_[static_cast<std::size_t>(position_)] = kBlank;
            } else {
                play_menu_sound(kMenuSoundConfirm);
                chars_[static_cast<std::size_t>(position_)] = static_cast<u8>(code_for_key(key_));
                if (position_ < kChars - 1) ++position_;
                else key_ = kEnd; // [I] the last character moves the cursor to End
            }
            return;
        } else if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            stage_ = can_light() ? Stage::Backlight : Stage::Design;
            return;
        }
        if (to != key_) {
            play_menu_sound(kMenuSoundCursor);
            key_ = to;
        }
    }

    void handle_question(MenuCode code)
    {
        if (code == MenuCode::Up || code == MenuCode::Down) {
            play_menu_sound(kMenuSoundCursor);
            answer_ = 1 - answer_;
        } else if (code == MenuCode::Confirm || code == MenuCode::Back) {
            if (code == MenuCode::Back) answer_ = 1;
            play_menu_sound(answer_ == 0 ? kMenuSoundConfirm : kMenuSoundBack);
            closing_window_ = yes_no_.close();
        }
    }

    // §18.2 YES: the type and the six characters into the record, back to TUNE UP
    void save_plate()
    {
        if (!save_ || record().empty()) return;
        set_byte(kPlateType, static_cast<u8>(type()));
        for (int i = 0; i < kChars; ++i)
            set_byte(kPlateChars + static_cast<u32>(i), chars_[static_cast<std::size_t>(i)]);
        fe_->request_page(fe_->tuning_page(), true);
        leaving_ = true;
    }

    void set_plate(ScreenView& v, i32 group, int type, bool sample)
    {
        const auto kids = v.children(v.item_by_id(group));
        if (kids.size() < 2) return;
        v.set_visible(kids[0], sample);
        v.set_property(kids[0], kPaletteProperty, static_cast<float>(kTypePalette[type]));
        v.set_property(kids[1], kPictureProperty, static_cast<float>(kTypeSlot[type]));
    }

    void fill(const TextBank* bank)
    {
        ScreenView& d = screens_[1];
        const int n = static_cast<int>(designs_.size());
        // the plates: the one before the chosen one, the chosen one (bigger, in the middle), the next; group 13 is for
        // sliding [I]
        for (int k = 0; k < 4; ++k) {
            const int i = design_ - 1 + k;
            const bool shown = (stage_ == Stage::Design && k < 3 && i >= 0 && i < n) || (stage_ != Stage::Design && k == 1);
            d.set_visible(d.item_by_id(kPlateGroups[k]), shown);
            if (shown) set_plate(d, kPlateGroups[k], k == 1 ? type() : designs_[static_cast<std::size_t>(i)], stage_ != Stage::Input);
        }
        d.set_property(d.item_by_id(kPlatesGroup), kYProperty, stage_ == Stage::Design ? kPlatesY : kPlatesTopY);
        d.set_visible(d.item_by_id(kArrows), stage_ == Stage::Design);
        if (bank) {
            ScreenView& b = screens_[4];
            b.set_text(b.item_by_id(5), bank->string(kBacklightYes));
            b.set_text(b.item_by_id(4), bank->string(kBacklightNo));
            // the chosen circle gold (picture 1) with its ring (2 / 3), the other white (picture 0) [C by eye: tu36]
            b.set_visible(b.item_by_id(2), lit_);
            b.set_visible(b.item_by_id(3), !lit_);
            b.set_property(b.item_by_id(0), kPictureProperty, lit_ ? 1.0f : 0.0f);
            b.set_property(b.item_by_id(1), kPictureProperty, lit_ ? 0.0f : 1.0f);
        }
        ScreenView& kb = screens_[3];
        for (int k = 0; k < kKeys; ++k) kb.set_visible(kb.item_by_id(kFirstKey + k), k == key_);
        kb.set_visible(kb.item_by_id(kEndCursor), key_ == kEnd);
        kb.set_visible(kb.item_by_id(kEndNormal), true); // the End pill [C: tu37]
        kb.set_visible(kb.item_by_id(kEndWide), false);
        for (int i = 0; i < kChars; ++i) {
            const int c = chars_[static_cast<std::size_t>(i)];
            const std::size_t item = kb.item_by_id(kFirstChar + i);
            kb.set_visible(item, c != kBlank && c != 11);
            if (c != kBlank && c != 11) {
                kb.set_property(item, kPictureProperty, static_cast<float>(glyph_slot(c)));
                kb.set_property(item, kPaletteProperty, static_cast<float>(kTypePalette[type()])); // as "SAMPLE" [I]
            }
            kb.set_visible(kb.item_by_id(kFirstUnderline + i), i == position_ && key_ != kEnd);
        }
    }

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> screens_;
    HudHeader hud_;
    Dialog yes_no_;
    MenuCodeReader reader_;
    Stage stage_ = Stage::Design;
    std::vector<int> designs_;
    std::array<u8, kChars> chars_{};
    int design_ = 0, key_ = 0, position_ = 0, answer_ = 0;
    bool lit_ = false, leaving_ = false, closing_window_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_number_plate_page() { return std::make_unique<NumberPlatePage>(); }

} // namespace txrd2r
