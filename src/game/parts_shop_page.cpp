// Page 24: the PARTS SHOP (docs/specs/frontend.md §24). What is bought and sold, and at what price, is game/parts_shop.hpp.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/car_model.hpp"
#include "formats/text.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "game/front_end.hpp"
#include "game/parts.hpp"
#include "game/parts_list.hpp"
#include "game/parts_motion.hpp"
#include "game/parts_page.hpp"
#include "game/parts_screens.hpp"
#include "game/parts_shop.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "save/system_data.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace txrd2r {

namespace {

using namespace parts_screens;

// §24.1 the page's screens
constexpr u32 kMenu = 19465, kMenuBackdrop = 19466, kBuyBackdrop = 19467, kBoltOnSheet = 19470, kTurboSheet = 19471,
              kTireSheet = 19475, kWearing = 19478, kMakerPill = 19479, kMakerList = 19480, kTitle = 19481,
              kPrice = 19483, kFittedTires = 19484, kValuePill = 19485, kFittedWheels = 19488,
              kRimBackdrop = 19489, kRimTiles = 19491, kStudioBackdrop = 19492, kWheelRows = 19493, kSteps_ = 19494,
              kList = 19495, kPlainBackdrop = 19496, kAeroLogo = 19498, kRimLogo = 19499, kSellMenu = 19500, kSellPrice = 19501,
              kHowMany = 19502, kSellAsk = 19503, kSellAxle = 19504, kSellAskLong = 19505, kSold = 19506, kKitWindow = 19403,
              kListBackdrop = 19404, kSpecRow = 19586, kListSpecRow = 19587;
constexpr int kEngineSign = 314, kTurboSign = 318;                        // the sign R1 HELP, when the cursor comes to the rows
constexpr int kListDown = 502, kListUp = 503, kTilesRight = 507, kTilesLeft = 508, kDressSlideDown = 326, kDressSlideUp = 325;
constexpr i32 kCountArrows = 32;

// §24.2 the menu and the sell menu
constexpr u32 kBuyWord = 955, kBuyHelp = 3398, kSellFittedHelp = 3451, kListHelp = 3453, kNoCarParts = 3483, kCantSell = 3470,
              kNothingFitted = 3471, kNothingOwned = 3472, kFittedWord = 3449, kTableWord = 3450, kNoHelp = 814;
constexpr i32 kMenuText = 8, kMenuFrames = 12, kSellTexts = 16, kSellFrames = 18;

// §24.3 the sheets: 19,475 has its own layout (row r: text 3r the kind, 3r + 1 front, 3r + 2 rear)
constexpr Sheet kSheets[kCategories] = {
    {19469, 6, 11, 38, 0, 6, 40, -1},     {kTurboSheet, 10, 19, 60, 0, 10, 64, -1}, {19472, 6, 11, -1, 0, 6, -1, -1},
    {19473, 10, 19, -1, 0, 10, -1, -1},   {19474, 4, 7, -1, 0, 4, -1, -1},          {kTireSheet, 12, 19, -1, 0, 12, -1, -1},
    {19476, 0, -1, -1, 0, 6, -1, -1},     {19477, 20, 29, -1, 2, 10, -1, -1}};
constexpr i32 kRowCursor[kCategories] = {36, 61, 36, 60, 24, 62, -1, 74};
constexpr int kRowCount[kCategories] = {3, 5, 3, 5, 2, 4, 0, 10};
constexpr int kEngine = 0, kTurbo = 1, kDressTextRow = 14;
constexpr u32 kEngineHelp = 3400, kBoltOnHelp = 3401, kBoltOnWord = 3418, kTakeOffWord = 3434,
              kTireKinds = 2431, kFrontWord = 1002, kRearWord = 1003, kNone = 880;
constexpr i32 kTakeOffRow = 59, kFrontHead = 56, kRearHead = 57;
constexpr u32 kHeadPalette = 3; // orange
constexpr u32 kFitTurboAsk = 3426, kTakeTurboAsk = 3427, kTurboFitted = 3428, kTurboTaken = 3429;
constexpr int kFirstTire = 25, kTurboKit = 5, kFullAero = 35, kWinker = 38;

// §24.4 makers and lists
constexpr int kMakers = 5;
constexpr u32 kEngineMakers = 2469, kTurboMakers = 2474, kCompany = 3482, kRimMakerNames = 2335, kPriceWord = 957;
constexpr i32 kMakerTexts = 45, kMakerCursor = 51, kMakerEquip = 0, kMakerTags = 50, kListPanel = 6;
constexpr u32 kMakerHelp = 3423, kLevelHelp = 3424, kDesignPick = 3440, kCaliperHelp = 3441, kPaintHelp = 3479,
              kColourHelp = 3480, kLightHelp = 3481, kRimMakerHelp = 3466, kRimHelp = 3467, kRimSizeHelp = 3468,
              kRimAxleHelp = 3469, kTireAxleHelp = 1016;
constexpr u32 kAxleWords[3] = {1004, 1002, 1003}; // FRONT & REAR, FRONT, REAR
constexpr u32 kNormalWord = 913, kSizeWord = 2403, kUpWord = 2404, kInch = 2405;
constexpr i32 kChangeView = 8;

// §24.5 the windows' words
constexpr u32 kNoMoney = 1011, kPurchaseAsk = 1012, kPurchased = 1013, kEquipAsk = 1014, kEquipped = 1015, kNewLine = 1025,
              kSpace = 814, kBothAsk = 3446, kSameAsk = 3461, kLowerAsk = 3462, kTooMany = 3464, kKitAsk = 3476, kAboveAsk = 3478;
// §24.5 the selling ones
constexpr u32 kSellWords = 3454, kSettingsSell = 3455, kRomSell = 3457, kWasSold = 3459, kPurchasePrice = 3473, kRimAxleAsk = 3474,
              kTireAxleAsk = 3475, kKitSell = 3477, kOfCount = 809, kYes = 711, kNo = 712, kAxleNames = 795;

class PartsShopPage final : public PartsPage {
public:
    PartsShopPage() : PartsPage(kScreens) {}

    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        loaded_ = load_screens(ctx.vfs, {kValuePill, kTitle, kMakerPill, kPrice, kWearing, kFittedTires, kStudioBackdrop, kPlainBackdrop,
                                         kListBackdrop, kSpecRow, kListSpecRow});
        list_.load(ctx.vfs, fe.anims);
        loaded_ = loaded_ && help_.load(ctx.vfs, &error) && fe.anims;
        paints_ = PaintTable::load(ctx.vfs, &error);
        db_ = CarDatabase::load(ctx.vfs, &error);
        prices_ = PartPrices::load(ctx.vfs, &error);
        hud_.load(ctx.vfs);
        yes_no_.load(ctx.vfs, Dialog::Kind::YesNo);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        loaded_ = loaded_ && paints_ && db_ && prices_ && save_;
        if (!loaded_) return;
        view(kHeader).set_property(view(kHeader).item_by_id(kHeaderTitle), 0, 2.0f);
        arrive(Screen::Menu);
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (!loaded_) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (closing_) {
            closing_ = window_ == Window::Ask ? yes_no_.close() : message_.close();
            if (!closing_) finish_window();
        } else if (help_.shown()) {
            help_.handle(code);
            help_.advance();
            if (!help_.shown()) go(Screen::Rows);
        } else if (!leaving_ && !moving() && !yes_no_.busy() && !message_.busy()) {
            if (window_ != Window::None) handle_window(code);
            else handle(code);
        }
        list_.advance();
        slide_.advance();
        advance_screens(list_.moving());
        if (shows_car()) car_.turn();
        // a screen on its way out keeps what it shows
        if (fe.text && fe.text->bank() && !after_) fill(*fe.text->bank());
        if (fe.text && fe.text->bank() && after_ && !out_) list_.fill(*fe.text->bank(), &*paints_, *save_);
        if (fe.text && fe.text->bank()) help_.fill(*fe.text->bank());
        yes_no_.frame(fe.text, answer_, words_);
        message_.frame(fe.text, 0, words_);
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel | (screen_ == Screen::Menu ? HelpBar::kHintShortcut : 0u);
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        if (!loaded_ || !bank) return;
        Renderer2D& r = ctx.renderer;
        const auto show = [&](u32 entry) { view(entry).draw(r, quiet(entry) ? nullptr : fe.text); };
        const auto header = [&] {
            hud_.set(*save_, bank);
            hud_.draw(r, fe.text);
        };
        bool spec = true;
        std::vector<u8> rec = record(), with = preview_;
        switch (screen_) {
        case Screen::Menu:
        case Screen::SellMenu:
            show(kMenuBackdrop);
            header();
            show(kMenu);
            if (screen_ == Screen::SellMenu) show(kSellMenu);
            break;
        case Screen::SellFitted:
        case Screen::SellTable:
        case Screen::HowMany:
        case Screen::SellAxle:
            show(kMenuBackdrop);
            header();
            list_.draw(r, fe.text);
            show(kSellPrice);
            if (screen_ == Screen::HowMany && window_ == Window::None) show(kHowMany);
            if (screen_ == Screen::SellAxle && window_ == Window::None) show(kSellAxle);
            spec = selling_fitted_;
            break;
        case Screen::Categories:
        case Screen::Rows:
            show(kBuyBackdrop);
            header();
            show(sheet().entry);
            show(kHeader);
            break;
        case Screen::Makers:
            show(kListBackdrop);
            header();
            for (const u32 e : {kPartPicture, kWearing, kMakerList, kTitle}) show(e);
            break;
        case Screen::Parts:
        case Screen::Step:
        case Screen::Look:
            show(screen_ == Screen::Look ? kPlainBackdrop : kListBackdrop);
            header();
            draw_picture(ctx, fe);
            if (screen_ == Screen::Look && category() == kFullAero) show(kAeroLogo);
            if (by_maker()) {
                show(kWearing);
                show(kMakerPill);
            }
            if (category_ == kTireSection) show(kFittedTires);
            if (screen_ != Screen::Look) show(list_entry());
            if (screen_ != Screen::Step || category() != kBrakeCategory) show(kPrice); // the caliper's colours have none [C]
            show(kTitle);
            spec = category_ != kTireSection;
            break;
        case Screen::Position:
        case Screen::RimMakers:
        case Screen::Rims:
        case Screen::RimSize: {
            const bool tire = category_ == kTireSection;
            show(tire ? kListBackdrop : screen_ == Screen::RimMakers ? kRimBackdrop : kStudioBackdrop);
            header();
            if (tire) show(kPartPicture);
            else if (screen_ == Screen::RimMakers) show(kRimLogo);
            else draw_car(ctx, false);
            show(tire ? kFittedTires : kFittedWheels);
            if (tire) show(kValuePill);
            show(list_entry());
            if (screen_ != Screen::RimMakers) show(kPrice);
            show(kTitle);
            spec = false;
            break;
        }
        }
        const int car = current().car;
        if (spec && db_->car(car)) draw_car_spec_row(view(selling_list() ? kListSpecRow : kSpecRow), *db_->car(car), car, *bank, r, fe.text, rec, with);
        for (const u32 e : {kSellAsk, kSellAskLong, kSold, kKitWindow})
            if (window_ == Window::Screen && window_entry_ == e) show(e);
        help_.draw(r, fe.text);
        if (yes_no_.shown()) yes_no_.draw(r, fe.text);
        if (message_.shown()) message_.draw(r, fe.text);
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help(), fe.help_hints);
    }

private:
    // §24.6
    static constexpr ScreenAnims kScreens[] = {
        {kMenu, 305, 307, -1, 306},       {kMenuBackdrop, 308, -1, 309, -1}, {kBuyBackdrop, 310, -1, 311, -1}, {kHeader, 312, -1, -1, -1},
        {19469, 313, -1, -1, -1},         {kBoltOnSheet, 315, -1, -1, -1},   {kTurboSheet, 317, -1, -1, -1},   {19472, 319, -1, -1, -1},
        {19473, 320, -1, -1, -1},         {19474, 321, -1, -1, -1},          {kTireSheet, 322, -1, -1, -1},    {19476, 323, -1, -1, -1},
        {19477, 324, -1, -1, -1, kDressArrows}, {kAeroLogo, 328, -1, -1, -1}, {kMakerList, 330, -1, -1, 331},  {kPartPicture, 492, -1, -1, -1},
        {kList, 500, -1, -1, 501, kPartItems.arrows}, {kRimTiles, 505, -1, -1, 506, kTileArrows}, {kWheelRows, 509, -1, -1, 510},
        {kSteps_, 511, -1, -1, 512},      {kSellMenu, 334, -1, -1, 335},     {kSellPrice, 336, -1, -1, -1},    {kHowMany, 337, -1, -1, 338, kCountArrows},
        {kSellAsk, 339, -1, -1, 340},     {kSellAxle, 341, -1, -1, 342},     {kSellAskLong, 343, -1, -1, 344}, {kSold, 345, -1, -1, -1},
        {kKitWindow, 188, -1, -1, 189},   {kRimLogo, 332, -1, -1, -1},       {kRimBackdrop, 359, -1, -1, -1},  {kFittedWheels, 504, -1, -1, -1},
    };
    enum class Screen {
        Menu, SellMenu, SellFitted, SellTable, HowMany, SellAxle,
        Categories, Rows, Makers, Parts, Look, Step, Position, RimMakers, Rims, RimSize
    };
    // Message and Ask are the front end's own two windows; Screen one of the page's (window_entry_), with or without answers.
    enum class Window { None, Message, Ask, Screen };
    struct ListCursor {
        int at = 0, row = 0; // of all, and on the screen
        // False when there is nothing that way.
        bool move(int step, int count, int shown)
        {
            if (at + step < 0 || at + step >= count) return false;
            at += step;
            row = std::clamp(row + step, 0, std::min(shown, count) - 1);
            return true;
        }
        int top() const { return at - row; }
    };

    // ---- small helpers ----
    const TextBank* bank() const { return fe_ && fe_->text ? fe_->text->bank() : nullptr; }
    std::vector<u16> text(u32 id) const { return bank() ? bank()->string(id) : std::vector<u16>{}; }
    std::vector<u16> number_text(u32 id, int n) const { return format_text(text(id), {TextArg::num(n)}); }
    // §24.6: a screen's texts are written once it is open; some also lose them as soon as they leave
    bool quiet(u32 entry)
    {
        const ScreenView& v = view(entry);
        if (entry == kHeader || (entry == kMenu && from_ == Screen::SellMenu)) return false;
        if (leaving(entry)) return entry != kMenu && entry != kMakerList && entry != kList && entry != kSteps_;
        return v.playing(kIn) || (outside_ && !opening_.empty());
    }
    void put_price(u32 entry, i32 item, u32 thousands) { put(entry, item, cp_text(*bank(), thousands, kValuePalette, kLabelPalette)); }

    SaveState::GarageCar current() const { return save_->current_car() >= 0 ? save_->garage_car(save_->current_car()) : SaveState::GarageCar{}; }
    std::vector<u8> record() const { return save_->current_car() >= 0 ? save_->garage_record(save_->current_car()) : std::vector<u8>{}; }
    const CarSpec* car_spec() const { return db_->car(current().car); }
    bool factory_turbo() const { return car_spec() && car_spec()->aspiration != 0; }
    bool turbo_car() const
    {
        const std::vector<u8> rec = record();
        return factory_turbo() || (rec.size() > kBoltOnTurboByte && rec[kBoltOnTurboByte] != 0);
    }
    bool takes(int category) const { return car_spec() && car_takes_part(car_spec()->dress_up_parts, category); }

    const Sheet& sheet() const
    {
        static constexpr Sheet kBoltOn{kBoltOnSheet, 9, 9, -1, 0, 2, -1, -1};
        return category_ == kTurbo && !turbo_car() ? kBoltOn : kSheets[category_];
    }
    bool two_axles() const { return category_ == kTireSection || category_ == kWheelSection; }
    bool selling_list() const { return screen_ == Screen::SellFitted || screen_ == Screen::SellTable || screen_ == Screen::HowMany || screen_ == Screen::SellAxle; }
    bool by_maker() const { return sold_by_maker(category_, row_); }
    // the row of parts.hpp that the chosen row stands for: a tyre row is a kind, not an axle
    int slot_row() const { return two_axles() ? 0 : row_; }
    // the category of the chosen part, or of the row's parts
    int category() const
    {
        if (part_ >= 0) return decode_part(part_).category;
        if (category_ == kTireSection) return kFirstTire + row_;
        const std::vector<int> cats = slot_categories(category_, slot_row());
        return cats.empty() ? -1 : cats.front();
    }
    std::vector<Step> steps() const
    {
        const CarSpec* c = car_spec();
        return steps_for(category(), c && (c->brake_disc[0] != 0 || c->brake_disc[1] != 0));
    }
    Step step() const
    {
        const std::vector<Step> all = steps();
        return all.empty() ? kMufflerStep : all[std::min(answers_.size(), all.size() - 1)];
    }
    std::vector<int> for_sale(int maker) const
    {
        std::vector<int> ids = parts_for_sale(*save_, record(), category_, slot_row(), maker);
        if (category_ == kTireSection) std::erase_if(ids, [&](int id) { return decode_part(id).category != kFirstTire + row_; });
        return ids;
    }
    u32 price() const { return static_cast<u32>(std::max(prices_->of(part_), 0)); }
    std::vector<u16> part_words() const // the name, and the value of a part that has one
    {
        return txrd2r::part_words(*bank(), &*paints_, part_);
    }

    // ---- going from screen to screen ----
    // §24.6: the screen that leaves when we go from here to there; 0: none, or the shared list
    u32 leaves_to(Screen to) const
    {
        switch (screen_) {
        case Screen::Menu: return kMenu;
        case Screen::SellMenu: return kSellMenu;
        case Screen::Makers: return to == Screen::Rows ? 0 : kMakerList;
        case Screen::Parts: return to == Screen::Makers ? kList : 0;
        case Screen::RimMakers: return to == Screen::Rims ? kList : 0;
        case Screen::Rims: return kRimTiles;
        case Screen::RimSize: return to == Screen::Rims ? kWheelRows : 0;
        case Screen::Step: return to == Screen::Step ? list_entry() : 0;
        default: return 0;
        }
    }
    void go(Screen to)
    {
        slide_.stop();
        if ((screen_ == Screen::SellFitted || screen_ == Screen::SellTable) && to == Screen::SellMenu && list_.size() > 0) {
            list_.close();
            out_ = nullptr;
            after_ = [this, to] { arrive(to); };
            return;
        }
        close(leaves_to(to), [this, to] { arrive(to); });
    }
    void arrive(Screen to)
    {
        const Screen from = from_ = screen_;
        outside_ = from == Screen::Menu || from == Screen::SellMenu || from == Screen::Categories || from == Screen::Rows;
        screen_ = to;
        cursor_frames_.deactivate();
        const auto frames = [&](u32 entry, i32 group, int at) { pulse(cursor_frames_, entry, group, at); };
        switch (to) {
        case Screen::Menu:
            open(kMenu);
            if (from == Screen::SellMenu) view(kMenu).stop(kIn2);
            else open(kMenuBackdrop);
            frames(kMenu, kMenuFrames, menu_);
            break;
        case Screen::SellMenu:
            open(kSellMenu);
            frames(kSellMenu, kSellFrames, sell_menu_);
            break;
        case Screen::SellFitted:
        case Screen::SellTable:
            if (from != Screen::SellMenu) break;
            open(kSellPrice);
            list_.open();
            break;
        case Screen::HowMany: open(kHowMany); break;
        case Screen::SellAxle:
            open(kSellAxle);
            frames(kSellAxle, 59, pick_.at);
            break;
        case Screen::Categories:
            if (from == Screen::Categories) { // the turbo came or went: its other sheet is there at once
                view(sheet().entry).finish(anim(anims_of(sheet().entry)->in));
            } else if (from != Screen::Rows) {
                for (const u32 e : {kBuyBackdrop, kHeader, sheet().entry}) open(e);
            }
            pulse(header_frames_, kHeader, kHeaderFrames, category_);
            top_ = 0;
            part_ = -1;
            break;
        case Screen::Rows:
            if (category_ == kEngine || category_ == kTurbo) view(sheet().entry).play(kIn2, anim(category_ == kEngine ? kEngineSign : kTurboSign), false);
            part_ = -1;
            frames(sheet().entry, kRowCursor[category_], row_ - top_);
            break;
        case Screen::Makers:
            if (from == Screen::Rows) open(kPartPicture);
            open(kMakerList);
            part_ = -1;
            frames(kMakerList, kMakerCursor, maker_);
            break;
        case Screen::Parts:
            if (from == Screen::Rows) open(kPartPicture);
            open(kList);
            frames(kList, kPartItems.cursor, pick_.row);
            break;
        case Screen::Look:
            if (category() == kFullAero) open(kAeroLogo);
            break;
        case Screen::Step:
        case Screen::Position:
        case Screen::RimMakers:
        case Screen::Rims:
        case Screen::RimSize:
            open(list_entry());
            if (to == Screen::RimMakers) {
                open(kRimBackdrop);
                open(kFittedWheels);
                if (from == Screen::Categories) open(kRimLogo);
                part_ = -1;
            }
            if (to == Screen::Position) frames(list_entry(), category_ == kWheelSection ? kWheelRowItems.cursor : kPartItems.cursor, pick_.row);
            else if (to == Screen::Rims) frames(kRimTiles, kTileCursor, pick_.row);
            else frames(list_entry(), to == Screen::RimSize ? kWheelRowItems.cursor : list_entry() == kSteps_ ? kStepItems.cursor : kPartItems.cursor, pick_.row);
            break;
        }
    }
    // the list screen of where we are
    u32 list_entry() const
    {
        if (screen_ == Screen::Rims) return kRimTiles;
        if (screen_ == Screen::RimSize || (screen_ == Screen::Position && category_ == kWheelSection)) return kWheelRows;
        return screen_ == Screen::Step && category() == kGtWing ? kSteps_ : kList;
    }

    void refuse() { play_menu_sound(kMenuSoundRefused); }
    // Moves a list's cursor by the code; true when it was a move.
    bool move(ListCursor& c, MenuCode code, int count, int shown, bool sideways = false)
    {
        const int step = code == (sideways ? MenuCode::Left : MenuCode::Up) ? -1 : code == (sideways ? MenuCode::Right : MenuCode::Down) ? 1 : 0;
        if (step == 0) return false;
        const int top = c.top();
        if (c.move(step, count, shown)) {
            play_menu_sound(kMenuSoundCursor);
            if (c.top() != top) slide(step);
            cursor_frames_.set(c.row, anim(static_cast<int>(FrameCursor::kPulseAnim)));
        } else {
            refuse();
        }
        return true;
    }

    void slide(int step)
    {
        const u32 entry = screen_ == Screen::Rows ? sheet().entry : list_entry();
        const bool down = step > 0;
        const int n = entry == kList ? (down ? kListDown : kListUp) : entry == kRimTiles ? (down ? kTilesRight : kTilesLeft) : down ? kDressSlideDown : kDressSlideUp;
        slide_.start(view(entry), anim(n), step);
        blink_arrows(entry);
    }

    void handle(MenuCode code)
    {
        if (slide_.active() && (code == MenuCode::Back || code == MenuCode::Confirm)) {
            slide_.stop();
            fill(*bank());
        }
        if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            back();
            return;
        }
        const bool confirm = code == MenuCode::Confirm;
        switch (screen_) {
        case Screen::Menu: {
            ListCursor c{menu_, menu_};
            if (move(c, code, 2, 2, true)) menu_ = c.at;
            else if (confirm) choose_menu();
            break;
        }
        case Screen::SellMenu: {
            ListCursor c{sell_menu_, sell_menu_};
            if (move(c, code, 2, 2)) sell_menu_ = c.at;
            else if (confirm) choose_sell_menu();
            break;
        }
        case Screen::SellFitted:
        case Screen::SellTable:
            if (!list_.handle(code) && confirm) choose_sold_part();
            break;
        case Screen::HowMany: {
            const int step = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
            if (step != 0) {
                const int to = std::clamp(count_ + step, 1, save_->part_count(part_));
                play_menu_sound(to == count_ ? kMenuSoundRefused : kMenuSoundCursor);
                count_ = to;
            } else if (confirm) {
                play_menu_sound(kMenuSoundConfirm);
                ask_sell(text(kSellWords));
            }
            break;
        }
        case Screen::SellAxle:
            if (!move(pick_, code, 3, 3) && confirm) {
                play_menu_sound(kMenuSoundConfirm);
                axle_ = pick_.at;
                count_ = axle_ == 0 ? 2 : 1;
                ask_sell(text(kSellWords));
            }
            break;
        case Screen::Categories: {
            ListCursor c{category_, category_};
            const int step = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
            if (step != 0) {
                if (c.move(step, kCategories, kCategories)) {
                    play_menu_sound(kMenuSoundCursor);
                    category_ = c.at;
                    header_frames_.set(category_, anim(static_cast<int>(FrameCursor::kPulseAnim)));
                    open(sheet().entry, false);
                } else {
                    refuse();
                }
            } else if (confirm && !view(sheet().entry).playing(kIn)) { // [C: 0x2A8A80]
                choose_category();
            }
            break;
        }
        case Screen::Rows: {
            ListCursor c{row_, row_ - top_};
            const int shown = category_ == kDressUp ? kDressRows : kRowCount[category_];
            if (move(c, code, kRowCount[category_], shown)) {
                row_ = c.at;
                top_ = c.top();
            } else if (confirm) {
                choose_row();
            } else if (code == MenuCode::R1 && (category_ == kEngine || category_ == kTurbo)) {
                play_menu_sound(kMenuSoundConfirm);
                cursor_frames_.deactivate();
                help_.open(category_ == kEngine ? PartsHelp::Topic::Engine : PartsHelp::Topic::Turbo, *fe_->anims);
            }
            break;
        }
        case Screen::Makers: {
            ListCursor c{maker_, maker_};
            if (move(c, code, kMakers, kMakers)) maker_ = c.at;
            else if (confirm) open_parts(maker_);
            break;
        }
        case Screen::Parts:
            if (!move(pick_, code, static_cast<int>(ids_.size()), kPickRows) && confirm) check_part();
            else if (!ids_.empty()) part_ = ids_[static_cast<std::size_t>(pick_.at)];
            break;
        case Screen::Look:
            if (confirm) check_part();
            break;
        case Screen::Step:
            if (move(pick_, code, step().rows, kPickRows) || !confirm) break;
            play_menu_sound(kMenuSoundConfirm);
            answers_.push_back(pick_.at);
            if (answers_.size() < steps().size()) {
                pick_ = {};
                go(Screen::Step);
            } else {
                fit();
            }
            break;
        case Screen::Position:
            if (!move(pick_, code, 3, 3) && confirm) choose_position();
            break;
        case Screen::RimMakers: {
            if (move(pick_, code, static_cast<int>(std::size(kRimMakers)), kPickRows)) {
                break;
            }
            if (!confirm) break;
            ids_ = rims_for_sale(*save_, *paints_, kRimMakers[pick_.at]);
            if (ids_.empty()) {
                refuse();
                break;
            }
            play_menu_sound(kMenuSoundConfirm);
            rim_maker_ = pick_;
            pick_ = {};
            part_ = ids_.front();
            view_wheels(0);
            go(Screen::Rims);
            break;
        }
        case Screen::Rims:
            if (code == MenuCode::R1) {
                view_wheels((wheel_view_ + 1) % 3);
            } else if (move(pick_, code, static_cast<int>(ids_.size()), kTilesShown, true)) {
                part_ = ids_[static_cast<std::size_t>(pick_.at)];
            } else if (confirm) {
                play_menu_sound(kMenuSoundConfirm);
                rim_ = pick_;
                pick_ = {};
                go(Screen::RimSize);
            }
            break;
        case Screen::RimSize:
            if (code == MenuCode::R1) {
                view_wheels((wheel_view_ + 1) % 3);
            } else if (!move(pick_, code, 3, 3) && confirm) {
                size_ = pick_.at;
                check_part();
            }
            break;
        }
    }

    void back()
    {
        switch (screen_) {
        case Screen::Menu:
            fe_->request_page(kShopPage, true);
            leaving_ = true;
            break;
        case Screen::SellMenu: go(Screen::Menu); break;
        case Screen::SellFitted: case Screen::SellTable: go(Screen::SellMenu); break;
        case Screen::HowMany: close(kHowMany, [this] { go(Screen::SellTable); }); break;
        case Screen::SellAxle: close(kSellAxle, [this] { go(Screen::SellFitted); }); break;
        case Screen::Categories: go(Screen::Menu); break;
        case Screen::Rows: go(Screen::Categories); break;
        case Screen::Makers: case Screen::Look: go(Screen::Rows); break;
        case Screen::Parts: go(by_maker() ? Screen::Makers : Screen::Rows); break;
        case Screen::Step:
        case Screen::Position:
            if (!answers_.empty()) {
                pick_ = {};
                pick_.at = pick_.row = answers_.back();
                answers_.pop_back();
                go(Screen::Step);
            } else {
                leave_fitting();
                ask_equip();
            }
            break;
        case Screen::RimMakers: go(Screen::Categories); break;
        case Screen::Rims:
            pick_ = rim_maker_;
            go(Screen::RimMakers);
            break;
        case Screen::RimSize:
            pick_ = rim_;
            go(Screen::Rims);
            break;
        }
    }
    // back from the fitting questions to the screen the part was bought on
    void leave_fitting()
    {
        const int part = part_;
        if (category_ == kWheelSection) {
            pick_.at = pick_.row = size_;
            go(Screen::RimSize);
        } else if (single_part(category())) {
            go(Screen::Look);
        } else {
            pick_ = bought_at_;
            go(Screen::Parts);
        }
        part_ = part;
    }

    // ---- the menus ----
    void choose_menu()
    {
        if (menu_ == 0 && !shop_takes_car(record())) return show_message(text(kNoCarParts), kMenuSoundRefused);
        play_menu_sound(kMenuSoundConfirm);
        go(menu_ == 0 ? Screen::Categories : Screen::SellMenu);
    }
    void choose_sell_menu()
    {
        selling_fitted_ = sell_menu_ == 0;
        if (selling_fitted_) {
            if (!shop_takes_car(record())) return show_message(text(kCantSell), kMenuSoundRefused);
            const std::vector<int> fitted = parts_on_car();
            if (fitted.empty()) return show_message(text(kNothingFitted), kMenuSoundRefused);
            list_.build_on_car(fitted);
        } else {
            list_.build(*save_, fitted_parts(record()));
            if (list_.size() == 0) return show_message(text(kNothingOwned), kMenuSoundRefused);
        }
        play_menu_sound(kMenuSoundConfirm);
        go(selling_fitted_ ? Screen::SellFitted : Screen::SellTable);
    }
    // what the car wears, each part once, in id order
    std::vector<int> parts_on_car() const
    {
        std::vector<int> ids = fitted_parts(record());
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
        return ids;
    }
    void choose_category()
    {
        if (category_ == kTurbo && !turbo_car()) {
            play_menu_sound(kMenuSoundConfirm);
            ask(text(kFitTurboAsk), 0, [this](bool yes) {
                if (!yes) return;
                const u32 cost = static_cast<u32>(std::max(prices_->of(kBoltOnTurbo), 0));
                if (save_->money() < cost) return show_message(text(kNoMoney));
                fit_bolt_on_turbo(*save_, cost);
                show_message(text(kTurboFitted), kMenuSoundConfirm, [this] { go(Screen::Categories); });
            });
            return;
        }
        play_menu_sound(kMenuSoundConfirm);
        row_ = top_ = 0;
        pick_ = {};
        go(category_ == kWheelSection ? Screen::RimMakers : Screen::Rows);
    }
    bool row_enabled(int row) const
    {
        if (category_ == kTurbo && row == 4) return !factory_turbo(); // only a turbo the shop fitted can go
        if (category_ != kDressUp) return true;
        const int cat = kRallyKit + row;
        return takes(cat) && ((cat != kFullAero && cat != kWinker) || slot_part(record(), kDressUp, row) < 0);
    }
    void choose_row()
    {
        if (!row_enabled(row_)) return refuse();
        if (category_ == kTurbo && row_ == 4) {
            play_menu_sound(kMenuSoundConfirm);
            ask(text(kTakeTurboAsk), 0, [this](bool yes) {
                if (!yes) return;
                if (save_->money() < kTakeTurboOffPrice) return show_message(text(kNoMoney));
                take_bolt_on_turbo(*save_);
                show_message(text(kTurboTaken), kMenuSoundConfirm, [this] { go(Screen::Categories); });
            });
            return;
        }
        if (by_maker()) {
            play_menu_sound(kMenuSoundConfirm);
            maker_ = 0;
            go(Screen::Makers);
            return;
        }
        open_parts(-1);
    }
    void open_parts(int maker)
    {
        const std::vector<int> ids = for_sale(maker);
        if (ids.empty()) return refuse(); // [I] nothing of it on sale yet
        play_menu_sound(kMenuSoundConfirm);
        ids_ = ids;
        pick_ = {};
        part_ = ids_.front();
        answers_.clear();
        if (const auto picture = car_picture(category())) car_.start_view(*picture);
        go(single_part(category()) || category() == kFullAero ? Screen::Look : Screen::Parts);
    }

    // ---- buying ----
    void check_part()
    {
        const auto buy = [this](bool yes) {
            if (yes) bought(false);
        };
        bought_at_ = pick_;
        switch (check_purchase(*save_, record(), category_, slot_row(), part_, price(), takes(category()))) {
        case PurchaseCheck::NoMoney: return show_message(text(kNoMoney), kMenuSoundRefused);
        case PurchaseCheck::TooMany: return show_message(part_words() + text(kTooMany), kMenuSoundRefused);
        case PurchaseCheck::AboveKit:
            play_menu_sound(kMenuSoundConfirm);
            return ask(text(kAboveAsk), 0, [this](bool yes) {
                if (yes) bought(true);
            });
        case PurchaseCheck::SameLevel: play_menu_sound(kMenuSoundConfirm); return ask(text(kSameAsk), 1, buy);
        case PurchaseCheck::LowerLevel: play_menu_sound(kMenuSoundConfirm); return ask(text(kLowerAsk), 1, buy);
        case PurchaseCheck::Fine: break;
        }
        play_menu_sound(kMenuSoundConfirm);
        ask(part_words() + text(kNewLine) + text(kPurchaseAsk), 0, buy);
    }
    // `above`: it can't be fitted
    void bought(bool above)
    {
        if (two_axles()) return ask_equip();
        show_message(part_words() + text(kNewLine) + text(kPurchased), kMenuSoundConfirm, [this, above] {
            const int c = category();
            if (above) return put_away();
            if (c == kFullAero || c == kWinker) {
                buy_and_fit(*save_, category_, slot_row(), price(), fit_bytes({}));
                return go(Screen::Rows);
            }
            if (c != kTurboKit) return ask_equip();
            put(kKitWindow, 35, text(kKitAsk));
            put(kKitWindow, 0, text(kYes));
            put(kKitWindow, 1, text(kNo));
            open_window(kKitWindow, 37, 0, [this](bool yes) { yes ? fit() : put_away(); });
        });
    }
    void ask_equip()
    {
        ask(part_words() + text(kNewLine) + text(kEquipAsk), 0, [this](bool yes) {
            if (yes) return start_fitting();
            if (!two_axles()) return put_away();
            show_message(part_words() + text(kNewLine) + text(kPurchased), kMenuSoundConfirm, [this] { put_away(); });
        });
    }
    void put_away()
    {
        buy_part(*save_, part_, price());
        go(category_ == kWheelSection ? Screen::Categories : Screen::Rows);
    }
    void start_fitting()
    {
        answers_.clear();
        pick_ = {};
        if (two_axles()) go(Screen::Position);
        else if (!steps().empty()) go(Screen::Step);
        else fit();
    }
    void choose_position()
    {
        axle_ = pick_.at;
        if (axle_ == 0 && save_->money() < 2 * price()) return show_message(text(kNoMoney), kMenuSoundRefused);
        play_menu_sound(kMenuSoundConfirm);
        if (axle_ != 0) return fit();
        ask(text(kBothAsk), 0, [this](bool yes) {
            if (yes) fit();
        });
    }
    // the record bytes that fit the chosen part, with the answers so far
    std::vector<std::pair<u32, u8>> fit_bytes(const std::vector<int>& answers) const
    {
        const int row = two_axles() ? axle_ : row_;
        auto bytes = fit_part_bytes(category_, row, part_);
        if (category_ == kWheelSection)
            for (int axle = 0; axle < 2; ++axle)
                if (row == 0 || row == 1 + axle) bytes.push_back({0x2Cu + 4u * static_cast<u32>(axle), static_cast<u8>(size_)});
        const std::vector<Step> all = steps();
        for (std::size_t k = 0; k < all.size() && k < answers.size(); ++k) {
            const int v = answers[k];
            if (is_muffler(all[k].category)) {
                bytes.push_back({kDesignLow, static_cast<u8>(v % 3)});
                bytes.push_back({kDesignHigh, static_cast<u8>(v / 3)});
            } else {
                bytes.push_back({all[k].offset, static_cast<u8>(v)});
            }
        }
        return bytes;
    }
    void fit()
    {
        const std::vector<u16> words = part_words() + text(kNewLine) + text(kEquipped);
        buy_and_fit(*save_, category_, two_axles() ? axle_ : row_, price(), fit_bytes(answers_));
        show_message(words, kMenuSoundConfirm, [this] { go(category_ == kWheelSection ? Screen::Categories : Screen::Rows); });
    }

    // ---- selling ----
    void choose_sold_part()
    {
        part_ = list_.current();
        if (part_ < 0) return refuse();
        play_menu_sound(kMenuSoundConfirm);
        count_ = 1;
        if (!selling_fitted_) return go(Screen::HowMany);
        const int c = decode_part(part_).category;
        find_slot(c);
        if (sell_axles()) {
            const std::vector<u8> rec = record();
            const int front = slot_part(rec, sell_section_, 1), rear = slot_part(rec, sell_section_, 2);
            if (front == rear) {
                pick_ = {};
                return go(Screen::SellAxle);
            }
            axle_ = part_ == front ? 1 : 2;
            return ask_sell(text(kSellWords));
        }
        if (c == kTurboKit) return ask_sell(text(kKitSell), true);
        if (!has_settings(c)) return ask_sell(text(kSellWords));
        const u32 words = c == 13 ? kRomSell : kSettingsSell;
        ask_sell(text(words) + part_words() + text(words + 1), true);
    }
    bool sell_axles() const { return sell_section_ == kTireSection || sell_section_ == kWheelSection; }
    // where on the car a part of this category sits
    void find_slot(int category)
    {
        for (int section = 0; section < kCategories; ++section)
            for (int row = 0; row < 10; ++row) {
                const std::vector<int> cats = slot_categories(section, row);
                if (std::find(cats.begin(), cats.end(), category) == cats.end()) continue;
                sell_section_ = section;
                sell_row_ = row;
                return;
            }
    }
    u32 sell_each() const { return selling_price(*prices_, part_); }
    // the texts all the selling windows have: the part, how many of how many, and the price
    void fill_sale(u32 entry, i32 word, i32 amount)
    {
        const int all = selling_fitted_ ? count_ : save_->part_count(part_);
        put(entry, 0, part_words());
        put(entry, 1, format_text(text(kOfCount), {TextArg::num(count_), TextArg::num(all)}));
        put(entry, word, text(kPurchasePrice), kLabelPalette);
        put_price(entry, amount, static_cast<u32>(count_) * sell_each());
    }
    void ask_sell(std::vector<u16> question, bool longer = false)
    {
        const u32 entry = longer ? kSellAskLong : kSellAsk;
        fill_sale(entry, 44, 45);
        put(entry, 43, std::move(question));
        put(entry, 46, text(kYes));
        put(entry, 47, text(kNo));
        const auto show = [this, entry] {
            open_window(entry, 50, 0, [this](bool yes) {
                if (yes) sell();
                else if (screen_ == Screen::HowMany || screen_ == Screen::SellAxle) arrive(screen_);
            });
        };
        if (screen_ == Screen::HowMany || screen_ == Screen::SellAxle) close(screen_ == Screen::HowMany ? kHowMany : kSellAxle, show);
        else show();
    }
    void sell()
    {
        put(kSold, 27, part_words() + text(kWasSold));
        fill_sale(kSold, 28, 29);
        if (!selling_fitted_) sell_owned(*save_, part_, count_, sell_each());
        else sell_fitted(*save_, sell_section_, sell_axles() ? axle_ : sell_row_, sell_each());
        play_menu_sound(kMenuSoundConfirm);
        open_window(kSold, -1, 0, [this](bool) {
            if (selling_fitted_) list_.build_on_car(parts_on_car(), true);
            else list_.build(*save_, fitted_parts(record()), true);
            go(list_.size() == 0 ? Screen::SellMenu : selling_fitted_ ? Screen::SellFitted : Screen::SellTable);
        });
    }

    // ---- windows ----
    void show_message(std::vector<u16> words, u8 sound = kMenuSoundConfirm, std::function<void()> then = {})
    {
        play_menu_sound(sound);
        window_ = Window::Message;
        words_ = std::move(words);
        then_ = [then = std::move(then)](bool) {
            if (then) then();
        };
        message_.open(fe_->anims);
    }
    void ask(std::vector<u16> words, int answer, std::function<void(bool)> then)
    {
        window_ = Window::Ask;
        words_ = std::move(words);
        answer_ = answer;
        then_ = std::move(then);
        yes_no_.open(fe_->anims);
    }
    // One of the page's own; `frames` the group of the answers' cursor frames, -1 for a message.
    void open_window(u32 entry, i32 frames, int answer, std::function<void(bool)> then)
    {
        window_ = Window::Screen;
        window_entry_ = entry;
        window_answers_ = frames >= 0;
        answer_ = answer;
        then_ = std::move(then);
        open(entry);
        window_frames_.deactivate();
        if (window_answers_) pulse(window_frames_, entry, frames, answer);
    }
    void handle_window(MenuCode code)
    {
        const bool answers = window_ == Window::Ask || (window_ == Window::Screen && window_answers_);
        if (answers && (code == MenuCode::Up || code == MenuCode::Down)) {
            const int to = code == MenuCode::Up ? 0 : 1;
            play_menu_sound(to == answer_ ? kMenuSoundRefused : kMenuSoundCursor);
            answer_ = to;
            if (window_ == Window::Screen) window_frames_.set(answer_, anim(static_cast<int>(FrameCursor::kPulseAnim)));
            return;
        }
        if (code != MenuCode::Confirm && code != MenuCode::Back) return;
        if (answers && code == MenuCode::Back) answer_ = 1;
        play_menu_sound(answers && answer_ == 1 ? kMenuSoundBack : kMenuSoundConfirm);
        if (window_ == Window::Screen) close(window_entry_, [this] { finish_window(); });
        else closing_ = window_ == Window::Ask ? yes_no_.close() : message_.close();
    }
    void finish_window()
    {
        const bool yes = answer_ == 0;
        window_ = Window::None;
        const std::function<void(bool)> then = std::move(then_);
        then_ = {};
        if (then) then(yes);
    }

    // ---- what the screens show ----
    int help() const
    {
        if (window_ != Window::None && window_ != Window::Screen) return -1;
        switch (screen_) {
        case Screen::Menu: return static_cast<int>(kBuyHelp) + menu_;
        case Screen::SellMenu: return static_cast<int>(kSellFittedHelp) + sell_menu_;
        case Screen::SellFitted: case Screen::SellAxle: return -1;
        case Screen::SellTable: return static_cast<int>(window_ == Window::None ? kListHelp : kNoHelp);
        case Screen::HowMany: return static_cast<int>(kNoHelp);
        case Screen::Categories: case Screen::Rows:
            return static_cast<int>(category_ == kEngine ? kEngineHelp : category_ == kTurbo && !turbo_car() ? kBoltOnHelp : kBoltOnHelp + static_cast<u32>(category_));
        case Screen::Makers: return static_cast<int>(kMakerHelp);
        case Screen::Look: return -1;
        case Screen::Parts:
            switch (category()) {
            case kBonnet: case kTrunklid: return static_cast<int>(kPaintHelp);
            case kMudflap: return static_cast<int>(kColourHelp);
            case kGtWing: return static_cast<int>(kStyleHelp);
            default: return static_cast<int>(kLevelHelp);
            }
        case Screen::Step:
            return static_cast<int>(is_muffler(category())              ? kDesignPick
                                    : category() == kBrakeCategory ? kCaliperHelp
                                    : category() == kLight         ? kLightHelp
                                                                   : step().help);
        case Screen::Position: return static_cast<int>(category_ == kWheelSection ? kRimAxleHelp : kTireAxleHelp + static_cast<u32>(pick_.at));
        case Screen::RimMakers: return static_cast<int>(kRimMakerHelp);
        case Screen::Rims: return static_cast<int>(kRimHelp);
        case Screen::RimSize: return static_cast<int>(kRimSizeHelp);
        }
        return -1;
    }

    void fill(const TextBank& b)
    {
        preview_.clear();
        switch (screen_) {
        case Screen::Menu:
        case Screen::SellMenu:
            put(kMenu, kMenuText, text(kBuyWord + static_cast<u32>(menu_)));
            put(kSellMenu, kSellTexts, text(kFittedWord));
            put(kSellMenu, kSellTexts + 1, text(kTableWord));
            break;
        case Screen::SellFitted:
        case Screen::SellTable:
        case Screen::HowMany:
        case Screen::SellAxle: fill_sell(b); break;
        case Screen::Categories:
        case Screen::Rows: fill_sheet(b); break;
        case Screen::Makers: fill_makers(b); break;
        default: fill_list(b); break;
        }
    }

    void fill_sell(const TextBank& b)
    {
        list_.fill(b, &*paints_, *save_);
        const int part = window_ == Window::None && screen_ != Screen::HowMany && screen_ != Screen::SellAxle ? list_.current() : part_;
        put(kSellPrice, 3, text(kPurchasePrice), kLabelPalette);
        put_price(kSellPrice, 4, selling_price(*prices_, part));
        if (screen_ == Screen::HowMany) {
            fill_sale(kHowMany, 29, 30);
            visible(kHowMany, kCountArrows, !moving() && save_->part_count(part_) > 1);
        }
        if (screen_ == Screen::SellAxle) {
            const int kept = count_;
            count_ = pick_.at == 0 ? 2 : 1;
            fill_sale(kSellAxle, 52, 53);
            count_ = kept;
            put(kSellAxle, 51, text(sell_section_ == kTireSection ? kTireAxleAsk : kRimAxleAsk));
            for (int r = 0; r < 3; ++r) put(kSellAxle, 54 + r, text(kAxleNames + static_cast<u32>(r)));
        }
        // the spec row's marks: the car without the part under the cursor, but for tyres and wheels
        if (!selling_fitted_ || part < 0) return;
        const int c = decode_part(part).category;
        if ((c >= kFirstTire && c < kFirstTire + 4) || c == 39 || window_ != Window::None) return;
        find_slot(c);
        preview_ = record();
        for (const u32 o : slot_bytes(sell_section_, sell_row_)) preview_[o] = 0;
    }

    // the row that DRESS UP's row r shows
    int dress_row(int r) const { return std::max(slide_.entry(top_, r, kDressRows), 0); }
    void fill_sheet(const TextBank& b)
    {
        const Sheet& sh = sheet();
        const std::vector<u8> rec = record();
        if (rec.size() < 0x40) return;
        const bool turbo = turbo_car();
        put(kHeader, kHeaderName, text(category_ == kTurbo && !turbo ? kBoltOnWord : kCategoryName + static_cast<u32>(category_)));
        light(kHeader, kHeaderIcons, screen_ == Screen::Rows ? category_ : -1);
        ScreenView& v = view(sh.entry);
        if (category_ == kTurbo && !turbo) {
            put(sh.entry, 0, text(kBoltOnWord), kLabelPalette);
            put_price(sh.entry, 1, static_cast<u32>(std::max(prices_->of(kBoltOnTurbo), 0)));
            return;
        }
        if (category_ == kTireSection) return fill_tire_sheet(rec);
        const auto texts = equipment_texts(b, &*paints_, rec, turbo, category_);
        const int shown = sh.shown_texts + (category_ == kDressUp ? 2 : 0); // and the row for the slide
        for (int i = 0; i < shown; ++i) {
            const bool label = category_ == kWheelSection ? i % 3 == 0 : i % 2 == 0;
            const std::size_t at = static_cast<std::size_t>(category_ == kDressUp ? 2 * dress_row(i / 2) + i % 2 : i);
            if (at < texts.size()) v.set_text(v.item_by_id(sh.first_text + i), texts[at], label ? kLabelPalette : kValuePalette);
        }
        if (category_ == kTurbo) {
            put(sh.entry, 8, text(kTakeOffWord), kLabelPalette);
            put_price(sh.entry, 9, kTakeTurboOffPrice);
            property(sh.entry, kTakeOffRow, kOpacityProperty, row_enabled(4) ? 1.0f : kDimmed);
        }
        if (sh.help >= 0) visible(sh.entry, sh.help, screen_ == Screen::Rows);
        if (category_ == kDressUp) {
            for (int r = 0; r <= kDressRows; ++r) property(sh.entry, kDressTextRow + r, kOpacityProperty, row_enabled(dress_row(r)) ? 1.0f : kDimmed);
            for (const i32 id : kDressSixth) visible(sh.entry, id, slide_.active());
            visible(sh.entry, kDressArrows, screen_ == Screen::Rows);
            visible(sh.entry, kDressUpArrow, top_ > 0);
            visible(sh.entry, kDressDownArrow, top_ + kDressRows < kRowCount[kDressUp]);
        }
        if (kRowCursor[category_] >= 0 && screen_ == Screen::Categories)
            for (const std::size_t c : v.children(v.item_by_id(kRowCursor[category_]))) v.set_visible(c, false);
        if (sh.badge < 0) return;
        std::array<int, 6> levels{};
        const std::size_t base = category_ == kEngine ? 0x0B : 0x13;
        for (std::size_t k = 0; k < levels.size(); ++k) levels[k] = rec[base + k];
        const int status = parts_set_status(static_cast<std::int8_t>(rec[0x0A]), levels, category_ == kTurbo);
        visible(sh.entry, sh.badge, status > 0);
        if (status > 0) property(sh.entry, sh.badge, 0, status == 2 ? kCriticalSlot : kModerateSlot);
    }
    void fill_tire_sheet(const std::vector<u8>& rec)
    {
        put(kTireSheet, kFrontHead, text(kFrontWord), kHeadPalette);
        put(kTireSheet, kRearHead, text(kRearWord), kHeadPalette);
        for (int kind = 0; kind < 4; ++kind) {
            put(kTireSheet, 3 * kind, text(kTireKinds + static_cast<u32>(kind)), kLabelPalette);
            for (int axle = 0; axle < 2; ++axle) {
                const std::size_t at = static_cast<std::size_t>(0x29 + 4 * axle);
                put(kTireSheet, 3 * kind + 1 + axle, text(rec[at] == kind ? part_state_string(24, rec[at + 1]) : kNone));
            }
        }
        if (screen_ != Screen::Categories) return;
        ScreenView& v = view(kTireSheet);
        for (const std::size_t c : v.children(v.item_by_id(kRowCursor[kTireSection]))) v.set_visible(c, false);
    }

    // the row's name and what the car wears there
    void fill_worn(const TextBank& b, const std::vector<u8>& rec)
    {
        const auto texts = equipment_texts(b, &*paints_, rec, turbo_car(), category_);
        const std::size_t at = static_cast<std::size_t>(2 * row_);
        if (texts.size() < at + 2) return;
        put(kTitle, kTitlePill, texts[at]);
        put(kWearing, 4, texts[at], kLabelPalette);
        put(kWearing, 5, texts[at + 1]);
        const int fitted = category_ == kEngine ? 1 + row_ : 5 + row_;
        property(kPartPicture, 0, 0, static_cast<float>(part_picture(fitted, rec[0x0A])));
    }
    void fill_makers(const TextBank& b)
    {
        const std::vector<u8> rec = record();
        fill_worn(b, rec);
        const PartCode worn = decode_part(slot_part(rec, category_, row_));
        for (int m = 0; m < kMakers; ++m) {
            put(kMakerList, kMakerTexts + m, text((category_ == kEngine ? kEngineMakers : kTurboMakers) + static_cast<u32>(m)) + text(kCompany));
            visible(kMakerList, kMakerEquip + m, worn.d > 0 && worn.c == m);
        }
        visible(kMakerList, kMakerTags, true);
        visible(kListBackdrop, kListPanel, false);
    }

    void fill_list(const TextBank& b)
    {
        const std::vector<u8> rec = record();
        if (rec.size() < 0x40) return;
        const int c = category();
        put(kTitle, kTitlePill, c == 39 ? text(2445) : part_name(b, part_ >= 0 ? part_ : 0));
        if (by_maker()) {
            fill_worn(b, rec);
            put(kMakerPill, 3, text((category_ == kEngine ? kEngineMakers : kTurboMakers) + static_cast<u32>(maker_)));
        } else {
            property(kPartPicture, 0, 0, static_cast<float>(part_picture(c, rec[0x0A])));
        }
        visible(kListBackdrop, kListPanel, c == kGtWing);
        const bool both = screen_ == Screen::Position && pick_.at == 0;
        put(kPrice, 2, text(kPriceWord), kLabelPalette);
        put_price(kPrice, 3, part_ >= 0 ? price() * (both ? 2u : 1u) : 0u);
        if (part_ >= 0) put(kValuePill, 3, part_value(b, &*paints_, part_));
        for (int axle = 0; axle < 2; ++axle) {
            const std::size_t at = static_cast<std::size_t>(0x29 + 4 * axle);
            put(kFittedTires, 2 * axle, rec[at + 1] > 0 ? text(2493u + rec[at]) + text(kSpace) + text(2497) : std::vector<u16>{});
            put(kFittedTires, 2 * axle + 1, text(part_state_string(24, rec[at + 1])), kLabelPalette);
            put(kFittedWheels, axle, wheel_text(b, &*paints_, rec[at + 2]));
        }
        visible(kFittedWheels, kChangeView, screen_ == Screen::Rims || screen_ == Screen::RimSize);
        fill_preview(rec);

        switch (screen_) {
        case Screen::Parts:
            rows(kList, kPartItems, static_cast<int>(ids_.size()), [&](int i) {
                const int id = ids_[static_cast<std::size_t>(i)];
                const PartCode p = decode_part(id);
                return by_maker() || category_ == kTireSection ? text(part_state_string(p.category, p.d)) : part_value(b, &*paints_, id);
            }, [&](int i) { return wears(rec, ids_[static_cast<std::size_t>(i)]); });
            break;
        case Screen::Step: {
            const Step s = step();
            rows(list_entry(), list_entry() == kSteps_ ? kStepItems : kPartItems, s.rows, [&](int i) {
                return !s.numbered ? text(s.text + static_cast<u32>(i))
                       : s.text == kTypeFormat ? number_text(kTypeFormat, i + 1)
                                               : text(s.text) + text(kSpace) + number_text(kNumber, i + 1);
            }, [](int) { return false; });
            break;
        }
        case Screen::Position:
            rows(list_entry(), list_entry() == kWheelRows ? kWheelRowItems : kPartItems, 3, [&](int i) { return text(kAxleWords[i]); },
                 [](int) { return false; });
            break;
        case Screen::RimMakers:
            rows(kList, kPartItems, static_cast<int>(std::size(kRimMakers)),
                 [&](int i) { return text(kRimMakerNames + static_cast<u32>(kRimMakers[i])); }, [](int) { return false; });
            property(kRimLogo, 0, 0, static_cast<float>(kRimMakers[pick_.at] - 1));
            break;
        case Screen::RimSize:
            rows(kWheelRows, kWheelRowItems, 3, [&](int i) {
                return i == 0 ? text(kNormalWord) + text(kSpace) + text(kSizeWord) : number_text(kInch, i) + text(kSpace) + text(kUpWord);
            }, [](int) { return false; });
            break;
        case Screen::Rims: fill_tiles(b, rec); break;
        default: break;
        }
    }
    bool wears(const std::vector<u8>& rec, int id) const
    {
        if (two_axles()) return slot_part(rec, category_, 1) == id || slot_part(rec, category_, 2) == id;
        return slot_part(rec, category_, row_) == id;
    }
    // a list's rows: `words(i)` and whether row i wears the Equip tag
    template <class Words, class Fitted> void rows(u32 entry, const ListScreen& items, int n, const Words& words, const Fitted& fitted)
    {
        const int shown = items.rows - 1; // the last one is for the slide
        for (int r = 0; r < items.rows; ++r) {
            const int i = items.arrows < 0 ? r : slide_.entry(pick_.top(), r, shown);
            const bool on = i >= 0 && i < n;
            visible(entry, items.bars + r, on);
            visible(entry, items.texts + r, on);
            if (items.equip >= 0) visible(entry, items.equip + r, on && fitted(i));
            if (on) put(entry, items.texts + r, words(i));
        }
        if (items.arrows < 0) return;
        visible(entry, kPickUp, pick_.top() > 0);
        visible(entry, kPickDown, pick_.top() + shown < n);
        visible(entry, items.arrows, !moving() && n > shown);
    }
    void fill_tiles(const TextBank& b, const std::vector<u8>& rec)
    {
        const int n = static_cast<int>(ids_.size());
        for (int r = 0; r < kTileItems; ++r) {
            const int i = slide_.entry(pick_.top(), r, kTilesShown);
            const bool on = i >= 0 && i < n;
            visible(kRimTiles, kTile + r, on);
            visible(kRimTiles, kTileBack + r, on);
            if (on) property(kRimTiles, kTile + r, 0, static_cast<float>(decode_part(ids_[static_cast<std::size_t>(i)]).d - 1));
        }
        visible(kRimTiles, kTileArrows, !moving());
        put(kRimTiles, kTileName, part_value(b, &*paints_, part_));
        const bool front = slot_part(rec, kWheelSection, 1) == part_, rear = slot_part(rec, kWheelSection, 2) == part_;
        visible(kRimTiles, kTileEquip, front || rear);
        visible(kRimTiles, kTileFront, front);
        visible(kRimTiles, kTileRear, rear);
        visible(kRimTiles, kTileLeft, pick_.top() > 0);
        visible(kRimTiles, kTileRight, pick_.top() + kTilesShown < n);
    }

    // the car's record wearing the part on the screen
    void fill_preview(const std::vector<u8>& rec)
    {
        if (part_ < 0) return;
        preview_ = rec;
        const int axle = axle_, size = size_;
        if (screen_ == Screen::Position) axle_ = pick_.at;
        else axle_ = 0;
        if (screen_ == Screen::Rims) size_ = 0;
        if (screen_ == Screen::RimSize) size_ = pick_.at;
        std::vector<int> answers = answers_;
        if (screen_ == Screen::Step && window_ == Window::None) answers.push_back(pick_.at);
        for (const auto& [offset, value] : fit_bytes(answers))
            if (offset < preview_.size()) preview_[offset] = value;
        axle_ = axle;
        size_ = size;
    }

    // ---- the pictures ----
    bool shows_car() const
    {
        if (screen_ == Screen::Rims || screen_ == Screen::RimSize || (screen_ == Screen::Position && category_ == kWheelSection)) return true;
        return (screen_ == Screen::Parts || screen_ == Screen::Look || screen_ == Screen::Step) && (car_picture(category()) || category() == kFullAero || category() == kWinker);
    }
    void view_wheels(int which)
    {
        static constexpr CarView::View kViews[3] = {CarView::View::Wheels, CarView::View::FrontWheel, CarView::View::RearWheel};
        wheel_view_ = which;
        car_.start_view(kViews[which]);
    }
    void draw_picture(GameContext& ctx, FrontEnd& fe)
    {
        if (is_muffler(category())) {
            const PartCode p = decode_part(part_);
            muffler_.show_muffler(ctx, current().car, screen_ == Screen::Step ? pick_.at : 0, p.d >= 4);
            muffler_.draw(ctx, 0, 0, 640, 448);
        } else if (shows_car()) {
            draw_car(ctx, category() == kLight);
        } else {
            view(kPartPicture).draw(ctx.renderer, fe.text);
        }
    }
    void draw_car(GameContext& ctx, bool lamps)
    {
        const SaveState::GarageCar g = current();
        CarTuning tuning = car_tuning(preview_.empty() ? record() : preview_);
        tuning.lamps = lamps;
        car_.show(ctx, *db_, g.car, g.colour, tuning);
        car_.draw(ctx, 0, 0, 640, 448);
    }

    SaveState* save_ = nullptr;
    PartsList list_;
    PartsHelp help_;
    RowSlide slide_;
    std::optional<PaintTable> paints_;
    std::optional<CarDatabase> db_;
    std::optional<PartPrices> prices_;
    HudHeader hud_;
    Dialog yes_no_, message_;
    MenuCodeReader reader_;
    CarView car_{"shop-car", kGarageStudioEntry}, muffler_{"shop-muffler"};

    Screen screen_ = Screen::Menu, from_ = Screen::Menu;
    int menu_ = 0, sell_menu_ = 0, category_ = 0, row_ = 0, top_ = 0, maker_ = 0;
    std::vector<int> ids_;                     // the parts of the list
    ListCursor pick_, rim_maker_, rim_, bought_at_; // the list on the screen, and the ones to come back to
    int part_ = -1;                            // under the cursor, or being bought or sold
    std::vector<int> answers_;                 // to the part's questions so far
    int axle_ = 0, size_ = 0, wheel_view_ = 0; // 0 front and rear, 1 front, 2 rear; +inches; R1's view
    int count_ = 1, sell_section_ = 0, sell_row_ = 0;
    bool selling_fitted_ = false;
    std::vector<u8> preview_; // the record the spec row compares with, and the car on show wears

    Window window_ = Window::None;
    u32 window_entry_ = 0;
    bool window_answers_ = false, closing_ = false, leaving_ = false, loaded_ = false;
    int answer_ = 0; // 0 YES, 1 NO
    std::vector<u16> words_;
    std::function<void(bool)> then_;
};

} // namespace

std::unique_ptr<FrontEndPage> make_parts_shop_page() { return std::make_unique<PartsShopPage>(); }

} // namespace txrd2r
