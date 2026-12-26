// The MYSTERIOUS SHOP (front-end page 16), open at night: it sells the four weather dolls (docs/specs/weather_dolls.md §2).
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/text.hpp"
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

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace txrd2r {

namespace {

constexpr u32 kRoomEntry = 19554, kShelfEntry = 19555;

enum class State { Shelf = 0, Ask = 1, Bought = 2, NoMoney = 3 };
constexpr int kYes = 0, kNo = 1;

// On the room: the picture of the doll under the cursor, which fades over from the one before
constexpr i32 kOldPicture = 18, kNewPicture = 19, kPictureProperty = 0;
constexpr std::array<int, WeatherDolls::kCount> kPictureOf{2, 1, 3, 4};
constexpr std::size_t kEnterSlot = 1, kLoopSlot = 2, kPictureSlot = 13;
constexpr u32 kRoomEnter = 423, kRoomLoop = 424, kPictureFade = 425, kShelfEnter = 426;
// On the shelf
constexpr i32 kFirstTile = 2, kFirstFrame = 10, kName = 14, kPrice = 17, kTiles = 19, kFrames = 20;
constexpr i32 kOpacity = 15;
constexpr float kDimmed = 0.3f;
constexpr u32 kCpPalette = 4;

constexpr u32 kTwoWords = 863, kFirstWeather = 3703, kDoll = 3708, kFirstHelp = 3709, kBlank = 814, kNewLine = 1025, kPurchase = 1012,
              kPurchased = 1013, kNoFunds = 1011;

class MysteriousShopPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error = "no save";
        auto room = save_ ? ScreenView::load(ctx.vfs, kRoomEntry, &error) : std::nullopt;
        auto shelf = room ? ScreenView::load(ctx.vfs, kShelfEntry, &error) : std::nullopt;
        if (!shelf) {
            TXRD2R_LOG_ERROR("mysterious shop: %s", error.c_str());
            leave();
            return;
        }
        screens_ = {std::move(*room), std::move(*shelf)};
        hud_.load(ctx.vfs);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        question_.load(ctx.vfs, Dialog::Kind::YesNo);
        frames_.attach(&shelf_view(), kFrames);
        offered_ = WeatherDolls::offered(*save_);
        open(State::Shelf, true);
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty() || leaving_) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (!opening_ && !closing_ && !message_.busy() && !question_.busy()) handle(code);
        if (leaving_) return;
        advance();
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        if (bank) {
            put(kName, opening_ && state_ == State::Shelf ? std::vector<u16>{} : name(*bank));
            put(kPrice, opening_ && state_ == State::Shelf ? std::vector<u16>{}
                                                          : cp_text(*bank, WeatherDolls::kPrice[static_cast<std::size_t>(cursor_)], 0, kCpPalette));
            if (question_.shown()) question_.frame(fe.text, answer_, words(*bank));
            if (message_.shown()) message_.frame(fe.text, 0, words(*bank));
        }
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        for (const ScreenView& s : screens_) s.draw(r, fe.text);
        hud_.set(*save_, fe.text ? fe.text->bank() : nullptr);
        hud_.draw(r, fe.text);
        if (message_.shown()) message_.draw(r, fe.text);
        if (question_.shown()) question_.draw(r, fe.text);
        if (fe.help_bar)
            fe.help_bar->draw(r, fe.text, static_cast<int>(state_ == State::Shelf ? kFirstHelp + static_cast<u32>(cursor_) : kBlank), fe.help_hints);
    }

private:
    ScreenView& room_view() { return screens_[0]; }
    ScreenView& shelf_view() { return screens_[1]; }
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    void put(i32 item, std::vector<u16> glyphs) { shelf_view().set_text(shelf_view().item_by_id(item), std::move(glyphs)); }

    std::vector<u16> name(const TextBank& bank) const
    {
        return format_text(bank.string(kTwoWords), {TextArg::str(bank.string(kFirstWeather + static_cast<u32>(cursor_))), TextArg::str(bank.string(kDoll))});
    }
    std::vector<u16> words(const TextBank& bank) const // of the windows
    {
        if (state_ == State::NoMoney) return bank.string(kNoFunds);
        std::vector<u16> all = name(bank);
        for (const u32 s : {kNewLine, state_ == State::Ask ? kPurchase : kPurchased}) {
            const std::vector<u16> more = bank.string(s);
            all.insert(all.end(), more.begin(), more.end());
        }
        return all;
    }

    void leave()
    {
        leaving_ = true;
        fe_->request_page(kNightHubPage, true);
    }

    void handle(MenuCode code) // 0x27D290
    {
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) return back();
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (state_ == State::Shelf && across != 0 && offered_ > 1) {
            play_menu_sound(kMenuSoundCursor);
            cursor_ = (cursor_ + offered_ + across) % offered_;
            frames_.set(cursor_, anim(FrameCursor::kPulseAnim));
        } else if (state_ == State::Ask && down != 0) {
            play_menu_sound(kMenuSoundCursor);
            answer_ = 1 - answer_;
        }
    }
    void confirm() // 0x27CFB0
    {
        if (state_ == State::Shelf && save_->has_doll(cursor_)) {
            play_menu_sound(kMenuSoundRefused);
            return;
        }
        play_menu_sound(kMenuSoundConfirm);
        switch (state_) {
        case State::Shelf:
            answer_ = kYes;
            go(WeatherDolls::can_pay(*save_, cursor_) ? State::Ask : State::NoMoney);
            return;
        case State::Ask: go(answer_ == kYes ? State::Bought : State::Shelf); return;
        case State::Bought: go(State::Shelf, true); return;
        case State::NoMoney: go(State::Shelf); return;
        }
    }
    void back() // 0x27CE80
    {
        play_menu_sound(kMenuSoundBack);
        switch (state_) {
        case State::Shelf: leave(); return;
        case State::Ask: answer_ = kNo; return;
        case State::Bought: go(State::Shelf, true); return;
        case State::NoMoney: go(State::Shelf); return;
        }
    }

    // `anew`: the shelf comes in as at first
    void go(State s, bool anew = false)
    {
        next_ = s;
        next_anew_ = anew;
        closing_ = true;
        frames_.deactivate();
    }
    void open(State s, bool anew) // 0x27DBA0
    {
        if (state_ == State::Bought) { // 0x27D1B0, as the message goes
            WeatherDolls::buy(*save_, cursor_);
            cursor_ = 0;
        }
        state_ = s;
        closing_ = false;
        opening_ = s == State::Shelf;
        switch (s) {
        case State::Shelf:
            if (anew) {
                room_view().play(kEnterSlot, anim(kRoomEnter), false);
                room_view().play(kLoopSlot, anim(kRoomLoop), true);
                shelf_view().play(kEnterSlot, anim(kShelfEnter), false);
                picture_ = old_picture_ = picture_wanted();
            }
            frames_.restart(cursor_, anim(FrameCursor::kPulseAnim));
            show_dolls();
            return;
        case State::Ask: question_.open(fe_->anims); return;
        case State::Bought:
        case State::NoMoney: message_.open(fe_->anims); return;
        }
    }
    void show_dolls()
    {
        ScreenView& v = shelf_view();
        const std::vector<std::size_t> tiles = v.children(v.item_by_id(kTiles));
        for (int d = 0; d < WeatherDolls::kCount; ++d) {
            const std::size_t i = static_cast<std::size_t>(d);
            if (i < tiles.size()) v.set_property(tiles[i], kOpacity, save_->has_doll(d) ? kDimmed : 1.0f);
            v.set_visible(v.item_by_id(kFirstTile + d), d < offered_);
            v.set_visible(v.item_by_id(kFirstFrame + d), d < offered_);
        }
    }

    void advance()
    {
        room_view().advance(kLoopSlot);
        frames_.advance();
        if (closing_) {
            const bool busy = message_.shown() ? message_.close() : question_.shown() && question_.close();
            if (!busy) open(next_, next_anew_);
        } else if (opening_) {
            const bool room = room_view().advance(kEnterSlot), shelf = shelf_view().advance(kEnterSlot);
            opening_ = room || shelf;
        }
        if (picture_wanted() != picture_) {
            old_picture_ = std::exchange(picture_, picture_wanted());
            room_view().play(kPictureSlot, anim(kPictureFade), false);
        }
        if (old_picture_ != picture_ && !room_view().advance(kPictureSlot)) old_picture_ = picture_;
        room_view().set_property(room_view().item_by_id(kOldPicture), kPictureProperty, static_cast<float>(old_picture_));
        room_view().set_property(room_view().item_by_id(kNewPicture), kPictureProperty, static_cast<float>(picture_));
    }
    int picture_wanted() const { return kPictureOf[static_cast<std::size_t>(cursor_)]; }

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> screens_;
    HudHeader hud_;
    Dialog message_, question_;
    FrameCursor frames_;
    MenuCodeReader reader_;
    State state_ = State::Shelf, next_ = State::Shelf;
    int cursor_ = 0, answer_ = kYes, offered_ = 1;
    int picture_ = 1, old_picture_ = 1;
    bool opening_ = false, closing_ = false, next_anew_ = false, leaving_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_mysterious_shop_page() { return std::make_unique<MysteriousShopPage>(); }

} // namespace txrd2r
