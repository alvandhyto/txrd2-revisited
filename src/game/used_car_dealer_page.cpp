// Page 46: USED CAR DEALER (docs/specs/frontend.md §13): BUY CAR out of the seven used cars, paid in cash or with a car of
// the garage, and SELL CAR.
//
// PLACEHOLDERS, tracked in §13.7: STATE CAR's sheets change without the game's slides, as on PLAYER'S CAR (§15.6).
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/car_panels.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "game/front_end.hpp"
#include "game/new_day.hpp"
#include "input/menu_code.hpp"
#include "menu/cursor.hpp"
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
#include <memory>
#include <optional>
#include <vector>

namespace txrd2r {

namespace {

// §13.1 screens
enum ScreenIndex : std::size_t { kBackdrop, kTiles, kTitle, kShowroom, kChoice, kPay, kMethod, kConfirm, kSell, kPrice, kArrows,
                                 kSheetBack, kSpecSheet, kEquipment, kTabs, kScreenCount };
constexpr std::array<u32, kScreenCount> kEntries{19331, 19329, 19330, 19332, 19333, 19338, 19339, 19340, 19341, 19342,
                                                 kCarSelectorEntry, 19709, kSpecSheetEntry, kEquipmentEntry, 19419};
constexpr u32 kSpecRowEntry = 19586;

// §13.4: the page's states, by the game's numbers. 20 to 23 are the EQUIPMENT sheet's four pages.
enum class State { Menu = 0, NoCars = 1, Choice = 2, Car = 3, Pay = 4, NoMoney = 5, GarageFull = 6, TradeCar = 7, Method = 8,
                   ConfirmTrade = 9, StillShort = 10, SwitchCar = 11, NumberPlate = 12, OnlyCar = 13, CurrentCar = 14, SellCar = 15,
                   SellMethod = 16, ConfirmSale = 17, Sold = 18, Spec = 19, Equipment = 20 };
enum class Phase { Opening, Steady, Closing };

enum : int { kBuyCar = 0, kSellCar = 1 };
enum : int { kBuy = 0, kDemonstration = 1 };
enum : int { kCash = 0, kTrade = 1, kCancel = 2 };
enum : int { kAll = 0, kCarOnly = 1, kStateCar = 2 }; // the trade-in's and the sale's three rows
constexpr int kEquipmentPages = 4;

// Strings
constexpr u32 kSelectCar = 3484, kPayAnswer = 3486, kPayHelp = 3489, kInsufficient = 3492, kNoRoom = 3493, kWillPurchase = 3494,
              kSwitchQuestion = 3495, kPlateQuestion = 3496, kMethodName = 3497, kMethodHelp = 3500, kSelectTradeCar = 3503,
              kSelectMethod = 3504, kTradeQuestion = 3505, kTradeShort = 3506, kMenuName = 3508, kMenuHelp = 3510, kChoiceName = 3512,
              kChoiceHelp = 3515, kNoUsedCars = 3517, kSellName = 3519, kSellHelp = 3522, kSelectSale = 3525, kSelectSellMethod = 3526,
              kSaleQuestion = 3527, kWasSold = 3528, kCurrentNotSold = 3529, kOnlyOneCar = 3530, kPriceLabel = 3542, kYes = 711,
              kNo = 712;
constexpr u32 kCpPalette = 4, kRedPalette = 3;

constexpr i32 kPictureProperty = 0, kOpacityProperty = 15;
constexpr std::size_t kEnterSlot = 0, kExitSlot = 1, kLoopSlot = 2;

class UsedCarDealerPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        db_ = CarDatabase::load(ctx.vfs, &error);
        prices_ = PartPrices::load(ctx.vfs, &error);
        paints_ = PaintTable::load(ctx.vfs, &error);
        std::vector<ScreenView> loaded;
        for (const u32 e : kEntries) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("used car dealer screen %u: %s", e, error.c_str());
                return;
            }
            loaded.push_back(std::move(*v));
        }
        if (!save_ || !db_ || !prices_) {
            TXRD2R_LOG_ERROR("used car dealer: %s", error.c_str());
            return;
        }
        screens_ = std::move(loaded);
        if (auto v = ScreenView::load(ctx.vfs, kSpecRowEntry, &error)) spec_row_ = std::move(*v);
        logo_.load(ctx.vfs);
        hud_.load(ctx.vfs);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        question_.load(ctx.vfs, Dialog::Kind::YesNo);
        bring_up_to_date(*save_, ctx.vfs, *db_);
        first_car_ = save_->has_event(SaveState::kEventNoCar);

        // §13.7: back from TEST RUN on the car's DEMONSTRATION MODEL, back from the car list where it was opened
        const bool from_test = fe.previous_page == kTestRunPage, from_list = fe.previous_page == kPlayerCarPage;
        used_ = std::clamp(fe.used_car, 0, std::max(0, used_count() - 1));
        if ((from_test || (from_list && !fe.used_selling)) && used_count() > 0) {
            back_ = {State::Menu, State::Car};
            take_car();
            choice_ = from_test ? kDemonstration : kBuy;
            if (from_list && garage_count() > 0) {
                back_.insert(back_.end(), {State::Choice, State::Pay});
                pay_ = kTrade;
                owned_ = std::clamp(fe.picked_car, 0, garage_count() - 1);
                open(State::TradeCar);
            } else {
                open(State::Choice);
            }
        } else if (from_list && garage_count() > 0) {
            menu_ = kSellCar;
            back_ = {State::Menu};
            owned_ = std::clamp(fe.picked_car, 0, garage_count() - 1);
            open(State::SellCar);
        } else {
            open(State::Menu);
        }
    }

    bool settled() const override { return !bought_; }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Steady && !message_.busy() && !question_.busy() && !leaving_) handle(code);
        advance();
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) {
            fill(*bank);
            frame_dialogs(*bank);
        }
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
        if (!on_menu()) {
            const std::vector<u8>& r = shown_record();
            const SaveState::GarageCar g = SaveState::record_car(r);
            view_.show(ctx, *db_, g.car, g.colour, car_tuning(r));
        }
        view_.turn();
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        hud_.set(*save_, bank);
        const auto screen = [&](ScreenIndex i) { screens_[i].draw(r, fe.text); };
        if (on_menu()) {
            screen(kBackdrop);
            screen(kTiles);
            screen(kTitle);
            hud_.draw(r, fe.text);
        } else if (state_ >= State::Spec) {
            screen(kSheetBack);
            hud_.draw(r, fe.text);
            if (state_ == State::Spec) screen(kSpecSheet);
            else screens_[kEquipment].draw(r, fe.text);
            screen(kTabs);
        } else {
            screen(kShowroom);
            view_.draw(ctx, 0, 0, 640, 448);
            // by the screens' depths (screen.md §2.2): the windows are in front of the price, the logo and the spec row
            if (choosing_car()) screen(kArrows);
            if (state_ != State::SwitchCar && state_ != State::NumberPlate) screen(kPrice);
            if (state_ == State::Choice) screen(kChoice);
            const std::vector<u8>& shown = shown_record();
            const int id = SaveState::record_car(shown).car;
            if (const CarSpec* c = db_->car(id); c && spec_row_ && bank)
                draw_car_spec_row(*spec_row_, *c, id, *bank, r, fe.text, shown);
            logo_.draw(r, id);
            hud_.draw(r, fe.text);
            if (state_ == State::Pay) screen(kPay);
            if (state_ == State::Method) screen(kMethod);
            if (state_ == State::ConfirmTrade) screen(kConfirm);
            if (state_ == State::SellMethod) screen(kSell);
        }
        if (message_.shown()) message_.draw(r, fe.text);
        if (question_.shown()) question_.draw(r, fe.text);
        // the sheets have the plain bar, without a help line (0x306950)
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, state_ >= State::Spec ? -1 : help_, fe.help_hints);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    int garage_count() const { return static_cast<int>(save_->garage().size()); }
    int used_count() const { return static_cast<int>(save_->used_cars().size()); }
    bool on_menu() const { return state_ == State::Menu || state_ == State::NoCars; }
    bool selling() const { return menu_ == kSellCar; }
    bool choosing_car() const { return state_ == State::Car || state_ == State::TradeCar || state_ == State::SellCar; }
    // The car on the stand is one of the garage: a trade-in being chosen, or the car to sell.
    bool owned_shown() const { return (state_ >= State::TradeCar && state_ <= State::StillShort) || state_ >= State::OnlyCar; }
    const std::vector<u8>& shown_record() const { return owned_shown() ? owned_record_ : car_; }

    // §13.4: the entries that can be chosen
    u32 menu_mask() const { return garage_count() > 0 ? 3u : 1u; }
    u32 choice_mask() const { return first_car_ ? 1u : 3u; } // no test drive before the first car
    u32 pay_mask() const { return garage_count() > 0 ? 7u : 5u; }

    // 0x30A260, 0x30A210: the used car and its price
    void take_car()
    {
        car_ = save_->used_record(used_);
        const int kind = car_[SaveState::kUsedKind];
        price_ = car_price(*db_, *prices_, car_, kind == 2 || kind == 3 ? PriceMode::UsedLess : PriceMode::Used, (kind & 1) == 0);
        to_pay_ = static_cast<i32>(price_);
    }
    // The dealer gives the same for a car traded in as for one sold: mode 6
    void take_owned_car()
    {
        owned_record_ = save_->garage_record(owned_);
        value_all_ = car_price(*db_, *prices_, owned_record_, PriceMode::Sale, true);
        value_car_ = car_price(*db_, *prices_, owned_record_, PriceMode::Sale, false);
    }
    i32 balance(int method) const { return static_cast<i32>(price_) - static_cast<i32>(method == kAll ? value_all_ : value_car_); }

    // --- States (§13.4) ---
    void go(State s)
    {
        next_ = s;
        phase_ = Phase::Closing;
        frames_.deactivate();
        exit_ = nullptr;
        const auto leave_by = [&](ScreenIndex i, u32 n) {
            exit_ = &screens_[i];
            exit_->play(kExitSlot, anim(n), false);
        };
        switch (state_) {
        case State::Car:
        case State::TradeCar:
        case State::SellCar: leave_by(kArrows, 593); break;
        case State::Choice: leave_by(kChoice, 80); break;
        case State::Pay: leave_by(kPay, 85); break;
        case State::ConfirmTrade: leave_by(kConfirm, 89); break;
        // the windows stay where they are when STATE CAR covers them (0x307E90)
        case State::Method:
            if (s != State::Spec) leave_by(kMethod, 87);
            break;
        case State::SellMethod:
            if (s != State::Spec) leave_by(kSell, 91);
            break;
        case State::Sold: message_.hide(); break; // gone at once with the car
        default: break;
        }
    }
    void forward(State s)
    {
        back_.push_back(state_);
        go(s);
    }
    void back()
    {
        if (back_.empty()) {
            leave(kShopPage);
            return;
        }
        const State to = back_.back();
        back_.pop_back();
        go(to);
    }
    void back_to(State s)
    {
        while (!back_.empty() && back_.back() != s) back_.pop_back();
        back();
    }
    void leave(int page)
    {
        leaving_ = true;
        fe_->used_car = used_;
        fe_->used_selling = selling();
        fe_->request_page(page, true);
    }

    void open(State s)
    {
        const State from = state_;
        state_ = s;
        phase_ = Phase::Opening;
        const auto enter = [&](ScreenIndex i, u32 n) { screens_[i].play(kEnterSlot, anim(n), false); };
        const auto window = [&](ScreenIndex i, u32 n, i32 group, int cursor) {
            enter(i, n);
            frames_.attach(&screens_[i], group);
            frames_.restart(cursor, anim(FrameCursor::kPulseAnim));
        };
        ScreenView& price = screens_[kPrice];
        price.set_property(price.item_by_id(3), kPictureProperty, owned_shown() ? 2.0f : 3.0f);
        switch (s) {
        case State::Menu:
            enter(kBackdrop, 77);
            screens_[kBackdrop].play(kLoopSlot, anim(78), true);
            enter(kTitle, 75);
            window(kTiles, 73, 7, menu_);
            enable(kTiles, 6, menu_mask());
            break;
        case State::Car:
            enter(kArrows, 592);
            break;
        case State::Choice:
            window(kChoice, 79, 11, choice_);
            enable(kChoice, 10, choice_mask());
            break;
        case State::Pay:
            window(kPay, 84, 46, pay_);
            enable(kPay, 45, pay_mask());
            break;
        case State::TradeCar:
        case State::SellCar:
            take_owned_car();
            enter(kArrows, 592);
            price.play(kLoopSlot, anim(92), true);
            break;
        case State::Method: window(kMethod, 86, 64, method_); break;
        case State::ConfirmTrade: window(kConfirm, 88, 36, answer_); break;
        case State::SellMethod: window(kSell, 90, 50, method_); break;
        case State::OnlyCar: take_owned_car(); [[fallthrough]];
        case State::NoCars:
        case State::NoMoney:
        case State::GarageFull:
        case State::StillShort:
        case State::CurrentCar:
        case State::Sold: message_.open(fe_->anims); break;
        case State::SwitchCar:
        case State::NumberPlate:
        case State::ConfirmSale: question_.open(fe_->anims); break;
        case State::Spec:
            if (from == State::Method || from == State::SellMethod) {
                equipment_page_ = 0;
                enter(kSheetBack, 835);
                enter(kSpecSheet, 363);
            }
            break;
        case State::Equipment: {
            ScreenView& e = screens_[kEquipment];
            e.play(kLoopSlot, anim(584), true, e.item_by_id(237));
            break;
        }
        }
    }
    // 0x222580: what can't be chosen is faint
    void enable(ScreenIndex i, i32 group, u32 mask)
    {
        ScreenView& v = screens_[i];
        const auto items = v.children(v.item_by_id(group));
        for (std::size_t k = 0; k < items.size(); ++k) v.set_property(items[k], kOpacityProperty, (mask >> k & 1u) != 0 ? 1.0f : 0.3f);
    }

    void advance()
    {
        frames_.advance();
        if (on_menu()) screens_[kBackdrop].advance(kLoopSlot);
        if (state_ == State::TradeCar || state_ == State::SellCar) screens_[kPrice].advance(kLoopSlot);
        if (state_ == State::Equipment) screens_[kEquipment].advance(kLoopSlot);
        if (phase_ == Phase::Opening) {
            bool busy = message_.busy() || question_.busy();
            for (ScreenView& v : screens_) busy |= v.advance(kEnterSlot);
            if (!busy) phase_ = Phase::Steady;
        } else if (phase_ == Phase::Closing) {
            bool busy = exit_ && exit_->advance(kExitSlot);
            if (message_.shown()) busy |= message_.close();
            if (question_.shown()) busy |= question_.close();
            if (busy) return;
            leave_state();
            open(next_);
        }
    }
    // 0x3066C0, as a state ends for good: the car changes hands before the question about the number plate, and leaves after
    // "was sold."
    void leave_state()
    {
        if (state_ == State::Sold) {
            give_up_owned();
            save_->add_money(static_cast<u32>(sale_));
            TXRD2R_LOG_INFO("garage car %d sold for %d CP", SaveState::record_car(owned_record_).car, sale_);
        }
        if (next_ != State::NumberPlate) return;
        if (pay_ == kTrade) give_up_owned();
        // the first car of all is the current one anyway
        buy_record(*save_, *db_, {car_.begin(), car_.begin() + SaveState::kCarRecordBytes},
                   state_ != State::SwitchCar || switch_answer_ == 0);
        bought_ = true;
        TXRD2R_LOG_INFO("used car %d bought for %d CP", SaveState::record_car(car_).car, to_pay_);
    }
    void give_up_owned()
    {
        if (method_ == kCarOnly) strip_parts(*save_, owned_);
        leave_garage(*save_, *db_, owned_);
    }
    // 0x290140, 0x30A160, once the last question is answered. A trade-in worth more than the car pays the difference out.
    void pay()
    {
        if (!bought_) return;
        bought_ = false;
        if (to_pay_ >= 0) save_->spend_money(static_cast<u32>(to_pay_));
        else save_->add_money(static_cast<u32>(-to_pay_));
        save_->take_used_car(used_);
        used_ = 0;
    }

    // --- Keys (§13.4) ---
    void handle(MenuCode code)
    {
        if (code == MenuCode::Confirm) {
            play_menu_sound(kMenuSoundConfirm);
            confirm();
            return;
        }
        if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            cancel();
            return;
        }
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        switch (state_) {
        case State::Menu: move(menu_, menu_mask(), across); break;
        case State::Car:
            if (turn(used_, used_count(), across)) take_car();
            break;
        case State::Choice: move(choice_, choice_mask(), across); break;
        case State::Pay: move(pay_, pay_mask(), down); break;
        case State::TradeCar:
        case State::SellCar:
            if (code == MenuCode::R1) {
                play_menu_sound(kMenuSoundConfirm);
                fe_->pick_for_page = kUsedCarDealerPage;
                fe_->picked_car = owned_;
                leave(kPlayerCarPage);
            } else if (turn(owned_, garage_count(), across)) {
                take_owned_car();
            }
            break;
        case State::Method:
        case State::SellMethod: move(method_, 7u, down); break;
        case State::ConfirmTrade: move(answer_, 3u, down); break;
        case State::SwitchCar: change_answer(switch_answer_, down); break;
        case State::NumberPlate: change_answer(plate_answer_, down); break;
        case State::ConfirmSale: change_answer(answer_, down); break;
        case State::Spec:
            if (across > 0) {
                // 0x304350: EQUIPMENT isn't there for a car in another state than NORMAL
                const bool allowed = owned_record_[0xC4] == 0;
                play_menu_sound(allowed ? kMenuSoundCursor : kMenuSoundRefused);
                if (allowed) open(State::Equipment);
            } else if (across < 0) {
                play_menu_sound(kMenuSoundRefused);
            }
            break;
        case State::Equipment:
            if (across < 0) {
                play_menu_sound(kMenuSoundCursor);
                open(State::Spec);
            } else if (across > 0) {
                play_menu_sound(kMenuSoundRefused);
            } else if (down != 0) {
                const int to = std::clamp(equipment_page_ + down, 0, kEquipmentPages - 1);
                play_menu_sound(to == equipment_page_ ? kMenuSoundRefused : kMenuSoundCursor);
                equipment_page_ = to;
            }
            break;
        default: break; // the messages
        }
    }
    bool move(int& cursor, u32 mask, int step)
    {
        if (step == 0) return false;
        const CursorMove m = move_cursor(mask, cursor, step);
        play_menu_sound(m.kind == MoveKind::Stayed ? kMenuSoundRefused : kMenuSoundCursor);
        if (m.index == cursor) return false;
        set_cursor(cursor, m.index);
        return true;
    }
    static bool turn(int& car, int count, int step)
    {
        if (step == 0) return false;
        const int to = (car + step + count) % count;
        play_menu_sound(to == car ? kMenuSoundRefused : kMenuSoundCursor);
        if (to == car) return false;
        car = to;
        return true;
    }
    static void change_answer(int& cursor, int step)
    {
        if (step == 0) return;
        play_menu_sound(kMenuSoundCursor);
        cursor = 1 - cursor;
    }
    void set_cursor(int& cursor, int to)
    {
        cursor = to;
        frames_.set(to, anim(FrameCursor::kPulseAnim));
    }

    void confirm() // 0x304680
    {
        switch (state_) {
        case State::Menu:
            if (menu_ == kBuyCar) {
                used_ = 0;
                if (used_count() > 0) take_car();
                forward(used_count() > 0 ? State::Car : State::NoCars);
            } else {
                owned_ = 0;
                forward(garage_count() == 1 ? State::OnlyCar : State::SellCar);
            }
            break;
        case State::Car:
            choice_ = kBuy;
            forward(State::Choice);
            break;
        case State::Choice:
            if (choice_ == kBuy) {
                pay_ = kCash;
                forward(State::Pay);
            } else {
                leave(kTestRunPage);
            }
            break;
        case State::Pay:
            if (pay_ == kCash) {
                to_pay_ = static_cast<i32>(price_);
                switch_answer_ = plate_answer_ = 0;
                forward(save_->money() < price_                       ? State::NoMoney
                        : garage_count() >= SaveState::kGarageSlots ? State::GarageFull
                        : garage_count() == 0                       ? State::NumberPlate
                                                                      : State::SwitchCar);
            } else if (pay_ == kTrade) {
                owned_ = 0;
                forward(State::TradeCar);
            } else {
                back();
            }
            break;
        case State::TradeCar:
            method_ = kAll;
            forward(State::Method);
            break;
        case State::Method:
            if (method_ == kStateCar) {
                forward(State::Spec);
                break;
            }
            answer_ = 0;
            forward(static_cast<i32>(save_->money()) < balance(method_) ? State::StillShort : State::ConfirmTrade);
            break;
        case State::ConfirmTrade:
            if (answer_ != 0) {
                back();
                break;
            }
            to_pay_ = balance(method_);
            switch_answer_ = plate_answer_ = 0;
            // the car driven now has to be replaced, so there is nothing to ask
            forward(owned_ == save_->current_car() ? State::NumberPlate : State::SwitchCar);
            break;
        case State::SwitchCar:
            plate_answer_ = 0;
            forward(State::NumberPlate);
            break;
        case State::NumberPlate:
            pay();
            // after the first car of a new game the way leads to Kaido World
            leave(plate_answer_ == 0 ? kNumberPlatePage : first_car_ ? kConquestHubPage : kShopPage);
            break;
        case State::SellCar:
            method_ = kAll;
            forward(owned_ == save_->current_car() ? State::CurrentCar : State::SellMethod);
            break;
        case State::SellMethod:
            answer_ = 0;
            forward(method_ == kStateCar ? State::Spec : State::ConfirmSale);
            break;
        case State::ConfirmSale:
            if (answer_ != 0) {
                back();
                break;
            }
            sale_ = static_cast<i32>(method_ == kAll ? value_all_ : value_car_);
            forward(State::Sold);
            break;
        case State::Sold: back_to(State::Menu); break;
        case State::Spec:
        case State::Equipment: leave_sheets(); break;
        default: back(); break; // the messages
        }
    }
    void cancel() // 0x304440
    {
        switch (state_) {
        case State::Pay: set_cursor(pay_, kCancel); break;
        case State::ConfirmTrade: set_cursor(answer_, 1); break;
        case State::SwitchCar: switch_answer_ = 1; break;
        case State::NumberPlate: plate_answer_ = 1; break;
        case State::ConfirmSale: answer_ = 1; break;
        case State::Sold: back_to(State::Menu); break;
        case State::Spec:
        case State::Equipment: leave_sheets(); break;
        default: back(); break;
        }
    }
    // Out of STATE CAR: to the window it was opened from
    void leave_sheets() { back_to(selling() ? State::SellMethod : State::Method); }

    // --- What the screens show (§13.5) ---
    void frame_dialogs(const TextBank& bank)
    {
        const auto composed = [&](u32 string) { return format_text(bank.string(string), car_name_args(bank, *db_, owned_record_)); };
        std::vector<u16> message, question;
        switch (state_) {
        case State::NoCars: message = bank.string(kNoUsedCars); break;
        case State::NoMoney: message = bank.string(kInsufficient); break;
        case State::GarageFull: message = bank.string(kNoRoom); break;
        case State::StillShort: message = bank.string(kTradeShort); break;
        case State::OnlyCar: message = bank.string(kOnlyOneCar); break;
        case State::CurrentCar: message = bank.string(kCurrentNotSold); break;
        case State::Sold: message = composed(kWasSold); break;
        case State::SwitchCar: question = bank.string(kSwitchQuestion); break;
        case State::NumberPlate: question = bank.string(kPlateQuestion); break;
        case State::ConfirmSale: question = composed(kSaleQuestion); break;
        default: break;
        }
        const int answer = state_ == State::SwitchCar ? switch_answer_ : state_ == State::NumberPlate ? plate_answer_ : answer_;
        message_.frame(fe_->text, 0, message);
        question_.frame(fe_->text, answer, question);
    }
    void fill(const TextBank& bank)
    {
        const auto text = [&](ScreenIndex i, i32 id, u32 string, u32 palette = 0) {
            screens_[i].set_text(screens_[i].item_by_id(id), bank.string(string), palette);
        };
        const auto amount = [&](ScreenIndex i, i32 id, i32 cp, u32 palette) {
            screens_[i].set_text(screens_[i].item_by_id(id), cp_text(bank, static_cast<u32>(std::max<i32>(cp, 0)), palette, kCpPalette),
                                 palette);
        };
        const auto help = [&](u32 first, int cursor) { help_ = static_cast<int>(first) + cursor; };
        ScreenView& price = screens_[kPrice];
        price.set_visible(price.item_by_id(4), state_ == State::TradeCar || state_ == State::SellCar);
        price.set_visible(price.item_by_id(0), owned_shown() && owned_ == save_->current_car());
        amount(kPrice, 2, static_cast<i32>(owned_shown() ? value_all_ : price_), 0);
        switch (state_) {
        case State::Menu:
            if (phase_ != Phase::Opening) text(kTitle, 3, kMenuName + static_cast<u32>(menu_));
            help(kMenuHelp, menu_);
            break;
        case State::Car:
            fill_car_selector(screens_[kArrows], used_, used_count(), dots_first_);
            help_ = static_cast<int>(kSelectCar);
            break;
        case State::Choice:
            text(kChoice, 8, kChoiceName + static_cast<u32>(choice_));
            help(kChoiceHelp, choice_);
            break;
        case State::Pay: {
            ScreenView& v = screens_[kPay];
            v.set_text(v.item_by_id(44), format_text(bank.string(kWillPurchase), car_name_args(bank, *db_, car_)));
            for (i32 i = 0; i < 3; ++i) text(kPay, i, kPayAnswer + static_cast<u32>(i));
            help(kPayHelp, pay_);
            break;
        }
        case State::TradeCar:
        case State::SellCar:
            fill_car_selector(screens_[kArrows], owned_, garage_count(), dots_first_);
            help_ = static_cast<int>(selling() ? kSelectSale : kSelectTradeCar);
            break;
        case State::Method:
            text(kMethod, 0, kSelectMethod);
            text(kMethod, 1, kPriceLabel, kCpPalette);
            amount(kMethod, 2, static_cast<i32>(price_), kRedPalette);
            for (i32 i = 0; i < 3; ++i) text(kMethod, 3 + i, kMethodName + static_cast<u32>(i));
            amount(kMethod, 6, static_cast<i32>(value_all_), 0);
            amount(kMethod, 7, static_cast<i32>(value_car_), 0);
            amount(kMethod, 8, balance(kAll), kRedPalette);
            amount(kMethod, 9, balance(kCarOnly), kRedPalette);
            help(kMethodHelp, method_);
            break;
        case State::ConfirmTrade: {
            ScreenView& v = screens_[kConfirm];
            std::vector<TextArg> args = car_name_args(bank, *db_, owned_record_);
            for (TextArg& a : car_name_args(bank, *db_, car_)) args.push_back(std::move(a));
            v.set_text(v.item_by_id(33), format_text(bank.string(kTradeQuestion), args));
            text(kConfirm, 34, kYes);
            text(kConfirm, 35, kNo);
            break;
        }
        case State::SellMethod:
            text(kSell, 0, kSelectSellMethod);
            for (i32 i = 0; i < 3; ++i) text(kSell, 1 + i, kSellName + static_cast<u32>(i));
            amount(kSell, 4, static_cast<i32>(value_all_), 0);
            amount(kSell, 5, static_cast<i32>(value_car_), 0);
            help(kSellHelp, method_);
            break;
        case State::Spec:
        case State::Equipment:
            fill_state_car(screens_[kSpecSheet], screens_[kEquipment], screens_[kTabs], bank, *db_, paints_ ? &*paints_ : nullptr,
                           owned_record_, SpecSheetFor::TradeIn, state_ == State::Spec ? -1 : equipment_page_, fe_->metric());
            break;
        default: break;
        }
    }

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::optional<CarDatabase> db_;
    std::optional<PartPrices> prices_;
    std::optional<PaintTable> paints_;
    std::vector<ScreenView> screens_;
    std::optional<ScreenView> spec_row_;
    CarLogo logo_;
    HudHeader hud_;
    Dialog message_, question_;
    FrameCursor frames_;
    MenuCodeReader reader_;
    CarView view_{"used-dealer-car"};
    State state_ = State::Menu, next_ = State::Menu;
    Phase phase_ = Phase::Opening;
    std::vector<State> back_;
    ScreenView* exit_ = nullptr;
    bool leaving_ = false;
    bool first_car_ = false; // the player came here without a car
    std::vector<u8> car_ = empty_car_record(), owned_record_ = empty_car_record();
    int menu_ = 0, choice_ = 0, pay_ = 0;
    int used_ = 0, owned_ = 0; // the dealer's car and the garage's, by list position
    int method_ = 0;           // how the garage car goes
    int answer_ = 0, switch_answer_ = 0, plate_answer_ = 0; // 0 YES, 1 NO
    u32 price_ = 0, value_all_ = 0, value_car_ = 0;
    i32 to_pay_ = 0, sale_ = 0;
    bool bought_ = false; // in the garage, not paid for yet
    int equipment_page_ = 0, dots_first_ = 0;
    int help_ = -1;
};

} // namespace

std::unique_ptr<FrontEndPage> make_used_car_dealer_page() { return std::make_unique<UsedCarDealerPage>(); }

} // namespace txrd2r
