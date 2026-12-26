// Page 39: SHOP (docs/specs/frontend.md §11): NEW CAR DEALER, USED CAR DEALER, TUNED CAR DEALER, PARTS SHOP and
// DRESS UP SHOP, from page 12.
//
// Screens 105 (background, 19,707) and 106 (the SHOP bar, 19,706).
// A rival who waits at the new car dealer's or in the parts shop asks for a race first.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/text.hpp"
#include "game/front_end.hpp"
#include "game/rival_challenge.hpp"
#include "input/menu_code.hpp"
#include "menu/cursor.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"

#include <array>
#include <vector>

namespace txrd2r {

namespace {

constexpr u32 kBackgroundEntry = 19707, kBarEntry = 19706;
constexpr i32 kIconsGroup = 20, kFramesGroup = 21, kNameText = 17;
constexpr u32 kFirstName = 992, kFirstHelp = 3046;
constexpr std::array<int, 5> kPageForItem{20, 46, 45, 24, 8};
constexpr u32 kNoCarMask = 0x3, kAllMask = 0x1F, kNoDressUpMask = 0xF;
constexpr std::size_t kCarKind = 0xC4; // of a car's record
constexpr u32 kBackgroundEnterAnim = 830, kBackgroundLoopAnim = 831, kBarEnterAnim = 832;
constexpr std::size_t kEnterSlot = 0, kLoopSlot = 1;
constexpr float kDisabledOpacity = 0.3f;
constexpr i32 kOpacityProperty = 15;

class ShopPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        ctx_ = &ctx;
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        for (const u32 e : {kBackgroundEntry, kBarEntry}) {
            std::string error;
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("shop screen %u: %s", e, error.c_str());
                return;
            }
            screens_.push_back(std::move(*v));
        }
        // frontend.md §11: the starting cursor is the shop the player comes back from.
        cursor_ = 0;
        for (std::size_t i = 0; i < kPageForItem.size(); ++i)
            if (kPageForItem[i] == fe.previous_page) cursor_ = static_cast<int>(i);
        if (fe.previous_page == kConquestHubPage) bg().play(kEnterSlot, anim(kBackgroundEnterAnim), false);
        bg().play(kLoopSlot, anim(kBackgroundLoopAnim), true);
        bar().play(kEnterSlot, anim(kBarEnterAnim), false);
        frames_.attach(&bar(), kFramesGroup);
        frames_.restart(cursor_, anim(FrameCursor::kPulseAnim));
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 2) return;
        const MenuCode code = reader_.next(ctx.pad);
        mask_ = kAllMask;
        if (save_ && save_->has_event(SaveState::kEventNoCar)) {
            mask_ = kNoCarMask;
        } else if (save_) { // a car of a kind that keeps its looks
            const std::vector<u8> car = save_->driven_record();
            if (car.size() > kCarKind && (car[kCarKind] == 2 || car[kCarKind] == 3)) mask_ = kNoDressUpMask;
        }
        if (challenge_.shown()) {
            meet(code);
            challenge_.tick(fe.text, *save_);
            fe.help_hints = HelpBar::kHintOk;
            return;
        }
        // Opening (0x2F44F0): no input until the bar's entrance ends.
        if (!bar().playing(kEnterSlot)) handle(code);
        bar().advance(kEnterSlot);
        bg().advance(kEnterSlot);
        bg().advance(kLoopSlot);
        frames_.advance();
        const auto kids = bar().children(bar().item_by_id(kIconsGroup));
        for (std::size_t i = 0; i < kids.size() && i < 32; ++i)
            bar().set_property(kids[i], kOpacityProperty, ((mask_ >> i) & 1u) ? 1.0f : kDisabledOpacity);
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr)
            bar().set_text(bar().item_by_id(kNameText), bank->string(kFirstName + static_cast<u32>(cursor_)));
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 2) return;
        if (challenge_.shown()) {
            challenge_.draw(ctx.renderer, fe.text);
            if (fe.help_bar) fe.help_bar->draw(ctx.renderer, fe.text, -1, fe.help_hints);
            return;
        }
        bg().draw(ctx.renderer, fe.text);
        bar().draw(ctx.renderer, fe.text);
        if (fe.help_bar)
            fe.help_bar->draw(ctx.renderer, fe.text, static_cast<int>(kFirstHelp + static_cast<u32>(cursor_)), fe.help_hints);
    }

private:
    ScreenView& bg() { return screens_[0]; }
    ScreenView& bar() { return screens_[1]; }
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }

    void handle(MenuCode code)
    {
        const int step = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        if (step != 0) {
            const CursorMove m = move_cursor(mask_, cursor_, step);
            play_menu_sound(m.kind == MoveKind::Stayed ? kMenuSoundRefused : kMenuSoundCursor);
            if (m.index != cursor_) {
                cursor_ = m.index;
                frames_.set(cursor_, anim(FrameCursor::kPulseAnim));
            }
            return;
        }
        if (code == MenuCode::Back) {
            // 0x2F2A90: back to the hub; PLACEHOLDER [I]: page 13 when save byte +0xD14 is 1 isn't modelled.
            play_menu_sound(kMenuSoundBack);
            fe_->request_page(kConquestHubPage, true);
            return;
        }
        if (code == MenuCode::Confirm) {
            if (!((mask_ >> cursor_) & 1u)) {
                play_menu_sound(kMenuSoundRefused);
                return;
            }
            play_menu_sound(kMenuSoundConfirm);
            frames_.deactivate();
            const int page = kPageForItem[static_cast<std::size_t>(cursor_)];
            const int place = page == kPartsShopPage ? SaveState::kMetAtParts : cursor_ == 0 ? SaveState::kMetAtDealer : -1;
            if (save_ && place >= 0 && challenge_.open(ctx_->vfs, fe_->anims, *save_, place)) return;
            fe_->request_page(page, true);
        }
    }

    // States 1 and 2: the rival, and whether to race. Back does nothing. (0x2F2BC0)
    void meet(MenuCode code)
    {
        if (settled_) {
            if (challenge_.closing()) return;
            settled_ = false;
            fe_->request_page(kPageForItem[static_cast<std::size_t>(cursor_)], true);
            return;
        }
        if (challenge_.busy()) return;
        if (code == MenuCode::Back) play_menu_sound(kMenuSoundRefused);
        if (code == MenuCode::Confirm) {
            play_menu_sound(kMenuSoundConfirm);
            if (challenge_.asking()) {
                challenge_.settle(*save_);
                settled_ = true;
            } else {
                challenge_.ask();
            }
        }
        if (challenge_.asking() && !settled_ && (code == MenuCode::Up || code == MenuCode::Down)) {
            const int to = code == MenuCode::Up ? 0 : 1;
            play_menu_sound(to == challenge_.answer() ? kMenuSoundRefused : kMenuSoundCursor);
            challenge_.choose(to);
        }
    }

    GameContext* ctx_ = nullptr;
    RivalChallenge challenge_;
    bool settled_ = false; // the question goes
    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> screens_;
    FrameCursor frames_;
    MenuCodeReader reader_;
    int cursor_ = 0;
    u32 mask_ = kNoCarMask;
};

} // namespace

std::unique_ptr<FrontEndPage> make_shop_page() { return std::make_unique<ShopPage>(); }

} // namespace txrd2r
