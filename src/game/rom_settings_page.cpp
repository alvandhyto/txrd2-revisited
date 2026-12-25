// Page 37: TUNE UP's ROM SETTINGS (docs/specs/frontend.md §20): the car's torque and power curves, the slider that moves
// the torque's peak (record +0x6B), and CUSTOM PARTS, which tries parts on without fitting them, keeps up to three such
// "emulations" beside the car's own curve and fits one's parts to the car.
//
// PLACEHOLDERS, tracked in frontend.md §20: the part list's rows jump instead of sliding; the curves are drawn over
// the whole graph sheet (the game's draw order between the two isn't traced).
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/front_end.hpp"
#include "game/parts.hpp"
#include "game/tuned_spec.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace txrd2r {

namespace {

// §20.1 screens: the backdrop, the two-item bar, the graph, CUSTOM PARTS' icon menu, the engine / turbo part rows, the
// part list, the emulation rows
enum Sheet : std::size_t { kBackdrop, kBar, kGraph, kMenu, kKinds, kList, kSlots, kSheetCount };
constexpr std::array<u32, kSheetCount> kEntries{19693, 19527, 19528, 19529, 19530, 19531, 19533};

// §20.2: the page's states, by the game's numbers
enum class State {
    Bar = 0, Peak = 1, PeakAsk = 2, Menu = 3, EngineParts = 4, TurboParts = 5, List = 6, Save = 7, Overwrite = 8,
    Erase = 9, Put = 10, Apply = 11, Applied = 12, AlreadyOn = 13, End = 14, KitTooLow = 15, KitAsk = 16,
};
enum class Phase { Opening, Steady, Closing };

// CUSTOM PARTS' items
constexpr int kItemEngine = 0, kItemMuffler = 1, kItemTurboKit = 2, kItemTurboParts = 3, kItemCooling = 4, kItemSave = 5,
              kItemPut = 6, kItemErase = 7, kItemApply = 8;
constexpr u32 kMenuNoTurbo = 0x1F3, kMenuTurbo = 0x1FF, kMenuPutBit = 0x40, kMenuEraseBit = 0x80;
// The list takes these as categories: 9 is both muffler kinds (parts.md §1: 10 and 11).
constexpr int kCategoryTurboKit = 5, kCategoryInterCooler = 6, kCategoryMufflers = 9, kCategoryCooling = 12;

constexpr int kNow = 0, kAfter = 1, kFirstSlot = 2, kCurves = 5, kSlotCount = 3;

// Strings (§20.3)
constexpr u32 kBarName = 2852, kBarHelp = 2854, kMenuName = 2856, kMenuHelp = 2865, kPeakHelp = 2874, kPeakQuestion = 2875,
              kEngineHelp = 2876, kListHelp = 2877, kSaveHelp = 2878, kOverwriteQuestion = 2879, kEraseHelp = 2880,
              kPutHelp = 2881, kSlotName = 2883, kTurboHelp = 2884, kKitQuestion = 2885, kKitTooLow = 2886,
              kEndQuestion = 2887, kCurveName = 2887, kApplyQuestion = 2892, kAlreadyOn = 2893, kAppliedMessage = 2894,
              kWindowHelp = 814, kNumber = 806, kEnginePart = 2407, kTurboPart = 2412;

constexpr i32 kPictureProperty = 0, kXProperty = 2, kScaleXProperty = 12, kOpacityProperty = 15;
constexpr float kDimmed = 0.3f;

// §20.4 the graph: 320 × 320 px in ten steps of 32; torque from y 304 up, power from y 368 up
constexpr float kGraphX = 264, kTorqueY = 304, kPowerY = 368, kStep = 32, kGraphRight = 584;
constexpr int kGraphTop = 24, kGraphBottom = 408;
constexpr float kFirstRpm = 800;
constexpr std::array<Rgba, kCurves> kCurveColour{{{192, 0, 0, 255}, {0, 128, 0, 255}, {0, 0, 160, 255}, {192, 96, 0, 255},
                                                  {176, 176, 0, 255}}};
constexpr u8 kBehindAlpha = 106; // 0x35 of 0x80: every curve but the active one
constexpr std::array<float, 5> kZoom{1.0f, 0.5f, 1.0f, 2.0f, 1.0f};
constexpr int kZoomLowest = 0, kZoomHighest = 4, kZoomWide = 3, kZoomStart = 2;
constexpr float kWideRpm = 1300;

// §20.2: how far the peak moves, by ROM's level (record +0x1F), in hundreds of rpm
constexpr std::array<int, 6> kPeakReach{0, 2, 4, 8, 10, 20};

constexpr u32 kRomPeak = 0x6B, kRomLevel = 0x1F, kKitLevel = 0x12;
using Record = std::vector<u8>;

class RomSettingsPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        std::vector<ScreenView> loaded;
        for (const u32 e : kEntries) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("ROM settings screen %u: %s", e, error.c_str());
                return;
            }
            loaded.push_back(std::move(*v));
        }
        db_ = CarDatabase::load(ctx.vfs, &error);
        if (!db_) TXRD2R_LOG_ERROR("car database: %s", error.c_str());
        records_[kNow] = car_record();
        const Record& now = records_[kNow];
        if (now.size() < 216 || !db_) return;
        spec_ = db_->car(static_cast<int>(now[8] | now[9] << 8));
        if (!spec_) return;
        for (Record& r : records_) r = now;
        original_ = work_ = now;
        const int reach = kPeakReach[static_cast<std::size_t>(std::min<int>(now[kRomLevel], 5))];
        peak_min_ = -reach;
        peak_max_ = reach;
        peak_ = std::clamp(rom_peak(now), peak_min_, peak_max_);
        shown_[kNow] = true;
        const bool turbo = spec_->aspiration != 0 || now[0x11] != 0;
        menu_mask_ = turbo ? kMenuTurbo : kMenuNoTurbo;

        sheets_ = std::move(loaded);
        yes_no_.load(ctx.vfs, Dialog::Kind::YesNo);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        bar_frames_.attach(&sheets_[kBar], 12);
        menu_frames_.attach(&sheets_[kMenu], 33);
        kind_frames_.attach(&sheets_[kKinds], 28);
        list_frames_.attach(&sheets_[kList], 101);
        slot_frames_.attach(&sheets_[kSlots], 29);
        // §20.5: the backdrop and the graph come in once; their other animations loop
        sheets_[kBackdrop].play(0, anim(797), false);
        sheets_[kBackdrop].play(1, anim(798), true);
        sheets_[kGraph].play(0, anim(535), false);
        sheets_[kGraph].play(1, anim(536), true);
        sheets_[kGraph].play(2, anim(537), true);
        opening_.push_back({kBackdrop, 0});
        opening_.push_back({kGraph, 0});
        open(State::Bar);
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (sheets_.empty()) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Steady && !leaving_) handle(code);
        advance();
        update_masks();
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        if (bank) fill(*bank);
        // [I] the hints: as on SETTINGS
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override // without the top bar: the graph takes its place [C: captures]
    {
        if (sheets_.empty()) return;
        Renderer2D& r = ctx.renderer;
        sheets_[kBackdrop].draw(r, fe.text);
        sheets_[kGraph].draw(r, fe.text);
        draw_curves(r);
        switch (state_) {
        case State::Bar: sheets_[kBar].draw(r, fe.text); break;
        case State::Peak:
        case State::PeakAsk: break;
        case State::Menu:
        case State::Apply:
        case State::Applied:
        case State::AlreadyOn:
        case State::End: sheets_[kMenu].draw(r, fe.text); break;
        case State::EngineParts:
        case State::TurboParts:
            sheets_[kMenu].draw(r, fe.text);
            sheets_[kKinds].draw(r, fe.text);
            break;
        case State::List:
        case State::KitTooLow:
        case State::KitAsk: sheets_[kList].draw(r, fe.text); break;
        case State::Save:
        case State::Overwrite:
        case State::Erase:
        case State::Put: sheets_[kSlots].draw(r, fe.text); break;
        }
        yes_no_.draw(r, fe.text);
        message_.draw(r, fe.text);
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help_, fe.help_hints);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    Record car_record() const
    {
        return save_ && save_->current_car() >= 0 ? save_->garage_record(save_->current_car()) : Record{};
    }
    void write_car(const Record& r)
    {
        if (!save_ || save_->current_car() < 0) return;
        for (std::size_t i = 0; i < r.size(); ++i)
            save_->set_garage_record_byte(save_->current_car(), static_cast<u32>(i), r[i]);
    }
    static int rom_peak(const Record& r) { return static_cast<int>(static_cast<std::int8_t>(r[kRomPeak])); }

    // --- States (§20.2, §20.5) ---

    static bool asks(State s)
    {
        return s == State::PeakAsk || s == State::Overwrite || s == State::Apply || s == State::End || s == State::KitAsk;
    }
    static bool tells(State s) { return s == State::Applied || s == State::AlreadyOn || s == State::KitTooLow; }
    static bool over_menu(State s)
    {
        return s == State::Apply || s == State::Applied || s == State::AlreadyOn || s == State::End;
    }
    static bool on_kinds(State s) { return s == State::EngineParts || s == State::TurboParts; }

    void go(State to)
    {
        next_ = to;
        phase_ = Phase::Closing;
        closing_.clear();
        for (FrameCursor* f : {&bar_frames_, &menu_frames_, &kind_frames_, &list_frames_, &slot_frames_}) f->deactivate();
        switch (state_) {
        case State::Bar: play_out(kBar, 1, 534); break;
        case State::Menu:
            if (over_menu(to)) break;
            play_out(kMenu, 2, 540);
            if (on_kinds(to)) play_out(kMenu, 4, 542);
            else play_out(kMenu, 3, 541);
            break;
        case State::EngineParts:
        case State::TurboParts: play_out(kKinds, 1, 545); break;
        case State::List:
            if (to != State::KitTooLow && to != State::KitAsk) play_out(kList, 1, 547);
            break;
        case State::Save:
        case State::Erase:
        case State::Put:
            if (to != State::Overwrite) play_out(kSlots, 1, 545);
            break;
        case State::Overwrite:
            if (to == State::Menu) play_out(kSlots, 1, 545);
            break;
        case State::End:
            if (to != State::Bar) break;
            play_out(kMenu, 2, 540);
            play_out(kMenu, 3, 541);
            break;
        case State::KitAsk:
            if (to == State::Menu) play_out(kList, 1, 547);
            break;
        default: break;
        }
    }
    void open(State to)
    {
        const State from = state_;
        const bool first = !opened_;
        opened_ = true;
        state_ = to;
        phase_ = Phase::Opening;
        const Anim* pulse = anim(FrameCursor::kPulseAnim);
        // Entering the menu or the two rows takes back what a list tried on.
        if (to == State::Menu || on_kinds(to)) records_[kAfter] = work_;
        switch (to) {
        case State::Bar:
            play_in(kBar, 0, 533);
            bar_frames_.restart(bar_cursor_, pulse);
            break;
        case State::Menu:
            if (!first && on_kinds(from)) {
                play_in(kMenu, 0, 538);
                play_in(kMenu, 5, 543);
            } else if (!over_menu(from)) {
                play_in(kMenu, 0, 538);
                play_in(kMenu, 1, 539);
            }
            update_masks();
            settle(menu_cursor_, menu_mask_);
            menu_frames_.restart(menu_cursor_, pulse);
            break;
        case State::EngineParts:
        case State::TurboParts:
            play_in(kKinds, 0, 544);
            kind_frames_.restart(to == State::EngineParts ? engine_cursor_ : turbo_cursor_, pulse);
            break;
        case State::List:
            if (from != State::KitTooLow && from != State::KitAsk) play_in(kList, 0, 546);
            list_frames_.restart(list_row_, pulse);
            break;
        case State::Save:
        case State::Erase:
        case State::Put:
            if (from != State::Overwrite) play_in(kSlots, 0, 544);
            if (to == State::Erase) settle(slot_cursor_, erase_mask_);
            if (to == State::Put) settle(slot_cursor_, put_mask_);
            slot_frames_.restart(slot_cursor_, pulse);
            break;
        default: break;
        }
        if (asks(to)) yes_no_.open(fe_->anims);
        if (tells(to)) message_.open(fe_->anims);
    }
    struct Track {
        Sheet sheet;
        std::size_t slot;
    };
    void play_in(Sheet s, std::size_t slot, u32 n)
    {
        sheets_[s].play(slot, anim(n), false);
        opening_.push_back({s, slot});
    }
    void play_out(Sheet s, std::size_t slot, u32 n)
    {
        sheets_[s].play(slot, anim(n), false);
        closing_.push_back({s, slot});
    }
    bool run(const std::vector<Track>& tracks)
    {
        bool busy = false;
        for (const Track& t : tracks) busy |= sheets_[t.sheet].advance(t.slot);
        return busy;
    }

    void advance()
    {
        if (phase_ == Phase::Closing) {
            bool busy = run(closing_);
            if (asks(state_)) busy |= yes_no_.close();
            if (tells(state_)) busy |= message_.close();
            if (!busy) {
                opening_.clear();
                open(next_);
            }
        }
        if (phase_ == Phase::Opening) {
            const bool busy = run(opening_);
            if (!busy && !yes_no_.busy() && !message_.busy()) phase_ = Phase::Steady;
        }
        sheets_[kBackdrop].advance(1);
        sheets_[kGraph].advance(1);
        sheets_[kGraph].advance(2);
        for (FrameCursor* f : {&bar_frames_, &menu_frames_, &kind_frames_, &list_frames_, &slot_frames_}) f->advance();
    }

    // The items there is something to do with: PUT with a saved curve that isn't shown, ERASE with one that is.
    void update_masks()
    {
        put_mask_ = erase_mask_ = 0;
        for (int k = 0; k < kSlotCount; ++k) {
            const auto c = static_cast<std::size_t>(kFirstSlot + k);
            if (shown_[c]) erase_mask_ |= 1u << k;
            else if (saved_[c]) put_mask_ |= 1u << k;
        }
        menu_mask_ = put_mask_ ? menu_mask_ | kMenuPutBit : menu_mask_ & ~kMenuPutBit;
        menu_mask_ = erase_mask_ ? menu_mask_ | kMenuEraseBit : menu_mask_ & ~kMenuEraseBit;
    }

    // --- Input (§20.2) ---

    static void sound(bool moved) { play_menu_sound(moved ? kMenuSoundCursor : kMenuSoundRefused); }
    // The masked cursor (§4.3): steps through 32 places, round the ends, to the next one that is on.
    static bool step(int& cursor, int by, u32 mask)
    {
        const int was = cursor;
        for (int n = 0; n < 32; ++n) {
            cursor = (cursor + by) & 31;
            if ((mask >> cursor) & 1u) return cursor != was;
        }
        cursor = was;
        return false;
    }
    static void settle(int& cursor, u32 mask)
    {
        if (!((mask >> cursor) & 1u)) step(cursor, 1, mask);
    }

    void handle(MenuCode code)
    {
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        const Anim* pulse = anim(FrameCursor::kPulseAnim);
        switch (state_) {
        case State::Bar:
            if (across == 0) break;
            sound(step(bar_cursor_, across, 3));
            bar_frames_.set(bar_cursor_, pulse);
            break;
        case State::Peak:
            if (across == 0) break;
            {
                const int to = std::clamp(peak_ + across, peak_min_, peak_max_);
                sound(to != peak_);
                peak_ = to;
            }
            break;
        case State::Menu:
            if (across == 0) break;
            sound(step(menu_cursor_, across, menu_mask_));
            menu_frames_.set(menu_cursor_, pulse);
            break;
        case State::EngineParts:
        case State::TurboParts:
            if (down == 0) break;
            {
                int& cursor = state_ == State::EngineParts ? engine_cursor_ : turbo_cursor_;
                sound(step(cursor, down, 7));
                kind_frames_.set(cursor, pulse);
            }
            break;
        case State::List:
            if (down != 0) move_list(down);
            break;
        case State::Save:
        case State::Erase:
        case State::Put:
            if (down == 0) break;
            sound(step(slot_cursor_, down, state_ == State::Save ? 7u : state_ == State::Erase ? erase_mask_ : put_mask_));
            slot_frames_.set(slot_cursor_, pulse);
            break;
        default:
            if (asks(state_) && down != 0) {
                play_menu_sound(kMenuSoundCursor);
                answer_ = 1 - answer_;
            }
            break;
        }

        if (code == MenuCode::L1 || code == MenuCode::R1) {
            const int to = std::clamp(zoom_ + (code == MenuCode::R1 ? 1 : -1), kZoomLowest, kZoomHighest);
            if (state_ == State::Bar) sound(to != zoom_);
            zoom_ = to;
        } else if ((code == MenuCode::L2 || code == MenuCode::R2) && !over_menu(state_)) {
            // the next shown curve comes to the front
            const int by = code == MenuCode::R2 ? 1 : kCurves - 1;
            do active_ = (active_ + by) % kCurves;
            while (!shown_[static_cast<std::size_t>(active_)]);
        } else if (code == MenuCode::Confirm) {
            play_menu_sound(kMenuSoundConfirm);
            confirm();
        } else if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            back();
        }
    }

    void confirm()
    {
        const auto slot = static_cast<std::size_t>(kFirstSlot + slot_cursor_);
        switch (state_) {
        case State::Bar:
            shown_[kAfter] = true;
            active_ = kAfter;
            if (bar_cursor_ == 0) {
                records_[kNow] = records_[kAfter] = car_record();
                peak_ = std::clamp(rom_peak(records_[kNow]), peak_min_, peak_max_);
                go(State::Peak);
            } else {
                records_[kAfter] = work_ = car_record();
                menu_cursor_ = 0;
                engine_cursor_ = turbo_cursor_ = slot_cursor_ = 0;
                go(State::Menu);
            }
            break;
        case State::Peak:
            answer_ = 0;
            go(State::PeakAsk);
            break;
        case State::PeakAsk:
            if (answer_ == 0) {
                active_ = kNow;
                shown_[kAfter] = false;
                records_[kNow][kRomPeak] = static_cast<u8>(static_cast<std::int8_t>(peak_));
                write_car(records_[kNow]);
                go(State::Bar);
            } else {
                go(State::Peak);
            }
            break;
        case State::Menu: confirm_menu(); break;
        case State::EngineParts: open_list(1 + engine_cursor_); break;
        case State::TurboParts: open_list(kCategoryInterCooler + turbo_cursor_); break;
        case State::List: {
            const PartCode part = decode_part(current_part());
            if (part.category == kCategoryTurboKit) {
                answer_ = 1;
                go(State::KitAsk);
            } else if (part.category >= kCategoryInterCooler && part.category < kCategoryInterCooler + 3 &&
                       part.d > work_[kKitLevel]) {
                go(State::KitTooLow);
            } else {
                work_ = records_[kAfter];
                go(State::Menu);
            }
            break;
        }
        case State::Save:
            if (saved_[slot]) {
                answer_ = 1;
                go(State::Overwrite);
            } else {
                save_curve(slot);
            }
            break;
        case State::Overwrite:
            if (answer_ == 0) save_curve(slot);
            else go(State::Save);
            break;
        case State::Erase:
            shown_[slot] = false;
            if (active_ == static_cast<int>(slot)) // the last shown one before it takes its place
                while (!shown_[static_cast<std::size_t>(active_)]) active_ = (active_ + kCurves - 1) % kCurves;
            go(State::Menu);
            break;
        case State::Put:
            if (saved_[slot]) shown_[slot] = true;
            go(State::Menu);
            break;
        case State::Apply:
            if (answer_ == 0) {
                apply();
                go(State::Applied);
            } else {
                go(State::Menu);
            }
            break;
        case State::Applied:
        case State::AlreadyOn: go(State::Menu); break;
        case State::End:
            if (answer_ == 0) {
                for (std::size_t c = kAfter; c < kCurves; ++c) shown_[c] = saved_[c] = false;
                active_ = kNow;
                work_ = car_record();
                peak_ = rom_peak(work_);
                go(State::Bar);
            } else {
                go(State::Menu);
            }
            break;
        case State::KitTooLow: go(State::List); break;
        case State::KitAsk:
            if (answer_ == 0) {
                for (int c = 0; c < 3; ++c) wear(records_[kAfter], encode_part(kCategoryInterCooler + c, 0, 0, 0, 0));
                work_ = records_[kAfter];
                go(State::Menu);
            } else {
                go(State::List);
            }
            break;
        }
    }
    void confirm_menu()
    {
        switch (menu_cursor_) {
        case kItemEngine:
            engine_cursor_ = 0;
            go(State::EngineParts);
            break;
        case kItemMuffler: open_list(kCategoryMufflers); break;
        case kItemTurboKit: open_list(kCategoryTurboKit); break;
        case kItemTurboParts:
            turbo_cursor_ = 0;
            go(State::TurboParts);
            break;
        case kItemCooling: open_list(kCategoryCooling); break;
        case kItemSave: go(State::Save); break;
        case kItemPut: go(State::Put); break;
        case kItemErase: go(State::Erase); break;
        case kItemApply:
            answer_ = 1;
            go(active_ == kNow ? State::AlreadyOn : State::Apply);
            break;
        default: break;
        }
    }
    void back()
    {
        switch (state_) {
        case State::Bar:
            fe_->request_page(kTuneUpPage, true);
            leaving_ = true;
            break;
        case State::Peak:
            active_ = kNow;
            shown_[kAfter] = false;
            go(State::Bar);
            break;
        case State::Menu:
            answer_ = 1;
            go(State::End);
            break;
        case State::List: go(list_from_); break;
        case State::EngineParts:
        case State::TurboParts:
        case State::Save:
        case State::Erase:
        case State::Put:
        case State::Applied:
        case State::AlreadyOn: go(State::Menu); break;
        case State::KitTooLow: go(State::List); break;
        default: answer_ = 1; break; // a question: to NO
        }
    }

    // --- Parts (§20.2) ---

    static void wear(Record& r, int part)
    {
        for (const auto& [offset, value] : fit_part_bytes(0, 0, part)) r[offset] = value;
    }
    static bool wears(const Record& r, int part)
    {
        const auto bytes = fit_part_bytes(0, 0, part);
        return !bytes.empty() && std::all_of(bytes.begin(), bytes.end(), [&](const auto& b) { return r[b.first] == b.second; });
    }
    int current_part() const { return parts_.empty() ? -1 : parts_[static_cast<std::size_t>(list_cursor_)]; }

    void open_list(int category)
    {
        parts_ = emulation_parts(*save_, original_, category);
        list_cursor_ = list_row_ = 0;
        for (std::size_t i = 0; i < parts_.size(); ++i)
            if (wears(work_, parts_[i])) list_cursor_ = static_cast<int>(i);
        list_row_ = std::min(list_cursor_, kListRows - 1);
        if (current_part() >= 0) wear(records_[kAfter], current_part());
        list_from_ = state_;
        go(State::List);
    }
    void move_list(int by)
    {
        const int to = std::clamp(list_cursor_ + by, 0, std::max(static_cast<int>(parts_.size()) - 1, 0));
        sound(to != list_cursor_);
        list_row_ = std::clamp(list_row_ + to - list_cursor_, 0, kListRows - 1);
        list_cursor_ = to;
        list_frames_.set(list_row_, anim(FrameCursor::kPulseAnim));
        if (current_part() >= 0) wear(records_[kAfter], current_part());
    }
    void save_curve(std::size_t slot)
    {
        records_[slot] = records_[kAfter];
        shown_[slot] = saved_[slot] = true;
        go(State::Menu);
    }
    // The chosen curve's parts go on the car, the ones it wore back to the inventory.
    void apply()
    {
        Record& chosen = records_[static_cast<std::size_t>(active_)];
        const Record before = records_[kNow];
        if (slot_part(before, 2, 0) != slot_part(chosen, 2, 0)) chosen[0x1C] = chosen[0x1D] = 0; // the muffler's design
        swap_inventory(*save_, before, chosen);
        write_car(chosen);
        original_ = records_[kNow] = chosen;
    }

    // --- The graph (§20.4) ---

    TunedCurve curve(int k) const
    {
        const Record& r = records_[static_cast<std::size_t>(k)];
        return tuned_curve(*spec_, r, k == kAfter ? peak_ : rom_peak(r));
    }
    struct Units { // what one 32-px step stands for
        float rpm = 1, torque = 1, power = 1;
    };
    Units units(const std::array<TunedCurve, kCurves>& curves) const
    {
        std::size_t by = kNow;
        if (zoom_ == kZoomLowest || zoom_ == kZoomHighest) {
            // the shown curve with the lowest / highest torque; while the peak moves, equal ones by their power
            const bool powers = state_ == State::Peak || state_ == State::PeakAsk;
            const float sign = zoom_ == kZoomLowest ? -1.0f : 1.0f;
            for (std::size_t k = 1; k < kCurves; ++k) {
                if (!shown_[k]) continue;
                const float t = sign * (curves[k].torque - curves[by].torque), p = sign * (curves[k].power - curves[by].power);
                if (t > 0 || (powers && t == 0 && p > 0)) by = k;
            }
        }
        const TunedCurve& c = curves[by];
        const float zoom = kZoom[static_cast<std::size_t>(zoom_)];
        const bool tight = zoom_ == kZoomLowest || zoom_ == kZoomHighest;
        Units u;
        u.rpm = zoom_ == kZoomWide ? kWideRpm : (2500.0f + c.rev_limit) / 10.0f;
        u.power = static_cast<float>(static_cast<int>(((tight ? 50.0f : 100.0f) + c.power) / 50.0f) * 50) * zoom / 10.0f;
        u.torque = static_cast<float>(static_cast<int>(((tight ? 5.0f : 10.0f) + c.torque) / 5.0f) * 5) * zoom / 10.0f;
        return u;
    }

    void fill_graph(const TextBank& bank)
    {
        ScreenView& g = sheets_[kGraph];
        for (int k = 0; k < kCurves; ++k)
            if (shown_[static_cast<std::size_t>(k)]) curves_[static_cast<std::size_t>(k)] = curve(k);
        units_ = units(curves_);
        const auto number = [&](i32 item, int n) {
            g.set_text(g.item_by_id(item), format_text(bank.string(kNumber), {TextArg::num(n)}));
        };
        for (int i = 0; i < 6; ++i) {
            number(10 + i, static_cast<int>(2.0f * units_.rpm * static_cast<float>(i) + 0.5f) / 100);
            number(21 - i, static_cast<int>(2.0f * units_.torque * static_cast<float>(i) + 0.5f));
        }
        for (int i = 1; i <= 10; ++i) number(10 - i, static_cast<int>(units_.power * static_cast<float>(i) + 0.5f));
        g.set_property(g.item_by_id(78), kPictureProperty, static_cast<float>(30 - zoom_));
        for (int k = 0; k < kCurves; ++k) {
            const auto c = static_cast<std::size_t>(k);
            const Record& r = records_[c];
            // the matching sets' badges: 23 CRITICAL, 24 MODERATE
            for (const bool turbo : {false, true}) {
                const std::size_t badge = g.item_by_id((turbo ? 52 : 47) + k);
                std::array<int, 6> b{};
                for (std::size_t i = 0; i < 6; ++i) b[i] = r[(turbo ? 0x13u : 0x0Bu) + i];
                const int status = shown_[c] ? parts_set_status(static_cast<std::int8_t>(r[0x0A]), b, turbo) : 0;
                g.set_visible(badge, status != 0);
                if (status != 0) g.set_property(badge, kPictureProperty, status == 2 ? 23.0f : 24.0f);
            }
            g.set_visible(g.item_by_id(60 + k), k == active_);
            const Rgba& colour = kCurveColour[c];
            for (int v = 0; v < 4; ++v)
                g.set_vertex_colour(g.item_by_id(72 + k), v, {colour.r, colour.g, colour.b, 0x80});
        }
        // the peak's marker and the stretch it may move over
        const bool peak = state_ == State::Peak;
        const std::size_t marker = g.item_by_id(33), range = g.item_by_id(42);
        g.set_visible(marker, peak);
        g.set_visible(range, peak);
        if (peak) {
            const float low = tuned_curve(*spec_, records_[kNow], peak_min_).torque_rpm;
            const float high = tuned_curve(*spec_, records_[kNow], peak_max_).torque_rpm;
            g.set_property(marker, kXProperty, kStep * curves_[kAfter].torque_rpm / units_.rpm - 2.0f);
            g.set_property(range, kXProperty, kStep * low / units_.rpm);
            g.set_property(range, kScaleXProperty, 2.0f * (high - low) / units_.rpm);
        }
    }

    void draw_curves(Renderer2D& r) const
    {
        for (int k = 0; k < kCurves; ++k)
            if (k != active_ && shown_[static_cast<std::size_t>(k)]) draw_curve(r, k, kBehindAlpha);
        if (shown_[static_cast<std::size_t>(active_)]) draw_curve(r, active_, 255);
    }
    void draw_curve(Renderer2D& r, int k, u8 alpha) const
    {
        const TunedCurve& c = curves_[static_cast<std::size_t>(k)];
        const auto n = c.points.size();
        if (n < 4) return;
        const auto across = [&](float rpm) { return kGraphX + kStep * rpm / units_.rpm; };
        r.set_clip(static_cast<int>(across(kFirstRpm)), kGraphTop,
                   static_cast<int>(std::min(across(c.rev_limit), kGraphRight)), kGraphBottom);
        Rgba colour = kCurveColour[static_cast<std::size_t>(k)];
        colour.a = alpha;
        CurvePoint a = c.points.front();
        for (std::size_t i = 1; i <= n; ++i) {
            const CurvePoint b = curve_at(c.points, static_cast<float>(i) / static_cast<float>(n));
            const float x0 = across(a.rpm), x1 = across(b.rpm);
            // torque counts double: its labels stand two steps apart
            line(r, x0, kTorqueY - kStep / 2 * a.torque / units_.torque, x1, kTorqueY - kStep / 2 * b.torque / units_.torque, colour);
            line(r, x0, kPowerY - kStep * a.power / units_.power, x1, kPowerY - kStep * b.power / units_.power, colour);
            a = b;
        }
        r.clear_clip();
    }
    // A line one pixel thick across its longer direction. A row of the picture the game draws is two of the screen's 448, so
    // the flatter parts are two units high and the steep ones one wide [C: measured in captures].
    static void line(Renderer2D& r, float x0, float y0, float x1, float y1, Rgba colour)
    {
        const float dx = std::abs(x1 - x0), dy = std::abs(y1 - y0) * 0.5f;
        if (dx + dy <= 0) return;
        const float nx = dx >= dy ? 0.0f : 0.5f, ny = dx >= dy ? 1.0f : 0.0f;
        const Vertex2D v[4] = {{x0 + nx, y0 + ny, 0, 0, colour}, {x0 - nx, y0 - ny, 0, 0, colour},
                               {x1 + nx, y1 + ny, 0, 0, colour}, {x1 - nx, y1 - ny, 0, 0, colour}};
        r.draw_strip(nullptr, v, 4);
    }

    // --- Texts (§20.3) ---

    static void light(ScreenView& v, i32 group, u32 mask)
    {
        const auto items = v.children(v.item_by_id(group));
        for (std::size_t i = 0; i < items.size(); ++i)
            v.set_property(items[i], kOpacityProperty, (mask >> i) & 1u ? 1.0f : kDimmed);
    }

    void fill(const TextBank& bank)
    {
        fill_graph(bank);
        const bool named = phase_ != Phase::Opening;
        const auto text = [&](u32 id) { return named ? bank.string(id) : std::vector<u16>{}; };
        help_ = bank.string(kWindowHelp);
        const std::vector<TextArg> slot{TextArg::num(slot_cursor_ + 1)};
        switch (state_) {
        case State::Bar: {
            ScreenView& v = sheets_[kBar];
            v.set_text(v.item_by_id(8), text(kBarName + static_cast<u32>(bar_cursor_)));
            help_ = bank.string(kBarHelp + static_cast<u32>(bar_cursor_));
            break;
        }
        case State::Peak: help_ = bank.string(kPeakHelp); break;
        case State::Menu:
        case State::Apply:
        case State::Applied:
        case State::AlreadyOn:
        case State::End: {
            ScreenView& v = sheets_[kMenu];
            if (named || state_ != State::Menu)
                v.set_text(v.item_by_id(29), bank.string(kMenuName + static_cast<u32>(menu_cursor_)));
            light(v, 32, menu_mask_);
            if (state_ == State::Menu) help_ = bank.string(kMenuHelp + static_cast<u32>(menu_cursor_));
            break;
        }
        case State::EngineParts:
        case State::TurboParts: {
            const bool engine = state_ == State::EngineParts;
            sheets_[kMenu].set_text(sheets_[kMenu].item_by_id(29),
                                    bank.string(kMenuName + static_cast<u32>(engine ? kItemEngine : kItemTurboParts)));
            ScreenView& v = sheets_[kKinds];
            for (int i = 0; i < 3; ++i)
                v.set_text(v.item_by_id(i), text((engine ? kEnginePart : kTurboPart) + static_cast<u32>(i)));
            help_ = bank.string(engine ? kEngineHelp : kTurboHelp);
            break;
        }
        case State::List:
        case State::KitTooLow:
        case State::KitAsk:
            fill_list(bank, named || state_ != State::List);
            if (state_ == State::List) help_ = bank.string(kListHelp);
            break;
        case State::Save:
        case State::Overwrite:
        case State::Erase:
        case State::Put: {
            ScreenView& v = sheets_[kSlots];
            if (state_ != State::Overwrite) {
                v.set_property(v.item_by_id(27), kPictureProperty, state_ == State::Save ? 0.0f : state_ == State::Put ? 1.0f : 2.0f);
                light(v, 28, state_ == State::Save ? 7u : state_ == State::Erase ? erase_mask_ : put_mask_);
                help_ = format_text(bank.string(state_ == State::Save ? kSaveHelp : state_ == State::Erase ? kEraseHelp : kPutHelp), slot);
            }
            for (int i = 0; i < kSlotCount; ++i)
                v.set_text(v.item_by_id(i), named || state_ == State::Overwrite
                                                ? format_text(bank.string(kSlotName), {TextArg::num(i + 1)})
                                                : std::vector<u16>{});
            break;
        }
        case State::PeakAsk: break;
        }
        yes_no_.frame(fe_->text, answer_, question(bank));
        message_.frame(fe_->text, 0, question(bank));
    }
    std::vector<u16> question(const TextBank& bank) const
    {
        const std::vector<TextArg> name{TextArg::str(bank.string(kCurveName + static_cast<u32>(std::max(active_, 1))))};
        switch (state_) {
        case State::PeakAsk: return bank.string(kPeakQuestion);
        case State::Overwrite: return format_text(bank.string(kOverwriteQuestion), {TextArg::num(slot_cursor_ + 1)});
        case State::Apply: return format_text(bank.string(kApplyQuestion), name);
        case State::Applied: return format_text(bank.string(kAppliedMessage), name);
        case State::AlreadyOn: return bank.string(kAlreadyOn);
        case State::End: return bank.string(kEndQuestion);
        case State::KitTooLow: return bank.string(kKitTooLow);
        case State::KitAsk: return bank.string(kKitQuestion);
        default: return {};
        }
    }

    void fill_list(const TextBank& bank, bool named)
    {
        ScreenView& v = sheets_[kList];
        const int part = current_part(), n = static_cast<int>(parts_.size()), top = list_cursor_ - list_row_;
        v.set_text(v.item_by_id(96), named && part >= 0 ? part_name(bank, part) : std::vector<u16>{});
        const auto tiles = v.children(v.item_by_id(102));
        for (int row = 0; row <= kListRows; ++row) { // the sixth row is only for the slide
            const bool shown = row < kListRows && top + row < n;
            const int id = shown ? parts_[static_cast<std::size_t>(top + row)] : -1;
            if (static_cast<std::size_t>(row) < tiles.size()) v.set_visible(tiles[static_cast<std::size_t>(row)], shown);
            v.set_text(v.item_by_id(4 + row), named && shown ? part_value(bank, nullptr, id) : std::vector<u16>{});
            // which curves have the part: "Equip" for the car, a coloured square for each of the others
            v.set_visible(v.item_by_id(46 + row), named && shown);
            for (int k = 0; shown && k < kCurves; ++k) {
                const auto c = static_cast<std::size_t>(k);
                v.set_visible(v.item_by_id(10 + 6 * row + k), shown_[c] && wears(k == kAfter ? work_ : records_[c], id));
            }
        }
        const bool arrows = state_ == State::List && phase_ == Phase::Steady;
        v.set_visible(v.item_by_id(98), arrows);
        v.set_visible(v.item_by_id(2), top > 0);
        v.set_visible(v.item_by_id(3), top + kListRows < n);
    }

    static constexpr int kListRows = 5;

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> sheets_;
    std::optional<CarDatabase> db_;
    const CarSpec* spec_ = nullptr;
    Dialog yes_no_, message_;
    MenuCodeReader reader_;
    FrameCursor bar_frames_, menu_frames_, kind_frames_, list_frames_, slot_frames_;

    State state_ = State::Bar, next_ = State::Bar, list_from_ = State::Menu;
    Phase phase_ = Phase::Opening;
    std::vector<Track> opening_, closing_;
    bool opened_ = false, leaving_ = false;

    // The car as it is, as tried on, and the three saved emulations; +0x6B of "After" is peak_ on the graph.
    std::array<Record, kCurves> records_;
    std::array<bool, kCurves> shown_{}, saved_{};
    Record work_, original_; // the parts tried on and kept; the car's own, for the lists
    std::array<TunedCurve, kCurves> curves_;
    Units units_;
    int active_ = kNow, zoom_ = kZoomStart, peak_ = 0, peak_min_ = 0, peak_max_ = 0;

    int bar_cursor_ = 0, menu_cursor_ = 0, engine_cursor_ = 0, turbo_cursor_ = 0, slot_cursor_ = 0, answer_ = 0;
    u32 menu_mask_ = kMenuNoTurbo, put_mask_ = 0, erase_mask_ = 0;
    std::vector<int> parts_;
    int list_cursor_ = 0, list_row_ = 0;
    std::vector<u16> help_;
};

} // namespace

std::unique_ptr<FrontEndPage> make_rom_settings_page() { return std::make_unique<RomSettingsPage>(); }

} // namespace txrd2r
