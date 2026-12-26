// Page 23: TUNE UP's PARTS LIBRARY pages (docs/specs/frontend.md §17): EQUIPMENT, SCRAP PARTS with the shared parts list
// (game/parts_list.hpp) and TAKE OFF PARTS. What has to do with buying and selling is page 24's.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/car_model.hpp"
#include "formats/text.hpp"
#include "game/car_view.hpp"
#include "game/front_end.hpp"
#include "game/parts.hpp"
#include "game/parts_list.hpp"
#include "game/parts_motion.hpp"
#include "game/parts_page.hpp"
#include "game/parts_screens.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace txrd2r {

namespace {

using namespace parts_screens;

// §17.1 screens: 352 = 19,571 the SCRAP PARTS title with "PARTS TABLE", 353 = 19,572 the grey backdrop, 349 = 19,568
// the EQUIPMENT title, 356 = 19,575 REMOVE PARTS with the category icons, 347 = 19,566 the blue-swoosh backdrop.
constexpr u32 kScrapTitle = 19571, kGreyBackdrop = 19572, kEquipTitle = 19568, kRemoveTitle = 19575,
              kBlueBackdrop = 19566, kRemoveBackdrop = 19574, kHowMany = 19573;
constexpr int kEquipment = 0, kScrap = 1, kRemove = 2;
// §17.3 EQUIPMENT: the header 19,468 (sprite 27 the title, picture 0 EQUIPMENT / 1 REMOVE PARTS / 2 PARTS SHOP;
// text 26 the category's name, strings 3409 +; group 30 the cursor frames over the eight icons) and one sheet per
// category; help 3560 + category.
constexpr u32 kCategoryHelp = 3560;
// §17.7 TAKE OFF PARTS: its own header 356 = 19,575 (nine icons, the ninth ALL (3417); text 29 the name, sprite 30
// REMOVE PARTS, group 32 the icons, 33 the frames), the same sheets; help 3598 (3604 on ALL); the windows' strings
// 3600 "will be removed. Proceed?", 3601 "was removed.", 3602 "Remove all parts from this?", 3603 "had all parts
// removed." after the part's (or car's) name.
constexpr i32 kRemoveName = 29, kRemoveIcons = 32, kRemoveFrames = 33;
constexpr int kAll = 8;
constexpr u32 kRemoveAllHelp = 3604, kRemoveAsk = 3600, kRemoveDone = 3601, kRemoveAllAsk = 3602,
              kRemoveAllDone = 3603, kNothingFitted = 3559, kCarName = 22;
constexpr Sheet kSheets[kCategories] = {
    {19469, 6, 11, 38, 0, 6, 40, -1},   {19471, 10, 19, 60, 0, 8, 64, 59}, {19472, 6, 11, -1, 0, 6, -1, -1},
    {19473, 10, 19, -1, 0, 10, -1, -1}, {19474, 4, 7, -1, 0, 4, -1, -1},   {19576, 5, 11, -1, 0, 5, -1, -1},
    {19476, 0, -1, -1, 0, 6, -1, -1},   {19477, 20, 29, -1, 2, 10, -1, -1},
};
// TAKE OFF PARTS' WHEEL sheet has a third row, FRONT & REAR WHEEL, before the others' texts [C: 0x29E370, 0x2A1730]
constexpr Sheet kRemoveWheels{19577, 7, 15, -1, 0, 7, -1, -1};
// the sheets' cursors on a row; EQUIPMENT's WHEEL has none
constexpr i32 kRowCursor[kCategories] = {36, 61, 36, 60, 24, 34, -1, 74}, kRemoveWheelCursor = 46;
// §17.1 the window that asks how many to scrap: texts 5 and 6 YES and NO, 40 the question, 41 "{n}/{owned}", arrows 0 and 1
constexpr i32 kCountCursor = 45, kCountArrows = 42, kCountLess = 0, kCountMore = 1, kCountYes = 5, kCountNo = 6, kCountAsk = 40, kCountText = 41;
constexpr u32 kYes = 711, kNo = 712, kOfCount = 1020;
// §17.10 the slides, and the sign R1 HELP that comes in on the rows
constexpr int kMakersDown = 457, kMakersUp = 456, kPartsDown = 502, kPartsUp = 503, kTilesRight = 507, kTilesLeft = 508,
              kDressSlideDown = 326, kDressSlideUp = 325, kEngineSign = 314, kTurboSign = 318;
// the Equip tags of a list, away while it comes in or goes out
constexpr i32 kMakerTags = 89, kPartTags = 59, kStepTags = 40;
// §17.5 the lists: 147 = 19,495 (row r: text 8 + r, the Equip tag 2 + r, the row's bar 52 + r, cursor bars group 61
// (five rows), arrows 0 / 1 in group 58) [C: twelve captures], and for the parts that come from several makers 348 =
// 19,567 with two columns (the maker in text 2 + 2r, the level in 3 + 2r, the Equip tag 20 + r, cursor bars group 90,
// arrows group 87) [C: 0x2A4E3C]; on the EQUIPMENT title 19,568 (text 3 the row's part name) and the backdrop 133 = 19,404
// [C by eye: the blue band and the dotted panel];
// help 3577; the windows' strings 1014 "Equip?" and 1015 "Equipped.".
constexpr u32 kMakerList = 19567, kPartList = 19495, kStepList = 19494, kPickerBackdrop = 19404, kSpecRow = 19586, kPickHelp = 3577, kEquipAsk = 1014,
              kEquipDone = 1015, kNewlineSource = 3596;
constexpr i32 kMakerText = 2, kLevelText = 3;
constexpr ListScreen kMakerItems{20, 81, 90, 87, kMakerText, 6};
constexpr u32 kEngineMakers = 2469, kTurboMakers = 2474;
// Look: a part without a list (RALLY KIT) shows the car wearing it, then asks on confirm (§17.8)
// Kind: a tyre's kind, before its level. Position, then Pick, then Size: a wheel's axle, design and size (§17.9)
enum class EquipState { Browse, Rows, Kind, Position, Pick, Size, Design, Look };
// §17.9 the tyres: 351 = 19,570 the axle's pill (text 3), 136 = 19,484 the fitted tyres (texts 0-3: kind and level, front then
// rear) where the others have the spec row; kinds 2431 +
constexpr u32 kTirePill = 19570, kFittedTires = 19484, kTireKinds = 2431, kTireName = 2430, kAxles = 795, kTireRowHelp = 3570;
constexpr int kKinds = 4, kFirstKind = 25;
// the wheels: 145 = 19,493 the axle and the size, 143 = 19,491 the designs, 140 = 19,488 the fitted wheels (texts 0, 1) with
// "R1 CHANGE VIEW" (sprite 8, not while the axle is chosen), on the backdrop 350 = 19,569
constexpr u32 kWheelRows = 19493, kWheelTiles = 19491, kFittedWheels = 19488, kWheelBackdrop = 19569,
              kPositionHelp = 3578, kDesignsHelp = 3579, kSizeHelp = 3580;
constexpr i32 kChangeView = 8;
// the parts without a list stand on the plain backdrop 148 = 19,496 [C: 0x2A0D30, the RALLY KIT capture]
constexpr u32 kPlainBackdrop = 19496;
// the size rows: "NORMAL SIZE", "+n INCH UP"
constexpr u32 kNormalWord = 913, kSizeWord = 2403, kUpWord = 2404, kInch = 2405;
// §17.5 the refusals, and the windows of the turbo kit and of the parts that are lost
constexpr u32 kCantEquip = 3569, kAskTurboKit = 3605, kAboveKit = 3606, kAskRemoveKit = 3607, kWillBeLost = 3599;
constexpr int kTurboKit = 5;
// §17.8 the lists' helps by part category; the others have kPickHelp
constexpr u32 kPaintHelp = 3586, kColourHelp = 3587;
// §17.1 strings: the helps, and the scrap window's texts after the part's name and value
constexpr u32 kScrapHelp = 3595, kRemoveHelp = 3598, kScrapAsk = 3596, kScrapDone = 3597,
              kSpace = 814;

class PartsLibraryPage final : public PartsPage {
public:
    PartsLibraryPage() : PartsPage(kScreens) {}

    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        mode_ = fe.parts_library_mode;
        std::string error;
        loaded_ = load_screens(ctx.vfs, {kPickerBackdrop, kWheelBackdrop, kPlainBackdrop, kSpecRow}) && fe.anims && save_;
        loaded_ = list_.load(ctx.vfs, fe.anims) && help_.load(ctx.vfs, &error) && loaded_;
        paints_ = PaintTable::load(ctx.vfs, &error);
        db_ = CarDatabase::load(ctx.vfs, &error);
        hud_.load(ctx.vfs);
        yes_no_.load(ctx.vfs, Dialog::Kind::YesNo);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        if (!loaded_) return;
        if (mode_ == kScrap) {
            rebuild(false);
            for (const u32 e : {kGreyBackdrop, kScrapTitle}) open(e);
            list_.open();
            return;
        }
        if (mode_ != kRemove) property(kHeader, kHeaderTitle, 0, 0.0f);
        open_sheet(EquipState::Browse, true);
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
        } else if (!leaving_ && !moving() && !list_.moving() && !yes_no_.busy() && !message_.busy()) {
            if (window_ != Window::None) handle_window(code);
            else handle(code);
        }
        list_.advance();
        slide_.advance();
        advance_screens(list_.moving());
        if (picking()) car_.turn();
        // a screen on its way out keeps what it shows
        if (const TextBank* b = bank(); b && !after_) fill(*b);
        yes_no_.frame(fe.text, answer_, words_);
        message_.frame(fe.text, 0, words_);
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (!loaded_ || !bank()) return;
        Renderer2D& r = ctx.renderer;
        const auto show = [&](u32 entry) { view(entry).draw(r, quiet(entry) ? nullptr : fe.text); };
        const auto hud = [&] {
            hud_.set(*save_, bank());
            hud_.draw(r, fe.text);
        };
        if (mode_ == kScrap) {
            show(kGreyBackdrop);
            hud();
            show(kScrapTitle);
            list_.draw(r, fe.text);
            if (window_ == Window::HowMany) show(kHowMany);
        } else if (picking()) {
            show(category_ == kWheelSection ? kWheelBackdrop : eq_ == EquipState::Look ? kPlainBackdrop : kPickerBackdrop);
            hud();
            const int car = current().car;
            draw_picture(ctx, car);
            show(kEquipTitle);
            if (eq_ != EquipState::Look) show(list_entry());
            if (category_ == kTireSection) {
                show(kTirePill);
                show(kFittedTires);
            } else if (category_ == kWheelSection) {
                show(kFittedWheels);
            } else if (db_ && db_->car(car)) {
                draw_car_spec_row(view(kSpecRow), *db_->car(car), car, *bank(), r, fe.text, record(), record_with_part());
            }
        } else {
            show(backdrop());
            hud();
            if (category_ < kCategories) show(sheet(category_).entry);
            show(header());
        }
        help_.draw(r, fe.text);
        if (yes_no_.shown()) yes_no_.draw(r, fe.text);
        if (message_.shown()) message_.draw(r, fe.text);
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help(), fe.help_hints);
    }

private:
    // §17.10
    static constexpr ScreenAnims kScreens[] = {
        {kBlueBackdrop, 452, -1, 453, -1},  {kRemoveBackdrop, 466, -1, 467, -1}, {kHeader, 312, -1, -1, -1},      {kRemoveTitle, 468, -1, -1, -1},
        {19469, 313, -1, -1, -1},           {19471, 317, -1, -1, -1},            {19472, 319, -1, -1, -1},        {19473, 320, -1, -1, -1},
        {19474, 321, -1, -1, -1},           {19576, 469, -1, -1, -1},            {19476, 323, -1, -1, -1},        {19577, 470, -1, -1, -1},
        {19477, 324, -1, -1, -1, kDressArrows}, {kEquipTitle, 458, -1, -1, -1},  {kPartPicture, 492, -1, -1, -1}, {kFittedTires, 497, -1, -1, -1},
        {kTirePill, 459, -1, -1, -1},       {kFittedWheels, 504, -1, -1, -1},    {kMakerList, 454, -1, -1, 455, kMakerItems.arrows},
        {kPartList, 500, -1, -1, 501, kPartItems.arrows}, {kStepList, 511, -1, -1, 512}, {kWheelRows, 509, -1, -1, 510},
        {kWheelTiles, 505, -1, -1, 506, kTileArrows}, {kGreyBackdrop, 462, -1, 463, -1}, {kScrapTitle, 461, -1, -1, -1},
        {kHowMany, 464, -1, -1, 465, kCountArrows},
    };
    enum class Window { None, Message, Ask, HowMany };

    const TextBank* bank() const { return fe_ && fe_->text ? fe_->text->bank() : nullptr; }
    u32 header() const { return mode_ == kRemove ? kRemoveTitle : kHeader; }
    u32 backdrop() const { return mode_ == kRemove ? kRemoveBackdrop : kBlueBackdrop; }
    // §17.10: a screen's texts are written once it is there, and go as it leaves; the category's name always shows
    bool quiet(u32 entry)
    {
        if (entry == header()) return false;
        return leaving(entry) || view(entry).playing(kIn) || (outside_ && !opening_.empty());
    }
    int help() const
    {
        // no help line while a window is up [C by eye: the "Equip?" screenshot], nor beside a part without a list [C: the RALLY KIT capture]
        if (window_ != Window::None || (picking() && eq_ == EquipState::Look)) return -1;
        if (mode_ == kScrap) return static_cast<int>(kScrapHelp);
        if (mode_ == kRemove) return static_cast<int>(category_ == kAll ? kRemoveAllHelp : kRemoveHelp);
        if (picking()) return static_cast<int>(list_help());
        if (category_ == kTireSection && eq_ == EquipState::Rows) return static_cast<int>(kTireRowHelp) + row_;
        return static_cast<int>(kCategoryHelp) + category_;
    }

    // ---- going from state to state ----
    // The categories or a sheet's rows. From a list, or on entering, every screen comes in; between the two only the sign does.
    void open_sheet(EquipState to, bool all)
    {
        eq_ = to;
        slide_.stop();
        cursor_frames_.deactivate();
        if (all) {
            outside_ = true;
            open(backdrop());
            open(header());
            if (category_ < kCategories) open(sheet(category_).entry);
            pulse(header_frames_, header(), mode_ == kRemove ? kRemoveFrames : kHeaderFrames, category_);
        }
        if (to == EquipState::Browse) {
            top_ = 0;
            return;
        }
        const u32 entry = sheet(category_).entry;
        if (sheet(category_).help >= 0 && mode_ == kEquipment) {
            view(entry).play(kIn2, anim(category_ == 0 ? kEngineSign : kTurboSign), false);
            wait_for(entry, kIn2);
        }
        pulse(cursor_frames_, entry, row_cursor(), row_ - top_);
    }
    i32 row_cursor() const { return category_ == kWheelSection ? kRemoveWheelCursor : kRowCursor[category_]; }
    void open_list(EquipState state, int row)
    {
        const bool all = !picking();
        eq_ = state;
        slide_.stop();
        cursor_frames_.deactivate();
        if (all) {
            outside_ = true;
            for (const u32 e : {kEquipTitle, kPartPicture}) open(e);
            if (category_ == kTireSection)
                for (const u32 e : {kFittedTires, kTirePill}) open(e);
            if (category_ == kWheelSection) open(kFittedWheels);
        }
        if (state == EquipState::Look) return;
        open(list_entry());
        pulse(cursor_frames_, list_entry(), tiles() ? kTileCursor : list_items().cursor, row);
    }
    // The list goes out before another one comes in its place.
    void leave_list(std::function<void()> then)
    {
        slide_.stop();
        if (const i32 tags = tags_of(list_entry()); tags >= 0) visible(list_entry(), tags, false);
        close(list_entry(), std::move(then));
    }
    static i32 tags_of(u32 list) { return list == kMakerList ? kMakerTags : list == kPartList ? kPartTags : list == kStepList ? kStepTags : -1; }
    void leave()
    {
        // §17: back to TUNE UP, which opens on PARTS LIBRARY's menu
        fe_->request_page(fe_->tuning_page(), true);
        leaving_ = true;
    }
    void slide(u32 entry, int step)
    {
        const bool down = step > 0;
        const int n = entry == kMakerList    ? (down ? kMakersDown : kMakersUp)
                      : entry == kPartList   ? (down ? kPartsDown : kPartsUp)
                      : entry == kWheelTiles ? (down ? kTilesRight : kTilesLeft)
                                             : (down ? kDressSlideDown : kDressSlideUp);
        slide_.start(view(entry), anim(n), step);
        blink_arrows(entry);
    }
    void move_cursor(int row) { cursor_frames_.set(row, anim(static_cast<int>(FrameCursor::kPulseAnim))); }

    // ---- what the screens show ----
    void fill(const TextBank& b)
    {
        help_.fill(b);
        if (mode_ == kScrap) {
            list_.fill(b, paints_ ? &*paints_ : nullptr, *save_);
            if (window_ == Window::HowMany) fill_how_many();
        } else if (picking()) {
            fill_picker(b);
        } else {
            fill_equipment(b);
        }
    }
    void fill_how_many()
    {
        const int owned = save_->part_count(pending_);
        put(kHowMany, kCountAsk, part_text(pending_, static_cast<int>(kScrapAsk)));
        put(kHowMany, kCountText, format_text(text(kOfCount), {TextArg::num(count_), TextArg::num(owned)}));
        put(kHowMany, kCountYes, text(kYes));
        put(kHowMany, kCountNo, text(kNo));
        visible(kHowMany, kCountArrows, !moving());
        visible(kHowMany, kCountLess, count_ > 1);
        visible(kHowMany, kCountMore, count_ < owned);
    }
    // the row that the sheet's row r shows: DRESS UP slides
    int sheet_row(int r) const { return category_ == kDressUp ? std::max(slide_.entry(top_, r, kDressRows), 0) : r; }

    // §17.3: the category's sheet filled from the current car's record, as EQUIPMENT's sections (§15.9)
    void fill_equipment(const TextBank& bank)
    {
        if (record().empty()) return;
        const bool rows = eq_ == EquipState::Rows;
        put(header(), mode_ == kRemove ? kRemoveName : kHeaderName, bank.string(kCategoryName + static_cast<u32>(category_)));
        light(header(), mode_ == kRemove ? kRemoveIcons : kHeaderIcons, rows ? category_ : -1);
        if (category_ >= kCategories) return;
        const Sheet& sh = sheet(category_);
        ScreenView& v = view(sh.entry);
        const std::vector<u8> rec = record();
        const bool turbo = rec.size() > 0xC4 && turbo_car(rec);
        auto texts = equipment_texts(bank, paints_ ? &*paints_ : nullptr, rec, turbo, category_);
        const bool wheels3 = category_ == kWheelSection && mode_ == kRemove;
        if (wheels3) texts.insert(texts.begin(), axle_name(0, kWheelSection));
        // the library's DRESS UP rows leave two parts out (part_row)
        if (category_ == kDressUp && mode_ == kEquipment && texts.size() >= 20) {
            texts.erase(texts.begin() + 18, texts.end());
            texts.erase(texts.begin() + 12, texts.begin() + 14);
        }
        const int shown = sh.shown_texts + (category_ == kDressUp ? 2 : 0); // and the row for the slide
        for (int i = 0; i < shown; ++i) {
            const std::size_t at = static_cast<std::size_t>(category_ == kDressUp ? 2 * sheet_row(i / 2) + i % 2 : i);
            if (at >= texts.size()) break;
            // the tyre and wheel sheets put a heading before each pair (texts 0, 3 on wheels; 0 on tyres)
            const bool label = category_ == 5 ? (i % 2 == 1 || i == 0) : category_ == 6 ? (wheels3 ? i == 0 || i % 3 == 1 : i % 3 == 0) : i % 2 == 0;
            const std::size_t item = v.item_by_id(sh.first_text + i);
            v.set_text(item, texts[at], label ? kLabelPalette : kValuePalette);
            if (!label) continue;
            // the tyres' and wheels' names stand at 0, 1, 3 and at 0, 3 (0, 1, 4 to take off)
            const int r = category_ == 5 ? (i + 1) / 2 : wheels3 ? (i + 2) / 3 : category_ == 6 ? 1 + i / 3 : part_row(sheet_row(i / 2));
            const bool enabled = mode_ == kRemove ? slot_part(rec, category_, r) >= 0
                                                  : slot_enabled(slot_candidates(*save_, rec, category_, r));
            v.set_property(item, kOpacityProperty, enabled ? 1.0f : kDimmed); // [C: 0x29B450's bit a row, both modes]
        }
        if (sh.help >= 0) visible(sh.entry, sh.help, rows && mode_ == kEquipment);
        if (category_ == kDressUp) {
            for (const i32 id : kDressSixth) visible(sh.entry, id, slide_.active());
            visible(sh.entry, kDressArrows, rows && !moving());
            visible(sh.entry, kDressUpArrow, top_ > 0);
            visible(sh.entry, kDressDownArrow, top_ + kDressRows < row_count());
        }
        if (!rows && row_cursor() >= 0 && (category_ != kWheelSection || wheels3))
            for (const std::size_t c : v.children(v.item_by_id(row_cursor()))) v.set_visible(c, false);
        if (sh.hidden_row >= 0) // the row's texts, its label bar (group 24) and its row bar (54) [C: 19,471's groups]
            for (const i32 id : {sh.hidden_row, 24, 54}) visible(sh.entry, id, false);
        if (sh.badge < 0) return;
        std::array<int, 6> levels{};
        const std::size_t base = category_ == 0 ? 0x0B : 0x13;
        for (std::size_t k = 0; k < levels.size(); ++k) levels[k] = rec[base + k];
        const int status = parts_set_status(static_cast<std::int8_t>(rec[0x0A]), levels, category_ == 1);
        visible(sh.entry, sh.badge, status > 0 && !v.playing(kIn)); // [C: 0x29DF20]
        if (status > 0) property(sh.entry, sh.badge, 0, status == 2 ? kCriticalSlot : kModerateSlot);
    }
    void set_byte(u32 offset, u8 value)
    {
        if (fe_->custom) fe_->set_tuned_byte(*save_, offset, value);
        else save_->set_garage_record_byte(save_->current_car(), offset, value);
    }
    std::vector<u8> record() const
    {
        if (fe_->custom) return fe_->custom->record;
        return save_ && save_->current_car() >= 0 ? save_->garage_record(save_->current_car()) : std::vector<u8>{};
    }
    // a list, or a part's picture without one, is up
    bool picking() const
    {
        return mode_ == kEquipment && eq_ != EquipState::Browse && eq_ != EquipState::Rows;
    }
    const Sheet& sheet(int category) const
    {
        return category == kWheelSection && mode_ == kRemove ? kRemoveWheels : kSheets[category];
    }
    // the ten dress-up parts' row (parts.hpp) behind the sheet's: the library has neither FULL AERO nor WINKER TUNE
    // [C: 0x29BC80]
    int part_row(int row) const { return category_ == kDressUp && mode_ == kEquipment && row >= 6 ? row + 1 : row; }
    int slot_row() const { return part_row(row_); }
    // "FRONT & REAR WHEEL", "FRONT TIRE" … [C: 0x319ED0]
    std::vector<u16> axle_name(int row, int section) const
    {
        return text(kAxles + static_cast<u32>(row)) + text(kSpace) + text(section == kWheelSection ? 2445u : kTireName);
    }
    const CarSpec* spec() const { return db_ ? db_->car(current().car) : nullptr; }
    std::vector<Step> steps_of(int category) const
    {
        const CarSpec* c = spec();
        return steps_for(category, c && (c->brake_disc[0] != 0 || c->brake_disc[1] != 0));
    }
    bool axle_or_size() const { return eq_ == EquipState::Position || eq_ == EquipState::Size; }
    bool tiles() const { return eq_ == EquipState::Pick && category_ == kWheelSection; }
    // the category of the list's parts, -1 without a list
    // (the kinds of a tyre: their first)
    int list_category() const { return pick_ids_.empty() ? -1 : decode_part(pick_ids_.front()).category; }
    // [C: 0x2A4E3C] two columns for the engine parts and the turbo parts but the turbo kit
    bool maker_columns() const
    {
        const int c = list_category();
        return (c >= 1 && c <= 3) || (c >= 6 && c <= 8);
    }
    // [C: 0x2A4E3C] the GT WING's steps have their own screen
    bool step_screen() const { return eq_ == EquipState::Design && list_category() == kGtWing; }
    u32 list_entry() const
    {
        return tiles() ? kWheelTiles : axle_or_size() ? kWheelRows : step_screen() ? kStepList : maker_columns() ? kMakerList : kPartList;
    }
    const ListScreen& list_items() const
    {
        return axle_or_size() ? kWheelRowItems : step_screen() ? kStepItems : maker_columns() ? kMakerItems : kPartItems;
    }
    u32 list_help() const
    {
        if (eq_ == EquipState::Design) return step().help;
        if (eq_ == EquipState::Position) return kPositionHelp;
        if (eq_ == EquipState::Size) return kSizeHelp;
        if (tiles()) return kDesignsHelp;
        switch (list_category()) {
        case kBonnet: case kTrunklid: return kPaintHelp;
        case kMudflap: return kColourHelp;
        case kGtWing: case kLight: return kStyleHelp;
        default: return kPickHelp;
        }
    }
    // from a step's list back to the one before it, at last to the parts; the CANARD has no list of parts
    void leave_designs()
    {
        if (chosen_.empty() && list_category() == kCanard) return open_sheet(EquipState::Rows, true);
        leave_list([this] {
            if (chosen_.empty()) return open_list(EquipState::Pick, pick_row_);
            const int row = chosen_.back();
            chosen_.pop_back();
            open_step(row);
        });
    }
    // the step that is asked now: one answer in chosen_ for each before it
    Step step() const
    {
        const std::vector<Step> all = steps_of(pick_category());
        return all.empty() ? kMufflerStep : all[std::min(chosen_.size(), all.size() - 1)];
    }
    // the category of the part whose steps are asked
    int pick_category() const { return pending_ >= 0 ? decode_part(pending_).category : list_category(); }
    // the step's row the car has, -1 while it wears no part of that kind
    int design_now(const std::vector<u8>& rec) const
    {
        const Step s = step();
        if (slot_part(rec, category_, slot_row()) < 0 || rec.size() <= s.offset) return -1;
        return is_muffler(s.category) ? rec[kDesignLow] + 3 * rec[kDesignHigh] : rec[s.offset];
    }
    // the record bytes that fit part `id`, with the steps' answers so far
    std::vector<std::pair<u32, u8>> fit_bytes(int id, const std::vector<int>& answers) const
    {
        auto bytes = fit_part_bytes(category_, slot_row(), id);
        if (const CarSpec* c = spec(); c && category_ == kWheelSection) // §17.9: the size, the stock one until it is asked
            for (int axle = 0; axle < 2; ++axle)
                if (row_ == 0 || row_ == 1 + axle)
                    bytes.push_back({0x2Cu + 4u * static_cast<u32>(axle),
                                     wheel_size((axle == 0 ? c->front : c->rear).rim_inch, eq_ == EquipState::Size ? design_cursor_ : 0)});
        const std::vector<Step> all = steps_of(decode_part(id).category);
        for (std::size_t k = 0; k < all.size() && k < answers.size(); ++k) {
            const int v = answers[k];
            if (is_muffler(all[k].category)) { // §17.6 [I: the write is the inverse of the read]
                bytes.push_back({kDesignLow, static_cast<u8>(v % 3)});
                bytes.push_back({kDesignHigh, static_cast<u8>(v / 3)});
            } else {
                bytes.push_back({all[k].offset, static_cast<u8>(v)});
            }
        }
        return bytes;
    }
    // row's part, NORMAL's too, is what the car has
    bool wears(const std::vector<u8>& rec, const std::vector<int>& fitted, int part) const
    {
        if (category_ == kTireSection || category_ == kWheelSection) // for front and rear: on either [C: 0x2A4E3C]
            return (row_ != 2 && on_axle(rec, 1, part)) || (row_ != 1 && on_axle(rec, 2, part));
        if (decode_part(part).d == 0) return slot_part(rec, category_, slot_row()) < 0;
        return std::find(fitted.begin(), fitted.end(), part) != fitted.end();
    }

    // axle 1 front, 2 rear
    bool on_axle(const std::vector<u8>& rec, int axle, int part) const
    {
        const int worn = slot_part(rec, category_, axle);
        return decode_part(part).d == 0 ? worn < 0 : worn == part;
    }

    // §17.5 the rows each sheet offers
    int row_count() const
    {
        // the library leaves FULL AERO and WINKER TUNE to the shop; they can be taken off [C]
        static constexpr int kRows[kCategories] = {3, 4, 3, 5, 2, 3, 2, 8};
        if (mode_ == kRemove && category_ == kDressUp) return 10;
        if (mode_ == kRemove && category_ == kWheelSection) return 3;
        return kRows[category_];
    }


    void handle_rows(MenuCode code)
    {
        const int step = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (step != 0) {
            const int to = row_ + step;
            if (to < 0 || to >= row_count()) return play_menu_sound(kMenuSoundRefused);
            play_menu_sound(kMenuSoundCursor);
            row_ = to;
            // DRESS UP: the cursor goes to the edge, then the rows move
            const int top = category_ == kDressUp ? std::clamp(top_, std::max(0, row_ - kDressRows + 1), row_) : 0;
            if (top != top_) slide(sheet(category_).entry, step);
            top_ = top;
            move_cursor(row_ - top_);
            return;
        }
        if (code == MenuCode::R1 && mode_ == kEquipment && (category_ == 0 || category_ == 1)) { // §24.7
            play_menu_sound(kMenuSoundConfirm);
            help_.open(category_ == 0 ? PartsHelp::Topic::Engine : PartsHelp::Topic::Turbo, *fe_->anims);
            return;
        }
        if (code != MenuCode::Confirm || !bank()) return;
        const std::vector<u8> rec = record();
        if (mode_ == kRemove) { // §17.7: the row's part, if one is fitted
            const int part = slot_part(rec, category_, slot_row());
            if (part < 0) return play_menu_sound(kMenuSoundRefused);
            play_menu_sound(kMenuSoundConfirm);
            pending_ = part;
            if (!lost_when_removed(decode_part(part).category)) return ask_remove();
            show_message(part_name(*bank(), part) + text(kWillBeLost), [this](bool on) { // [C: 0x2A2740, state 27] a warning first
                if (on) ask_remove();
            });
            return;
        }
        pick_ids_ = slot_candidates(*save_, rec, category_, slot_row());
        if (!slot_enabled(pick_ids_)) return play_menu_sound(kMenuSoundRefused); // [C: the row's bit] nothing owned, or the one part fitted
        play_menu_sound(kMenuSoundConfirm);
        if (const CarSpec* c = spec(); c && !car_takes_part(c->dress_up_parts, list_category())) { // [C: 0x31C160]
            show_message(format_text(text(kCantEquip), {TextArg::str(part_name(*bank(), pick_ids_.back()))}));
            return;
        }
        pending_ = -1;
        chosen_.clear();
        if (category_ == kTireSection) return open_kinds(0); // §17.9: the kind first
        cursor_to_fitted();
        const int cat = list_category();
        if (const auto view = car_picture(cat)) car_.start_view(*view);
        if (cat == kRallyKit || cat == kEyeLine) {
            pending_ = pick_ids_.front();
            open_list(EquipState::Look, 0);
        } else if (cat == kCanard) {
            pending_ = pick_ids_.front();
            open_step(std::max(design_now(rec), 0));
        } else {
            open_list(EquipState::Pick, pick_row_);
        }
    }

    // the list opens on the fitted part if it is in it
    void cursor_to_fitted()
    {
        const std::vector<u8> rec = record();
        const std::vector<int> fitted = fitted_parts(rec);
        pick_cursor_ = 0;
        for (std::size_t i = 0; i < pick_ids_.size(); ++i)
            if (wears(rec, fitted, pick_ids_[i])) pick_cursor_ = static_cast<int>(i);
        pick_row_ = std::min(pick_cursor_, rows_shown() - 1);
    }
    int rows_shown() const { return category_ == kWheelSection ? kTilesShown : kPickRows; }
    // what the row's list offers, of one category or (−1) of all
    std::vector<int> candidates(int category) const
    {
        std::vector<int> ids = slot_candidates(*save_, record(), category_, slot_row());
        if (category >= 0)
            std::erase_if(ids, [&](int id) { return decode_part(id).category != category; });
        return ids;
    }

    // §17.9 a tyre's kinds
    void open_kinds(int row)
    {
        pick_ids_ = candidates(-1);
        design_cursor_ = design_row_ = row;
        open_list(EquipState::Kind, row);
    }
    void handle_kind(MenuCode code)
    {
        if (move_rows(code, kKinds) || code != MenuCode::Confirm) return;
        if (candidates(kFirstKind + design_cursor_).empty()) return play_menu_sound(kMenuSoundRefused);
        play_menu_sound(kMenuSoundConfirm);
        leave_list([this] {
            pick_ids_ = candidates(kFirstKind + design_cursor_);
            cursor_to_fitted();
            open_list(EquipState::Pick, pick_row_);
        });
    }
    // §17.9 the wheels: the axle (row_ as in parts.hpp), the design, the size
    void open_position()
    {
        pick_ids_ = candidates(-1);
        view_wheels(0);
        open_list(EquipState::Position, row_);
    }
    void handle_position(MenuCode code)
    {
        design_cursor_ = design_row_ = row_;
        const bool moved = move_rows(code, 3);
        row_ = design_cursor_;
        if (moved || code != MenuCode::Confirm) return;
        play_menu_sound(kMenuSoundConfirm);
        leave_list([this] {
            pick_ids_ = candidates(-1);
            cursor_to_fitted();
            open_list(EquipState::Pick, pick_row_);
        });
    }
    int size_rows() const
    {
        const CarSpec* c = spec();
        return c ? wheel_size_rows(c->front.rim_inch, c->rear.rim_inch, row_) : 1;
    }
    void handle_size(MenuCode code)
    {
        if (move_rows(code, size_rows()) || code != MenuCode::Confirm) return;
        play_menu_sound(kMenuSoundConfirm);
        ask_equip();
    }
    // up and down a short list that doesn't scroll
    bool move_rows(MenuCode code, int n)
    {
        const int step = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (step == 0) return false;
        const int to = std::clamp(design_cursor_ + step, 0, n - 1);
        play_menu_sound(to == design_cursor_ ? kMenuSoundRefused : kMenuSoundCursor);
        design_cursor_ = design_row_ = to;
        move_cursor(to);
        return true;
    }
    // R1: both wheels, the front one, the rear one [C: states 14 and 15]
    void view_wheels(int view)
    {
        static constexpr CarView::View kWheelViews[3] = {CarView::View::Wheels, CarView::View::FrontWheel, CarView::View::RearWheel};
        wheel_view_ = view;
        car_.start_view(kWheelViews[view]);
    }

    // the list of the step that is due, the cursor on `row`
    void open_step(int row)
    {
        design_cursor_ = std::clamp(row, 0, step().rows - 1);
        design_row_ = std::min(design_cursor_, kPickRows - 1);
        open_list(EquipState::Design, design_row_);
    }
    // One step in a list that may scroll: `at` of `n`, `row` of the `shown` ones on the screen.
    void move_list(int& at, int& row, int step, int n, int shown)
    {
        const int to = std::clamp(at + step, 0, n - 1), top = at - row;
        play_menu_sound(to == at ? kMenuSoundRefused : kMenuSoundCursor);
        row = std::clamp(row + (to - at), 0, std::min(shown, n) - 1);
        at = to;
        if (at - row != top) slide(list_entry(), step);
        move_cursor(row);
    }

    void handle_pick(MenuCode code)
    {
        const MenuCode back = tiles() ? MenuCode::Left : MenuCode::Up, on = tiles() ? MenuCode::Right : MenuCode::Down;
        const int step = code == back ? -1 : code == on ? 1 : 0;
        if (step != 0) return move_list(pick_cursor_, pick_row_, step, static_cast<int>(pick_ids_.size()), rows_shown());
        if (code != MenuCode::Confirm) return;
        play_menu_sound(kMenuSoundConfirm);
        const int part = pick_ids_[static_cast<std::size_t>(pick_cursor_)];
        const std::vector<u8> rec = record();
        const PartCode code_of = decode_part(part);
        // [C: 0x29C510] an inter cooler, turbine or air cleaner above the turbo kit's level
        if (code_of.category >= 6 && code_of.category <= 8 && code_of.d > rec[0x12]) return show_message(text(kAboveKit));
        pending_ = part;
        chosen_.clear();
        if (tiles()) { // §17.9: the size, NORMAL's too
            leave_list([this] {
                design_cursor_ = design_row_ = 0;
                open_list(EquipState::Size, 0);
            });
        } else if (code_of.d > 0 && !steps_of(code_of.category).empty()) {
            // §17.6: a muffler asks its design first [C: the screenshots], the GT WING and the LIGHT theirs; NORMAL nothing
            leave_list([this] { open_step(std::max(design_now(record()), 0)); });
        } else {
            ask_equip();
        }
    }

    void handle_design(MenuCode code)
    {
        const int move = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (move != 0) return move_list(design_cursor_, design_row_, move, step().rows, kPickRows);
        if (code != MenuCode::Confirm) return;
        play_menu_sound(kMenuSoundConfirm);
        if (chosen_.size() + 1 < steps_of(pick_category()).size()) {
            leave_list([this] {
                chosen_.push_back(design_cursor_);
                open_step(std::max(design_now(record()), 0));
            });
            return;
        }
        ask_equip();
    }

    // the steps answered, and the one under the cursor
    std::vector<int> answers() const
    {
        std::vector<int> a = chosen_;
        if (eq_ == EquipState::Design) a.push_back(design_cursor_);
        return a;
    }

    // what a fitted or removed part changed goes into the garage record, and the parts it swapped into the inventory
    // [C: 0x2992C0, 0x298750]
    void store(const std::vector<u8>& before, const std::vector<u8>& after)
    {
        for (std::size_t o = 0; o < after.size() && o < before.size(); ++o)
            if (after[o] != before[o]) set_byte(static_cast<u32>(o), after[o]);
        swap_inventory(*save_, before, after);
    }

    // ---- the windows ----
    void show_message(std::vector<u16> words, std::function<void(bool)> then = {})
    {
        window_ = Window::Message;
        words_ = std::move(words);
        then_ = std::move(then);
        message_.open(fe_->anims);
    }
    void ask(std::vector<u16> question, std::function<void(bool)> then)
    {
        window_ = Window::Ask;
        words_ = std::move(question);
        then_ = std::move(then);
        answer_ = 0;
        yes_no_.open(fe_->anims);
    }
    void handle_window(MenuCode code)
    {
        const bool answers = window_ != Window::Message;
        const int more = code == MenuCode::Right ? 1 : code == MenuCode::Left ? -1 : 0;
        if (window_ == Window::HowMany && more != 0) {
            const int to = std::clamp(count_ + more, 1, save_->part_count(pending_));
            play_menu_sound(to == count_ ? kMenuSoundRefused : kMenuSoundCursor);
            count_ = to;
            return;
        }
        if (answers && (code == MenuCode::Up || code == MenuCode::Down || code == MenuCode::Back)) {
            // §7: Back only moves the cursor to NO
            play_menu_sound(code == MenuCode::Back ? kMenuSoundBack : kMenuSoundCursor);
            answer_ = code == MenuCode::Back ? 1 : 1 - answer_;
            if (window_ == Window::HowMany) window_frames_.set(answer_, anim(static_cast<int>(FrameCursor::kPulseAnim)));
            return;
        }
        if (code != MenuCode::Confirm && code != MenuCode::Back) return;
        play_menu_sound(code == MenuCode::Back ? kMenuSoundBack : kMenuSoundConfirm);
        yes_ = answers ? answer_ == 0 : code == MenuCode::Confirm;
        if (window_ == Window::HowMany) close(kHowMany, [this] { finish_window(); });
        else closing_ = window_ == Window::Ask ? yes_no_.close() : message_.close();
    }
    void finish_window()
    {
        window_ = Window::None;
        const std::function<void(bool)> then = std::move(then_);
        then_ = {};
        if (then) then(yes_);
    }

    // YES: "Equipped."; when that is read [C: 0x29CC60] the part goes into the record's bytes for that row, and the rows are
    // back, or the icons for the wheels
    void ask_equip()
    {
        const auto question = part_text(pending_, 0) + (decode_part(pending_).category == kTurboKit ? text(kAskTurboKit) : newline() + text(kEquipAsk));
        ask(question, [this](bool yes) {
            if (!yes) return;
            show_message(part_text(pending_, 0) + newline() + text(kEquipDone), [this](bool) {
                const std::vector<u8> before = record();
                std::vector<u8> after = before;
                fit_part(after, category_, slot_row(), pending_, fit_bytes(pending_, answers()));
                store(before, after);
                pending_ = -1;
                open_sheet(category_ == kWheelSection ? EquipState::Browse : EquipState::Rows, true);
            });
        });
    }

    // [C: 0x2A2740] FRONT & REAR names no part, only the row; a turbo kit has its own words
    void ask_remove()
    {
        if (!bank() || pending_ < 0) return;
        const auto question = decode_part(pending_).category == kTurboKit ? part_name(*bank(), pending_) + text(kAskRemoveKit) : removed_name() + text(kRemoveAsk);
        ask(question, [this](bool yes) {
            if (yes) show_message(removed_name() + text(kRemoveDone), [this](bool) { remove(false); });
        });
    }
    std::vector<u16> removed_name() const
    {
        const bool axles = category_ == kTireSection || category_ == kWheelSection;
        return axles && row_ == 0 ? axle_name(0, category_) : part_text(pending_, 0);
    }
    // the current car's name (string 22 + car id)
    std::vector<u16> car_name() const { return text(kCarName + static_cast<u32>(std::max(current().car, 0))); }

    void ask_remove_all()
    {
        ask(car_name() + text(kRemoveAllAsk), [this](bool yes) {
            if (yes) show_message(car_name() + text(kRemoveAllDone), [this](bool) { remove(true); });
        });
    }
    // §17.7: the row's bytes go back to NORMAL and the part back to the inventory. With nothing left the page closes.
    void remove(bool all)
    {
        const std::vector<u8> before = record();
        std::vector<u8> after = before;
        if (all) take_off_all(after);
        else take_off_part(after, category_, slot_row());
        store(before, after);
        pending_ = -1;
        if (all) leave();
        else if (fitted_parts(record()).empty()) show_message(text(kNothingFitted), [this](bool) { leave(); });
    }

    // §17.1 how many of the part, then "… was scrapped."; with no part left the page closes [C: 0x29C510, 0x29BF40]
    void ask_scrap(int part)
    {
        pending_ = part;
        count_ = 1;
        answer_ = 0;
        window_ = Window::HowMany;
        then_ = [this](bool yes) {
            if (yes) show_message(part_text(pending_, static_cast<int>(kScrapDone)), [this](bool) { scrap(); });
        };
        open(kHowMany);
        pulse(window_frames_, kHowMany, kCountCursor, answer_);
    }
    void scrap()
    {
        save_->set_part_count(pending_, save_->part_count(pending_) - count_);
        pending_ = -1;
        rebuild(true);
        bool any = false;
        for (int id = 0; id < kPartCount; ++id) any = any || save_->part_owned(id);
        if (!any) leave();
    }

    std::vector<u16> text(u32 id) const
    {
        const TextBank* bank = fe_ && fe_->text ? fe_->text->bank() : nullptr;
        return bank ? bank->string(id) : std::vector<u16>{};
    }
    // the line break the game's two-line strings start with [I: taken from string 3596]
    std::vector<u16> newline() const
    {
        const std::vector<u16> t = text(kNewlineSource);
        return t.empty() ? std::vector<u16>{} : std::vector<u16>{t.front()};
    }


    // the rows of the list on its screen, `n` of them from `top`; `fitted(i)`: row i wears the Equip tag
    template <class Text, class Fitted> void fill_rows(int n, int top, const Text& text_of, const Fitted& fitted)
    {
        const u32 entry = list_entry();
        const ListScreen& items = list_items();
        if (const i32 tags = tags_of(entry); tags >= 0) visible(entry, tags, !moving());
        for (int r = 0; r < items.rows; ++r) { // the sixth row is for the slide
            const int i = items.arrows < 0 ? r : slide_.entry(top, r, kPickRows);
            const bool shown = i >= 0 && i < n;
            visible(entry, items.bars + r, shown);
            if (items.equip >= 0) visible(entry, items.equip + r, shown && fitted(i));
            visible(entry, entry == kMakerList ? 14 + r : items.texts + r, shown); // the makers' rows have two texts
            if (shown) text_of(view(entry), r, i);
        }
        if (items.arrows < 0) return;
        visible(entry, kPickUp, top > 0);
        visible(entry, kPickDown, top + kPickRows < n);
        visible(entry, items.arrows, !moving() && n > kPickRows); // none when every part shows [C by eye]
    }

    void fill_picker(const TextBank& bank)
    {
        if (pick_ids_.empty()) return;
        put(kEquipTitle, kTitlePill, eq_ == EquipState::Kind ? bank.string(kTireName) : part_name(bank, pick_ids_.front()));
        if (eq_ == EquipState::Look) return;
        const std::vector<u8> rec = record();
        if (rec.size() < 0x40) return;
        property(kPartPicture, 0, 0, static_cast<float>(part_picture(category_ == kTireSection ? kFirstKind : list_category(), rec[0x0A])));
        if (category_ == kTireSection) fill_tires(bank, rec);
        if (category_ == kWheelSection) fill_wheels(bank, rec);
        // the parts' list keeps no dimmed names of the tyres' kinds
        for (int r = 0; r < kPartItems.rows; ++r)
            property(kPartList, kPartItems.texts + r, kOpacityProperty, 1.0f);
        if (eq_ == EquipState::Kind) {
            fill_rows(kKinds, 0,
                      [&](ScreenView& v, int r, int i) {
                          const std::size_t item = v.item_by_id(kPartItems.texts + r);
                          v.set_text(item, bank.string(kTireKinds + static_cast<u32>(i)));
                          v.set_property(item, kOpacityProperty, candidates(kFirstKind + i).empty() ? kDimmed : 1.0f);
                      },
                      [](int) { return false; });
            return;
        }
        if (eq_ == EquipState::Position) {
            fill_rows(3, 0, [&](ScreenView& v, int r, int i) { v.set_text(v.item_by_id(kWheelRowItems.texts + r), bank.string(kAxles + static_cast<u32>(i))); },
                      [](int) { return false; });
            return;
        }
        if (eq_ == EquipState::Size) {
            const std::vector<u16> space = bank.string(kSpace);
            fill_rows(size_rows(), 0,
                      [&](ScreenView& v, int r, int i) {
                          v.set_text(v.item_by_id(kWheelRowItems.texts + r),
                                     i == 0 ? bank.string(kNormalWord) + space + bank.string(kSizeWord)
                                            : format_text(bank.string(kInch), {TextArg::num(i)}) + space + bank.string(kUpWord));
                      },
                      [](int) { return false; });
            return;
        }
        if (tiles()) return;
        if (eq_ == EquipState::Design) {
            // §17.6 "TYPE n", the Equip tag on the car's design while it has such a part (0x2AF5B0 for the muffler)
            const int now = design_now(rec);
            const Step st = step();
            const i32 texts = list_items().texts;
            fill_rows(st.rows, design_cursor_ - design_row_,
                      [&](ScreenView& v, int r, int i) {
                          const auto number = [&](u32 id) { return format_text(bank.string(id), {TextArg::num(i + 1)}); };
                          v.set_text(v.item_by_id(texts + r),
                                     !st.numbered              ? bank.string(st.text + static_cast<u32>(i))
                                     : st.text == kTypeFormat ? number(kTypeFormat)
                                                               : bank.string(st.text) + bank.string(kSpace) + number(kNumber));
                      },
                      [&](int i) { return i == now; });
            return;
        }
        const std::vector<int> fitted = fitted_parts(rec);
        fill_rows(static_cast<int>(pick_ids_.size()), pick_cursor_ - pick_row_,
                  [&](ScreenView& v, int r, int i) {
                      const int part = pick_ids_[static_cast<std::size_t>(i)];
                      if (!maker_columns()) {
                          v.set_text(v.item_by_id(kPartItems.texts + r), part_value(bank, paints_ ? &*paints_ : nullptr, part));
                          return;
                      }
                      const PartCode p = decode_part(part);
                      const u32 makers = p.category <= 3 ? kEngineMakers : kTurboMakers;
                      // NORMAL has no maker, as in the parts' values [I]
                      v.set_text(v.item_by_id(kMakerText + 2 * r),
                                 p.d > 0 ? bank.string(makers + static_cast<u32>(p.c)) : std::vector<u16>{});
                      v.set_text(v.item_by_id(kLevelText + 2 * r), bank.string(part_state_string(p.category, p.d)));
                  },
                  [&](int i) { return wears(rec, fitted, pick_ids_[static_cast<std::size_t>(i)]); });
    }

    // §17.9 [C: 0x2A0D30] the axle's pill and the fitted tyres: "SPORTS TIRE" and its level, no kind for NORMAL
    void fill_tires(const TextBank& bank, const std::vector<u8>& rec)
    {
        put(kTirePill, 3, bank.string(kAxles + static_cast<u32>(row_)));
        for (int axle = 0; axle < 2; ++axle) {
            const u32 kind = rec[static_cast<std::size_t>(0x29 + 4 * axle)], level = rec[static_cast<std::size_t>(0x2A + 4 * axle)];
            put(kFittedTires, 2 * axle, level > 0 ? bank.string(2493 + kind) + bank.string(kSpace) + bank.string(2497) : std::vector<u16>{});
            put(kFittedTires, 2 * axle + 1, bank.string(part_state_string(24, static_cast<int>(level))), kLabelPalette);
        }
    }
    // §17.9 [C: 0x29EF20] the fitted wheels, and the designs: eight tiles, the ninth for the slide
    void fill_wheels(const TextBank& bank, const std::vector<u8>& rec)
    {
        const PaintTable* paints = paints_ ? &*paints_ : nullptr;
        for (int axle = 0; axle < 2; ++axle)
            put(kFittedWheels, axle, wheel_text(bank, paints, rec[static_cast<std::size_t>(0x2B + 4 * axle)]));
        visible(kFittedWheels, kChangeView, eq_ != EquipState::Position);
        if (!tiles()) return;
        ScreenView& v = view(kWheelTiles);
        const int n = static_cast<int>(pick_ids_.size()), top = pick_cursor_ - pick_row_;
        for (int r = 0; r < kTileItems; ++r) {
            const std::size_t item = v.item_by_id(kTile + r);
            const int i = slide_.entry(top, r, kTilesShown);
            const bool shown = i >= 0 && i < n;
            v.set_visible(item, shown);
            v.set_visible(v.item_by_id(kTileBack + r), shown);
            if (!shown) continue;
            const int wheel = decode_part(pick_ids_[static_cast<std::size_t>(i)]).d;
            v.set_property(item, 0, wheel > 0 ? static_cast<float>(wheel - 1) : kNormalTile);
        }
        const int part = pick_ids_[static_cast<std::size_t>(pick_cursor_)];
        v.set_text(v.item_by_id(kTileName), part_value(bank, paints, part));
        const bool front = on_axle(rec, 1, part), rear = on_axle(rec, 2, part);
        v.set_visible(v.item_by_id(kTileEquip), front || rear);
        v.set_visible(v.item_by_id(kTileFront), front);
        v.set_visible(v.item_by_id(kTileRear), rear);
        v.set_visible(v.item_by_id(kTileArrows), !moving());
        v.set_visible(v.item_by_id(kTileLeft), top > 0);
        v.set_visible(v.item_by_id(kTileRight), top + kTilesShown < n);
    }

    // §17.8: the picture beside the list. A muffler: the parts list shows TYPE 1 whatever the car wears, in the colours
    // of the level under the cursor; the design list the TYPE under the cursor [C: five GS dumps]. Parts one can see: the
    // car wearing the part (and the design) under the cursor [C: ten captures].
    void draw_picture(GameContext& ctx, int car)
    {
        if (eq_ == EquipState::Position && db_) { // §17.9: the car as it is
            draw_car(ctx, car, record(), false);
            return;
        }
        const int part = eq_ == EquipState::Kind ? -1 : pictured_part();
        if (part < 0) return draw_part(ctx);
        const PartCode code = decode_part(part);
        if (is_muffler(code.category)) {
            if (code.d == 0) return; // what NORMAL shows isn't traced
            const int design = eq_ == EquipState::Design ? design_cursor_ : 0;
            muffler_.show_muffler(ctx, car, design, code.d >= 4);
            muffler_.draw(ctx, 0, 0, 640, 448);
        } else if (db_ && (car_picture(code.category) || category_ == kWheelSection)) {
            draw_car(ctx, car, record_with_part(), code.category == kLight); // the LIGHT list alone has them on [C: 0x367940, two captures]
        } else {
            draw_part(ctx);
        }
    }
    // the drawing of the part, for those that don't show on the car [C: 0x2A3FB0]
    void draw_part(GameContext& ctx) { view(kPartPicture).draw(ctx.renderer, nullptr); }
    // the part whose question is open, else the one under the cursor; -1 for none
    int pictured_part() const
    {
        if (eq_ == EquipState::Design || eq_ == EquipState::Look || eq_ == EquipState::Size) return pending_;
        return pick_cursor_ < static_cast<int>(pick_ids_.size()) ? pick_ids_[static_cast<std::size_t>(pick_cursor_)] : -1;
    }
    // the car's record wearing that part (0x187110: the part's own bytes only)
    std::vector<u8> record_with_part() const
    {
        std::vector<u8> rec = record();
        if (const int part = pictured_part(); part >= 0)
            for (const auto& [offset, value] : fit_bytes(part, answers()))
                if (offset < rec.size()) rec[offset] = value;
        return rec;
    }
    void draw_car(GameContext& ctx, int car, const std::vector<u8>& rec, bool lamps)
    {
        const SaveState::GarageCar g = current();
        CarTuning tuning = car_tuning(rec);
        tuning.lamps = lamps;
        car_.show(ctx, *db_, car, g.colour >= 0 ? g.colour : -1, tuning);
        car_.draw(ctx, 0, 0, 640, 448);
    }

    // the car has a turbo: the database's aspiration, or a fitted bolt-on turbo (0x31C380)
    bool turbo_car(const std::vector<u8>& rec) const
    {
        const int id = static_cast<std::int16_t>(rec[8] | rec[9] << 8);
        return (db_ && db_->car(id) && db_->car(id)->aspiration != 0) || rec[0x11] != 0;
    }

    SaveState::GarageCar current() const
    {
        const std::vector<u8> rec = record();
        return rec.empty() ? SaveState::GarageCar{} : SaveState::record_car(rec);
    }
    std::vector<int> current_fitted() const
    {
        const std::vector<u8> rec = record();
        return rec.empty() ? std::vector<int>{} : fitted_parts(rec);
    }
    void rebuild(bool keep) { list_.build(*save_, current_fitted(), keep); }
    // "{name} {value}" and one of the window's strings (they start on a new line) [I: the layout]
    std::vector<u16> part_text(int part, int tail) const
    {
        const TextBank* bank = fe_ && fe_->text ? fe_->text->bank() : nullptr;
        if (!bank) return {};
        std::vector<u16> t = part_name(*bank, part);
        for (const auto& piece : {bank->string(kSpace), part_value(*bank, paints_ ? &*paints_ : nullptr, part),
                                  tail > 0 ? bank->string(static_cast<u32>(tail)) : std::vector<u16>{}})
            t.insert(t.end(), piece.begin(), piece.end());
        return t;
    }

    void handle(MenuCode code)
    {
        // a slide ends at once, so that what is chosen is what shows
        if (slide_.active() && (code == MenuCode::Back || code == MenuCode::Confirm)) {
            slide_.stop();
            if (bank()) fill(*bank());
        }
        if (mode_ == kScrap) {
            if (code == MenuCode::Back) {
                play_menu_sound(kMenuSoundBack);
                leave();
            } else if (!list_.handle(code) && code == MenuCode::Confirm && list_.current() >= 0) {
                play_menu_sound(kMenuSoundConfirm);
                ask_scrap(list_.current());
            }
            return;
        }
        if (eq_ == EquipState::Browse) return handle_categories(code);
        if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            return back();
        }
        if (code == MenuCode::R1 && (tiles() || eq_ == EquipState::Size)) return view_wheels((wheel_view_ + 1) % 3); // no sound [C: 0x29BE10]
        switch (eq_) {
        case EquipState::Browse: break;
        case EquipState::Rows: return handle_rows(code);
        case EquipState::Kind: return handle_kind(code);
        case EquipState::Position: return handle_position(code);
        case EquipState::Pick: return handle_pick(code);
        case EquipState::Size: return handle_size(code);
        case EquipState::Design: return handle_design(code);
        case EquipState::Look:
            if (code != MenuCode::Confirm) return;
            play_menu_sound(kMenuSoundConfirm);
            return ask_equip();
        }
    }
    void back()
    {
        switch (eq_) {
        case EquipState::Design: return leave_designs();
        case EquipState::Size: return leave_list([this] { open_list(EquipState::Pick, pick_row_); });
        case EquipState::Rows: return open_sheet(EquipState::Browse, false);
        case EquipState::Position: return open_sheet(EquipState::Browse, true);
        case EquipState::Pick:
            if (tiles()) return leave_list([this] { open_position(); });
            if (category_ == kTireSection) return leave_list([this] { open_kinds(std::max(list_category() - kFirstKind, 0)); });
            break;
        default: break;
        }
        open_sheet(EquipState::Rows, true);
    }
    // §17.3: left / right through the eight categories (nine with ALL to take off) [C by eye: the screenshots]
    void handle_categories(MenuCode code)
    {
        const int categories = mode_ == kRemove ? kCategories + 1 : kCategories;
        const int step = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        if (step != 0) {
            const int to = category_ + step;
            if (to < 0 || to >= categories) return play_menu_sound(kMenuSoundRefused);
            play_menu_sound(kMenuSoundCursor);
            category_ = to;
            header_frames_.set(category_, anim(static_cast<int>(FrameCursor::kPulseAnim)));
            if (category_ < kCategories) open(sheet(category_).entry, false);
            return;
        }
        // nothing else is taken while the sheet comes in [C: 0x29D6A0]
        if (category_ < kCategories && view(sheet(category_).entry).playing(kIn)) return;
        if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            return leave();
        }
        if (code != MenuCode::Confirm) return;
        // §17.5: down into the sheet's rows (turbo parts need a turbo)
        if (category_ == 1 && !turbo_car(record())) return play_menu_sound(kMenuSoundRefused);
        play_menu_sound(kMenuSoundConfirm);
        if (category_ == kAll) return ask_remove_all(); // §17.7: ALL asks once for the whole car
        row_ = top_ = 0;
        if (category_ == kWheelSection && mode_ == kEquipment) open_position(); // §17.9: no rows on the sheet
        else open_sheet(EquipState::Rows, false);
    }

    SaveState* save_ = nullptr;
    PartsList list_;
    PartsHelp help_;
    RowSlide slide_;
    std::optional<CarDatabase> db_;
    std::optional<PaintTable> paints_;
    CarView muffler_{"parts-muffler"}, car_{"parts-car", kGarageStudioEntry};
    HudHeader hud_;
    Dialog yes_no_, message_;
    MenuCodeReader reader_;

    int mode_ = kScrap;
    EquipState eq_ = EquipState::Browse;
    int category_ = 0, row_ = 0;
    int top_ = 0;               // DRESS UP's first row on the sheet
    std::vector<int> pick_ids_; // the parts of the list
    int pick_cursor_ = 0, pick_row_ = 0, design_cursor_ = 0, design_row_ = 0; // of all, and on the screen
    std::vector<int> chosen_;   // the steps answered before the one on the screen
    int pending_ = -1;          // the part being fitted, taken off or scrapped
    int count_ = 1;             // how many to scrap
    int wheel_view_ = 0;        // R1's: both, front, rear

    Window window_ = Window::None;
    int answer_ = 0; // 0 YES, 1 NO
    std::vector<u16> words_;
    std::function<void(bool)> then_; // what follows a window: YES, or a message read with Confirm
    bool yes_ = false, closing_ = false, leaving_ = false, loaded_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_parts_library_page() { return std::make_unique<PartsLibraryPage>(); }

} // namespace txrd2r
