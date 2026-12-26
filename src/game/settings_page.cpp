// Page 38: TUNE UP's SETTINGS (docs/specs/frontend.md §19): the four categories POWERTRAIN, SUSPENSION, ALIGNMENT and
// OTHERS, POWERTRAIN's three items, and the slider sheets that change the current car's set-up (record +0x40 … +0x6A)
// with OK / CANCEL / DEFAULT, each row with its R1 HELP.
//
// The port's own (§19.7, not with --no-extras): SUSPENSION and ALIGNMENT show two rows at a time with the car over them as the
// values make it, and ALIGNMENT has WHEEL OFFSET, which only moves the wheels that are drawn.
//
// PLACEHOLDER, tracked in frontend.md §19: the values the game forces on a rival's car aren't set.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/car_view.hpp"
#include "game/front_end.hpp"
#include "game/gearing.hpp"
#include "game/parts.hpp"
#include "game/tuned_spec.hpp"
#include "input/menu_code.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace txrd2r {

namespace {

// §19.1 screens: the backdrop, the category bar, POWERTRAIN's items, the "R1 HELP" badge and the help page
constexpr u32 kBackdrop = 19693, kBar = 19694, kItems = 19695, kBadge = 19697, kHelp = 19698;
constexpr i32 kBarName = 14, kBarFrames = 18, kItemFrames = 28, kHelpBody = 6, kHelpTitle = 7;
constexpr u32 kFirstCategory = 2895, kFirstCategoryHelp = 2899, kFirstItem = 2903, kFirstItemHelp = 2906;
constexpr u32 kOk = 792, kButtonHelp = 2918, kFront = 796, kRear = 797, kOn = 798, kBlank = 814;
constexpr u32 kNumber = 806, kMillimetres = 790, kPercent = 789, kAngle = 791, kNegativeAngle = 2993, kRatio = 2965,
              kSpeed = 1030, kFirstGear = 2958;
constexpr i32 kXProperty = 2, kYProperty = 3, kScaleProperty = 12, kOpacityProperty = 15;
constexpr float kDimmed = 0.3f;
constexpr u32 kPulseArrows = 584, kPulseSwitch = 585;

// §19.5: the help page's composed text
constexpr u32 kHelpGear = 2967, kHelpTorqueFront = 2968, kHelpTorqueRear = 2969, kHelpLsdFront = 2970, kHelpLsdRear = 2971,
              kHelpWing = 2982, kHelpBalance = 2984, kNeedsPart = 2987, kNeedsPartEnd = 2988, kNeedsFourWheelDrive = 2994,
              kNeedsWingEnd = 2995, kSpecialCar = 2996, kRivalCar = 2997, kTorqueRearOnFf = 2998, kLsdRearOnFf = 3002;
constexpr int kTransmissionPart = 519, kLsdPart = 531, kLsdKindStep = 4, kSuspensionPart = 543, kWingPart = 608;

// Record bytes
constexpr u32 kTransmission = 0x20, kLsdKind = 0x22, kLsdLevel = 0x23, kSuspensionLevel = 0x24, kWing = 0x39, kState = 0xC4;
constexpr int kRivalState = 3, kSpecialDbCar = 2, kSplitSystem = 3;

enum class Format { Number, Millimetres, Height, Percent, Camber, Balance, Switch, Gear, Offset };
// How far a row may move (frontend.md §19.2a, the constructor 0x2EFB10) [C]:
//   Suspension ±L, Toe ±2L, Camber −2L…0 with L = record +0x24 (the SUSPENSION part's level; 0 locks the rows);
//   LsdFront / LsdRear 0…5 / 7 / 10 by record +0x23 (the LSD's level; 0 locks them), and only the driven axle's row
//   (0x31DE90, car database +0x2F6: FF front, FR / MR / RR rear, 4WD both); Wing only with a GT WING (record +0x39).
//   OTHERS (+0xD8 / +0xDC / +0xE0): brakes, hand brake, TCS and ABS unless the record's state (+0xC4) is 3; STEERING
//   always; TORQUE BALANCE (switch and ratio) only when the state isn't 3, database +0x2E0 isn't 2 and database
//   +0x164 (the 4WD system) is 3. Gear by the ratios themselves (gearing.hpp).
enum class Limit { Suspension, Toe, Camber, LsdFront, LsdRear, Wing, Others, Steering, Balance, Gear, Offset };

// One row (§19.3): the record byte, its range, how it's shown, and the screen's items for it. A switch has no slider.
struct Row {
    u32 offset;
    int min, max, fallback; // fallback: what DEFAULT writes [C: 0x2E4F60]
    Format format;
    i32 label, value;       // texts: FRONT / REAR (-1: none) and the value
    i32 now, saved, range;  // the current and saved markers, and the bar of where the row may go
    u32 help;
    u32 title, body;        // R1 HELP
    Limit limit;
};
struct SheetAnims {
    u32 in, out;
    std::array<u32, 2> forward{}, back{}; // from page n to the next one, and back
};
// Ours: the rows shown in twos beside the car. A pair is a few items, moved as they are to where the last pair of a sheet stands.
struct Pair {
    std::vector<i32> items;
    float first_row;       // where its rows stand on the sheet
    bool offset = false;   // WHEEL OFFSET: TOE's items once more, with a scale and words of its own
};
struct Sheet {
    u32 entry;
    std::vector<std::pair<i32, u32>> labels; // the rows' titles
    std::vector<Row> rows;
    std::array<i32, 3> buttons;
    i32 frames;                  // the cursor's group: a child per row, then the buttons
    i32 texts;                   // the group whose child n is row n's texts: dimmed when the row is locked
    SheetAnims anims;
    std::vector<int> pages{0};   // the first row of each page
    i32 arrows = -1;             // the up / down arrows
    i32 dimmed_markers = -1;     // the group of the saved markers, where they're dimmed too
    i32 switch_on = -1, switch_off = -1, switch_texts = -1, switch_pulse = -1;
    std::vector<Pair> pairs{};   // none: the sheet as the game has it
    int frame_rows = 0;          // the rows with a child in `frames`, where a pair is used twice
};

// Marker x: 360 px for a row's whole range (0x2E9F90 and the other sheets), 356 for a ratio of 8 (0x2EC5C0)
float marker_x(const Row& r, int v)
{
    if (r.format == Format::Gear) return 356.0f * (static_cast<float>(v) / 1000.0f) / 8.0f - 4.0f;
    return 360.0f * static_cast<float>(v - r.min) / static_cast<float>(r.max - r.min) - 4.0f;
}

// WHEEL OFFSET's words
constexpr const char *kOffsetName = "WHEEL OFFSET", *kOffsetLabel = "OFFSET", *kOffsetLine = "Move the front/rear wheels out or in.",
                     *kOffsetHelp = "Sets how far out the wheels stand under the car.\n"
                                    "OUT moves them toward the fenders and past them,\n"
                                    "IN tucks them under the body.\n\n"
                                    "This changes the car's looks only, not its handling.";
constexpr float kPairTop = 272;     // where the first of the two rows stands
constexpr float kOffScreen = 2000;  // far below everything
constexpr float kCarTop = -52;      // the car's picture, 640x448, over the rows
constexpr int kShadeTop = 246, kShadeFull = 264, kShadeEnd = 390; // the floor under the rows is darkened as far as this, for the scale's
constexpr u8 kShadeGrey = 140, kShade = 180;                      // white figures
constexpr float kLastPage = 344;    // how much lower SUSPENSION has its buttons
constexpr float kMarkY = 256;       // of the scale's figures

constexpr int kSuspension = 0, kAlignment = 1, kOthers = 2, kTorque = 3, kLsd = 4, kGear = 5;

// The two sheets with the car: four pairs of SUSPENSION, and ALIGNMENT's two with WHEEL OFFSET after them.
void put_beside_car(std::vector<Sheet>& s)
{
    const auto range = [](i32 from, int n) {
        std::vector<i32> v;
        for (i32 i = from; i < from + n; ++i) v.push_back(i);
        return v;
    };
    const auto pair = [&](const Sheet& sh, i32 first_row, std::vector<i32> scale, i32 label, i32 texts, i32 bars, float y) {
        Pair p{std::move(scale), y};
        p.items.push_back(label);
        for (const i32 i : range(first_row, 2)) {
            const Row& r = sh.rows[static_cast<std::size_t>(i)];
            for (const i32 item : {r.now, r.saved, r.range, texts + i, bars + i}) p.items.push_back(item);
        }
        return p;
    };
    Sheet& susp = s[kSuspension];
    constexpr std::array<float, 4> kRows{136, 232, 480, 576};
    for (int i = 0; i < 4; ++i) {
        Pair p = pair(susp, 2 * i, range(2 + 3 * i, 3), 14 + i, 37, 167, kRows[static_cast<std::size_t>(i)]);
        for (const i32 frame : range(100 + 2 * i, 2)) p.items.push_back(frame);
        susp.pairs.push_back(std::move(p));
    }
    susp.pages = {0, 2, 4, 6};
    Sheet& align = s[kAlignment];
    align.pairs = {pair(align, 0, range(0, 3), 5, 18, 92, 136), pair(align, 2, range(3, 2), 6, 18, 92, 232)};
    for (int i = 0; i < 2; ++i)
        for (const i32 frame : range(57 + 2 * i, 2)) align.pairs[static_cast<std::size_t>(i)].items.push_back(frame);
    align.pairs.push_back(align.pairs[0]);
    align.pairs.back().offset = true;
    align.frame_rows = 4;
    align.pages = {0, 2, 4};
    for (u32 i = 0; i < 2; ++i) {
        Row r = align.rows[i];
        r.offset = CarTuning::kOffsetByte + i;
        r.min = -CarTuning::kMostOffset;
        r.max = CarTuning::kMostOffset;
        r.format = Format::Offset;
        r.limit = Limit::Offset;
        align.rows.push_back(r);
    }
}

std::vector<Sheet> make_sheets()
{
    std::vector<Sheet> s;
    // SUSPENSION, 19,700 (0x2E9F90): spring rate, damper, stabilizer −5…+5, ride height −5…+5 shown ×6 mm
    {
        Sheet sh{19700, {{14, 2921}, {15, 2922}, {16, 2923}, {17, 2924}}, {}, {34, 35, 36}, 182, 180,
                 {815, 816, {817}, {818}}, {0, 4}, 185};
        for (int i = 0; i < 8; ++i) {
            const u32 pair = static_cast<u32>(i / 2);
            sh.rows.push_back(Row{0x5C + static_cast<u32>(i), -5, 5, 0, i >= 6 ? Format::Height : Format::Number,
                                  18 + 2 * i, 19 + 2 * i, 48 + i, 56 + i, 64 + i, 2909 + pair, 2921 + pair, 2974 + pair,
                                  Limit::Suspension});
        }
        s.push_back(std::move(sh));
    }
    // ALIGNMENT, 19,701 (0x2E91E0): toe −10…+10 mm, camber −10…0 in quarter degrees
    {
        Sheet sh{19701, {{5, 2927}, {6, 2928}}, {}, {15, 16, 17}, 103, 101, {819, 820}};
        for (int i = 0; i < 4; ++i) {
            const u32 pair = static_cast<u32>(i / 2);
            sh.rows.push_back(Row{0x58 + static_cast<u32>(i), -10, i < 2 ? 10 : 0, 0,
                                  i < 2 ? Format::Millimetres : Format::Camber, 7 + 2 * i, 8 + 2 * i, 25 + i, 29 + i,
                                  33 + i, 2913 + pair, 2927 + pair, 2978 + pair, i < 2 ? Limit::Toe : Limit::Camber});
        }
        s.push_back(std::move(sh));
    }
    // OTHERS, 19,702 (0x2E7C60): brakes 0…10, hand brake −5…+5 as 100 + 10v %, wing 0…10, steering −5…+5,
    // torque balance ON / OFF and 0…20, traction control and ABS 0…10
    {
        Sheet sh{19702,
                 {{20, 2937}, {21, 2938}, {22, 2939}, {23, 2940}, {24, 2942}, {25, 2943}, {26, 2944}},
                 {},
                 {39, 40, 41},
                 200,
                 198,
                 {821, 822, {823, 825}, {824, 826}},
                 {0, 4, 7},
                 203};
        sh.rows = {
            Row{0x64, 0, 10, 5, Format::Number, 27, 28, 56, 65, 75, 2945, 2937, 2980, Limit::Others},
            Row{0x65, 0, 10, 5, Format::Number, 29, 30, 57, 66, 76, 2945, 2937, 2980, Limit::Others}, // [C: 0x2E4F60]
            Row{0x66, -5, 5, 0, Format::Percent, -1, 31, 58, 67, 77, 2946, 2938, 2981, Limit::Others},
            Row{0x6A, 0, 10, 0, Format::Number, -1, 32, 59, 68, 78, 2947, 2939, kHelpWing, Limit::Wing},
            Row{0x67, -5, 5, 0, Format::Number, -1, 33, 60, 69, 79, 2948, 2940, 2983, Limit::Steering},
            Row{0x68, 0, 1, 0, Format::Switch, -1, -1, -1, -1, -1, 2949, 2942, kHelpBalance, Limit::Balance},
            Row{0x69, 0, 20, 10, Format::Balance, -1, 36, 62, 72, 80, 2949, 2942, kHelpBalance, Limit::Balance},
            Row{0x56, 0, 10, 3, Format::Number, -1, 37, 63, 73, 81, 2950, 2943, 2985, Limit::Others},
            Row{0x57, 0, 10, 7, Format::Number, -1, 38, 64, 74, 82, 2951, 2944, 2986, Limit::Others},
        };
        sh.switch_on = 70;
        sh.switch_off = 71;
        sh.switch_texts = 34;
        sh.switch_pulse = 61;
        s.push_back(std::move(sh));
    }
    // INITIAL TORQUE, 19,699 (0x2EBD70) and LSD RATIO, 19,703 (0x2EB570): front / rear 0…10
    s.push_back(Sheet{19699,
                      {{3, 2904}},
                      {Row{0x52, 0, 10, 2, Format::Number, 4, 5, 16, 18, 20, 2907, 2904, kHelpTorqueFront, Limit::LsdFront},
                       Row{0x53, 0, 10, 2, Format::Number, 6, 7, 17, 19, 21, 2907, 2904, kHelpTorqueRear, Limit::LsdRear}},
                      {8, 9, 10},
                      73,
                      71,
                      {813, 814}});
    s.back().dimmed_markers = 23;
    s.push_back(Sheet{19703,
                      {{15, 2905}},
                      {Row{0x54, 0, 10, 2, Format::Number, 0, 1, 16, 18, 20, 2908, 2905, kHelpLsdFront, Limit::LsdFront},
                       Row{0x55, 0, 10, 2, Format::Number, 2, 3, 17, 19, 21, 2908, 2905, kHelpLsdRear, Limit::LsdRear}},
                      {4, 5, 6},
                      73,
                      69,
                      {828, 829}});
    s.back().dimmed_markers = 23;
    // GEAR RATIO, 19,696 (0x2EC5C0): gears 1–6 and FINAL, in thousandths
    {
        Sheet sh{19696, {}, {}, {14, 15, 16}, 132, 130, {805, 806}};
        for (int i = 0; i < kGearRows; ++i)
            sh.rows.push_back(Row{gear_record_offset(i), 0, 8000, 0, Format::Gear, 2 * i, 2 * i + 1, 35 + i, 42 + i, 49 + i,
                                  2966, 2903, kHelpGear, Limit::Gear});
        s.push_back(std::move(sh));
    }
    return s;
}

// The page's states without the row being edited: the bar, POWERTRAIN's items, a sheet's page, the help over it
enum class Stage { Bar, Items, Sheet, Help };
enum class Phase { Opening, Steady, Closing };

class SettingsPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        sheets_ = make_sheets();
        beside_car_ = fe.extras != nullptr;
        if (beside_car_) put_beside_car(sheets_);
        std::string error;
        const auto load = [&](u32 entry, std::vector<ScreenView>& to) {
            auto v = ScreenView::load(ctx.vfs, entry, &error);
            if (v) to.push_back(std::move(*v));
            else TXRD2R_LOG_ERROR("settings screen %u: %s", entry, error.c_str());
            return v.has_value();
        };
        std::vector<ScreenView> screens;
        for (const u32 e : {kBackdrop, kBar, kItems, kBadge, kHelp})
            if (!load(e, screens)) return;
        for (const Sheet& sh : sheets_)
            if (!load(sh.entry, sheet_views_)) return;
        for (std::size_t i = 0; beside_car_ && i < sheets_.size(); ++i) {
            for (const Pair& p : sheets_[i].pairs)
                for (const i32 id : p.items) {
                    const std::size_t item = sheet_views_[i].item_by_id(id);
                    places_[i].try_emplace(id, sheet_views_[i].property(item, kYProperty));
                }
        }
        if (beside_car_) set_up_arrows(ctx.vfs);
        db_ = CarDatabase::load(ctx.vfs, &error);
        if (!db_) TXRD2R_LOG_ERROR("car database: %s", error.c_str());
        const std::vector<u8> driven = record();
        const int id = SaveState::record_car(driven).car;
        if (db_ && !driven.empty()) spec_ = db_->car(id);
        // database +0x164 (the 4WD system, int) and +0x2E0, read raw as the original does (0x186610)
        if (const auto raw = ctx.vfs.load(kCarDbEntry, &error); raw && !driven.empty()) {
            const std::size_t at = static_cast<std::size_t>(std::max(id, 0)) * kCarRecordSize;
            if (at + kCarRecordSize <= raw->size()) {
                db_4wd_ = static_cast<int>((*raw)[at + 0x164] | (*raw)[at + 0x165] << 8 | (*raw)[at + 0x166] << 16 |
                                           static_cast<u32>((*raw)[at + 0x167]) << 24);
                db_kind_ = (*raw)[at + 0x2E0];
            }
        }
        screens_ = std::move(screens);
        hud_.load(ctx.vfs);
        frames_.attach(&screens_[kBarScreen], kBarFrames);
        item_frames_.attach(&screens_[kItemScreen], kItemFrames);
        screens_[kBackScreen].play(kIn, anim(797), false);
        screens_[kBackScreen].play(kLoop, anim(798), true);
        opening_.push_back({&screens_[kBackScreen], kIn});
        open(Stage::Bar, 0);
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Steady && !leaving_) {
            switch (stage_) {
            case Stage::Bar: handle_bar(code); break;
            case Stage::Items: handle_items(code); break;
            case Stage::Sheet:
                if (editing_) handle_edit(code);
                else handle_sheet(code);
                break;
            case Stage::Help:
                if (code == MenuCode::Confirm || code == MenuCode::Back) {
                    play_menu_sound(kMenuSoundBack);
                    go(Stage::Sheet, page_);
                }
                break;
            }
        }
        advance();
        if (paired() && (stage_ == Stage::Sheet || stage_ == Stage::Help)) {
            place_pair();
            show_car(ctx);
        }
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) fill(*bank);
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        screens_[kBackScreen].draw(r, fe.text);
        if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr);
        hud_.draw(r, fe.text);
        const bool help = stage_ == Stage::Help;
        if (help) screens_[kHelpScreen].draw(r, fe.text);
        // The sheet stays behind the help until it has opened, and is back as it closes (0x2EF850)
        if (stage_ == Stage::Sheet || (help && phase_ != Phase::Steady)) {
            if (paired()) draw_car(ctx);
            view().draw(r, fe.text);
            if (paired() && phase_ == Phase::Steady) draw_beside_car(r, fe.text);
            if (!help && help_text().body != 0) screens_[kBadgeScreen].draw(r, fe.text);
        } else if (!help) {
            screens_[kBarScreen].draw(r, fe.text);
            if (stage_ == Stage::Items) screens_[kItemScreen].draw(r, fe.text);
        }
        if (!fe.help_bar) return;
        if (stage_ == Stage::Sheet && phase_ == Phase::Steady && !on_buttons() && sheet().rows[static_cast<std::size_t>(row_)].limit == Limit::Offset)
            fe.help_bar->draw(r, fe.text, ascii_to_glyphs(kOffsetLine), fe.help_hints);
        else fe.help_bar->draw(r, fe.text, help_message(), fe.help_hints);
    }

private:
    enum Screen : std::size_t { kBackScreen, kBarScreen, kItemScreen, kBadgeScreen, kHelpScreen };
    // Animation tracks: in, out / a loop, a page's slide, the pulses
    static constexpr std::size_t kIn = 0, kOut = 1, kLoop = 1, kBadgeLoop = 2, kHelpLoop = 2, kSlide = 3, kMarkerPulse = 13,
                                 kArrowPulse = 5, kSwitchPulse = 6;
    struct Track {
        ScreenView* screen;
        std::size_t slot;
    };

    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    const Sheet& sheet() const { return sheets_[static_cast<std::size_t>(sheet_)]; }
    ScreenView& view() { return sheet_views_[static_cast<std::size_t>(sheet_)]; }
    std::vector<u8> record() const
    {
        return fe_->tuned_record(save_);
    }
    int record_byte(u32 offset) const
    {
        const std::vector<u8> rec = record();
        return rec.size() > offset ? static_cast<int>(rec[offset]) : 0;
    }

    // --- The car over a pair of rows (§19.7) ---

    bool paired() const { return !sheet().pairs.empty(); }
    const Pair& pair() const { return sheet().pairs[static_cast<std::size_t>(page_)]; }
    // The pair that is on goes to its place, the others go off the screen, where no tap finds them either.
    void place_pair()
    {
        ScreenView& v = view();
        const auto& home = places_[static_cast<std::size_t>(sheet_)];
        for (const auto& [id, y] : home) v.set_property(v.item_by_id(id), kYProperty, kOffScreen);
        for (const i32 id : pair().items) v.set_property(v.item_by_id(id), kYProperty, home.at(id) + kPairTop - pair().first_row);
        if (sheet_ == kSuspension)
            for (const auto& [id, y] : {std::pair{45, 565.0f}, {46, 565.0f}, {47, 565.0f}, {108, 560.0f}, {109, 560.0f}, {110, 560.0f}, {184, 696.0f}})
                v.set_property(v.item_by_id(id), kYProperty, y - kLastPage);
        if (sheet_ != kAlignment) return;
        // WHEEL OFFSET has IN on the left and OUT on the right, and figures of its own
        const bool offset = pair().offset;
        for (const i32 id : {0, 1, 2})
            if (offset) v.set_property(v.item_by_id(id), kYProperty, kOffScreen);
        for (const i32 out : {64, 71}) {
            v.set_property(v.item_by_id(out), kXProperty, offset ? 512.0f : 192.0f);
            v.set_property(v.item_by_id(out + 1), kXProperty, offset ? 192.0f : 520.0f);
        }
    }
    // The car with the sheet's values on it, saved or not
    void show_car(GameContext& ctx)
    {
        std::vector<u8> rec = record();
        if (!db_ || rec.size() < SaveState::kCarRecordBytes) return;
        for (int i = 0; i < rows(); ++i)
            rec[sheet().rows[static_cast<std::size_t>(i)].offset] = static_cast<u8>(values_[static_cast<std::size_t>(i)] & 0xFF);
        const SaveState::GarageCar g = SaveState::record_car(rec);
        car_.show(ctx, *db_, g.car, g.colour >= 0 ? g.colour : -1, car_tuning(rec));
        car_.turn();
    }
    // The front wheels for a front row, the rear ones for a rear row; the buttons leave it as it is
    void look_at_row()
    {
        if (paired() && !on_buttons()) car_.glide_to(row_ % 2 == 0 ? CarView::View::StanceFront : CarView::View::StanceRear);
    }
    // SUSPENSION's own two arrows, on both sheets
    void set_up_arrows(const Vfs& vfs)
    {
        arrows_ = ScreenView::load(vfs, sheets_[kSuspension].entry, nullptr);
        if (!arrows_) return;
        for (const i32 id : {186, 187}) arrows_->set_visible(arrows_->item_by_id(id), false);
        const std::size_t both = arrows_->item_by_id(185);
        arrows_->set_property(both, kXProperty, 608);
        arrows_->set_property(both, kYProperty, 184);
        arrows_->set_property(arrows_->item_by_id(1), kYProperty, 40);
        arrows_->play(kArrowPulse, anim(kPulseArrows), true, both);
    }
    void draw_car(GameContext& ctx)
    {
        car_.draw(ctx, 0, kCarTop, 640, 448);
        const auto shade = [&](int from, int to, int alpha) {
            ctx.renderer.fill(0, static_cast<float>(from), kScreenWidth, static_cast<float>(to - from), {kShadeGrey, kShadeGrey, kShadeGrey, static_cast<u8>(alpha)});
        };
        for (int y = kShadeTop; y < kShadeFull; ++y) shade(y, y + 1, kShade * (y - kShadeTop) / (kShadeFull - kShadeTop));
        shade(kShadeFull, kShadeEnd, kShade);
    }
    void draw_beside_car(Renderer2D& r, TextRenderer* text)
    {
        if (arrows_ && !editing_) {
            arrows_->set_visible(arrows_->item_by_id(0), page_ > 0);
            arrows_->set_visible(arrows_->item_by_id(1), page_ + 1 < static_cast<int>(sheet().pages.size()));
            arrows_->draw(r, text);
        }
        if (!text || !pair().offset) return;
        constexpr int kMost = CarTuning::kOffsetStep * CarTuning::kMostOffset;
        const auto mark = [&](int x, int mm) {
            const std::string figure = (mm > 0 ? "+" : "") + std::to_string(mm) + "mm";
            text->draw({x - 40, static_cast<i32>(kMarkY), x + 40, static_cast<i32>(kMarkY) + 16, 0, 0x12, 1, 1}, ascii_to_glyphs(figure));
        };
        mark(248, -kMost);
        mark(404, 0);
        mark(560, kMost);
    }

    // --- The rows' ranges (§19.2a, §19.4) ---

    struct Bounds {
        int lo, hi;
        bool enabled;
    };
    Bounds bounds(int row) const
    {
        const Row& r = sheet().rows[static_cast<std::size_t>(row)];
        const auto at = [this](u32 o) { return record_byte(o); };
        const int susp = at(kSuspensionLevel), lsd = at(kLsdLevel);
        const bool rival = at(kState) == kRivalState;
        switch (r.limit) {
        case Limit::Suspension: return {-susp, susp, susp > 0};
        case Limit::Toe: return {-2 * susp, 2 * susp, susp > 0};
        case Limit::Camber: return {-2 * susp, 0, susp > 0};
        case Limit::Wing: return {r.min, r.max, !rival && at(kWing) > 0};
        case Limit::Others: return {r.min, r.max, !rival};
        case Limit::Steering:
        case Limit::Offset: return {r.min, r.max, true};
        case Limit::Balance: return {r.min, r.max, !rival && db_kind_ != kSpecialDbCar && db_4wd_ == kSplitSystem};
        case Limit::LsdFront:
        case Limit::LsdRear: {
            static constexpr int kTop[4] = {2, 5, 7, 10}; // level 0: the value is held at 2 (bound 2…3)
            const int top = kTop[std::clamp(lsd, 0, 3)];
            const int lo = lsd > 0 ? 0 : 2;
            const bool front = drive() == 0 || drive() == 4, rear = drive() != 0;
            return {lo, top, lsd > 0 && (r.limit == Limit::LsdFront ? front : rear)};
        }
        case Limit::Gear: {
            const GearRange& g = gearing_.rows[static_cast<std::size_t>(row)];
            return {g.lo, g.hi, at(kTransmission) > 0};
        }
        }
        return {r.min, r.max, true};
    }
    int drive() const { return spec_ ? spec_->drive : 1; }
    bool has_row(int row) const { return sheet_ != kGear || gearing_.has(row); }

    // --- Opening and closing (§19.6) ---

    void play_in(ScreenView& v, u32 n, std::size_t slot = kIn)
    {
        v.play(slot, anim(n), false);
        opening_.push_back({&v, slot});
    }
    void play_out(ScreenView& v, u32 n, std::size_t slot = kOut)
    {
        v.play(slot, anim(n), false);
        closing_.push_back({&v, slot});
    }
    static bool run(const std::vector<Track>& tracks)
    {
        bool busy = false;
        for (const Track& t : tracks) busy |= t.screen->advance(t.slot);
        return busy;
    }

    void go(Stage to, int page)
    {
        next_ = to;
        next_page_ = page;
        phase_ = Phase::Closing;
        closing_.clear();
        frames_.deactivate();
        item_frames_.deactivate();
        sheet_frames_.deactivate();
        switch (stage_) {
        case Stage::Bar: play_out(screens_[kBarScreen], 801); break;
        case Stage::Items: play_out(screens_[kItemScreen], 804); break;
        case Stage::Sheet:
            if (to == Stage::Sheet) {
                const SheetAnims& a = sheet().anims;
                const bool forward = page > page_;
                play_out(view(), forward ? a.forward[static_cast<std::size_t>(page_)] : a.back[static_cast<std::size_t>(page)],
                         kSlide);
            } else if (to != Stage::Help) {
                play_out(view(), sheet().anims.out);
                play_out(screens_[kBadgeScreen], 808);
            }
            break;
        case Stage::Help: play_out(screens_[kHelpScreen], 811); break;
        }
    }
    void open(Stage to, int page)
    {
        const Stage from = stage_;
        stage_ = to;
        page_ = page;
        phase_ = Phase::Opening;
        const Anim* pulse = anim(FrameCursor::kPulseAnim);
        switch (to) {
        case Stage::Bar:
            play_in(screens_[kBarScreen], 799);
            frames_.restart(category_, pulse);
            break;
        case Stage::Items:
            play_in(screens_[kItemScreen], 803);
            item_frames_.restart(item_, pulse);
            break;
        case Stage::Sheet:
            if (from == Stage::Bar || from == Stage::Items) {
                play_in(view(), sheet().anims.in);
                play_in(screens_[kBadgeScreen], 807);
                screens_[kBadgeScreen].play(kBadgeLoop, anim(809), true);
            }
            if (page_of(row_) != page_) turn_page(); // on over the pages in between
            else sheet_frames_.restart(frame(), pulse);
            break;
        case Stage::Help:
            play_in(screens_[kHelpScreen], 810);
            screens_[kHelpScreen].play(kHelpLoop, anim(812), true);
            break;
        }
    }
    void advance()
    {
        if (phase_ == Phase::Closing && !run(closing_)) {
            opening_.clear();
            open(next_, next_page_);
        }
        if (phase_ == Phase::Opening && !run(opening_)) phase_ = Phase::Steady;
        screens_[kBackScreen].advance(kLoop);
        frames_.advance();
        item_frames_.advance();
        if (stage_ == Stage::Help) screens_[kHelpScreen].advance(kHelpLoop);
        if (stage_ != Stage::Sheet) return;
        screens_[kBadgeScreen].advance(kBadgeLoop);
        sheet_frames_.advance();
        view().advance(kArrowPulse);
        if (arrows_) arrows_->advance(kArrowPulse);
        if (!editing_) return;
        view().advance(kMarkerPulse);
        switch_frames_.advance();
    }

    // --- The bar and the items ---

    void handle_bar(MenuCode code)
    {
        if (code == MenuCode::Left || code == MenuCode::Right) {
            const int to = category_ + (code == MenuCode::Left ? -1 : 1);
            if (to < 0 || to > 3) {
                play_menu_sound(kMenuSoundRefused);
                return;
            }
            play_menu_sound(kMenuSoundCursor);
            category_ = to;
            frames_.set(category_, anim(FrameCursor::kPulseAnim));
        } else if (code == MenuCode::Confirm) {
            play_menu_sound(kMenuSoundConfirm);
            if (category_ == 0) go(Stage::Items, 0);
            else open_sheet(category_ == 1 ? kSuspension : category_ == 2 ? kAlignment : kOthers);
        } else if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            fe_->request_page(fe_->tuning_page(), true);
            leaving_ = true;
        }
    }

    void handle_items(MenuCode code)
    {
        if (code == MenuCode::Up || code == MenuCode::Down) {
            const int to = item_ + (code == MenuCode::Up ? -1 : 1);
            if (to < 0 || to > 2) {
                play_menu_sound(kMenuSoundRefused);
                return;
            }
            play_menu_sound(kMenuSoundCursor);
            item_ = to;
            item_frames_.set(item_, anim(FrameCursor::kPulseAnim));
        } else if (code == MenuCode::Confirm) {
            play_menu_sound(kMenuSoundConfirm);
            open_sheet(item_ == 0 ? kGear : item_ == 1 ? kTorque : kLsd);
        } else if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            go(Stage::Bar, 0);
        }
    }

    // --- A sheet (§19.3): the cursor on a row or on the buttons ---

    int rows() const { return static_cast<int>(sheet().rows.size()); }
    bool on_buttons() const { return row_ >= rows(); }
    // The frame group's child: a row's, or the button's
    int frame() const
    {
        const int with_frame = sheet().frame_rows > 0 ? sheet().frame_rows : rows();
        return on_buttons() ? with_frame + button_ : row_ % with_frame;
    }
    int page_of(int row) const
    {
        if (paired() && row >= rows()) return page_; // the buttons are there with every pair
        const std::vector<int>& first = sheet().pages;
        int page = 0;
        while (page + 1 < static_cast<int>(first.size()) && row >= first[static_cast<std::size_t>(page + 1)]) ++page;
        return page;
    }

    void open_sheet(int sheet_number)
    {
        sheet_ = sheet_number;
        row_ = button_ = 0;
        editing_ = false;
        if (sheet_ == kGear && spec_) gearing_ = gearing(*spec_, record_byte(kTransmission) > 0);
        load_values();
        if (paired()) car_.start_view(CarView::View::StanceFront);
        ScreenView& v = view();
        sheet_frames_.attach(&v, sheet().frames);
        if (sheet().switch_pulse >= 0) {
            switch_frames_.attach(&v, sheet().switch_pulse, kSwitchPulse);
            switch_frames_.deactivate();
        }
        if (sheet().arrows >= 0) v.play(kArrowPulse, anim(kPulseArrows), true, v.item_by_id(sheet().arrows));
        go(Stage::Sheet, 0);
    }
    void load_values()
    {
        const std::vector<u8> rec = record();
        const auto byte = [&](u32 o) { return rec.size() > o ? static_cast<int>(static_cast<std::int8_t>(rec[o])) : 0; };
        values_.clear();
        for (int i = 0; i < rows(); ++i) {
            const Row& r = sheet().rows[static_cast<std::size_t>(i)];
            const Bounds b = bounds(i);
            if (r.format == Format::Gear) {
                const int delta = byte(r.offset + 1) * 256 + (byte(r.offset) & 0xFF);
                values_.push_back(gearing_.rows[static_cast<std::size_t>(i)].stock + delta);
            } else if (r.format == Format::Switch) {
                values_.push_back(byte(r.offset) != 0 ? 0 : 1); // the slider is 1 − the byte: ON is 0
            } else {
                // the constructor clamps each value into its row's range (0x2162B0's caller, §19.2a)
                const int v = b.enabled ? std::clamp(byte(r.offset), b.lo, b.hi) : byte(r.offset);
                values_.push_back(std::clamp(v, r.min, r.max));
            }
        }
        saved_ = values_;
    }

    void turn_page()
    {
        if (!paired()) return go(Stage::Sheet, page_ + (page_of(row_) > page_ ? 1 : -1));
        page_ = page_of(row_); // the rows change where they stand
        sheet_frames_.restart(frame(), anim(FrameCursor::kPulseAnim));
    }
    void move_to(int row)
    {
        play_menu_sound(kMenuSoundCursor);
        row_ = row;
        look_at_row();
        if (page_of(row_) != page_) turn_page();
        else sheet_frames_.set(frame(), anim(FrameCursor::kPulseAnim));
    }
    void step_row(int by)
    {
        int to = row_;
        do {
            to += by;
            // One page: round from the buttons to the first row. More: the ends stop the cursor.
            if (sheet().pages.size() == 1 || paired()) to = (to + rows() + 1) % (rows() + 1);
        } while (to >= 0 && to < rows() && !has_row(to));
        if (to < 0 || to > rows()) play_menu_sound(kMenuSoundRefused);
        else move_to(to);
    }

    void handle_sheet(MenuCode code)
    {
        if (code == MenuCode::Up || code == MenuCode::Down) {
            step_row(code == MenuCode::Up ? -1 : 1);
        } else if (code == MenuCode::Left || code == MenuCode::Right) {
            if (!on_buttons()) return;
            const int to = button_ + (code == MenuCode::Left ? -1 : 1);
            if (to < 0 || to > 2) {
                play_menu_sound(kMenuSoundRefused);
                return;
            }
            button_ = to;
            play_menu_sound(kMenuSoundCursor);
            sheet_frames_.set(frame(), anim(FrameCursor::kPulseAnim));
        } else if (code == MenuCode::Confirm) {
            if (on_buttons()) press_button();
            else if (bounds(row_).enabled) start_edit();
            else play_menu_sound(kMenuSoundRefused);
        } else if (code == MenuCode::Back) {
            // to CANCEL, over the pages in between
            play_menu_sound(kMenuSoundBack);
            button_ = 1;
            row_ = rows();
            if (page_of(row_) != page_) turn_page();
            else sheet_frames_.set(frame(), anim(FrameCursor::kPulseAnim));
        } else if (code == MenuCode::R1 && help_text().body != 0) {
            play_menu_sound(kMenuSoundConfirm);
            help_ = help_text();
            go(Stage::Help, page_);
        }
    }
    void press_button()
    {
        if (button_ == 2) {
            play_menu_sound(kMenuSoundConfirm);
            reset_values();
            return;
        }
        play_menu_sound(button_ == 0 ? kMenuSoundConfirm : kMenuSoundBack);
        if (button_ == 0) apply();
        go(sheet_ == kTorque || sheet_ == kLsd || sheet_ == kGear ? Stage::Items : Stage::Bar, 0);
    }
    // [C: 0x2E4F60, the DEFAULT button] gears their stock ratios; suspension and alignment 0, initial torque and LSD 2; OTHERS
    // only its enabled rows: brakes 5, hand brake 0, wing 0, steering 0, balance ON and 10, TCS 3, ABS 7
    void reset_values()
    {
        for (int i = 0; i < rows(); ++i) {
            const auto k = static_cast<std::size_t>(i);
            if (sheet_ == kGear) values_[k] = gearing_.rows[k].stock;
            else if (sheet_ != kOthers || bounds(i).enabled) values_[k] = sheet().rows[k].fallback;
        }
    }
    void apply()
    {
        if (record().empty()) return;
        const auto write = [this](u32 offset, int v) {
            fe_->set_tuned_byte(*save_, offset, static_cast<u8>(v & 0xFF));
        };
        for (int i = 0; i < rows(); ++i) {
            if (!has_row(i)) continue;
            const Row& r = sheet().rows[static_cast<std::size_t>(i)];
            const int v = values_[static_cast<std::size_t>(i)];
            if (r.format == Format::Gear) {
                const int delta = v - gearing_.rows[static_cast<std::size_t>(i)].stock;
                write(r.offset, delta);
                write(r.offset + 1, delta >> 8);
            } else {
                write(r.offset, r.format == Format::Switch ? 1 - v : v);
            }
        }
    }

    // --- Changing a row: confirm keeps the value, back takes the old one again ---

    void start_edit()
    {
        play_menu_sound(kMenuSoundConfirm);
        editing_ = true;
        backup_ = values_[static_cast<std::size_t>(row_)];
        const Row& r = sheet().rows[static_cast<std::size_t>(row_)];
        sheet_frames_.deactivate();
        if (r.format == Format::Switch) switch_frames_.restart(backup_, anim(kPulseSwitch));
        else view().play(kMarkerPulse, anim(FrameCursor::kPulseAnim), true, view().item_by_id(r.now));
    }
    void end_edit()
    {
        const Row& r = sheet().rows[static_cast<std::size_t>(row_)];
        editing_ = false;
        if (r.format == Format::Switch) {
            switch_frames_.deactivate();
        } else {
            view().stop(kMarkerPulse);
            view().set_property(view().item_by_id(r.now), kOpacityProperty, 1.0f);
        }
        sheet_frames_.restart(frame(), anim(FrameCursor::kPulseAnim));
    }
    void handle_edit(MenuCode code)
    {
        int& v = values_[static_cast<std::size_t>(row_)];
        const Row& r = sheet().rows[static_cast<std::size_t>(row_)];
        const Bounds b = bounds(row_);
        if (code == MenuCode::Left || code == MenuCode::Right) {
            const int step = r.format == Format::Gear ? (b.hi - b.lo) / 16 : 1;
            const int to = std::clamp(v + (code == MenuCode::Left ? -step : step), b.lo, b.hi);
            play_menu_sound(to != v ? kMenuSoundCursor : kMenuSoundRefused);
            v = to;
            if (r.format == Format::Switch) switch_frames_.set(v, anim(kPulseSwitch));
        } else if (code == MenuCode::Confirm) {
            play_menu_sound(kMenuSoundConfirm);
            end_edit();
        } else if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            v = backup_;
            end_edit();
        } else if (r.format == Format::Gear) {
            // The fine steps, in thousandths: silent, and they may go past the end by less than a step, as in the game
            const int by = code == MenuCode::R1 ? 10 : code == MenuCode::L1 ? -10 : code == MenuCode::R2 ? 1
                           : code == MenuCode::L2 ? -1 : 0;
            if ((by > 0 && v < b.hi) || (by < 0 && v > b.lo)) v += by;
        }
    }

    // --- Texts ---

    struct HelpText {
        u32 title = 0, body = 0;
    };
    // §19.5 (0x2E6780): the row's own text, or why it can't be changed. Body 0: there's no help here.
    HelpText help_text() const
    {
        if (stage_ != Stage::Sheet || editing_ || on_buttons()) return {};
        const Row& r = sheet().rows[static_cast<std::size_t>(row_)];
        HelpText h{r.title, r.body};
        const int d = drive();
        if ((r.body == kHelpTorqueFront || r.body == kHelpLsdFront) && d >= 1 && d <= 3)
            h.body = kLsdRearOnFf + static_cast<u32>(d); // both sheets use the LSD's sentences here
        else if (r.body == kHelpTorqueRear && d == 0) h.body = kTorqueRearOnFf;
        else if (r.body == kHelpLsdRear)
            h.body = d == 0 ? kLsdRearOnFf : kHelpLsdRear + static_cast<u32>(std::clamp(record_byte(kLsdKind), 0, 2));
        const bool any_car = r.limit == Limit::Others || r.limit == Limit::Steering;
        if (r.limit == Limit::Offset) return {0, kOwnHelp};
        if (r.limit != Limit::Steering && record_byte(kState) == kRivalState) h.body = kRivalCar;
        else if (!any_car && db_kind_ == kSpecialDbCar) h.body = kSpecialCar;
        return h;
    }
    // 0x2E6CD0: with the part missing, the help says which one instead
    std::vector<u16> help_body(const TextBank& bank) const
    {
        int part = -1;
        if (help_.body == kHelpGear && record_byte(kTransmission) == 0) part = kTransmissionPart;
        else if (help_.body >= kHelpTorqueFront && help_.body <= kHelpLsdRear + 2 && record_byte(kLsdLevel) == 0)
            part = kLsdPart + kLsdKindStep * std::clamp(record_byte(kLsdKind), 0, 2);
        else if (help_.body >= 2974 && help_.body <= 2979 && record_byte(kSuspensionLevel) == 0) part = kSuspensionPart;
        else if (help_.body == kHelpWing && record_byte(kWing) == 0) part = kWingPart;
        else if (help_.body == kHelpBalance && db_4wd_ != kSplitSystem) return bank.string(kNeedsFourWheelDrive);
        if (part < 0) return bank.string(help_.body);
        std::vector<u16> text = format_text(bank.string(kNeedsPart), {TextArg::str(bank.string(help_.title))});
        const auto append = [&text](const std::vector<u16>& g) { text.insert(text.end(), g.begin(), g.end()); };
        append(part_name(bank, part));
        if (part != kWingPart) {
            append(bank.string(kBlank)); // a space
            append(part_value(bank, nullptr, part));
        }
        append(bank.string(part == kWingPart ? kNeedsWingEnd : kNeedsPartEnd));
        return text;
    }

    int help_message() const
    {
        if (phase_ != Phase::Steady) return static_cast<int>(kBlank);
        switch (stage_) {
        case Stage::Bar: return static_cast<int>(kFirstCategoryHelp) + category_;
        case Stage::Items: return static_cast<int>(kFirstItemHelp) + item_;
        case Stage::Sheet:
            if (on_buttons()) return static_cast<int>(kButtonHelp) + button_;
            return static_cast<int>(sheet().rows[static_cast<std::size_t>(row_)].help);
        case Stage::Help: break;
        }
        return -1;
    }

    std::vector<u16> value_text(const TextBank& bank, const Row& r, int v) const
    {
        switch (r.format) {
        case Format::Number: return format_text(bank.string(kNumber), {TextArg::num(v)});
        case Format::Millimetres: return format_text(bank.string(kMillimetres), {TextArg::num(v)});
        case Format::Height: return format_text(bank.string(kMillimetres), {TextArg::num(v * 6)});
        case Format::Offset: return format_text(bank.string(kMillimetres), {TextArg::num(v * CarTuning::kOffsetStep)});
        case Format::Percent: return format_text(bank.string(kPercent), {TextArg::num(100 + 10 * v)});
        case Format::Camber: {
            const int a = std::abs(v);
            return format_text(bank.string(v < 0 ? kNegativeAngle : kAngle), {TextArg::num(a / 4), TextArg::num(a % 4 * 15)});
        }
        case Format::Balance:
            return format_text(bank.string(kRatio), {TextArg::num(100 - 5 * v), TextArg::num(5 * v)});
        case Format::Gear: { // string 2957's own code, three decimals (text.md §3.1)
            const std::string decimals = std::to_string(1000 + std::abs(v) % 1000);
            return ascii_to_glyphs(std::to_string(v / 1000) + "." + decimals.substr(1));
        }
        case Format::Switch: break;
        }
        return {};
    }

    void fill(const TextBank& bank)
    {
        // The screens' texts are written only while nothing opens or closes
        const bool steady = phase_ == Phase::Steady;
        const auto text = [&](ScreenView& v, i32 id, std::vector<u16> glyphs, u32 palette = 0) {
            v.set_text(v.item_by_id(id), steady ? std::move(glyphs) : std::vector<u16>{}, palette);
        };
        ScreenView& bar = screens_[kBarScreen];
        text(bar, kBarName, bank.string(kFirstCategory + static_cast<u32>(category_)));
        for (int i = 0; i < 3; ++i) text(screens_[kItemScreen], i, bank.string(kFirstItem + static_cast<u32>(i)));
        if (stage_ == Stage::Help) {
            const bool own = help_.body == kOwnHelp;
            text(screens_[kHelpScreen], kHelpTitle, own ? ascii_to_glyphs(kOffsetName) : bank.string(help_.title), 4);
            text(screens_[kHelpScreen], kHelpBody, own ? ascii_to_glyphs(kOffsetHelp) : help_body(bank));
        }
        if (stage_ == Stage::Bar || stage_ == Stage::Items) return;

        const Sheet& sh = sheet();
        ScreenView& v = view();
        const auto text_rows = v.children(v.item_by_id(sh.texts));
        const auto marker_rows = v.children(v.item_by_id(sh.dimmed_markers));
        for (const auto& [item, string] : sh.labels) text(v, item, paired() && pair().offset ? ascii_to_glyphs(kOffsetLabel) : bank.string(string), 3);
        for (int i = 0; i < rows(); ++i) {
            if (paired() && page_of(i) != page_) continue;
            const auto k = static_cast<std::size_t>(i), child = sh.frame_rows > 0 ? k % static_cast<std::size_t>(sh.frame_rows) : k;
            const Row& r = sh.rows[k];
            const bool here = has_row(i), edited = editing_ && row_ == i;
            const Bounds b = bounds(i);
            if (child < text_rows.size()) v.set_property(text_rows[child], kOpacityProperty, b.enabled ? 1.0f : kDimmed);
            if (k < marker_rows.size()) v.set_property(marker_rows[k], kOpacityProperty, b.enabled ? 1.0f : kDimmed);
            if (r.format == Format::Switch) continue;
            if (r.label >= 0) {
                const u32 name = r.format == Format::Gear ? kFirstGear + static_cast<u32>(i) : i % 2 == 0 ? kFront : kRear;
                text(v, r.label, here ? bank.string(name) : std::vector<u16>{}, 4);
            }
            text(v, r.value, here ? value_text(bank, r, values_[k]) : std::vector<u16>{});
            v.set_visible(v.item_by_id(r.now), here);
            v.set_visible(v.item_by_id(r.saved), here);
            v.set_property(v.item_by_id(r.now), kXProperty, marker_x(r, values_[k]));
            v.set_property(v.item_by_id(r.saved), kXProperty, marker_x(r, saved_[k]));
            const std::size_t range = v.item_by_id(r.range);
            v.set_visible(range, edited);
            v.set_property(range, kXProperty, marker_x(r, b.lo));
            v.set_property(range, kScaleProperty, 1.0f + (marker_x(r, b.hi) - marker_x(r, b.lo)) / 8.0f);
        }
        if (sh.switch_on >= 0) {
            const bool on = values_[kSwitchRow] == 0;
            text(v, sh.switch_texts, bank.string(kOn));
            text(v, sh.switch_texts + 1, bank.string(kOn + 1));
            v.set_visible(v.item_by_id(sh.switch_on), on);
            v.set_visible(v.item_by_id(sh.switch_off), !on);
        }
        if (sheet_ == kGear) fill_speeds(bank, v, steady);
        for (std::size_t b = 0; b < sh.buttons.size(); ++b)
            text(v, sh.buttons[b], bank.string(kOk + static_cast<u32>(b)), 1);
        const std::size_t arrows = v.item_by_id(sh.arrows);
        if (const auto both = v.children(arrows); both.size() == 2) {
            v.set_visible(arrows, !editing_ && !paired()); // beside the car they stand elsewhere
            v.set_visible(both[0], page_ > 0);
            v.set_visible(both[1], page_ + 1 < static_cast<int>(sh.pages.size()));
        }
    }
    // §19.4: the speed each gear reaches, red past what the car can do
    void fill_speeds(const TextBank& bank, ScreenView& v, bool steady)
    {
        if (!spec_) return;
        const std::vector<u8> rec = record();
        const float rev_limit = tuned_spec(*spec_, rec).rev_limit, reach = reachable_speed(*spec_, rec);
        for (int i = 0; i < kFinalRow; ++i) {
            std::vector<u16> t;
            if (steady && has_row(i)) {
                const float mph = gear_speed(*spec_, rev_limit, values_[static_cast<std::size_t>(i)], values_[kFinalRow]);
                const float shown = fe_->metric() ? mph * 1.6093f : mph;
                t = format_text(bank.string(kSpeed), {TextArg::num(reach < mph ? 3 : 0), TextArg::num(static_cast<int>(shown)),
                                                      TextArg::num(4)});
                if (fe_->metric()) change_unit(t, "mph", "km/h");
            }
            v.set_text(v.item_by_id(kFirstSpeed + i), std::move(t));
        }
    }

    static constexpr std::size_t kSwitchRow = 5; // OTHERS: TORQUE BALANCE's ON / OFF
    static constexpr i32 kFirstSpeed = 17;
    static constexpr u32 kOwnHelp = 0xFFFFFFFF; // WHEEL OFFSET's help isn't on the disc

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::optional<CarDatabase> db_;
    const CarSpec* spec_ = nullptr;
    std::vector<ScreenView> screens_, sheet_views_;
    std::optional<ScreenView> arrows_;
    std::array<std::map<i32, float>, 6> places_; // where the pairs' items stand on their sheets, by id
    bool beside_car_ = false;
    CarView car_{"settings-car", kGarageStudioEntry};
    std::vector<Sheet> sheets_;
    HudHeader hud_;
    MenuCodeReader reader_;
    FrameCursor frames_, item_frames_, sheet_frames_, switch_frames_;
    std::vector<Track> opening_, closing_;
    Stage stage_ = Stage::Bar, next_ = Stage::Bar;
    Phase phase_ = Phase::Opening;
    int category_ = 0, item_ = 0, sheet_ = 0, row_ = 0, button_ = 0, page_ = 0, next_page_ = 0;
    std::vector<int> values_, saved_;
    Gearing gearing_;
    HelpText help_;
    int backup_ = 0;
    bool editing_ = false, leaving_ = false;
    int db_4wd_ = 0, db_kind_ = 0; // car database +0x164, +0x2E0
};

} // namespace

std::unique_ptr<FrontEndPage> make_settings_page() { return std::make_unique<SettingsPage>(); }

} // namespace txrd2r
