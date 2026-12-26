// The garage's DOLL (front-end page 5): puts up one of the player's weather dolls, or takes it away
// (docs/specs/weather_dolls.md §3).
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/car_view.hpp"
#include "game/front_end.hpp"
#include "game/weather_dolls.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace txrd2r {

namespace {

constexpr u32 kBackdropEntry = 19678, kShelfEntry = 19553;

constexpr i32 kFirstTag = 0, kFirstTile = 7, kFirstFrame = 17, kTitle = 29, kNow = 30, kThen = 31, kTags = 28, kFrames = 36;
constexpr int kPlaces = 5;
constexpr i32 kPictureProperty = 0;
constexpr int kFirstTilePicture = 2; // no doll's comes after the four

// The band behind the shelf: two pictures side by side, fading over from the doll before
constexpr std::array<std::array<i32, 2>, 2> kBandOld{{{24, 0}, {25, 1}}}, kBandNew{{{26, 0}, {27, 1}}};
constexpr int kFirstBandPicture = 7;
constexpr std::array<int, WeatherDolls::kCount + 1> kBandOf{1, 0, 3, 4, 2};
constexpr std::size_t kEnterSlot = 0, kExitSlot = 1, kBandSlot = 13;
constexpr u32 kEnter = 419, kExit = 420, kBandFade = 421;

constexpr u32 kTwoWords = 863, kFirstWeather = 3703, kDoll = 3708, kFirstHelp = 3694, kBlank = 814, kPlaced = 3699, kRemoved = 3700,
              kAlreadySet = 3701, kNotSet = 3702, kChosenPalette = 3;

class DollPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error = "no save";
        auto backdrop = save_ ? ScreenView::load(ctx.vfs, kBackdropEntry, &error) : std::nullopt;
        auto shelf = backdrop ? ScreenView::load(ctx.vfs, kShelfEntry, &error) : std::nullopt;
        db_ = CarDatabase::load(ctx.vfs, &error);
        if (!shelf || !db_) {
            TXRD2R_LOG_ERROR("dolls: %s", error.c_str());
            leave();
            return;
        }
        screens_ = {std::move(*backdrop), std::move(*shelf)};
        hud_.load(ctx.vfs);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        frames_.attach(&shelf_view(), kFrames);
        choices_ = WeatherDolls::choices(*save_);
        set_ = save_->weather_setting();
        const auto at = std::ranges::find(choices_, set_);
        cursor_ = at != choices_.end() ? static_cast<int>(at - choices_.begin()) : 0;
        for (int p = 0; p < kPlaces; ++p) {
            const bool used = p < count();
            for (const i32 first : {kFirstTile, kFirstFrame}) shelf_view().set_visible(shelf_view().item_by_id(first + p), used);
            if (used) picture(kFirstTile + p, kFirstTilePicture + choices_[static_cast<std::size_t>(p)]);
        }
        open_shelf(true);
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (!opening_ && !closing_ && !leaving_ && !message_.busy()) handle(code);
        advance();
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) {
            const bool told = !opening_ && !leaving_;
            put(kTitle, told ? name(*bank, choice()) : std::vector<u16>{});
            put(kNow, told ? name(*bank, set_) : std::vector<u16>{});
            put(kThen, told ? name(*bank, choice()) : std::vector<u16>{}, kChosenPalette);
            if (message_.shown()) message_.frame(fe.text, 0, words(*bank));
        }
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
        const int position = save_->current_car();
        const SaveState::GarageCar g = position >= 0 ? save_->garage_car(position) : SaveState::GarageCar{};
        const bool known = g.car >= 0 && db_->car(g.car);
        car_view_.show(ctx, *db_, known ? g.car : -1, g.colour >= 0 ? g.colour : -1,
                       position >= 0 ? car_tuning(save_->garage_record(position)) : CarTuning{});
        car_view_.turn();
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        screens_[0].draw(r, fe.text);
        car_view_.draw(ctx, 0, 0, 640, 448);
        hud_.set(*save_, fe.text ? fe.text->bank() : nullptr);
        hud_.draw(r, fe.text);
        shelf_view().draw(r, fe.text);
        if (message_.shown()) message_.draw(r, fe.text);
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, static_cast<int>(telling_ ? kBlank : kFirstHelp + static_cast<u32>(choice())), fe.help_hints);
    }

private:
    ScreenView& shelf_view() { return screens_[1]; }
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    void put(i32 item, std::vector<u16> glyphs, u32 palette = 0)
    {
        shelf_view().set_text(shelf_view().item_by_id(item), std::move(glyphs), palette);
    }
    void picture(i32 item, int n) { shelf_view().set_property(shelf_view().item_by_id(item), kPictureProperty, static_cast<float>(n)); }

    int count() const { return std::min(static_cast<int>(choices_.size()), kPlaces); }
    int choice() const { return choices_[static_cast<std::size_t>(cursor_)]; }

    static std::vector<u16> weather(const TextBank& bank, int doll) { return bank.string(kFirstWeather + static_cast<u32>(doll)); }
    static std::vector<u16> name(const TextBank& bank, int doll)
    {
        return format_text(bank.string(kTwoWords), {TextArg::str(weather(bank, doll)), TextArg::str(bank.string(kDoll))});
    }
    std::vector<u16> words(const TextBank& bank) const // 0x257BF0
    {
        const TextArg doll = TextArg::str(bank.string(kDoll));
        const bool none = choice() == SaveState::kWeatherAnew;
        if (choice() == set_) return format_text(bank.string(none ? kNotSet : kAlreadySet), {doll});
        return format_text(bank.string(none ? kRemoved : kPlaced), {TextArg::str(weather(bank, none ? set_ : choice())), doll});
    }

    void leave()
    {
        leaving_ = true;
        fe_->request_page(kGaragePage, false);
    }

    void handle(MenuCode code) // 0x2574A0
    {
        const int step = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        if (code == MenuCode::Confirm || code == MenuCode::Back) {
            play_menu_sound(code == MenuCode::Confirm ? kMenuSoundConfirm : kMenuSoundBack);
            frames_.deactivate();
            if (telling_) {
                closing_ = true;
            } else if (code == MenuCode::Confirm) {
                telling_ = true;
                message_.open(fe_->anims);
            } else {
                tags(false);
                leave();
            }
        } else if (!telling_ && step != 0) {
            play_menu_sound(count() > 1 ? kMenuSoundCursor : kMenuSoundRefused);
            cursor_ = (cursor_ + count() + step) % count();
            frames_.set(cursor_, anim(FrameCursor::kPulseAnim));
        }
    }

    // `anew`: the shelf comes in as at first
    void open_shelf(bool anew) // 0x2583D0
    {
        if (anew) {
            shelf_view().play(kEnterSlot, anim(kEnter), false);
            shelf_view().play(kExitSlot, anim(kExit), false);
        }
        opening_ = true;
        tags(false);
        band_ = old_band_ = band_wanted();
        frames_.restart(cursor_, anim(FrameCursor::kPulseAnim));
    }
    void tags(bool shown)
    {
        shelf_view().set_visible(shelf_view().item_by_id(kTags), shown);
        for (int p = 0; p < kPlaces; ++p) {
            const int doll = p < count() ? choices_[static_cast<std::size_t>(p)] : SaveState::kWeatherAnew;
            shelf_view().set_visible(shelf_view().item_by_id(kFirstTag + p), doll == set_ && doll != SaveState::kWeatherAnew);
        }
    }

    void advance()
    {
        frames_.advance();
        if (leaving_) shelf_view().advance(kExitSlot);
        if (closing_ && !message_.close()) { // the choice is made as the message goes (0x257370)
            closing_ = telling_ = false;
            const bool changed = choice() != set_;
            set_ = choice();
            save_->set_weather_setting(set_);
            open_shelf(changed);
        }
        if (opening_ && !shelf_view().advance(kEnterSlot)) {
            opening_ = false;
            tags(true);
        }
        if (band_wanted() != band_) {
            old_band_ = std::exchange(band_, band_wanted());
            shelf_view().play(kBandSlot, anim(kBandFade), false);
        }
        if (old_band_ != band_ && !shelf_view().advance(kBandSlot)) old_band_ = band_;
        for (const auto& [item, half] : kBandOld) picture(item, kFirstBandPicture + 2 * old_band_ + half);
        for (const auto& [item, half] : kBandNew) picture(item, kFirstBandPicture + 2 * band_ + half);
    }
    int band_wanted() const { return kBandOf[static_cast<std::size_t>(choice())]; }

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> screens_;
    std::optional<CarDatabase> db_;
    HudHeader hud_;
    Dialog message_;
    CarView car_view_{"doll-car", kGarageStudioEntry};
    FrameCursor frames_;
    MenuCodeReader reader_;
    std::vector<int> choices_;
    int cursor_ = 0, set_ = SaveState::kWeatherAnew;
    int band_ = 0, old_band_ = 0;
    bool telling_ = false; // state 1, the message
    bool opening_ = false, closing_ = false, leaving_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_doll_page() { return std::make_unique<DollPage>(); }

} // namespace txrd2r
