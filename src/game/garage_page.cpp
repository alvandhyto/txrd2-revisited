// Page 10: GARAGE (docs/specs/frontend.md §14), from page 12: the current car turning on the backdrop, its spec row,
// and the 9-icon bar PLAYER'S CAR, TUNE UP, CONNECTION NET, PLAYER STATS, RIVAL INFO, SPONSOR INFO, PRIZE INFO,
// COURSE INFO and DOLL.
//
// Screens 286 (19,678, the backdrop) and 287 (19,679, the bar: GARAGE title, name pill text 29, icons group 32,
// frames group 33); the day / money header and the spec row are the dealers' (§12.5).
// PLACEHOLDERS, tracked in frontend.md §14: the opening wait (0x274A40) is "until the bar's slot 0 ends", as the shop;
// the viewer flag +0x1F0 (0x20FE10 / 0x210020(5, 1)) isn't modelled; the record's tuning parts aren't drawn.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/car_view.hpp"
#include "game/front_end.hpp"
#include "input/menu_code.hpp"
#include "menu/cursor.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"

#include <array>
#include <optional>
#include <vector>

namespace txrd2r {

namespace {

constexpr u32 kBackdropEntry = 19678, kBarEntry = 19679, kSpecScreen = 19586;
constexpr i32 kIconsGroup = 32, kFramesGroup = 33, kNameText = 29;
constexpr u32 kFirstName = 983, kFirstHelp = 2830;
// §14.2: confirm (0x2742F0, jump table 0x3DB640) by cursor.
constexpr std::array<int, 9> kPageForItem{25, 44, 3, 41, 36, 40, 27, 4, 5};
constexpr u32 kAllMask = 0x1FF, kDollBit = 1u << 8;
constexpr u32 kDollFlags = 0xCDC; // §14.1: save bit array; DOLL is on when any of bits 0-3 is set
constexpr u32 kBarEnterAnim = 723, kBarSecondAnim = 724;
constexpr std::size_t kEnterSlot = 0, kSecondSlot = 1;
constexpr float kDisabledOpacity = 0.3f;
constexpr i32 kOpacityProperty = 15;
constexpr u32 kNightFlag = 0xD14; // §11: back goes to page 13 when this byte is 1 [I: night]
// The car fills the screen, as on the dealers [C: the garage dump's camera is the showroom one, §14.3].
constexpr float kCarX = 0, kCarY = 0, kCarW = 640, kCarH = 448;

class GaragePage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        for (const u32 e : {kBackdropEntry, kBarEntry}) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("garage screen %u: %s", e, error.c_str());
                return;
            }
            screens_.push_back(std::move(*v));
        }
        db_ = CarDatabase::load(ctx.vfs, &error);
        if (!db_) TXRD2R_LOG_ERROR("car database: %s", error.c_str());
        if (auto v = ScreenView::load(ctx.vfs, kSpecScreen, &error)) spec_ = std::move(*v);
        hud_.load(ctx.vfs);
        if (save_) {
            const auto cars = save_->garage();
            TXRD2R_LOG_INFO("garage: %zu cars, current position %d", cars.size(), save_->current_car());
        }
        // §14.1: the mask, DOLL only once one of the four doll flags is set.
        mask_ = kAllMask;
        if (save_) {
            const auto& b = save_->bytes();
            if (b.size() > kDollFlags && (b[kDollFlags] & 0xFu) == 0) mask_ &= ~kDollBit;
        }
        // §14.1: the starting cursor is the item whose page the player comes back from, else 0.
        cursor_ = 0;
        for (std::size_t i = 0; i < kPageForItem.size(); ++i)
            if (kPageForItem[i] == fe.previous_page) cursor_ = static_cast<int>(i);
        if (!((mask_ >> cursor_) & 1u)) cursor_ = 0;
        // §14.1 open (0x274AF0): the bar is given 723 at slot 0 (the entrance) and 724 at slot 1 (the exit), neither
        // looping; the frame widget on group 33 with pulse 583.
        bar().play(kEnterSlot, anim(kBarEnterAnim), false);
        bar().play(kSecondSlot, anim(kBarSecondAnim), false);
        frames_.attach(&bar(), kFramesGroup);
        frames_.restart(cursor_, anim(FrameCursor::kPulseAnim));
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 2) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (!bar().playing(kEnterSlot) && !closing_) handle(code);
        bar().advance(kEnterSlot);
        // §14.1: 724 is the tiles' exit (scale 1 → 0, palette 7 → 0); it only moves once the page is left [I: the close
        // 0x274940 advances slot 1, as the opening 0x274A40 advances slot 0].
        if (closing_) bar().advance(kSecondSlot);
        frames_.advance();
        const auto kids = bar().children(bar().item_by_id(kIconsGroup));
        for (std::size_t i = 0; i < kids.size() && i < 32; ++i)
            bar().set_property(kids[i], kOpacityProperty, ((mask_ >> i) & 1u) ? 1.0f : kDisabledOpacity);
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr)
            bar().set_text(bar().item_by_id(kNameText), bank->string(kFirstName + static_cast<u32>(cursor_)));
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
        // §14.3: the current car (save +0x387C, a list position) in its colour.
        // PLACEHOLDER [I]: with no current car the game shows the record at +0x3880; ours shows none.
        if (db_) {
            const SaveState::GarageCar g = save_ && save_->current_car() >= 0 ? save_->garage_car(save_->current_car())
                                                                                : SaveState::GarageCar{};
            car_ = g.car >= 0 && db_->car(g.car) ? g.car : -1;
            view_.show(ctx, *db_, car_, g.colour >= 0 ? g.colour : -1,
                       save_ && save_->current_car() >= 0 ? car_tuning(save_->garage_record(save_->current_car())) : CarTuning{}); // [?] negative values (−2 seen): not a dealer colour
        }
        view_.turn();
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 2) return;
        Renderer2D& r = ctx.renderer;
        screens_[0].draw(r, fe.text);
        view_.draw(ctx, kCarX, kCarY, kCarW, kCarH);
        if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr);
        hud_.draw(r, fe.text);
        bar().draw(r, fe.text);
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        if (spec_ && bank && car_ >= 0)
            if (const CarSpec* c = db_->car(car_)) 
                draw_car_spec_row(*spec_, *c, car_, *bank, r, fe.text,
                                  save_ ? save_->garage_record(save_->current_car()) : std::vector<u8>{});
        if (fe.help_bar)
            fe.help_bar->draw(r, fe.text, static_cast<int>(kFirstHelp + static_cast<u32>(cursor_)), fe.help_hints);
    }

private:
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
            // §14.2 (0x2741F0): page 12, or 13 when save byte +0xD14 is 1.
            play_menu_sound(kMenuSoundBack);
            const bool night = save_ && save_->bytes().size() > kNightFlag && save_->bytes()[kNightFlag] == 1;
            fe_->request_page(night ? 13 : kConquestHubPage, true);
            closing_ = true;
            return;
        }
        if (code == MenuCode::Confirm) {
            if (!((mask_ >> cursor_) & 1u)) {
                play_menu_sound(kMenuSoundRefused);
                return;
            }
            play_menu_sound(kMenuSoundConfirm);
            frames_.deactivate();
            // §14.2: pages 25, 44 and 5 are asked for without the timer (third argument 0), the others with it.
            const int page = kPageForItem[static_cast<std::size_t>(cursor_)];
            fe_->request_page(page, !(page == 25 || page == 44 || page == 5));
            closing_ = true;
        }
    }

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> screens_;
    std::optional<ScreenView> spec_;
    std::optional<CarDatabase> db_;
    HudHeader hud_;
    CarView view_{"garage-car", kGarageStudioEntry};
    FrameCursor frames_;
    MenuCodeReader reader_;
    int cursor_ = 0, car_ = -1;
    bool closing_ = false;
    u32 mask_ = kAllMask;
};

} // namespace

std::unique_ptr<FrontEndPage> make_garage_page() { return std::make_unique<GaragePage>(); }

} // namespace txrd2r
