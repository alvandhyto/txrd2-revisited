// Page 20: NEW CAR DEALER (docs/specs/frontend.md §12): maker, car, payment, "Switch to this car?".
//
// Screens 110 (backdrop, 19,328), 108 (the circle, 19,327), 109 (title, 19,326), 10 (selector arrows, 19,590), 115
// (info and PRICE, 19,342) and 111 (the CASH / TRADE / CANCEL window, 19,338), plus the shared YES/NO window.
// The car turns in the circle, drawn by the software 3D path (docs/dev/RENDER3D.md); its camera, turning speed and
// lighting are PLACEHOLDERS until the game's viewer (frontend.md §12, car_model.md §8) is traced.
// Other PLACEHOLDERS, tracked in frontend.md §12 and dev/APP.md: the name, maker, model code and price are text; the original's selector widgets, animations and window frames aren't traced, so
// the layout of the names is ours; no body colour choice (colour 0), no TRADE, no licence plate.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/front_end.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

namespace {

constexpr u32 kBackdrop = 19328, kCircle = 19327, kTitle = 19326, kArrows = 19590, kInfo = 19342, kPayWindow = 19338;
constexpr i32 kPriceText = 2;                        // on 19,342
constexpr i32 kPayMessage = 44;                      // on 19,338
constexpr std::array<i32, 3> kPayAnswerText{0, 1, 2}; // in group 45 of 19,338
constexpr u32 kSelectColour = 3485;
// TRADE (frontend.md §12.1 step 4): 3497 TRADE ALL, 3498 TRADE CAR ONLY, 3499 STATE CAR, helps 3500-3502,
// 3503 "Select the car to trade in.", 3504 "Select the trade in method.", 3506 "You will not have enough money after".
constexpr u32 kTradeAll = 3497, kTradeHelpFirst = 3500, kSelectTradeCar = 3503, kSelectTradeMethod = 3504,
              kTradeShort = 3506;
constexpr u32 kSelectCar = 3484, kCash = 3486, kInsufficient = 3492, kGarageFull = 3493, kWillPurchase = 3494,
              kSwitchQuestion = 3495, kSelectMaker = 3507, kPayHelpFirst = 3489;

enum class Step { Maker, Car, Colour, Pay, TradeCar, TradeMethod, Switch };

// The car step's 3D view covers the whole screen; the camera is the game's (soft_raster showroom_camera).
constexpr float kCarX = 0, kCarY = 0, kCarW = 640, kCarH = 448;
// Car logos: screen 19,724's own TIM2 of 220 pictures of 176×48, picture n = the logo of car n; 219 is a generic
// "RIVAL CAR" (frontend.md §12.1). Not 19,723: that set has two more logos (Octavia RS, Fabia RS) at 185-186, so
// every car from 185 up would be off by two [C: user's screenshots 2026-12-20]. The TIM2 follows the screen data.
constexpr u32 kLogoEntry = 19724, kLogoCount = 220;              // FF FR MR RR 4WD (car_db.md §2)
// The spec row (frontend.md §12.5): screens 19,585-19,587 are the same block at three heights. Sprite 0 = drive
// layout picture (pictures 0/1 4WD, 2 FF, 3 FR, 4 MR, 5 RR), sprite 1 = NA / TURBO pill (6 / 7), text 2 maker, 4 model code (same box, other alignment),
// 3 name, 6/7 kg and cc, 8/9 PS and torque, 10/11 the two rpm, 12-17 the units (filled by draw_car_spec_row).
// frontend.md §12.6 [C by eye]: the maker step's strip (19,593: arrows, 8 tiles, frames, the name pill) and the big
// logo in the circle (19,592). Both draw maker pictures 0-19 (alphabetical by brand name); the maker string → picture
// table below is read off the pictures [I] (the game's own table is not traced). -1 = no picture.
constexpr u32 kMakerStrip = 19593, kMakerLogo = 19592;
constexpr int kMakerPicture[22] = {1, 5, 8, 9, 10, 11, 16, 17, 18, 0, 2, 6, 7, 12, 13, 14, 19, 15, -1, -1, -1, -1};
constexpr int kStripTiles = 7; // the 8th tile slot sits under the right arrow; 7 show in the screenshots
constexpr u32 kSpecScreen = 19586; // screen object 4: rows at y 352 / 368, as in the screenshots


class CarDealerPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        db_ = CarDatabase::load(ctx.vfs, &error);
        if (!db_) TXRD2R_LOG_ERROR("car database: %s", error.c_str());
        part_prices_ = PartPrices::load(ctx.vfs, &error);
        if (!part_prices_) TXRD2R_LOG_ERROR("parts' prices: %s", error.c_str());
        for (const u32 e : {kBackdrop, kCircle, kTitle, kArrows, kInfo, kPayWindow}) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("car dealer screen %u: %s", e, error.c_str());
                return;
            }
            screens_.push_back(std::move(*v));
        }
        yes_no_.load(ctx.vfs, Dialog::Kind::YesNo);
        hud_.load(ctx.vfs);
        if (auto v = ScreenView::load(ctx.vfs, kSpecScreen, &error)) spec_ = std::move(*v);
        if (auto v = ScreenView::load(ctx.vfs, kMakerStrip, &error)) strip_ = std::move(*v);
        if (auto v = ScreenView::load(ctx.vfs, kMakerLogo, &error)) big_logo_ = std::move(*v);
        if (const auto logos = ctx.vfs.load(kLogoEntry, &error)) {
            for (std::size_t o = 0; o + 4 <= logos->size(); o += 16)
                if (std::memcmp(logos->data() + o, "TIM2", 4) == 0) {
                    logo_offset_ = static_cast<long long>(o);
                    break;
                }
        }
        // frontend.md §12.1 step 1: the makers with a car in stock (0x28FFE0).
        if (db_ && save_)
            for (int id = 0; id < static_cast<int>(db_->size()); ++id)
                if (save_->in_stock(id) && db_->car(id)) {
                    const int m = db_->car(id)->maker;
                    if (std::find(makers_.begin(), makers_.end(), m) == makers_.end()) makers_.push_back(m);
                }
        std::sort(makers_.begin(), makers_.end());
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 6) return;
        // the viewer turns the car once per game frame (60 Hz), whatever the display's frame rate (it used to turn
        // per drawn frame: a slow draw slowed the turn too)
        view_.turn();
        const MenuCode code = reader_.next(ctx.pad);
        if (!yes_no_.busy()) handle(code);
        yes_no_.frame(fe.text, answer_, step_ == Step::Switch ? static_cast<int>(kSwitchQuestion) : -1);
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        ScreenView& info = screens_[4];
        ScreenView& pay = screens_[5];
        if (bank && car() >= 0)
            info.set_text(info.item_by_id(kPriceText), cp_text(*bank, price(), 0, 4)); // black digits, navy CP [C: screenshots]
        // The "R1 CAR LIST / PLAYER'S CAR" tab (group 4 of 19,342) isn't shown in the real game's car step.
        info.set_visible(info.item_by_id(4), step_ == Step::Maker);
        // Selector widget 19,590 (frontend.md §12.1): "No. n/ N" in its text box (item 45) and one dot per car of the
        // maker in group 48 (items 4-23; palette 1 = orange for the current car, 0 = blue — matches the screenshots); the second dot row (group 49) is not
        // used here.
        if (step_ != Step::Maker && car() >= 0) {
            ScreenView& sel = screens_[3];
            const int n = static_cast<int>(cars().size());
            char buf[32];
            std::snprintf(buf, sizeof buf, "No.%2d/%2d", car_cursor_ + 1, n);
            sel.set_text(sel.item_by_id(45), ascii_to_glyphs(buf));
            for (int i = 0; i < 20; ++i) {
                const std::size_t it = sel.item_by_id(4 + i);
                sel.set_visible(it, i < n);
                sel.set_property(it, 23, i == car_cursor_ ? 1.0f : 0.0f);
            }
            sel.set_visible(sel.item_by_id(49), false);
            // the small page arrows at the ends of the dot row (items 2, 3) don't show in the real game's car step
            sel.set_visible(sel.item_by_id(2), false);
            sel.set_visible(sel.item_by_id(3), false);
        }
        // the three answer bars (groups 45-47 of 19,338) belong to the questions, not to the trade-in car list
        for (const i32 g : {45, 46, 47}) pay.set_visible(pay.item_by_id(g), step_ != Step::TradeCar);
        // [C by eye, real-game screenshots 2026-12-13] every answer has a grey bar (groups 24-26,
        // pictures 0-2); the chosen one also gets the gold bar on top (groups 12-14); the answer text stays black.
        {
            const int cur = step_ == Step::TradeMethod ? method_cursor_ : pay_cursor_;
            for (int i = 0; i < 3; ++i) {
                pay.set_visible(pay.item_by_id(12 + i), i == cur);
                pay.set_visible(pay.item_by_id(24 + i), true); // under the gold one too: its light rim
            }
        }
        if (bank && step_ == Step::TradeCar && save_) {
            // PLACEHOLDER layout (ours): the pay window shows the garage car and what the dealer gives for it.
            const auto g = save_->garage_car(trade_cursor_);
            std::vector<u16> line = bank->string(kCarNameFirstString + static_cast<u32>(std::max(g.car, 0)));
            const auto v = ascii_to_glyphs("   " + format_cp(trade_value()));
            line.insert(line.end(), v.begin(), v.end());
            pay.set_text(pay.item_by_id(kPayMessage), line);
            for (int i = 0; i < 3; ++i) pay.set_text(pay.item_by_id(kPayAnswerText[static_cast<std::size_t>(i)]), {});
        }
        if (bank && step_ == Step::TradeMethod) {
            pay.set_text(pay.item_by_id(kPayMessage), bank->string(kSelectTradeMethod));
            for (int i = 0; i < 3; ++i)
                pay.set_text(pay.item_by_id(kPayAnswerText[static_cast<std::size_t>(i)]),
                             bank->string(kTradeAll + static_cast<u32>(i)));
        }
        if (bank && step_ == Step::Pay) {
            const CarSpec* c = db_->car(car());
            if (c) pay.set_text(pay.item_by_id(kPayMessage),
                         format_text(bank->string(kWillPurchase),
                                     {TextArg::str(bank->string(c->maker)),
                                      TextArg::str(bank->string(kCarNameFirstString + static_cast<u32>(car()))),
                                      TextArg::str(bank->string(kCarModelFirstString + static_cast<u32>(car())))}));
            for (int i = 0; i < 3; ++i)
                pay.set_text(pay.item_by_id(kPayAnswerText[static_cast<std::size_t>(i)]),
                             bank->string(kCash + static_cast<u32>(i)));
        }
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 6) return;
        Renderer2D& r = ctx.renderer;
        if (step_ == Step::Maker) {
            for (std::size_t i = 0; i < 3; ++i) screens_[i].draw(r, fe.text);
            if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr);
            hud_.draw(r, fe.text);
            draw_makers(r, fe);
        } else {
            // The car step is the showroom: backdrop, the car, arrows and the price panel; the circle and the
            // title belong to the maker step (real-game screenshots).
            screens_[0].draw(r, fe.text);
            draw_car(ctx);
            if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr);
            hud_.draw(r, fe.text);
            screens_[3].draw(r, fe.text);
            screens_[4].draw(r, fe.text);
        }
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        if (bank && fe.text) {
            if (step_ != Step::Maker && car() >= 0) {
                ctx_renderer_ = &r;
                draw_car_info(fe, *bank);
            }
        }
        if (step_ == Step::Pay || step_ == Step::TradeCar || step_ == Step::TradeMethod) screens_[5].draw(r, fe.text);
        if (yes_no_.shown()) yes_no_.draw(r, fe.text);
        int help = -1;
        if (step_ == Step::Maker) help = static_cast<int>(kSelectMaker);
        else if (step_ == Step::Car) help = static_cast<int>(kSelectCar);
        else if (step_ == Step::Colour) help = static_cast<int>(kSelectColour);
        else if (step_ == Step::Pay) help = notice_ >= 0 ? notice_ : static_cast<int>(kPayHelpFirst + static_cast<u32>(pay_cursor_));
        else if (step_ == Step::TradeCar) help = static_cast<int>(kSelectTradeCar);
        else if (step_ == Step::TradeMethod)
            help = notice_ >= 0 ? notice_ : static_cast<int>(kTradeHelpFirst + static_cast<u32>(method_cursor_));
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help, fe.help_hints);
    }

private:
    static int maker_picture(int maker) { return maker >= 0 && maker < 22 ? kMakerPicture[maker] : -1; }

    // The maker step (frontend.md §12.6): the big logo in the circle, the strip of up to 8 tiles with the current one
    // framed in gold, the name pill and the strip's arrows when there are more makers than tiles.
    void draw_makers(Renderer2D& r, FrontEnd& fe)
    {
        if (makers_.empty()) return;
        const int n = static_cast<int>(makers_.size());
        if (maker_cursor_ < strip_first_) strip_first_ = maker_cursor_;
        if (maker_cursor_ >= strip_first_ + kStripTiles) strip_first_ = maker_cursor_ - kStripTiles + 1;
        strip_first_ = std::clamp(strip_first_, 0, std::max(0, n - kStripTiles));
        const int current = makers_[static_cast<std::size_t>(maker_cursor_)];
        if (big_logo_) {
            const int pic = maker_picture(current);
            big_logo_->set_visible(big_logo_->item_by_id(1), false);
            big_logo_->set_visible(big_logo_->item_by_id(0), pic >= 0);
            if (pic >= 0) big_logo_->set_property(big_logo_->item_by_id(0), 0, static_cast<float>(pic));
            big_logo_->draw(r, fe.text);
        }
        if (strip_) {
            ScreenView& s = *strip_;
            for (int i = 0; i < kStripTiles; ++i) {
                const int m = strip_first_ + i;
                const int pic = m < n ? maker_picture(makers_[static_cast<std::size_t>(m)]) : -1;
                const std::size_t tile = s.item_by_id(11 + i), frame = s.item_by_id(19 + i);
                s.set_visible(tile, pic >= 0);
                s.set_visible(frame, m < n);
                if (pic >= 0) s.set_property(tile, 0, static_cast<float>(pic));
                // the frame picture's 8 palettes are its fade-in; 7 = fully in (light box, dark edge) [C by eye]
                s.set_property(frame, 23, 7.0f);
            }
            for (int i = kStripTiles; i < 8; ++i) {
                s.set_visible(s.item_by_id(11 + i), false);
                s.set_visible(s.item_by_id(19 + i), false);
            }
            // gold frame: item 4 moved onto the current tile (72 px apart); the other copies stay hidden [I]
            for (int i = 0; i < 7; ++i) s.set_visible(s.item_by_id(4 + i), i == 0);
            s.set_property(s.item_by_id(4), 2, -8.0f + 72.0f * static_cast<float>(maker_cursor_ - strip_first_));
            // both strip arrows show in the screenshots, also at the first maker
            s.set_visible(s.item_by_id(0), n > 1);
            s.set_visible(s.item_by_id(1), n > 1);
            if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr)
                s.set_text(s.item_by_id(27), bank->string(static_cast<u32>(current)));
            s.draw(r, fe.text);
        }
    }

    void draw_car(GameContext& ctx)
    {
        const int id = car();
        if (id < 0 || !db_) return;
        view_.show(ctx, *db_, id, colour_);
        view_.draw(ctx, kCarX, kCarY, kCarW, kCarH);
    }

    // PLACEHOLDER layout (ours, after the real game's screenshots): "No. n/ N", the car's name top right (the
    // game shows the maker's logo there), the spec row and the player's money. Positions and font slots are ours.
    void draw_car_info(FrontEnd& fe, const TextBank& bank)
    {
        const int id = car();
        const CarSpec* c = db_->car(id);
        if (!c) return; // an id the database doesn't have (a damaged or foreign save): show nothing rather than crash
        const auto list = cars();
        char buf[64];
        (void)list;
        if (step_ == Step::Colour) {
            std::snprintf(buf, sizeof buf, "COLOR %d/ %d", colour_ + 1,
                          std::max<int>(1, static_cast<int>(c->dealer_colours.size())));
            fe.text->draw(TextBox{40, 300, 260, 320, 1, 0x11, 1, 0}, ascii_to_glyphs(buf));
        }
        const Texture* logo = logo_offset_ >= 0
                                  ? ctx_renderer_->texture(PictureRef{kLogoEntry, static_cast<u32>(logo_offset_),
                                                                      static_cast<u32>(std::min<int>(id, kLogoCount - 1)), 0},
                                                           false)
                                  : nullptr;
        if (logo) ctx_renderer_->draw(*logo, 436, 92); // [placeholder position, after the screenshots]
        else
            fe.text->draw(TextBox{360, 62, 616, 86, 1, 0x14, 1, 0},
                          bank.string(kCarNameFirstString + static_cast<u32>(id)));
        if (spec_) draw_car_spec_row(*spec_, *c, id, bank, *ctx_renderer_, fe.text);
    }

    // The cars of the current maker in stock, by id (0x328360 AND the stock).
    std::vector<int> cars() const
    {
        std::vector<int> v;
        if (!db_ || !save_ || makers_.empty()) return v;
        for (int id = 0; id < static_cast<int>(db_->size()); ++id)
            if (save_->in_stock(id) && db_->car(id) && db_->car(id)->maker == makers_[static_cast<std::size_t>(maker_cursor_)]) v.push_back(id);
        return v;
    }
    int car() const
    {
        const auto v = cars();
        return car_cursor_ < static_cast<int>(v.size()) ? v[static_cast<std::size_t>(car_cursor_)] : -1;
    }
    u32 trade_value() const
    {
        if (!save_ || !db_ || !part_prices_) return 0;
        // the car browser shows the car with its parts, as TRADE ALL does
        return car_price(*db_, *part_prices_, save_->garage_record(trade_cursor_), PriceMode::TradeIn,
                         step_ == Step::TradeCar || method_cursor_ == 0);
    }
    u32 price() const
    {
        if (car() < 0) return 0;
        const CarSpec* spec = db_->car(car());
        return spec ? dealer_price(spec->price, save_ ? save_->day() : 1) : 0;
    }

    static int wrap(int v, int n) { return n <= 0 ? 0 : (v % n + n) % n; }

    void handle(MenuCode code)
    {
        const int step = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        switch (step_) {
        case Step::Maker:
            if (step && !makers_.empty()) {
                play_menu_sound(kMenuSoundCursor);
                maker_cursor_ = wrap(maker_cursor_ + step, static_cast<int>(makers_.size()));
            } else if (code == MenuCode::Confirm && !makers_.empty()) {
                play_menu_sound(kMenuSoundConfirm);
                car_cursor_ = 0;
                colour_ = 0;
                step_ = Step::Car;
            } else if (code == MenuCode::Back) {
                play_menu_sound(kMenuSoundBack);
                fe_->request_page(kShopPage, true);
            }
            break;
        case Step::Car:
            if (step) {
                play_menu_sound(kMenuSoundCursor);
                car_cursor_ = wrap(car_cursor_ + step, static_cast<int>(cars().size()));
                colour_ = 0; // each car is shown first in its first dealer colour
            } else if (code == MenuCode::Confirm && car() >= 0) {
                play_menu_sound(kMenuSoundConfirm);
                step_ = Step::Colour;
            } else if (code == MenuCode::Back) {
                play_menu_sound(kMenuSoundBack);
                step_ = Step::Maker;
            }
            break;
        case Step::Colour: {
            // frontend.md §12.1 step 3: the car's dealer colours (car_db.md §2b), browsed left and right.
            const CarSpec* spec = db_->car(car());
            const int n = std::max<int>(1, spec ? static_cast<int>(spec->dealer_colours.size()) : 1);
            if (step) {
                play_menu_sound(kMenuSoundCursor);
                colour_ = wrap(colour_ + step, n);
            } else if (code == MenuCode::Confirm) {
                play_menu_sound(kMenuSoundConfirm);
                pay_cursor_ = 0;
                notice_ = -1;
                step_ = Step::Pay;
            } else if (code == MenuCode::Back) {
                play_menu_sound(kMenuSoundBack);
                step_ = Step::Car;
            }
            break;
        }
        case Step::Pay:
            if (code == MenuCode::Up || code == MenuCode::Down) {
                play_menu_sound(kMenuSoundCursor);
                pay_cursor_ = wrap(pay_cursor_ + (code == MenuCode::Up ? -1 : 1), 3);
                notice_ = -1;
            } else if (code == MenuCode::Back || (code == MenuCode::Confirm && pay_cursor_ == 2)) {
                play_menu_sound(code == MenuCode::Back ? kMenuSoundBack : kMenuSoundConfirm);
                step_ = Step::Colour;
            } else if (code == MenuCode::Confirm && pay_cursor_ == 1) {
                // TRADE: only with a car in the garage.
                if (!save_ || save_->garage().empty()) {
                    play_menu_sound(kMenuSoundRefused);
                } else {
                    play_menu_sound(kMenuSoundConfirm);
                    trade_cursor_ = 0;
                    step_ = Step::TradeCar;
                }
            } else if (code == MenuCode::Confirm) {
                // frontend.md §12.1 step 4: CASH.
                if (!save_ || save_->money() < price()) {
                    play_menu_sound(kMenuSoundRefused);
                    notice_ = static_cast<int>(kInsufficient);
                } else if (save_->garage().size() >= static_cast<std::size_t>(SaveState::kGarageSlots)) {
                    play_menu_sound(kMenuSoundRefused);
                    notice_ = static_cast<int>(kGarageFull);
                } else {
                    play_menu_sound(kMenuSoundConfirm);
                    answer_ = 0;
                    step_ = Step::Switch;
                    yes_no_.open(fe_->anims);
                }
            }
            break;
        case Step::TradeCar: {
            const int n = static_cast<int>(save_->garage().size());
            if (step) {
                play_menu_sound(kMenuSoundCursor);
                trade_cursor_ = wrap(trade_cursor_ + step, n);
            } else if (code == MenuCode::Confirm) {
                play_menu_sound(kMenuSoundConfirm);
                method_cursor_ = 0;
                notice_ = -1;
                step_ = Step::TradeMethod;
            } else if (code == MenuCode::Back) {
                play_menu_sound(kMenuSoundBack);
                step_ = Step::Pay;
            }
            break;
        }
        case Step::TradeMethod:
            if (code == MenuCode::Up || code == MenuCode::Down) {
                play_menu_sound(kMenuSoundCursor);
                method_cursor_ = wrap(method_cursor_ + (code == MenuCode::Up ? -1 : 1), 3);
                notice_ = -1;
            } else if (code == MenuCode::Back) {
                play_menu_sound(kMenuSoundBack);
                step_ = Step::TradeCar;
            } else if (code == MenuCode::Confirm && method_cursor_ == 2) {
                play_menu_sound(kMenuSoundRefused); // PLACEHOLDER: STATE CAR (the car's info page) isn't done
            } else if (code == MenuCode::Confirm) {
                if (save_->money() + trade_value() < price()) {
                    play_menu_sound(kMenuSoundRefused);
                    notice_ = static_cast<int>(kTradeShort);
                } else {
                    play_menu_sound(kMenuSoundConfirm);
                    trading_ = true;
                    answer_ = 0;
                    step_ = Step::Switch;
                    yes_no_.open(fe_->anims);
                }
            }
            break;
        case Step::Switch:
            if (code == MenuCode::Up || code == MenuCode::Down) { // 0x2910B0: a vertical option, round the ends
                play_menu_sound(kMenuSoundCursor);
                answer_ = 1 - answer_;
            } else if (code == MenuCode::Confirm) {
                play_menu_sound(kMenuSoundConfirm);
                const int id = car();
                const u32 cost = price();
                // 0x28C180 / 0x290F90: pay, then the car goes into the garage. A trade-in first leaves the garage
                // and its value is paid in [I: the order].
                if (trading_) {
                    const u32 value = trade_value();
                    if (method_cursor_ == 1) strip_parts(*save_, trade_cursor_); // TRADE CAR ONLY keeps the parts
                    leave_garage(*save_, *db_, trade_cursor_);
                    save_->add_money(value);
                    TXRD2R_LOG_INFO("traded in garage car %d for %u CP", trade_cursor_, value);
                }
                trading_ = false;
                save_->spend_money(cost);
                // the record keeps the database's price, not what was paid (0x23A0D0)
                std::vector<u8> bought = new_car_record(*db_, id);
                bought[0] = static_cast<u8>(colour_);
                bought[1] = static_cast<u8>(colour_ >> 8);
                buy_record(*save_, *db_, std::move(bought), answer_ == 0);
                TXRD2R_LOG_INFO("bought car %d for %u CP (%u CP left)", id, cost, save_->money());
                yes_no_.close();
                // PLACEHOLDER [I]: after a purchase we go back to the shop.
                fe_->request_page(kShopPage, true);
            }
            break;
        }
    }

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::optional<CarDatabase> db_;
    std::optional<PartPrices> part_prices_;
    std::vector<ScreenView> screens_;
    Dialog yes_no_;
    MenuCodeReader reader_;
    Step step_ = Step::Maker;
    std::vector<int> makers_;
    std::optional<ScreenView> strip_, big_logo_;
    int strip_first_ = 0;
    int maker_cursor_ = 0, car_cursor_ = 0, pay_cursor_ = 0, answer_ = 0, notice_ = -1;
    CarView view_{"dealer-car"}; // the turning car (car_view.hpp)
    int colour_ = 0;
    int trade_cursor_ = 0, method_cursor_ = 0;
    bool trading_ = false;
    long long logo_offset_ = -1;
    HudHeader hud_;
    std::optional<ScreenView> spec_;
    Renderer2D* ctx_renderer_ = nullptr;
};

} // namespace

std::unique_ptr<FrontEndPage> make_car_dealer_page() { return std::make_unique<CarDealerPage>(); }

} // namespace txrd2r
