// Page 45: TUNED CAR DEALER (docs/specs/frontend.md §22): one tuned car per drive layout, its colour, BUY / DEMONSTRATION
// MODEL / STATE CAR, the payment in cash or with a car of the garage, and the two questions after it.
//
// PLACEHOLDERS, tracked in §22.7: STATE CAR's sheets change without the game's slides, as on PLAYER'S CAR (§15.6).
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/car_model.hpp"
#include "formats/text.hpp"
#include "game/car_panels.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "game/front_end.hpp"
#include "input/menu_code.hpp"
#include "menu/cursor.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "render/car_scene.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace txrd2r {

namespace {

// §22.1 screens
enum ScreenIndex : std::size_t { kBackdrop, kLayouts, kShowroom, kChoice, kPay, kMethod, kConfirm, kPrice, kArrows, kColours,
                                 kSheetBack, kSpecSheet, kEquipment, kTabs, kScreenCount };
constexpr std::array<u32, kScreenCount> kEntries{19335, 19334, 19336, 19337, 19338, 19339, 19340,
                                                 19342, kCarSelectorEntry, 19591, 19709, kSpecSheetEntry, kEquipmentEntry, 19419};
constexpr u32 kSpecRowEntry = 19586;

// §22.2: the page's states, by the game's numbers. 14 to 17 are the EQUIPMENT sheet's four pages.
enum class State { Layout = 0, Car = 1, Colour = 2, Choice = 3, Pay = 4, NoMoney = 5, GarageFull = 6, TradeCar = 7, Method = 8,
                   ConfirmTrade = 9, StillShort = 10, SwitchCar = 11, NumberPlate = 12, Spec = 13, Equipment = 14 };
enum class Phase { Opening, Steady, Closing };

enum : int { kBuy = 0, kDemonstration = 1, kStateCar = 2 };
enum : int { kCash = 0, kTrade = 1, kCancel = 2 };
enum : int { kTradeAll = 0, kTradeCarOnly = 1, kTradeStateCar = 2 };
constexpr int kEquipmentPages = 4;

// Strings
constexpr u32 kSelectCar = 3484, kSelectColour = 3485, kPayAnswer = 3486, kPayHelp = 3489, kInsufficient = 3492, kNoRoom = 3493,
              kWillPurchase = 3494, kSwitchQuestion = 3495, kPlateQuestion = 3496, kMethodName = 3497, kMethodHelp = 3500,
              kSelectTradeCar = 3503, kSelectMethod = 3504, kTradeQuestion = 3505, kTradeShort = 3506, kChoiceName = 3512,
              kLayoutName = 3531, kLayoutHelp = 3535, kChoiceHelp = 3539, kPriceLabel = 3542, kYes = 711, kNo = 712;
constexpr u32 kCpPalette = 4, kRedPalette = 3;

constexpr i32 kPictureProperty = 0, kColourProperty = 25;
constexpr std::size_t kEnterSlot = 0, kExitSlot = 1, kLoopSlot = 2;

class TunedCarDealerPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        db_ = CarDatabase::load(ctx.vfs, &error);
        const auto presets = PresetCars::load(ctx.vfs, &error);
        prices_ = PartPrices::load(ctx.vfs, &error);
        paints_ = PaintTable::load(ctx.vfs, &error);
        std::vector<ScreenView> loaded;
        for (const u32 e : kEntries) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("tuned car dealer screen %u: %s", e, error.c_str());
                return;
            }
            loaded.push_back(std::move(*v));
        }
        if (!save_ || !db_ || !presets || !prices_) {
            TXRD2R_LOG_ERROR("tuned car dealer: %s", error.c_str());
            return;
        }
        screens_ = std::move(loaded);
        if (auto v = ScreenView::load(ctx.vfs, kSpecRowEntry, &error)) spec_row_ = std::move(*v);
        logo_.load(ctx.vfs);
        hud_.load(ctx.vfs);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        question_.load(ctx.vfs, Dialog::Kind::YesNo);
        stock_ = tuned_car_stock(*presets, *db_, save_->unlocked_courses());

        // §22.6: back from TEST RUN on the car's DEMONSTRATION MODEL, back from the car list on the trade-in
        const bool from_test = fe.previous_page == kTestRunPage, from_list = fe.previous_page == kPlayerCarPage;
        if (from_test || from_list) {
            layout_ = std::clamp(fe.tuned_layout, 0, kTunedCars - 1);
            colour_ = std::clamp(fe.tuned_colour, 0, colours() - 1);
            back_ = {State::Layout, State::Car, State::Colour};
            take_car();
        }
        if (from_test) {
            choice_ = kDemonstration;
            open(State::Choice);
        } else if (from_list && garage_count() > 0) {
            back_.insert(back_.end(), {State::Choice, State::Pay});
            pay_ = kTrade;
            trade_ = std::clamp(fe.picked_car, 0, garage_count() - 1);
            open(State::TradeCar);
        } else {
            open(State::Layout);
        }
    }

    bool settled() const override { return !bought_; }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Steady && !message_.busy() && !question_.busy() && !leaving_) handle(code);
        advance();
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) fill(*bank);
        const int text = state_ == State::NoMoney      ? static_cast<int>(kInsufficient)
                         : state_ == State::GarageFull ? static_cast<int>(kNoRoom)
                         : state_ == State::StillShort ? static_cast<int>(kTradeShort)
                                                       : -1;
        message_.frame(fe.text, 0, text);
        if (state_ == State::SwitchCar) question_.frame(fe.text, switch_answer_, static_cast<int>(kSwitchQuestion));
        else question_.frame(fe.text, plate_answer_, state_ == State::NumberPlate ? static_cast<int>(kPlateQuestion) : -1);
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
        if (state_ != State::Layout) {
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
        if (state_ == State::Layout) {
            screen(kBackdrop);
            screen(kLayouts);
            hud_.draw(r, fe.text);
        } else if (state_ >= State::Spec) {
            screen(kShowroom);
            screen(kSheetBack);
            hud_.draw(r, fe.text);
            if (state_ == State::Spec) screen(kSpecSheet);
            else screens_[kEquipment].draw(r, fe.text);
            screen(kTabs);
        } else {
            screen(kShowroom);
            view_.draw(ctx, 0, 0, 640, 448);
            // by the screens' depths (screen.md §2.2): the windows are in front of the price, the logo and the spec row
            if (state_ == State::Car || state_ == State::TradeCar) screen(kArrows);
            if (state_ == State::Colour) screen(kColours);
            if (state_ != State::ConfirmTrade || phase_ != Phase::Opening) screen(kPrice);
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
        }
        if (message_.shown()) message_.draw(r, fe.text);
        if (question_.shown()) question_.draw(r, fe.text);
        // the sheets have the plain bar, without a help line (0x300340); their tabs stand where the line would be
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, state_ >= State::Spec ? -1 : help_, fe.help_hints);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    int garage_count() const { return static_cast<int>(save_->garage().size()); }
    int colours() const
    {
        const CarSpec* c = db_->car(SaveState::record_car(stock_[static_cast<std::size_t>(layout_)]).car);
        return std::max(1, c ? static_cast<int>(c->dealer_colours.size()) : 1);
    }
    bool trading() const
    {
        return state_ == State::TradeCar || state_ == State::Method || state_ == State::ConfirmTrade || state_ == State::StillShort;
    }
    // The car on the stand: the dealer's, or while a trade-in is chosen the garage's.
    const std::vector<u8>& shown_record() const
    {
        if (state_ >= State::Spec) return trade_sheets_ ? trade_record_ : car_;
        return trading() ? trade_record_ : car_;
    }

    // 0x2FEDD0 entering state 1: the layout's car in the colour chosen, and its price
    void take_car()
    {
        car_ = stock_[static_cast<std::size_t>(layout_)];
        car_[0] = static_cast<u8>(colour_);
        car_[1] = static_cast<u8>(colour_ >> 8);
        price_ = car_price(*db_, *prices_, car_, PriceMode::Tuned, true);
        to_pay_ = static_cast<i32>(price_);
    }
    void take_trade_car()
    {
        trade_record_ = save_->garage_record(trade_);
        value_all_ = car_price(*db_, *prices_, trade_record_, PriceMode::TradeIn, true);
        value_car_ = car_price(*db_, *prices_, trade_record_, PriceMode::TradeIn, false);
    }
    i32 balance(int method) const { return static_cast<i32>(price_) - static_cast<i32>(method == kTradeAll ? value_all_ : value_car_); }

    // --- States (§22.2) ---
    void go(State s)
    {
        next_ = s;
        phase_ = Phase::Closing;
        frames_.deactivate();
        exit_ = nullptr;
        // the windows stay where they are when STATE CAR covers them (0x301230)
        if (s != State::Spec) {
            if (state_ == State::Choice) exit_ = &screens_[kChoice];
            if (state_ == State::Method) exit_ = &screens_[kMethod];
        }
        if (state_ == State::Pay) exit_ = &screens_[kPay];
        if (state_ == State::ConfirmTrade) exit_ = &screens_[kConfirm];
        if (state_ == State::Colour) exit_ = &screens_[kColours];
        if (state_ == State::Car || state_ == State::TradeCar) exit_ = &screens_[kArrows];
        if (exit_) exit_->play(kExitSlot, exit_animation(), false);
    }
    const Anim* exit_animation() const
    {
        switch (state_) {
        case State::Car:
        case State::TradeCar: return anim(593);
        case State::Colour: return anim(597);
        case State::Choice: return anim(83);
        case State::Pay: return anim(85);
        case State::Method: return anim(87);
        default: return anim(89);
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
    // Out of STATE CAR: to the window it was opened from, whatever sheets came between
    void leave_sheets()
    {
        while (!back_.empty() && back_.back() >= State::Spec) back_.pop_back();
        back();
    }
    void leave(int page)
    {
        leaving_ = true;
        fe_->tuned_layout = layout_;
        fe_->tuned_colour = colour_;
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
        price.set_visible(price.item_by_id(4), s == State::TradeCar);
        price.set_property(price.item_by_id(3), kPictureProperty, trading() ? 2.0f : 3.0f);
        switch (s) {
        case State::Layout:
            enter(kBackdrop, 77);
            screens_[kBackdrop].play(kLoopSlot, anim(78), true);
            window(kLayouts, 81, 18, layout_);
            break;
        case State::Car: enter(kArrows, 592); break;
        case State::Colour:
            enter(kColours, 596);
            frames_.attach(&screens_[kColours], 63);
            frames_.restart(colour_, anim(FrameCursor::kPulseAnim));
            break;
        case State::Choice: window(kChoice, 82, 14, choice_); break;
        case State::Pay: window(kPay, 84, 46, pay_); break;
        case State::TradeCar:
            take_trade_car();
            enter(kArrows, 592);
            price.play(kLoopSlot, anim(92), true);
            break;
        case State::Method: window(kMethod, 86, 64, method_); break;
        case State::ConfirmTrade: window(kConfirm, 88, 36, trade_answer_); break;
        case State::NoMoney:
        case State::GarageFull:
        case State::StillShort: message_.open(fe_->anims); break;
        case State::SwitchCar:
        case State::NumberPlate: question_.open(fe_->anims); break;
        case State::Spec:
            if (from == State::Choice || from == State::Method) {
                trade_sheets_ = from == State::Method;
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

    void advance()
    {
        frames_.advance();
        if (state_ == State::Layout) screens_[kBackdrop].advance(kLoopSlot);
        if (state_ == State::TradeCar) screens_[kPrice].advance(kLoopSlot);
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
    // 0x300250, as a state ends for good: the car changes hands before the question about the number plate
    void leave_state()
    {
        if (next_ != State::NumberPlate) return;
        const bool make_current = state_ == State::ConfirmTrade || switch_answer_ == 0;
        if (pay_ == kTrade) {
            if (method_ == kTradeCarOnly) strip_parts(*save_, trade_);
            leave_garage(*save_, *db_, trade_);
        }
        buy_record(*save_, *db_, car_, make_current);
        bought_ = true;
        TXRD2R_LOG_INFO("tuned car %d bought for %d CP", SaveState::record_car(car_).car, to_pay_);
    }
    // 0x290140, once the last question is answered. A trade-in worth more than the car pays the difference out.
    void pay()
    {
        if (!bought_) return;
        bought_ = false;
        if (to_pay_ >= 0) save_->spend_money(static_cast<u32>(to_pay_));
        else save_->add_money(static_cast<u32>(-to_pay_));
    }

    // --- Keys (§22.3) ---
    void handle(MenuCode code)
    {
        if (code == MenuCode::Confirm) {
            if (state_ >= State::Spec) return leave_with(kMenuSoundConfirm);
            if (state_ == State::Pay && pay_ == kTrade && garage_count() == 0) {
                play_menu_sound(kMenuSoundRefused); // ours: the game doesn't look whether there is a car to trade in
                return;
            }
            play_menu_sound(kMenuSoundConfirm);
            confirm();
            return;
        }
        if (code == MenuCode::Back) {
            if (state_ >= State::Spec) return leave_with(kMenuSoundBack);
            play_menu_sound(kMenuSoundBack);
            cancel();
            return;
        }
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        switch (state_) {
        case State::Layout: move(layout_, kTunedCars, across); break;
        case State::Car:
            if (across != 0) play_menu_sound(kMenuSoundRefused); // the only one of its layout
            break;
        case State::Colour:
            if (move(colour_, colours(), across)) take_car();
            break;
        case State::Choice: move(choice_, 3, across); break;
        case State::Pay: move(pay_, 3, down); break;
        case State::TradeCar:
            if (code == MenuCode::R1) {
                play_menu_sound(kMenuSoundConfirm);
                fe_->pick_for_page = kTunedCarDealerPage;
                fe_->picked_car = trade_;
                leave(kPlayerCarPage);
            } else if (across != 0) {
                const int n = garage_count(), to = (trade_ + across + n) % n;
                play_menu_sound(to == trade_ ? kMenuSoundRefused : kMenuSoundCursor);
                trade_ = to;
                take_trade_car();
            }
            break;
        case State::Method: move(method_, 3, down); break;
        case State::ConfirmTrade: move(trade_answer_, 2, down); break;
        case State::SwitchCar: answer(switch_answer_, down); break;
        case State::NumberPlate: answer(plate_answer_, down); break;
        case State::Spec:
            if (across > 0) {
                // 0x2FEB30: EQUIPMENT isn't there for a trade-in in another state than NORMAL
                const bool allowed = !trade_sheets_ || trade_record_[0xC4] == 0;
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
        case State::NoMoney:
        case State::GarageFull:
        case State::StillShort: break;
        }
    }
    void leave_with(MenuSound sound)
    {
        play_menu_sound(sound);
        leave_sheets();
    }
    bool move(int& cursor, int count, int step)
    {
        if (step == 0) return false;
        const CursorMove m = move_cursor((1u << count) - 1, cursor, step);
        play_menu_sound(m.kind == MoveKind::Stayed ? kMenuSoundRefused : kMenuSoundCursor);
        if (m.index == cursor) return false;
        cursor = m.index;
        frames_.set(cursor, anim(FrameCursor::kPulseAnim));
        return true;
    }
    static void answer(int& cursor, int step)
    {
        if (step == 0) return;
        play_menu_sound(kMenuSoundCursor);
        cursor = 1 - cursor;
    }

    void confirm() // 0x2FEDD0
    {
        switch (state_) {
        case State::Layout:
            colour_ = 0;
            take_car();
            forward(State::Car);
            break;
        case State::Car: forward(State::Colour); break;
        case State::Colour: forward(State::Choice); break;
        case State::Choice:
            if (choice_ == kBuy) {
                pay_ = kCash;
                forward(State::Pay);
            } else if (choice_ == kDemonstration) {
                leave(kTestRunPage);
            } else {
                forward(State::Spec);
            }
            break;
        case State::Pay:
            if (pay_ == kCash) {
                to_pay_ = static_cast<i32>(price_);
                switch_answer_ = 0;
                forward(save_->money() < price_                       ? State::NoMoney
                        : garage_count() >= SaveState::kGarageSlots ? State::GarageFull
                                                                      : State::SwitchCar);
            } else if (pay_ == kTrade) {
                trade_ = 0;
                forward(State::TradeCar);
            } else {
                back();
            }
            break;
        case State::TradeCar:
            method_ = kTradeAll;
            forward(State::Method);
            break;
        case State::Method:
            if (method_ == kTradeStateCar) {
                forward(State::Spec);
                break;
            }
            trade_answer_ = 0;
            forward(static_cast<i32>(save_->money()) < balance(method_) ? State::StillShort : State::ConfirmTrade);
            break;
        case State::ConfirmTrade:
            if (trade_answer_ != 0) {
                back();
                break;
            }
            to_pay_ = balance(method_);
            switch_answer_ = plate_answer_ = 0;
            // the car driven now has to be replaced, so there is nothing to ask
            forward(trade_ == save_->current_car() ? State::NumberPlate : State::SwitchCar);
            break;
        case State::SwitchCar:
            plate_answer_ = 0;
            forward(State::NumberPlate);
            break;
        case State::NumberPlate:
            pay();
            leave(plate_answer_ == 0 ? kNumberPlatePage : kShopPage);
            break;
        default: back(); break; // the messages
        }
    }
    void cancel() // 0x2FEC20
    {
        const auto to_answer = [&](int& cursor, int to) {
            cursor = to;
            frames_.set(to, anim(FrameCursor::kPulseAnim));
        };
        switch (state_) {
        case State::Pay: to_answer(pay_, kCancel); break;
        case State::ConfirmTrade: to_answer(trade_answer_, 1); break;
        case State::SwitchCar: switch_answer_ = 1; break;
        case State::NumberPlate: plate_answer_ = 1; break;
        default: back(); break;
        }
    }

    // --- What the screens show (§22.4) ---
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
        const bool in_use = trading() && trade_ == save_->current_car();
        price.set_visible(price.item_by_id(4), state_ == State::TradeCar);
        price.set_visible(price.item_by_id(0), in_use);
        amount(kPrice, 2, static_cast<i32>(trading() ? value_all_ : price_), 0);
        const bool steady = phase_ == Phase::Steady;
        switch (state_) {
        case State::Layout:
            if (steady) text(kLayouts, 15, kLayoutName + static_cast<u32>(layout_));
            help(kLayoutHelp, layout_);
            break;
        case State::Car:
            fill_car_selector(screens_[kArrows], 0, 1, dots_first_);
            help_ = static_cast<int>(kSelectCar);
            break;
        case State::Colour:
            fill_colours();
            help_ = static_cast<int>(kSelectColour);
            break;
        case State::Choice:
            text(kChoice, 11, kChoiceName + static_cast<u32>(choice_));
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
            fill_car_selector(screens_[kArrows], trade_, garage_count(), dots_first_);
            help_ = static_cast<int>(kSelectTradeCar);
            break;
        case State::Method: {
            text(kMethod, 0, kSelectMethod);
            text(kMethod, 1, kPriceLabel, kCpPalette);
            amount(kMethod, 2, static_cast<i32>(price_), kRedPalette);
            for (i32 i = 0; i < 3; ++i) text(kMethod, 3 + i, kMethodName + static_cast<u32>(i));
            amount(kMethod, 6, static_cast<i32>(value_all_), 0);
            amount(kMethod, 7, static_cast<i32>(value_car_), 0);
            amount(kMethod, 8, balance(kTradeAll), kRedPalette);
            amount(kMethod, 9, balance(kTradeCarOnly), kRedPalette);
            help(kMethodHelp, method_);
            break;
        }
        case State::ConfirmTrade: {
            ScreenView& v = screens_[kConfirm];
            std::vector<TextArg> args = car_name_args(bank, *db_, trade_record_);
            for (TextArg& a : car_name_args(bank, *db_, car_)) args.push_back(std::move(a));
            v.set_text(v.item_by_id(33), format_text(bank.string(kTradeQuestion), args));
            text(kConfirm, 34, kYes);
            text(kConfirm, 35, kNo);
            break;
        }
        case State::Spec:
        case State::Equipment:
            fill_state_car(screens_[kSpecSheet], screens_[kEquipment], screens_[kTabs], bank, *db_, paints_ ? &*paints_ : nullptr,
                           shown_record(), trade_sheets_ ? SpecSheetFor::TradeIn : SpecSheetFor::DealersCar,
                           state_ == State::Spec ? -1 : equipment_page_, fe_->metric());
            break;
        default: break;
        }
    }
    // 0x21E340: a swatch for each dealer colour, its halves the colour's two paints
    void fill_colours()
    {
        ScreenView& v = screens_[kColours];
        const CarSpec* c = db_->car(SaveState::record_car(car_).car);
        const auto swatches = v.children(v.item_by_id(64));
        for (std::size_t i = 0; i < swatches.size(); ++i) {
            const bool there = c && i < c->dealer_colours.size();
            v.set_visible(swatches[i], there);
            if (!there) continue;
            const auto halves = v.children(swatches[i]);
            for (std::size_t k = 0; k < 2 && k < halves.size(); ++k) {
                const PaintColour& p = c->dealer_colours[i][k];
                float rgb[3];
                paint_to_rgb(p.hue, p.saturation, p.value, rgb);
                u32 packed = 0;
                for (const float channel : rgb)
                    packed = packed << 8 | static_cast<u32>(std::clamp(channel, 0.0f, 1.0f) * 255.0f + 0.001f);
                v.set_property(halves[k], kColourProperty, static_cast<float>(packed));
            }
        }
        v.set_visible(v.item_by_id(62), false);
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
    CarView view_{"tuned-dealer-car"};
    State state_ = State::Layout, next_ = State::Layout;
    Phase phase_ = Phase::Opening;
    std::vector<State> back_;
    ScreenView* exit_ = nullptr;
    bool leaving_ = false;
    std::vector<std::vector<u8>> stock_; // the four cars, by drive layout
    std::vector<u8> car_ = empty_car_record(), trade_record_ = empty_car_record();
    int layout_ = 0, colour_ = 0, choice_ = 0, pay_ = 0;
    int trade_ = 0, method_ = 0;                                   // the garage car traded in, and how
    int trade_answer_ = 0, switch_answer_ = 0, plate_answer_ = 0; // 0 YES, 1 NO
    u32 price_ = 0, value_all_ = 0, value_car_ = 0;
    i32 to_pay_ = 0;
    bool bought_ = false;       // in the garage, not paid for yet
    bool trade_sheets_ = false; // STATE CAR shows the trade-in
    int equipment_page_ = 0, dots_first_ = 0;
    int help_ = -1;
};

} // namespace

std::unique_ptr<FrontEndPage> make_tuned_car_dealer_page() { return std::make_unique<TunedCarDealerPage>(); }

} // namespace txrd2r
