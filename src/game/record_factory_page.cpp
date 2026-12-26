// RECORD CHALLENGE's CUSTOM FACTORY (front-end page 31, docs/specs/record_challenge.md §8): cars made to be raced here only, kept in
// a registry of their own. The number plate, the parts, the settings and the test run are TUNE UP's pages, with FrontEnd::custom set.
#include "formats/car_db.hpp"
#include "formats/car_model.hpp"
#include "game/car_panels.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "game/maker_strip.hpp"
#include "game/net_page.hpp"
#include "game/parts.hpp"
#include "game/race_records.hpp"
#include "game/record_lists.hpp"
#include "menu/cursor.hpp"

#include <algorithm>
#include <optional>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kMakerBack, kShowroom, kListKey, kArrows, kColours, kAsk, kMenu, kParts, kSheetBack, kPointsBar, kSpecSheet,
                                 kEquipment, kTabs };
// The game's numbers; 13-16 are the four pages of kEquipmentSheet.
enum State { kMaker = 0, kCar = 1, kColour = 2, kAskRegister = 3, kRegistered = 4, kAskGiveUp = 5, kAskCustomize = 6, kChoose = 7, kBench = 8,
             kNoParts = 9, kEquip = 10, kNothingFitted = 11, kSpec = 12, kEquipmentSheet = 13, kLastSheet = 16, kAskDelete = 17, kDeleted = 18 };
enum BenchLine { kStateCar, kEquipmentParts, kSetting, kTestRun, kDelete, kBenchLines };

constexpr u32 kSpecRowEntry = 19586;
constexpr u32 kMakerHelp = 958, kCarHelp = 959, kColourHelp = 973, kEquipHelp = 3555, kTakeOffHelp = 3557;
constexpr u32 kCustomizeNow = 2665, kDeleteAsk = 2666, kDeletedText = 2667, kBenchName = 2668, kBenchHelp = 2673, kRegisterAsk = 2678, kGiveUpAsk = 2679,
              kRegisteredText = 2680, kNoPartsText = 2686, kEquipmentName = 3552, kTakeOffName = 3554, kNothingToTakeOff = 3559;
constexpr u32 kYesText = 711, kNoText = 712;
constexpr i32 kPictureProperty = 0;
constexpr int kTakeOffMode = 2; // FrontEnd::parts_library_mode
constexpr int kNoTuningMaker = 17; // its cars have no EQUIPMENT sheet (0x31DEF0)
constexpr std::size_t kNameSlot = 3; // the track of the bench's name

class RecordFactoryPage final : public NetPage {
public:
    RecordFactoryPage()
        : NetPage({19408, 19409, kCarSelectorEntry, kColourSelectorEntry, 19424, 19421, 19422, 19709, 19420, kSpecSheetEntry, kEquipmentEntry, 19419}, 19406)
    {
    }

private:
    int home() const override { return kRecordPage; }
    bool with_header() const override { return false; }
    bool timed(int) const override { return true; }
    bool sheets() const { return state_ >= kSpec && state_ <= kLastSheet; }
    bool is_new() const { return state_ <= kColour; }

    // 0x3573E0: where it was left goes by the page it comes back from.
    bool begin(GameContext& ctx, std::string* error) override
    {
        cars_ = CarDatabase::load(ctx.vfs, error);
        paints_ = PaintTable::load(ctx.vfs, error);
        auto row = ScreenView::load(ctx.vfs, kSpecRowEntry, error);
        if (!cars_ || !row) return false;
        spec_row_ = std::move(*row);
        strip_.load(ctx.vfs);
        logo_.load(ctx.vfs);
        book_.emplace(*save_);
        colour_frames_.attach(&view(kColours), 63);
        ask_frames_.attach(&view(kAsk), 36);
        bench_frames_.attach(&view(kMenu), 20);
        equip_frames_.attach(&view(kParts), 19);
        set(kMakerBack, 13, kPictureProperty, 15);
        set(kPointsBar, 2, kPictureProperty, 5);
        for (int id = 0; id < RecordBook::kCars; ++id) {
            const CarSpec* c = book_->owns_car(id) ? cars_->car(id) : nullptr;
            if (c && std::find(makers_.begin(), makers_.end(), c->maker) == makers_.end()) makers_.push_back(c->maker);
        }
        std::sort(makers_.begin(), makers_.end());

        const int from = fe_->previous_page;
        if (fe_->custom) {
            car_ = std::move(*fe_->custom);
            fe_->custom.reset();
            if (car_.slot < 0) state_ = kAskRegister;
            else {
                book_->write_custom_car(car_.slot, car_.record);
                state_ = from == kPartsLibraryPage ? kEquip : kBench;
                bench_ = from == kPartsLibraryPage ? kEquipmentParts : from == kSettingsPage ? kSetting : kTestRun;
                take_off_ = fe_->parts_library_mode == kTakeOffMode;
            }
        } else {
            state_ = from == kPlayerCarPage || fe_->record_line == 1 ? kChoose : kMaker;
        }
        list_customs();
        if (state_ == kChoose) {
            if (customs_.empty()) return false;
            if (from == kPlayerCarPage) custom_ = std::clamp(fe_->picked_car, 0, count() - 1);
            take_custom();
        }
        return state_ != kMaker || !makers_.empty();
    }

    // --- The cars ---
    void list_cars() // of the maker
    {
        list_.clear();
        for (int id = 0; id < RecordBook::kCars; ++id) {
            const CarSpec* c = book_->owns_car(id) ? cars_->car(id) : nullptr;
            if (c && c->maker == makers_[static_cast<std::size_t>(maker_)]) list_.push_back(id);
        }
        model_ = colour_ = first_dot_ = 0;
        take_new();
    }
    void take_new()
    {
        car_.slot = -1;
        car_.record = new_car_record(*cars_, list_[static_cast<std::size_t>(model_)]);
        car_.record[0] = static_cast<u8>(colour_);
        car_.record[1] = static_cast<u8>(colour_ >> 8);
    }
    void list_customs()
    {
        customs_ = book_->custom_cars();
        const auto at = std::find(customs_.begin(), customs_.end(), car_.slot);
        custom_ = at == customs_.end() ? 0 : static_cast<int>(at - customs_.begin());
    }
    void take_custom()
    {
        car_.slot = customs_[static_cast<std::size_t>(custom_)];
        car_.record = book_->custom_car(*cars_, car_.slot);
    }
    int count() const { return static_cast<int>(is_new() ? list_.size() : customs_.size()); }
    const CarSpec* spec() const { return car_.record.empty() ? nullptr : cars_->car(SaveState::record_car(car_.record).car); }
    int colours() const { return spec() ? std::max(static_cast<int>(spec()->dealer_colours.size()), 1) : 1; }
    bool ready_made() const { return spec() && spec()->record_state != 0; } // neither its colour nor its parts can be chosen
    bool has_equipment() const { return !spec() || spec()->maker != kNoTuningMaker; }

    // --- States (0x35AF40 comes, 0x35A510 goes) ---
    void open(int from) override
    {
        if (state_ != kMaker && !shown(kShowroom)) {
            vanish(kMakerBack);
            appear(kShowroom);
            view(kShowroom).play(2, anim(197), true);
        }
        set(kShowroom, 4, kPictureProperty, state_ < kChoose ? 6 : 10); // CUSTOM, INSPECT CAR
        switch (state_) {
        case kMaker:
            for (const std::size_t s : {kShowroom, kArrows}) vanish(s);
            appear(kMakerBack);
            bring(kMakerBack, 195);
            view(kMakerBack).play(2, anim(194), true);
            break;
        case kCar: bring(kArrows, 592); break;
        case kChoose:
            appear(kListKey);
            bring(kArrows, 592);
            break;
        case kColour:
            bring(kColours, 596);
            colour_frames_.restart(colour_, anim(FrameCursor::kPulseAnim));
            break;
        case kAskRegister:
            answer_ = kYes;
            bring(kAsk, 231);
            ask_frames_.restart(answer_, anim(FrameCursor::kPulseAnim));
            break;
        case kBench:
            if (from >= kSpec && from <= kLastSheet) {
                for (const std::size_t s : {kSheetBack, kPointsBar, kSpecSheet, kEquipment, kTabs}) vanish(s);
            } else if (from != kNoParts && from != kAskDelete) {
                bring(kMenu, 223);
                view(kMenu).play(kNameSlot, anim(224), false);
                bench_frames_.restart(bench_, anim(FrameCursor::kPulseAnim));
            }
            break;
        case kEquip:
            if (from == kNothingFitted) break;
            bring(kParts, 227);
            equip_frames_.restart(take_off_ ? 1 : 0, anim(FrameCursor::kPulseAnim));
            break;
        case kSpec:
            if (from != kBench) break;
            sheet_ = 0;
            bring(kSheetBack, 835);
            bring(kSpecSheet, 363);
            for (const std::size_t s : {kPointsBar, kTabs}) appear(s);
            break;
        case kAskGiveUp:
        case kAskCustomize:
        case kAskDelete:
            answer_ = state_ == kAskDelete ? kNo : kYes;
            question_.open(fe_->anims);
            break;
        default:
            if (!sheets()) message_.open(fe_->anims);
            break;
        }
    }
    void close(int to) override
    {
        if (sheets()) shown_arrows_ = false;
        switch (state_) {
        case kCar:
        case kChoose:
            take(kArrows, 593);
            vanish(kListKey);
            break;
        case kColour: take(kColours, 597); break;
        case kAskRegister:
            ask_frames_.deactivate();
            take(kAsk, 232);
            break;
        case kBench:
            if (to == kNoParts || to == kSpec || to == kAskDelete) break;
            bench_frames_.deactivate();
            take(kMenu, 225);
            view(kMenu).play(kNameSlot, anim(226), false);
            break;
        case kEquip:
            if (to == kNothingFitted) break;
            equip_frames_.deactivate();
            take(kParts, 228);
            break;
        default: break;
        }
    }

    // --- Keys ---
    void handle(MenuCode code) override
    {
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) return back();
        switch (state_) {
        case kMaker: return step(maker_, static_cast<int>(makers_.size()), across);
        case kCar:
            step(model_, count(), across);
            return take_new();
        case kColour:
            step(colour_, colours(), across);
            colour_frames_.set(colour_, anim(FrameCursor::kPulseAnim));
            return take_new();
        case kChoose:
            if (code == MenuCode::R1) { // the list of PLAYER'S CAR (0x35D1BC)
                play_menu_sound(kMenuSoundConfirm);
                fe_->pick_for_page = fe_->page;
                fe_->picked_car = custom_;
                fe_->pick_custom = true;
                return leave(kPlayerCarPage);
            }
            step(custom_, count(), across);
            return take_custom();
        case kBench:
            if (across == 0) return;
            step(bench_, kBenchLines, across);
            return bench_frames_.set(bench_, anim(FrameCursor::kPulseAnim));
        case kEquip:
            if (down == 0) return;
            play_menu_sound(kMenuSoundCursor);
            take_off_ = !take_off_;
            return equip_frames_.set(take_off_ ? 1 : 0, anim(FrameCursor::kPulseAnim));
        case kAskRegister:
        case kAskGiveUp:
        case kAskCustomize:
        case kAskDelete:
            if (down == 0) return;
            answer_ = 1 - answer_;
            if (state_ == kAskRegister) ask_frames_.set(answer_, anim(FrameCursor::kPulseAnim));
            return play_menu_sound(kMenuSoundCursor);
        default:
            if (sheets()) turn_sheet(across, down);
            return;
        }
    }
    void step(int& cursor, int n, int by)
    {
        if (by == 0) return;
        play_menu_sound(n < 2 ? kMenuSoundRefused : kMenuSoundCursor);
        cursor = (cursor + by + n) % n;
    }
    void turn_sheet(int across, int down) // 0x35CF2C on
    {
        if (across == 0 && (down == 0 || state_ == kSpec)) return;
        int to = state_;
        if (across > 0 && state_ == kSpec && has_equipment()) to = kEquipmentSheet + sheet_;
        else if (across < 0) to = kSpec;
        else if (down != 0) to = std::clamp(state_ + down, static_cast<int>(kEquipmentSheet), static_cast<int>(kLastSheet));
        play_menu_sound(to == state_ ? kMenuSoundRefused : kMenuSoundCursor);
        if (to == state_) return;
        if (to != kSpec) sheet_ = to - kEquipmentSheet;
        state_ = to; // at once
        for (const auto& [s, front] : {std::pair{kSpecSheet, to == kSpec}, std::pair{kEquipment, to != kSpec}}) {
            if (front) appear(s);
            else vanish(s);
        }
        if (to != kSpec && !shown_arrows_) view(kEquipment).play(2, anim(kArrowPulse), true, view(kEquipment).item_by_id(237));
        shown_arrows_ = to != kSpec;
    }
    void confirm() // 0x35C790
    {
        if (sheets()) return back();
        play_menu_sound(kMenuSoundConfirm);
        switch (state_) {
        case kMaker: list_cars(); return go(kCar);
        case kCar:
            colour_ = 0;
            take_new();
            if (ready_made()) return hand_over(kNumberPlatePage);
            return go(kColour);
        case kColour: return hand_over(kNumberPlatePage);
        case kAskRegister:
            if (answer_ == kNo) return go(kAskGiveUp);
            car_.slot = book_->add_custom_car(car_.record);
            list_customs();
            return go(kRegistered);
        case kRegistered: return go(kAskCustomize);
        case kAskGiveUp: return answer_ == kYes ? leave(kRecordPage) : go(kAskRegister);
        case kAskCustomize:
            bench_ = kStateCar;
            return answer_ == kYes ? go(kBench) : leave(kRecordPage);
        case kChoose:
            bench_ = kStateCar;
            return go(kBench);
        case kBench: return confirm_bench();
        case kEquip:
            if (take_off_ && fitted_parts(car_.record).empty()) return go(kNothingFitted);
            fe_->parts_library_mode = take_off_ ? kTakeOffMode : 0;
            return hand_over(kPartsLibraryPage);
        case kAskDelete: return go(answer_ == kYes ? kDeleted : kBench);
        default: return close_message();
        }
    }
    void confirm_bench()
    {
        switch (bench_) {
        case kStateCar: return go(kSpec);
        case kEquipmentParts:
            take_off_ = false;
            return go(ready_made() ? kNoParts : kEquip);
        case kSetting: return hand_over(kSettingsPage);
        case kTestRun: return hand_over(kTestRunPage);
        default: return go(kAskDelete);
        }
    }
    void hand_over(int page)
    {
        fe_->custom = car_;
        leave(page);
    }
    void close_message()
    {
        if (state_ == kNoParts) return go(kBench);
        if (state_ == kNothingFitted) return go(kEquip);
        book_->remove_custom_car(car_.slot); // kDeleted
        leave(kRecordPage);
    }
    void back() // 0x35C630
    {
        play_menu_sound(kMenuSoundBack);
        switch (state_) {
        case kCar: return go(kMaker);
        case kColour: return go(kCar);
        case kAskRegister: return go(kAskGiveUp);
        case kRegistered: return go(kAskCustomize);
        case kAskGiveUp: return go(kAskRegister);
        case kBench: return go(kChoose);
        case kEquip:
        case kAskDelete: return go(kBench);
        case kNoParts:
        case kNothingFitted:
        case kDeleted: return close_message();
        default: return sheets() ? go(kBench) : leave(kRecordPage);
        }
    }

    void move() override
    {
        for (FrameCursor* f : {&colour_frames_, &ask_frames_, &bench_frames_, &equip_frames_}) f->advance();
        car_view_.turn();
    }

    // --- What it shows ---
    void fill(const TextBank& bank) override
    {
        const auto points = format_text(bank.string(kRecordNumber), {TextArg::num(book_->points())});
        put(kMakerBack, 14, points);
        put(kShowroom, 2, points);
        put(kPointsBar, 0, points);
        if (state_ == kMaker) return;
        fill_car_selector(view(kArrows), is_new() ? model_ : custom_, count(), first_dot_);
        fill_colour_swatches(view(kColours), spec());
        put(kAsk, 33, bank.string(kRegisterAsk));
        put(kAsk, 34, bank.string(kYesText));
        put(kAsk, 35, bank.string(kNoText));
        put(kMenu, 17, bank.string(kBenchName + static_cast<u32>(bench_)));
        put(kParts, 0, bank.string(kEquipmentName));
        put(kParts, 1, bank.string(kTakeOffName));
        if (!sheets()) return;
        fill_state_car(view(kSpecSheet), view(kEquipment), view(kTabs), bank, *cars_, paints_ ? &*paints_ : nullptr, car_.record, SpecSheetFor::DealersCar,
                       state_ - kEquipmentSheet, fe_->metric());
        view(kTabs).set_property(view(kTabs).item_by_id(2), kOpacity, has_equipment() ? 1.0f : 0.3f);
    }
    std::size_t behind() const override { return kShowroom; }
    void draw_behind(GameContext& ctx) override
    {
        if (!shown(kShowroom) || car_.record.empty()) return;
        const SaveState::GarageCar g = SaveState::record_car(car_.record);
        car_view_.show(ctx, *cars_, g.car, g.colour, is_new() ? CarTuning{} : car_tuning(car_.record));
        car_view_.draw(ctx, 0, 0, 640, 448);
    }
    void draw_over(GameContext& ctx) override
    {
        const TextBank* bank = fe_->text ? fe_->text->bank() : nullptr;
        if (!bank || sheets()) return;
        if (state_ == kMaker) return strip_.draw(ctx.renderer, fe_->text, makers_, maker_);
        const CarSpec* c = spec();
        if (!c) return;
        const int id = SaveState::record_car(car_.record).car;
        draw_car_spec_row(*spec_row_, *c, id, *bank, ctx.renderer, fe_->text, is_new() ? std::vector<u8>{} : car_.record);
        logo_.draw(ctx.renderer, id);
    }
    std::vector<u16> words(const TextBank& bank) const override
    {
        const auto named = [&](u32 text) { return format_text(bank.string(text), car_name_args(bank, *cars_, car_.record)); };
        switch (state_) {
        case kRegistered: return named(kRegisteredText);
        case kAskGiveUp: return bank.string(kGiveUpAsk);
        case kAskCustomize: return bank.string(kCustomizeNow);
        case kNoParts: return bank.string(kNoPartsText);
        case kNothingFitted: return bank.string(kNothingToTakeOff);
        case kAskDelete: return named(kDeleteAsk);
        default: return named(kDeletedText);
        }
    }
    std::vector<u16> help(const TextBank& bank) const override
    {
        switch (state_) {
        case kMaker: return bank.string(kMakerHelp);
        case kCar:
        case kChoose: return bank.string(kCarHelp);
        case kColour: return bank.string(kColourHelp);
        case kBench: return bank.string(kBenchHelp + static_cast<u32>(bench_));
        case kEquip: return bank.string(take_off_ ? kTakeOffHelp : kEquipHelp);
        default: return sheets() ? std::vector<u16>{} : bank.string(kBlank); // the tabs stand where the line would be
        }
    }
    u32 hints() const override
    {
        return state_ <= kColour || state_ == kChoose || state_ == kBench || state_ == kEquip ? kPlainHints : kQuestionHints;
    }

    std::optional<CarDatabase> cars_;
    std::optional<PaintTable> paints_;
    std::optional<ScreenView> spec_row_;
    std::optional<RecordBook> book_;
    MakerStrip strip_;
    CarLogo logo_;
    CarView car_view_{"factory-car"};
    FrameCursor colour_frames_, ask_frames_, bench_frames_, equip_frames_;
    CustomCar car_;                              // the one it is about
    std::vector<int> makers_, list_, customs_;   // the makers' strings, the cars of one, the registry's slots
    int maker_ = 0, model_ = 0, colour_ = 0, custom_ = 0, first_dot_ = 0;
    int bench_ = kStateCar, sheet_ = 0;
    bool take_off_ = false, shown_arrows_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_record_factory_page() { return std::make_unique<RecordFactoryPage>(); }

} // namespace txrd2r
