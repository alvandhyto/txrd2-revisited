// Page 25: PLAYER'S CAR (docs/specs/frontend.md §15), from the GARAGE (page 10): the garage's cars one at a time with
// the 3D car and the spec row (state 0), the CHANGE CAR / STATE CAR bar (state 1), "Ride in this car?" (state 2),
// STATE CAR (state 3), the car list (state 9) and its sort menu (state 10).
//
// Same screens as the garage (pages 10, 25, 44 and 5 share one list); the car list and the shared backdrop are among
// the 21 screens every page has (19,540 and 19,709).
// PLACEHOLDER, tracked in frontend.md §15.6: the screens' exit animations aren't played.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/car_figures.hpp"
#include "game/car_panels.hpp"
#include "game/car_view.hpp"
#include "game/front_end.hpp"
#include "game/parts.hpp"
#include "game/parts_list.hpp"
#include "game/race_records.hpp"
#include "game/tuned_spec.hpp"
#include "input/menu_code.hpp"
#include "menu/cursor.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "formats/car_model.hpp"
#include "render/car_scene.hpp"
#include "save/system_data.hpp"
#include "render/renderer2d.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

namespace {

constexpr u32 kBackdropEntry = 19678; // the garage's backdrop (screen 286)
constexpr u32 kTitleEntry = 19534;    // screen 234: the PLAYER'S CAR title
constexpr u32 kSubBarEntry = 19535;   // screen 235: CHANGE CAR / STATE CAR
constexpr u32 kListBackEntry = 19709; // screen 37: the band behind the list
constexpr u32 kListEntry = 19540;     // screen 240: the car list
constexpr u32 kSortEntry = 19541;     // shared screen 241: the sort menu
constexpr u32 kTabsEntry = 19537;      // shared screen 237: SPEC <-> EQUIPMENT <-> PARTS
// §15.11 PARTS (state 8, 0x2BD930): the shared parts list (game/parts_list.hpp) and the PARTS title (screen 239 =
// 19,539).
constexpr u32 kPartsTitleEntry = 19539;
constexpr u32 kSpecEntry = 19586;     // shared screen 4: the spec row (as the garage, §14.3)

// §15.1 animations (0x223610: slot, number, loop)
constexpr u32 kTitleLoop = 360, kSubBarEnter = 361; // 362 at slot 1: the bar's exit [I], not played yet
constexpr u32 kListBackEnter = 835, kListEnter = 383, kListLoop = 387, kSortEnter = 388;
// Sort menu 19,541 (§15.3): texts 0-6, group 81 the cursor bars (the list widget's), the names string 863
// "{string} {string}" of 841 FF, 842 FR, 843 MR, 845 4WD, 3637 RANGE, 957 PRICE, 887 DEFAULT and 3638 SORT.
constexpr i32 kSortCursorGroup = 81;
constexpr u32 kSpecEnter = 363, kTabsEnter = 367;
constexpr u32 kEquipArrowsAnim = 584;
constexpr u32 kSortFormat = 863, kSortWord = 3638;
constexpr u32 kSortNames[7] = {841, 842, 843, 845, 3637, 957, 887};

// §15.2 strings
constexpr u32 kSelectCarHelp = 3645, kSubBarHelp = 3646, kRideQuestion = 3648, kSubBarName = 3608, kMilesUnit = 778;
constexpr u32 kCpPalette = 4; // the navy "cp" after a price (strings 800-804, cp_text)

// Sub-bar 19,535: text 8 the name, group 10 the icons (both always on), 11 the frames.
constexpr i32 kSubName = 8, kSubFrames = 11;
// Car list 19,540 (§15.4): row r has texts 7..11 + 5r (group 47 + r), icons 55..59 + 5r (group 95 + r); group 230
// holds the cursor bars (the list widget's group), 231 the row bars.
constexpr i32 kListCursorGroup = 230, kListRowBars = 231, kRowTexts = 47, kRowIcons = 95;
constexpr int kListRows = 7; // children of group 230 (0x223200(screen, 230) in 0x2BCDC0)
constexpr i32 kPictureProperty = 0, kColourProperty = 25;
constexpr u32 kModelPalette = 4; // §15.4: the model code's text palette (0x222F10 third argument)
constexpr u32 kPricePalette = 3; // orange-red, as the screenshots show the prices [C by eye]
// Scroll bar (group 227 of 19,540): items 2 and 3 the thumb (16 px tall pictures, scaled) on a 280-px track from y 32
constexpr float kScrollTop = 32, kScrollTrack = 280;

std::string with_commas(long v)
{
    const std::string d = std::to_string(v);
    std::string out;
    for (std::size_t i = 0; i < d.size(); ++i) {
        if (i && (d.size() - i) % 3 == 0) out += ',';
        out += d[i];
    }
    return out;
}

enum class State { Browse = 0, Bar = 1, Ride = 2, Info = 3, List = 9, Sort = 10 };

class PlayerCarPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        for (const u32 e : {kBackdropEntry, kTitleEntry, kSubBarEntry, kCarSelectorEntry, kListBackEntry, kListEntry, kSortEntry,
                            kSpecSheetEntry, kTabsEntry, kEquipmentEntry, kPartsTitleEntry}) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("player's car screen %u: %s", e, error.c_str());
                return;
            }
            screens_.push_back(std::move(*v));
        }
        if (auto v = ScreenView::load(ctx.vfs, kSpecEntry, &error)) spec_ = std::move(*v);
        paints_ = PaintTable::load(ctx.vfs, &error);
        db_ = CarDatabase::load(ctx.vfs, &error);
        if (!db_) TXRD2R_LOG_ERROR("car database: %s", error.c_str());
        hud_.load(ctx.vfs);
        yes_no_.load(ctx.vfs, Dialog::Kind::YesNo);
        parts_.load(ctx.vfs, fe.anims);
        logo_.load(ctx.vfs);
        // §15.1: the viewed car (+0xC8) starts at the current car.
        cursor_ = save_ ? std::max(0, save_->current_car()) : 0;
        // the dots show 20 cars; the row starts at the entered car and then scrolls to keep the cursor on it [I: from
        // the screenshots, "No.25/ 47" on the first dot]
        dots_first_ = std::max(0, std::min(cursor_, count() - kCarSelectorDots));
        title().play(3, anim(kTitleLoop), true);
        // §15.12: another page wants a car picked; the page is only its list then
        picking_for_ = fe.pick_for_page;
        fe.pick_for_page = -1;
        if (fe.pick_custom && save_ && db_) {
            customs_.emplace();
            const RecordBook book(*save_);
            for (const int slot : book.custom_cars()) customs_->push_back(book.custom_car(*db_, slot));
        }
        fe.pick_custom = false;
        if (picking_for_ >= 0 && count() > 0) {
            cursor_ = std::clamp(fe.picked_car, 0, count() - 1);
            open(State::List);
        } else {
            picking_for_ = -1;
            open(State::Browse);
        }
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 11) return;
        const MenuCode code = reader_.next(ctx.pad);
        const int n = count();
        if (n > 0) cursor_ = std::clamp(cursor_, 0, n - 1);
        if (!yes_no_.busy() && !leaving_) handle(code);
        yes_no_.frame(fe.text, answer_, state_ == State::Ride ? static_cast<int>(kRideQuestion) : -1);
        equip().advance(2);
        for (ScreenView* s : {&title(), &sub_bar(), &list(), &list_back(), &sort_menu(), &spec_sheet(), &tabs()})
            for (std::size_t slot : {std::size_t{0}, std::size_t{1}, std::size_t{3}}) s->advance(slot);
        frames_.advance();
        list_frames_.advance();
        parts_.advance();
        sort_frames_.advance();
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) {
            sub_bar().set_text(sub_bar().item_by_id(kSubName), bank->string(kSubBarName + static_cast<u32>(bar_cursor_)));
            fill_car_selector(arrows(), cursor_, count(), dots_first_);
            if (state_ == State::List || state_ == State::Sort) fill_list(*bank);
            if (state_ == State::Info && sheet_ == 0 && db_) fill_spec_sheet(spec_sheet(), *bank, *db_, viewed_record(), SpecSheetFor::Owner, fe_->metric());
            if (state_ == State::Info && sheet_ == 1 && db_) fill_equipment_sheet(equip(), *bank, *db_, paints_ ? &*paints_ : nullptr, viewed_record(), equip_page_);
            if (state_ == State::Info && sheet_ == 2 && save_) parts_.fill(*bank, paints_ ? &*paints_ : nullptr, *save_);
            // the shown sheet's tab (item 2 SPEC, 3 EQUIPMENT, 4 PARTS) in its second palette [C by eye: orange text]
            for (int t = 0; t < 3; ++t) tabs().set_property(tabs().item_by_id(2 + t), 23, t == sheet_ ? 1.0f : 0.0f);
            if (state_ == State::Sort)
                for (int i = 0; i < 7; ++i)
                    sort_menu().set_text(sort_menu().item_by_id(i),
                                         format_text(bank->string(kSortFormat), {TextArg::str(bank->string(kSortNames[i])),
                                                                                 TextArg::str(bank->string(kSortWord))}));
        }
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
        // the viewer shows the car at the cursor (+0xC8) in its colour
        if (db_) {
            const SaveState::GarageCar g = n > 0 ? SaveState::record_car(record_at(cursor_)) : SaveState::GarageCar{};
            car_ = g.car >= 0 && db_->car(g.car) ? g.car : -1;
            view_.show(ctx, *db_, car_, g.colour >= 0 ? g.colour : -1,
                       n > 0 ? car_tuning(record_at(cursor_)) : CarTuning{});
        }
        view_.turn();
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 11) return;
        Renderer2D& r = ctx.renderer;
        backdrop().draw(r, fe.text);
        // the list covers the car (real-game screenshots)
        const bool listing = state_ == State::List || state_ == State::Sort;
        const bool sheet = state_ == State::Info;
        if (!listing && !sheet) view_.draw(ctx, 0, 0, 640, 448);
        if (listing || sheet) list_back().draw(r, fe.text); // under the day / money header
        if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr);
        hud_.draw(r, fe.text);
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        if (listing) {
            list().draw(r, fe.text);
            if (state_ == State::Sort) sort_menu().draw(r, fe.text);
        } else if (sheet) {
            if (sheet_ == 0) spec_sheet().draw(r, fe.text);
            if (sheet_ == 1) equip().draw(r, fe.text);
            if (sheet_ == 2) {
                parts_title().draw(r, fe.text);
                parts_.draw(r, fe.text);
            }
            tabs().draw(r, fe.text);
        } else {
            // the "R1 CAR LIST / PLAYER'S CAR" title and the arrows belong to the browser only (screenshots)
            if (state_ == State::Browse) title().draw(r, fe.text);
            if (state_ == State::Browse) arrows().draw(r, fe.text);
            logo_.draw(r, car_);
            if (state_ == State::Bar || state_ == State::Ride) sub_bar().draw(r, fe.text);
            if (spec_ && bank && car_ >= 0)
                if (const CarSpec* c = db_->car(car_)) 
                    draw_car_spec_row(*spec_, *c, car_, *bank, r, fe.text,
                                      viewed_record());
        }
        if (yes_no_.shown()) yes_no_.draw(r, fe.text);
        int help = -1;
        if (state_ == State::Browse) help = static_cast<int>(kSelectCarHelp);
        else if (state_ == State::Bar) help = static_cast<int>(kSubBarHelp + static_cast<u32>(bar_cursor_));
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help, fe.help_hints);
    }

private:
    ScreenView& backdrop() { return screens_[0]; }
    ScreenView& title() { return screens_[1]; }
    ScreenView& sub_bar() { return screens_[2]; }
    ScreenView& arrows() { return screens_[3]; }
    ScreenView& list_back() { return screens_[4]; }
    ScreenView& list() { return screens_[5]; }
    ScreenView& sort_menu() { return screens_[6]; }
    ScreenView& spec_sheet() { return screens_[7]; }
    ScreenView& tabs() { return screens_[8]; }
    ScreenView& equip() { return screens_[9]; }
    ScreenView& parts_title() { return screens_[10]; }
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    std::vector<u8> record_at(int position) const { return customs_ ? (*customs_)[static_cast<std::size_t>(position)] : save_->garage_record(position); }
    std::vector<u8> viewed_record() const { return count() > 0 ? record_at(cursor_) : std::vector<u8>{}; }
    int count() const { return customs_ ? static_cast<int>(customs_->size()) : save_ ? static_cast<int>(save_->garage().size()) : 0; }

    // §15.1 open (0x2BF9B0) by state
    void open(State s)
    {
        state_ = s;
        switch (s) {
        case State::Bar:
            sub_bar().play(0, anim(kSubBarEnter), false);
            frames_.attach(&sub_bar(), kSubFrames);
            frames_.restart(bar_cursor_, anim(FrameCursor::kPulseAnim));
            break;
        case State::Ride:
            answer_ = 0;
            yes_no_.open(fe_->anims);
            break;
        case State::Info:
            sheet_ = 0;
            equip_page_ = 0;
            // 0x2C0010: the page arrows (group 237) play 584 at slot 2, looping (0x223580)
            equip().play(2, anim(kEquipArrowsAnim), true, equip().item_by_id(237));
            list_back().play(0, anim(kListBackEnter), false);
            spec_sheet().play(0, anim(kSpecEnter), false);
            tabs().play(0, anim(kTabsEnter), false);
            break;
        case State::Sort:
            sort_menu().play(0, anim(kSortEnter), false);
            sort_frames_.attach(&sort_menu(), kSortCursorGroup);
            sort_frames_.restart(sort_cursor_, anim(FrameCursor::kPulseAnim));
            break;
        case State::List: {
            list_back().play(0, anim(kListBackEnter), false);
            list().play(0, anim(kListEnter), false);
            list().play(3, anim(kListLoop), true);
            // the list opens with the viewed car at the cursor, on the top row (+0xDC = +0xC8, +0xE4 = 0)
            list_cursor_ = cursor_;
            list_row_ = 0;
            list_frames_.attach(&list(), kListCursorGroup);
            list_frames_.restart(list_row_, anim(FrameCursor::kPulseAnim));
            break;
        }
        default: break;
        }
    }

    void handle(MenuCode code)
    {
        switch (state_) {
        case State::Browse: handle_browse(code); break;
        case State::Bar: handle_bar(code); break;
        case State::Ride: handle_ride(code); break;
        case State::Info:
            // §15.9: left / right between the sheets, up / down through EQUIPMENT's pages or PARTS's rows
            if (code == MenuCode::Left || code == MenuCode::Right) {
                const int to = sheet_ + (code == MenuCode::Left ? -1 : 1);
                if (to < 0 || to > 2) play_menu_sound(kMenuSoundRefused);
                else {
                    play_menu_sound(kMenuSoundCursor);
                    sheet_ = to;
                    equip_page_ = 0;
                    if (sheet_ == 2) open_parts();
                }
            }
            if (sheet_ == 2) parts_.handle(code);
            if ((code == MenuCode::Up || code == MenuCode::Down) && sheet_ == 1) {
                const int to = equip_page_ + (code == MenuCode::Up ? -1 : 1);
                if (to < 0 || to > 3) play_menu_sound(kMenuSoundRefused);
                else {
                    play_menu_sound(kMenuSoundCursor);
                    equip_page_ = to;
                }
            }
            if (code == MenuCode::Back) {
                play_menu_sound(kMenuSoundBack);
                open(State::Bar);
            }
            break;
        case State::List: handle_list(code); break;
        case State::Sort: handle_sort(code); break;
        }
    }

    void handle_browse(MenuCode code)
    {
        const int n = count();
        if ((code == MenuCode::Left || code == MenuCode::Right) && n > 0) {
            // §15.3: left / right step through the garage's cars, wrapping
            const int next = (cursor_ + (code == MenuCode::Left ? -1 : 1) + n) % n;
            play_menu_sound(next == cursor_ ? kMenuSoundRefused : kMenuSoundCursor);
            cursor_ = next;
        } else if (code == MenuCode::Confirm && n > 0) {
            play_menu_sound(kMenuSoundConfirm);
            bar_cursor_ = 0; // +0xD8
            open(State::Bar);
        } else if (code == MenuCode::R1 && n > 0) {
            play_menu_sound(kMenuSoundConfirm);
            open(State::List);
        } else if (code == MenuCode::Back) {
            // §15.3 (0x2BB890): back to the garage, without the timer
            play_menu_sound(kMenuSoundBack);
            fe_->request_page(kGaragePage, false);
            leaving_ = true;
        }
    }

    void handle_bar(MenuCode code)
    {
        if (code == MenuCode::Left || code == MenuCode::Right) {
            const CursorMove m = move_cursor(0x3, bar_cursor_, code == MenuCode::Left ? -1 : 1);
            play_menu_sound(m.kind == MoveKind::Stayed ? kMenuSoundRefused : kMenuSoundCursor);
            if (m.index != bar_cursor_) {
                bar_cursor_ = m.index;
                frames_.set(bar_cursor_, anim(FrameCursor::kPulseAnim));
            }
        } else if (code == MenuCode::Confirm) {
            play_menu_sound(kMenuSoundConfirm);
            open(bar_cursor_ == 1 ? State::Info : State::Ride); // +0xD8: 0 → state 2, 1 → state 3
        } else if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            open(State::Browse);
        }
    }

    void handle_ride(MenuCode code)
    {
        if (code == MenuCode::Up || code == MenuCode::Down) { // 0x2C0DD0: a vertical option, round the ends
            play_menu_sound(kMenuSoundCursor);
            answer_ = 1 - answer_;
        } else if (code == MenuCode::Confirm || code == MenuCode::Back) {
            const bool yes = code == MenuCode::Confirm && answer_ == 0;
            play_menu_sound(code == MenuCode::Back ? kMenuSoundBack : kMenuSoundConfirm);
            yes_no_.close();
            // §15.3: leaving state 2 with YES (+0xD9 = 0) makes the viewed car the current one (0x239D00) and goes
            // back to state 0; NO goes back to the bar
            if (yes && save_) save_->set_current_car(cursor_);
            open(yes ? State::Browse : State::Bar);
        }
    }

    void handle_list(MenuCode code)
    {
        const int n = count();
        int to = list_cursor_;
        if (code == MenuCode::Up) to = list_cursor_ - 1;
        else if (code == MenuCode::Down) to = list_cursor_ + 1;
        else if (code == MenuCode::L2) to = list_cursor_ - kListRows; // PAGE UP [I: a screen of rows]
        else if (code == MenuCode::R2) to = list_cursor_ + kListRows; // PAGE DOWN
        if (to != list_cursor_ && n > 0) {
            to = std::clamp(to, 0, n - 1);
            play_menu_sound(to == list_cursor_ ? kMenuSoundRefused : kMenuSoundCursor);
            // the cursor row moves until it hits the top or bottom row, then the rows scroll [I]
            list_row_ = std::clamp(list_row_ + (to - list_cursor_), 0, std::min(kListRows, n) - 1);
            list_cursor_ = to;
            list_frames_.set(list_row_, anim(FrameCursor::kPulseAnim));
            return;
        }
        if (picking_for_ >= 0 && (code == MenuCode::Confirm || code == MenuCode::Back)) {
            // 0x2BB890, 0x2BBA90 state 11: either way the car at the cursor goes back
            play_menu_sound(code == MenuCode::Confirm ? kMenuSoundConfirm : kMenuSoundBack);
            fe_->picked_car = list_cursor_;
            fe_->request_page(picking_for_, true);
            leaving_ = true;
        } else if (code == MenuCode::Confirm) {
            // §15.3: leaving state 9 by confirm takes the list's cursor as the viewed car
            play_menu_sound(kMenuSoundConfirm);
            cursor_ = list_cursor_;
            open(State::Browse);
        } else if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            open(State::Browse);
        } else if (code == MenuCode::R1 && customs_) {
            play_menu_sound(kMenuSoundRefused); // the order is the garage's only [I]
        } else if (code == MenuCode::R1) {
            play_menu_sound(kMenuSoundConfirm);
            open(State::Sort);
        }
    }

    // §15.3: state 10. Confirm sorts by the cursor's key and goes back to the list; back goes back unsorted.
    void handle_sort(MenuCode code)
    {
        if (code == MenuCode::Up || code == MenuCode::Down) {
            const CursorMove m = move_cursor(0x7F, sort_cursor_, code == MenuCode::Up ? -1 : 1);
            play_menu_sound(m.kind == MoveKind::Stayed ? kMenuSoundRefused : kMenuSoundCursor);
            if (m.index != sort_cursor_) {
                sort_cursor_ = m.index;
                sort_frames_.set(sort_cursor_, anim(FrameCursor::kPulseAnim));
            }
        } else if (code == MenuCode::Confirm) {
            play_menu_sound(kMenuSoundConfirm);
            sort_garage(sort_cursor_);
            // the state switch puts the viewed car back on the current one (0x2BBD50), and the list opens there
            if (save_) cursor_ = std::max(0, save_->current_car());
            open(State::List);
        } else if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            open(State::List);
        }
    }

    // 0x239D70 → 0x326FA0 (§15.5): sorts the garage's list by key 0-3 (cars of drive FF / FR / MR / 4WD first), 4
    // (RANGE: most miles first), 5 (PRICE: highest price paid first) or 6 (DEFAULT); ties, and DEFAULT itself, go by
    // the maker's place in 0x3DF250, then the car's id, then the colour.
    void sort_garage(int key)
    {
        if (!save_ || !db_) return;
        struct Entry {
            int slot, car, colour, maker_rank, drive;
            float miles;
            u32 paid;
        };
        const std::vector<int> slots = save_->garage_slots();
        std::vector<Entry> e;
        for (std::size_t i = 0; i < slots.size(); ++i) {
            const SaveState::GarageCar g = save_->garage_car(static_cast<int>(i));
            const CarSpec* c = db_->car(g.car);
            const int maker = c ? static_cast<int>(c->maker) : 0;
            e.push_back({slots[i], g.car, g.colour, maker >= 0 && maker < 20 ? kMakerRank[maker] : maker,
                         c ? static_cast<int>(c->drive) : -1, g.mileage, g.paid});
        }
        const auto by_default = [](const Entry& a, const Entry& b) {
            if (a.maker_rank != b.maker_rank) return a.maker_rank < b.maker_rank;
            if (a.car != b.car) return a.car < b.car;
            return a.colour < b.colour;
        };
        std::stable_sort(e.begin(), e.end(), [&](const Entry& a, const Entry& b) {
            if (key <= 3) {
                const bool am = a.drive == key, bm = b.drive == key;
                if (am != bm) return am;
            } else if (key == 4) {
                if (a.miles != b.miles) return a.miles > b.miles;
            } else if (key == 5) {
                if (a.paid != b.paid) return a.paid > b.paid;
            }
            return by_default(a, b);
        });
        std::vector<int> order;
        for (const Entry& x : e) order.push_back(x.slot);
        save_->reorder_garage(order);
    }

    // §15.11 PARTS: the inventory, with the parts fitted to the viewed car tagged "Equip" (0x31BF60).
    void open_parts()
    {
        if (save_) parts_.build(*save_, count() > 0 ? fitted_parts(save_->garage_record(cursor_)) : std::vector<int>{});
    }

    // Scroll bar: the bar spans the shown rows' share of the list, from the top row's place [C by eye: the
    // screenshot with the 27th of 47 cars on top].
    void place_scroll_bar(int top, int n)
    {
        ScreenView& v = list();
        if (n <= 0) return;
        const float length = kScrollTrack * static_cast<float>(std::min(kListRows, n)) / static_cast<float>(n);
        for (i32 id : {2, 3}) { // [C by eye: placed this way it matches the screenshot]
            const std::size_t bar = v.item_by_id(id);
            v.set_property(bar, 3, kScrollTop + kScrollTrack * static_cast<float>(top) / static_cast<float>(n));
            v.set_property(bar, 13, length / 16.0f);
        }
    }

    // §15.4 (0x2BC7D0, 0x2BCDC0): one row per car from the top row's car on.
    void fill_list(const TextBank& bank)
    {
        ScreenView& v = list();
        const int n = count();
        const int top = list_cursor_ - list_row_;
        const int current = save_ ? save_->current_car() : -1;
        place_scroll_bar(top, n);
        for (int r = 0; r < 8; ++r) {
            const int index = top + r;
            const bool on = r < kListRows && index >= 0 && index < n;
            v.set_visible(v.item_by_id(kRowTexts + r), on);
            v.set_visible(v.item_by_id(kRowIcons + r), on);
            if (const auto bars = v.children(v.item_by_id(kListRowBars)); static_cast<std::size_t>(r) < bars.size())
                v.set_visible(bars[static_cast<std::size_t>(r)], on);
            if (!on || !db_) continue;
            const SaveState::GarageCar g = SaveState::record_car(record_at(index));
            const CarSpec* c = db_->car(g.car);
            if (!c) continue;
            const i32 t = 7 + 5 * r, i = 55 + 5 * r;
            v.set_text(v.item_by_id(t), bank.string(c->maker));
            v.set_text(v.item_by_id(t + 1), bank.string(kCarModelFirstString + static_cast<u32>(g.car)), kModelPalette);
            v.set_text(v.item_by_id(t + 2), bank.string(kCarNameFirstString + static_cast<u32>(g.car)));
            // record +0xCC / 1.609 (the float 0x3FCDFD8B), then string 778 (the "mi" glyph)
            std::vector<u16> miles = ascii_to_glyphs(with_commas(shown_mileage(g.mileage, fe_->metric())));
            const std::vector<u16> unit = fe_->metric() ? ascii_to_glyphs("km") : bank.string(kMilesUnit);
            miles.insert(miles.end(), unit.begin(), unit.end());
            v.set_text(v.item_by_id(t + 3), std::move(miles));
            // 0x32E310 mode 0 in the garage: the car's base price (database +0x2DC; the record's +0xD4 is mode 7),
            // written by 0x222A40 with strings 800-804: the number, a palette switch to 4 and glyph 0x21, "cp"
            v.set_text(v.item_by_id(t + 4), cp_text(bank, c->price, kPricePalette, kCpPalette), kPricePalette);
            // icons: 55 the current-car mark, 56 "no colour", 57 / 58 the two paint colours, 59 the drive layout
            v.set_visible(v.item_by_id(i), index == current);
            const bool dealer_colour = g.colour >= 0 && static_cast<std::size_t>(g.colour) < c->dealer_colours.size();
            v.set_visible(v.item_by_id(i + 1), !dealer_colour);
            for (int layer = 0; layer < 2; ++layer) {
                const std::size_t it = v.item_by_id(i + 2 + layer);
                v.set_visible(it, dealer_colour);
                if (!dealer_colour) continue;
                const PaintColour& p = c->dealer_colours[static_cast<std::size_t>(g.colour)][static_cast<std::size_t>(layer)];
                float rgb[3];
                paint_to_rgb(p.hue, p.saturation, p.value, rgb);
                u32 packed = 0;
                for (int k = 0; k < 3; ++k)
                    packed = packed << 8 | static_cast<u32>(std::lround(std::clamp(rgb[k], 0.0f, 1.0f) * 255.0f));
                v.set_property(it, kColourProperty, static_cast<float>(packed));
            }
            v.set_property(v.item_by_id(i + 4), kPictureProperty, c->drive >= 4 ? 0.0f : static_cast<float>(c->drive + 1));
        }
    }

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> screens_;
    std::optional<ScreenView> spec_;
    std::optional<CarDatabase> db_;
    HudHeader hud_;
    Dialog yes_no_;
    CarView view_{"player-car", kGarageStudioEntry};
    FrameCursor frames_, list_frames_, sort_frames_;
    PartsList parts_;
    MenuCodeReader reader_;
    State state_ = State::Browse;
    int cursor_ = 0, car_ = -1, bar_cursor_ = 0, answer_ = 0, list_cursor_ = 0, list_row_ = 0;
    bool leaving_ = false;
    int dots_first_ = 0, sort_cursor_ = 0; // +0xE8
    int sheet_ = 0, equip_page_ = 0;       // STATE CAR: 0 SPEC, 1 EQUIPMENT, 2 PARTS; EQUIPMENT's page (states 4-7)
    std::optional<PaintTable> paints_;
    int picking_for_ = -1; // the page this list picks a car for
    std::optional<std::vector<std::vector<u8>>> customs_; // the cars of CUSTOM FACTORY, when it picks one of those
    CarLogo logo_;
};

} // namespace

std::unique_ptr<FrontEndPage> make_player_car_page() { return std::make_unique<PlayerCarPage>(); }

} // namespace txrd2r
