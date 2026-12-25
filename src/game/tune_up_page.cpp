// Page 44: TUNE UP (docs/specs/frontend.md §16), from the garage: the current car turning on the garage's backdrop and
// the five-item bar SETTINGS, ROM SETTINGS, PARTS LIBRARY, NUMBER PLATE and TEST RUN (screen 332 = 19,718).
//
// PLACEHOLDERS, tracked in frontend.md §16: the three-line panel (screen 346 = 19,565) isn't drawn; the bar's other
// animations (861 / 862, slots 3 and 4) aren't played.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/car_view.hpp"
#include "game/front_end.hpp"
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
#include <vector>

namespace txrd2r {

namespace {

constexpr u32 kBackdropEntry = 19678, kBarEntry = 19718;
// 19,718 (§16.1): text 17 the item's name, group 20 the icons, 21 the cursor frames, 22 the tiles.
constexpr i32 kNameText = 17, kFramesGroup = 21;
constexpr u32 kFirstName = 2839, kFirstHelp = 2844;
// §16.2 (0x2F7BF0): confirm by cursor, and the constructor's starting cursor by the page entered from.
constexpr std::array<int, 5> kPageForItem{38, 37, 23, 21, 42};
constexpr int kRomSettings = 1, kPartsLibrary = 2, kNumberPlate = 3;
// §16.2: the refusals' messages
constexpr u32 kNoRomMessage = 2849, kNoPlateMessage = 2850, kNoPartsMessage = 2851;
// §16.1 open (0x2F8F70): 858-862 at slots 0-4, none looping; the frame widget on group 21 with pulse 583.
constexpr u32 kFirstBarAnim = 858;
constexpr std::size_t kEnterSlot = 0, kPillSlot = 1;
constexpr int kRivalState = 3, kSpecialState = 2; // record +0xC4 (§15.7)
constexpr std::size_t kNoRomFlag = 0x2E0;         // car database byte: 2 = no ROM settings (0x31DEB0)
constexpr float kCarX = 0, kCarY = 0, kCarW = 640, kCarH = 448;
// §16.3 PARTS LIBRARY (state 1): screen 346 = 19,565, texts 0-2 (EQUIPMENT, SCRAP PARTS, TAKE OFF PARTS from 3552),
// group 28 the cursor bars, group 29 the rows; 450 (slot 0) its entrance, 451 (slot 1) its exit; help 3555 + cursor.
constexpr u32 kLibraryEntry = 19565, kLibraryName = 3552, kLibraryHelp = 3555, kLibraryEnter = 450,
              kLibraryExit = 451;
constexpr i32 kLibraryFrames = 28;
constexpr int kLibraryItems = 3;
constexpr u32 kNoEquipMessage = 3558, kNoRemoveMessage = 3559;
// the bar's slots (§16.1): 0 tiles in (858), 1 pill in (859), 2 tiles out (860), 3 name up (861), 4 name down (862)
constexpr std::size_t kTilesOutSlot = 2, kNameUpSlot = 3, kNameDownSlot = 4;

class TuneUpPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        for (const u32 e : {kBackdropEntry, kBarEntry, kLibraryEntry}) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("tune up screen %u: %s", e, error.c_str());
                return;
            }
            screens_.push_back(std::move(*v));
        }
        db_ = CarDatabase::load(ctx.vfs, &error);
        if (!db_) TXRD2R_LOG_ERROR("car database: %s", error.c_str());
        car_db_ = ctx.vfs.load(kCarDbEntry, &error);
        hud_.load(ctx.vfs);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        // §16.1: back from one of the item's pages, the cursor starts on that item
        cursor_ = 0;
        for (std::size_t i = 0; i < kPageForItem.size(); ++i)
            if (kPageForItem[i] == fe.previous_page) cursor_ = static_cast<int>(i);
        frames_.attach(&bar(), kFramesGroup);
        library_frames_.attach(&library(), kLibraryFrames);
        // §16.3: back from page 23 the page opens in state 1, PARTS LIBRARY's menu, on the item that was chosen
        // (constructor: +0xCC = 1 when entered from 23)
        if (fe.previous_page == kPageForItem[kPartsLibrary]) {
            library_cursor_ = std::clamp(fe.parts_library_mode, 0, kLibraryItems - 1);
            in_library_ = true;
            frames_.restart(cursor_, anim(FrameCursor::kPulseAnim));
            frames_.deactivate();
            bar().finish(anim(kFirstBarAnim + 3));
            bar().finish(anim(kFirstBarAnim + 2));
            show_library();
            return;
        }
        // §16.1 open (0x2F8F70), state 0: the tiles and the pill come in
        bar().play(kEnterSlot, anim(kFirstBarAnim), false);
        bar().play(kPillSlot, anim(kFirstBarAnim + 1), false);
        frames_.restart(cursor_, anim(FrameCursor::kPulseAnim));
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 3) return;
        const MenuCode code = reader_.next(ctx.pad);
        // a refusal's message window: confirm or back closes it (0x21CFE0, called until it is gone) [I: the keys]
        if (closing_message_) closing_message_ = message_.close();
        else if (!bar().playing(kEnterSlot) && !closing_ && !message_.busy()) {
            if (message_.shown()) {
                if (code == MenuCode::Confirm || code == MenuCode::Back) {
                    play_menu_sound(kMenuSoundConfirm);
                    closing_message_ = message_.close();
                }
            } else if (in_library_) {
                handle_library(code);
            } else {
                handle(code);
            }
        }
        for (std::size_t slot = 0; slot < 5; ++slot) bar().advance(slot);
        library().advance(0);
        library().advance(1);
        frames_.advance();
        library_frames_.advance();
        message_.frame(fe.text, 0, message_id_);
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) {
            bar().set_text(bar().item_by_id(kNameText), bank->string(kFirstName + static_cast<u32>(cursor_)));
            for (int i = 0; i < kLibraryItems; ++i)
                library().set_text(library().item_by_id(i), bank->string(kLibraryName + static_cast<u32>(i)));
        }
        // [C by eye: the screenshots] the SELECT short-cut hint is lit on the bar, not in PARTS LIBRARY
        fe.help_hints = (in_library_ ? 0u : HelpBar::kHintShortcut) | HelpBar::kHintOk | HelpBar::kHintCancel;
        if (db_) {
            const SaveState::GarageCar g = current();
            car_ = g.car >= 0 && db_->car(g.car) ? g.car : -1;
            view_.show(ctx, *db_, car_, g.colour >= 0 ? g.colour : -1,
                       save_ && save_->current_car() >= 0 ? car_tuning(save_->garage_record(save_->current_car())) : CarTuning{});
        }
        view_.turn();
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 3) return;
        Renderer2D& r = ctx.renderer;
        screens_[0].draw(r, fe.text);
        view_.draw(ctx, kCarX, kCarY, kCarW, kCarH);
        if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr);
        hud_.draw(r, fe.text);
        bar().draw(r, fe.text);
        if (in_library_ || library().playing(1)) library().draw(r, fe.text);
        if (message_.shown()) message_.draw(r, fe.text);
        if (fe.help_bar)
            fe.help_bar->draw(r, fe.text,
                              static_cast<int>(in_library_ ? kLibraryHelp + static_cast<u32>(library_cursor_)
                                                           : kFirstHelp + static_cast<u32>(cursor_)),
                              fe.help_hints);
    }

private:
    ScreenView& bar() { return screens_[1]; }
    ScreenView& library() { return screens_[2]; }

    // §16.3: PARTS LIBRARY opens over the bar: the tiles leave (860), the title and pill slide up 32 px (861), and
    // the three rows come in (450) with the cursor on +0xCE.
    void open_library()
    {
        in_library_ = true;
        bar().play(kTilesOutSlot, anim(kFirstBarAnim + 2), false);
        bar().play(kNameUpSlot, anim(kFirstBarAnim + 3), false);
        frames_.deactivate();
        show_library();
    }
    void show_library()
    {
        library().play(0, anim(kLibraryEnter), false);
        library_frames_.restart(library_cursor_, anim(FrameCursor::kPulseAnim));
    }
    // back to the bar: the rows leave (451), the title slides down (862), the tiles come back (858) [I: the order]
    void close_library()
    {
        in_library_ = false;
        library().play(1, anim(kLibraryExit), false);
        library_frames_.deactivate();
        bar().play(kNameDownSlot, anim(kFirstBarAnim + 4), false);
        bar().play(kEnterSlot, anim(kFirstBarAnim), false);
        frames_.restart(cursor_, anim(FrameCursor::kPulseAnim));
    }

    void handle_library(MenuCode code)
    {
        const int step = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (step != 0) {
            const int to = library_cursor_ + step;
            if (to < 0 || to >= kLibraryItems) {
                play_menu_sound(kMenuSoundRefused);
                return;
            }
            play_menu_sound(kMenuSoundCursor);
            library_cursor_ = to;
            library_frames_.set(library_cursor_, anim(FrameCursor::kPulseAnim));
            return;
        }
        if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            close_library();
            return;
        }
        if (code == MenuCode::Confirm) {
            // [I] special and rival cars can't change or lose their equipment (3558 / 3559)
            const int state = current().state;
            const int m = state >= kSpecialState && library_cursor_ == 0   ? static_cast<int>(kNoEquipMessage)
                          : state >= kSpecialState && library_cursor_ == 2 ? static_cast<int>(kNoRemoveMessage)
                                                                           : -1;
            if (m >= 0) {
                play_menu_sound(kMenuSoundRefused);
                message_id_ = m;
                message_.open(fe_->anims);
                return;
            }
            play_menu_sound(kMenuSoundConfirm);
            library_frames_.deactivate();
            fe_->parts_library_mode = library_cursor_;
            fe_->request_page(kPageForItem[kPartsLibrary], true);
            closing_ = true;
        }
    }
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    SaveState::GarageCar current() const
    {
        return save_ && save_->current_car() >= 0 ? save_->garage_car(save_->current_car()) : SaveState::GarageCar{};
    }

    // §16.2: the reason an item is refused for the current car, as a message id, or −1.
    int refusal(int item) const
    {
        const SaveState::GarageCar g = current();
        if (item == kRomSettings) {
            // special and rival cars, and cars whose database byte +0x2E0 is 2
            if (g.state >= kSpecialState) return static_cast<int>(kNoRomMessage);
            const std::size_t at = static_cast<std::size_t>(g.car) * kCarRecordSize + kNoRomFlag;
            if (g.car >= 0 && car_db_ && at < car_db_->size() && (*car_db_)[at] == 2) return static_cast<int>(kNoRomMessage);
        }
        if (item == kNumberPlate && g.state >= kRivalState) return static_cast<int>(kNoPlateMessage);
        if (item == kPartsLibrary) {
            bool any = false;
            for (int id = 0; id < 0x30E && save_ && !any; ++id) any = save_->part_owned(id);
            if (!any) return static_cast<int>(kNoPartsMessage);
        }
        return -1;
    }

    void handle(MenuCode code)
    {
        const int step = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        if (step != 0) {
            const int to = cursor_ + step;
            if (to < 0 || to >= static_cast<int>(kPageForItem.size())) {
                play_menu_sound(kMenuSoundRefused);
                return;
            }
            play_menu_sound(kMenuSoundCursor);
            cursor_ = to;
            frames_.set(cursor_, anim(FrameCursor::kPulseAnim));
            return;
        }
        if (code == MenuCode::Back) {
            // §16.2: back to the garage (page 10, without the timer)
            play_menu_sound(kMenuSoundBack);
            fe_->request_page(kGaragePage, false);
            closing_ = true;
            return;
        }
        if (code == MenuCode::Confirm) {
            if (const int m = refusal(cursor_); m >= 0) {
                play_menu_sound(kMenuSoundRefused);
                message_id_ = m;
                message_.open(fe_->anims);
                return;
            }
            play_menu_sound(kMenuSoundConfirm);
            if (cursor_ == kPartsLibrary) { // §16.2: state 1, the three-row menu
                open_library();
                return;
            }
            frames_.deactivate();
            fe_->request_page(kPageForItem[static_cast<std::size_t>(cursor_)], true);
            closing_ = true;
        }
    }

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> screens_;
    std::optional<CarDatabase> db_;
    std::optional<std::vector<u8>> car_db_;
    HudHeader hud_;
    Dialog message_;
    CarView view_{"tune-up-car", kGarageStudioEntry};
    FrameCursor frames_, library_frames_;
    MenuCodeReader reader_;
    int cursor_ = 0, car_ = -1, message_id_ = -1, library_cursor_ = 0;
    bool in_library_ = false;
    bool closing_ = false, closing_message_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_tune_up_page() { return std::make_unique<TuneUpPage>(); }

} // namespace txrd2r
