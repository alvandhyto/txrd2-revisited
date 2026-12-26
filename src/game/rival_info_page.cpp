// The garage's RIVAL INFO (front-end page 36): the 357 rivals, their cars and what is known of them (docs/specs/rival_info.md).
#include "formats/car_db.hpp"
#include "formats/car_model.hpp"
#include "formats/race_table.hpp"
#include "game/car_figures.hpp"
#include "game/car_record.hpp"
#include "game/car_view.hpp"
#include "game/connection_text.hpp"
#include "game/net_page.hpp"
#include "game/parking.hpp"
#include "game/parts_motion.hpp"
#include "game/rival_list.hpp"

#include <array>
#include <optional>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kBackdrop, kList, kChoices, kPlate, kMarks, kSheet, kNothing };
// 6 and 7 are 2 and 3 for whom the BBS asks about
enum State : int { kListed = 0, kSorting = 1, kCar = 2, kProfile = 3, kAskRide = 4, kRiding = 5, kPostCar = 6, kPostProfile = 7 };

constexpr u32 kBackdropEntry = 19543;
constexpr int kRows = 9, kChoiceRows = 7, kLongCourses = 11;
constexpr int kSeen = 2, kCompanion = 3; // ParkingBoard::Past::known
constexpr int kStrangeCar = 182;         // with a drive picture of its own
constexpr int kSecretState = 2;
constexpr int kLineHeight = 22, kLastLines = 3, kMostShown = 999;

constexpr u32 kRivalName = 1087, kNickname = 1728, kTeamName = 2297, kProfileText = 4689, kCourseName = 713, kUnknown = 1008, kPlaceNumber = 1009,
              kPlateNumber = 1010, kNone = 881, kFirstOrder = 3663, kQuestion = 3672, kChanged = 3673, kBeatenWord = 3674, kNoData = 3675,
              kCompanionWord = 3678, kNoInformation = 3686, kTwoStrings = 863, kDownhill = 821, kUphill = 822, kTally = 3685;
constexpr std::array<u32, 4> kFigureLabels{3680, 3615, 3619, 3620}, kLabels{3681, 3682, 3683, 3684}, kSecretFigures{775, 774, 776, 777};
constexpr u32 kRed = 3, kLabel = 4, kLosses = 5; // text palettes
constexpr float kDimmed = 0.3f;

// The list: five texts a row, an icon each, and what goes only with a list that stands
constexpr i32 kFirstIcon = 7, kRight = 37, kCarColumn = 38, kMakerColumn = 39, kNameColumn = 40, kNumberColumn = 41, kRowTexts = 5;
constexpr i32 kSortHint = 192, kPageOn = 193, kPageBack = 194, kListArrows = 195, kListFrames = 199;
// The choices: the courses' names stand elsewhere than the rest
constexpr i32 kOrderText = 8, kChoiceUp = 76, kChoiceDown = 77, kChoiceFrames = 97, kChoiceArrows = 99;
// The plate
constexpr i32 kRaceKind = 5, kNick = 6, kName = 7, kCompanionMark = 10, kMoreHint = 11, kPlateArrows = 12, kRaceKinds = 13, kMorePlate = 14, kNumberText = 15;
// The sheet
constexpr i32 kRideHintPicture = 1, kUp = 2, kDown = 3, kModel = 21, kDrive = 25, kTurbo = 24, kWords = 51, kRideHint = 52, kSheetArrows = 53;

constexpr std::size_t kSlideSlot = 11;
constexpr int kTurnOver = 10; // frames into the plate's slide, when it is another's

class RivalInfoPage final : public NetPage {
public:
    RivalInfoPage() : NetPage({19547, 19548, 19549, 19550, 19551, 19546}, kBackdropEntry) {}

private:
    bool begin(GameContext& ctx, std::string* error) override
    {
        const TextBank* bank = fe_->text ? fe_->text->bank() : nullptr;
        db_ = CarDatabase::load(ctx.vfs, error);
        tables_ = db_ ? RaceTables::load(ctx.vfs, error) : std::nullopt;
        presets_ = tables_ ? PresetCars::load(ctx.vfs, error) : std::nullopt;
        if (!presets_ || !bank) return false;
        std::vector<int> cars;
        for (int d = 0; d < RaceTables::kDrivers; ++d) cars.push_back(SaveState::record_car(presets_->record(*db_, d)).car);
        rivals_.emplace(*tables_, *db_, *bank, std::move(cars));
        orders_ = RivalList::orders(*save_);
        list_frames_.attach(&view(kList), kListFrames);
        choice_frames_.attach(&view(kChoices), kChoiceFrames);
        list_frames_.deactivate();
        choice_frames_.deactivate();
        words_top_ = view(kSheet).property(view(kSheet).item_by_id(kWords), 3);
        if (from_post()) {
            state_ = kPostCar;
            at_.place(std::clamp(fe_->rival_asked, 0, rivals_->count() - 1), kRows, rivals_->count());
        }
        plate_ = at_.cursor();
        return true;
    }

    bool from_post() const { return fe_->previous_page == kBoardsPage; }
    int driver() const { return rivals_->driver(plate_); }
    const DriverEntry& row(int d) const { return tables_->drivers[static_cast<std::size_t>(d)]; }
    ParkingBoard::Past past(int d) const { return ParkingBoard::past(*save_, d); }
    std::vector<u8> record(int d) const { return presets_->record(*db_, d); }
    bool at_plate() const { return state_ == kCar || state_ == kPostCar; }
    bool at_sheet() const { return state_ == kProfile || state_ == kPostProfile; }
    bool sliding() const override { return row_slide_.active() || sliding_ > 0; }
    bool timed(int) const override { return true; }

    // ---- the pad ----
    void handle(MenuCode code) override // 0x2D6340
    {
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        const int right = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) return back();
        switch (state_) {
        case kListed:
            if (down != 0) step(kList, at_, down, rivals_->count(), kRows);
            else if (code == MenuCode::R1) {
                play_menu_sound(kMenuSoundConfirm);
                go(kSorting);
            } else if (code == MenuCode::R2 || code == MenuCode::L2) page(code == MenuCode::R2 ? 1 : -1);
            return;
        case kSorting:
            if (down != 0) step(kChoices, choice_, down, RivalList::kOrders, kChoiceRows);
            return;
        case kCar:
        case kPostCar:
            if (right != 0) turn_over(right);
            return;
        case kProfile:
        case kPostProfile:
            if (down == 0) return;
            if (line_ + down < 0 || line_ + down >= lines_) return play_menu_sound(kMenuSoundRefused);
            play_menu_sound(kMenuSoundCursor);
            line_ += down;
            return;
        case kAskRide:
            if (down == 0) return;
            play_menu_sound(kMenuSoundCursor);
            answer_ = 1 - answer_;
            return;
        default: return;
        }
    }
    void confirm() // 0x2D5B10
    {
        const ParkingBoard::Past p = past(driver());
        int to = kListed;
        bool may = true;
        switch (state_) {
        case kListed: to = kCar; break;
        case kSorting: may = (orders_ >> choice_.cursor() & 1u) != 0; break;
        case kCar: to = kProfile, may = p.won > 0; break;
        case kPostCar: to = kPostProfile, may = p.won > 0; break;
        case kProfile: to = kAskRide, may = p.known >= kCompanion; break;
        case kAskRide: to = answer_ == kYes ? kRiding : kProfile; break;
        case kRiding: to = kCar; break;
        default: to = kPostCar; break;
        }
        play_menu_sound(may ? kMenuSoundConfirm : kMenuSoundRefused);
        sorts_ = may && state_ == kSorting;
        if (may) go(to);
    }
    void back() // 0x2D5970
    {
        play_menu_sound(kMenuSoundBack);
        switch (state_) {
        case kListed: return leave(fe_->previous_page);
        case kPostCar: return leave(kBoardsPage);
        case kSorting: sorts_ = false; [[fallthrough]];
        case kCar: return go(kListed);
        case kProfile:
        case kRiding: return go(kCar);
        case kPostProfile: return go(kPostCar);
        default: return go(kProfile);
        }
    }
    void step(std::size_t s, ListPlace& p, int by, int n, int rows)
    {
        if (p.cursor() + by < 0 || p.cursor() + by >= n) return play_menu_sound(kMenuSoundRefused);
        play_menu_sound(kMenuSoundCursor);
        const bool list = s == kList;
        if (p.step(by, rows)) {
            row_slide_.start(view(s), anim(list ? (by > 0 ? 402 : 403) : (by > 0 ? 406 : 407)), by);
            blink(s, list ? kListArrows : kChoiceArrows);
        }
        (list ? list_frames_ : choice_frames_).set(p.row, anim(FrameCursor::kPulseAnim));
    }
    void page(int by)
    {
        const int was = at_.cursor();
        at_.page(by, kRows, rivals_->count());
        play_menu_sound(at_.cursor() != was ? kMenuSoundCursor : kMenuSoundRefused);
        list_frames_.set(at_.row, anim(FrameCursor::kPulseAnim));
    }
    void turn_over(int by) // to the next in the list, round its ends
    {
        const int n = rivals_->count();
        play_menu_sound(kMenuSoundCursor);
        at_.place((at_.cursor() + n + by) % n, kRows, n);
        view(kPlate).play(kSlideSlot, anim(by > 0 ? 410 : 411), false);
        view(kMarks).play(kSlideSlot, anim(414), false);
        blink(kPlate, kPlateArrows);
        sliding_ = 1;
    }

    // ---- states ----
    void close(int to) override // 0x2D9470
    {
        list_frames_.deactivate();
        choice_frames_.deactivate();
        switch (state_) {
        case kListed:
            if (to == kSorting) return;
            take(kList, 401);
            return;
        case kSorting: take(kChoices, 405); return;
        case kCar:
        case kPostCar:
            if (to == kProfile || to == kPostProfile) return;
            take(kPlate, 409);
            take(kMarks, 413);
            vanish(kNothing);
            return;
        case kProfile:
        case kPostProfile: take(kSheet, 416); return;
        default: return;
        }
    }
    void left(int) override // 0x2D5F80
    {
        if (state_ == kSorting && std::exchange(sorts_, false)) {
            order_ = choice_.cursor();
            rivals_->sort(*save_, order_);
            at_ = {};
        }
        if (state_ == kRiding) save_->borrow_car(record(driver()));
    }
    void open(int from) override // 0x2D9D40
    {
        switch (state_) {
        case kListed:
            if (from != kSorting) bring(kList, 400);
            blink(kList, kListArrows);
            list_frames_.restart(at_.row, anim(FrameCursor::kPulseAnim));
            return;
        case kSorting:
            choice_ = {};
            bring(kChoices, 404);
            blink(kChoices, kChoiceArrows);
            choice_frames_.restart(0, anim(FrameCursor::kPulseAnim));
            return;
        case kCar:
        case kPostCar:
            plate_ = at_.cursor();
            if (from <= kListed) {
                bring(kPlate, 408);
                bring(kMarks, 412);
            }
            blink(kPlate, kPlateArrows);
            return;
        case kProfile:
        case kPostProfile:
            line_ = 0;
            bring(kSheet, 415);
            blink(kSheet, kSheetArrows);
            return;
        case kAskRide:
            answer_ = kYes;
            question_.open(fe_->anims);
            return;
        case kRiding: message_.open(fe_->anims); return;
        default: return;
        }
    }
    void move() override
    {
        list_frames_.advance();
        choice_frames_.advance();
        row_slide_.advance();
        if (sliding_ == 0) return;
        if (sliding_++ == kTurnOver) plate_ = at_.cursor();
        const bool plate = view(kPlate).advance(kSlideSlot), marks = view(kMarks).advance(kSlideSlot);
        if (plate || marks) return;
        plate_ = at_.cursor();
        sliding_ = 0;
    }

    // ---- what the screens show ----
    void fill(const TextBank& bank) override
    {
        if (shown(kList)) fill_list(bank);
        if (shown(kChoices)) fill_choices(bank);
        if (shown(kPlate)) fill_plate(bank);
        if (shown(kSheet)) fill_sheet(bank);
    }
    std::vector<u16> right_word(const TextBank& bank, int d) const // 0x2D71A4
    {
        const ParkingBoard::Past p = past(d);
        const bool seen = p.known >= kSeen;
        if (order_ < kLongCourses) {
            const int c = row(d).course;
            return (save_->unlocked_courses() >> c & 1u) != 0 ? bank.string(kCourseName + ConnectionText::course_order(c)) : bank.string(kUnknown);
        }
        switch (order_) {
        case RivalList::kBeaten:
        case RivalList::kUnbeaten: return bank.string(p.won > 0 ? kBeatenWord : kNoData);
        case RivalList::kTeam:
            if (row(d).team < 0) return bank.string(kNone);
            return bank.string(seen ? kTeamName + static_cast<u32>(row(d).team) : kUnknown);
        case RivalList::kCompanion: return bank.string(p.known >= kCompanion ? kCompanionWord : kNone);
        default: return bank.string(seen ? kCarNameFirstString + static_cast<u32>(SaveState::record_car(record(d)).car) : kUnknown);
        }
    }
    void fill_list(const TextBank& bank)
    {
        const bool still = steady() && state_ == kListed, told = steady();
        const int n = rivals_->count();
        for (int r = 0; r <= kRows; ++r) {
            const int i = row_slide_.entry(at_.top, r, kRows);
            const i32 texts = kRowTexts * r;
            const bool there = i >= 0 && i < n;
            set(kList, kFirstIcon + 2 * r, kPicture, there && past(rivals_->driver(i)).won > 0 ? 0 : 1);
            for (i32 t = kRight; t <= kNumberColumn; ++t) put(kList, t + texts, {});
            if (!there || !told) continue;
            const int d = rivals_->driver(i);
            const bool seen = past(d).known >= kSeen;
            put(kList, kNumberColumn + texts, format_text(bank.string(kPlaceNumber), {TextArg::num(d + 1)}), kLabel);
            if (seen && order_ == RivalList::kCarName) {
                const CarSpec* car = db_->car(SaveState::record_car(record(d)).car);
                put(kList, kMakerColumn + texts, car ? bank.string(car->maker) : std::vector<u16>{});
            } else {
                put(kList, kNameColumn + texts, bank.string(seen ? kNickname + static_cast<u32>(d) : kUnknown));
            }
            put(kList, (order_ < kLongCourses || order_ == RivalList::kTeam ? kRight : kCarColumn) + texts, right_word(bank, d));
        }
        show(kList, kSortHint, still);
        show(kList, kListArrows, still && n > kRows);
        show(kList, 0, at_.top > 0);
        show(kList, 1, at_.top + kRows < n);
        show(kList, kPageBack, still && at_.cursor() > 0);
        show(kList, kPageOn, still && at_.cursor() < n - 1);
    }
    void fill_choices(const TextBank& bank) // 0x2D6DE0
    {
        const bool still = steady();
        for (int r = 0; r <= kChoiceRows; ++r) {
            const int c = row_slide_.entry(choice_.top, r, kChoiceRows);
            const bool there = still && c >= 0 && c < RivalList::kOrders, course = c < kLongCourses, may = there && (orders_ >> c & 1u) != 0;
            put(kChoices, r, !there || !course ? std::vector<u16>{} : bank.string(may ? kCourseName + ConnectionText::course_order(c) : kUnknown));
            put(kChoices, kOrderText + r, !there || course ? std::vector<u16>{} : bank.string(kFirstOrder + static_cast<u32>(c)));
            for (const i32 text : {r, kOrderText + r}) view(kChoices).set_property(view(kChoices).item_by_id(text), kOpacity, may ? 1.0f : kDimmed);
        }
        show(kChoices, kChoiceArrows, still);
        show(kChoices, kChoiceUp, choice_.top > 0);
        show(kChoices, kChoiceDown, choice_.top + kChoiceRows < RivalList::kOrders);
    }
    void fill_plate(const TextBank& bank) // 0x2D7770, 0x2D6C40
    {
        constexpr std::array<int, 9> kRacePicture{9, 4, 9, 6, 7, 10, 5, 9, 4};
        constexpr std::array<int, 16> kRankPicture{-1, -1, 51, 38, 46, 50, 47, 48, 49, 39, 43, 44, 45, 42, 41, 40};
        const int d = driver();
        const DriverEntry& r = row(d);
        const ParkingBoard::Past p = past(d);
        const bool seen = p.known >= kSeen, still = steady() && !sliding(), told = still || sliding_ == 0;
        show(kPlate, kPlateArrows, still && at_plate());
        show(kPlate, kRaceKinds, seen);
        if (seen) set(kPlate, kRaceKind, 0, static_cast<std::size_t>(r.race_kind) < kRacePicture.size() ? kRacePicture[static_cast<std::size_t>(r.race_kind)] : 9);
        show(kPlate, kMoreHint, p.won > 0);
        show(kPlate, kMorePlate, p.won > 0);
        show(kPlate, kCompanionMark, p.known >= kCompanion);
        const int rank = static_cast<std::size_t>(r.kind) < kRankPicture.size() ? kRankPicture[static_cast<std::size_t>(r.kind)] : -1;
        show(kMarks, 1, seen && r.team >= 0);
        show(kMarks, 0, seen && rank >= 0);
        if (seen && r.team >= 0) set(kMarks, 1, 0, r.team);
        if (seen && rank >= 0) set(kMarks, 0, 0, rank);
        put(kPlate, kNumberText, told ? format_text(bank.string(kPlateNumber), {TextArg::num(static_cast<int>(kLabel)), TextArg::num(d + 1)}) : std::vector<u16>{});
        put(kPlate, kName, told ? bank.string(seen ? kRivalName + static_cast<u32>(d) : kUnknown) : std::vector<u16>{});
        put(kPlate, kNick, told ? bank.string(seen ? kNickname + static_cast<u32>(d) : kUnknown) : std::vector<u16>{}, kLabel);
        seen || !at_plate() ? vanish(kNothing) : appear(kNothing);
        put(kNothing, 1, told ? bank.string(kNoInformation) : std::vector<u16>{});
    }
    void fill_sheet(const TextBank& bank) // 0x2D74A0, 0x2D6740
    {
        const int d = driver();
        const DriverEntry& r = row(d);
        const ParkingBoard::Past p = past(d);
        const std::vector<u8> rec = record(d);
        const int id = SaveState::record_car(rec).car;
        const CarSpec* car = db_->car(id);
        if (!car) return;
        constexpr std::array<int, 5> kDrivePicture{4, 5, 6, 7, 2};
        const bool still = steady();
        set(kSheet, kDrive, 0, id == kStrangeCar ? 3 : kDrivePicture[std::min<std::size_t>(car->drive, 4)]);
        set(kSheet, kTurbo, 0, car->aspiration != 0 ? 9 : 8);
        set(kSheet, kRideHintPicture, 0, state_ == kPostProfile ? 1 : 0);
        show(kSheet, kRideHint, state_ == kPostProfile || p.known >= kCompanion);
        const std::vector<u16>& words = bank.string(kProfileText + static_cast<u32>(d));
        lines_ = std::max(1 + static_cast<int>(std::ranges::count(words, u16{kTextNewLine})) - kLastLines, 0);
        show(kSheet, kSheetArrows, still && lines_ > 1);
        show(kSheet, kUp, line_ > 0);
        show(kSheet, kDown, line_ < lines_ - 1);
        view(kSheet).set_property(view(kSheet).item_by_id(kWords), 3, words_top_ - static_cast<float>(kLineHeight * line_));
        const auto tell = [&](i32 item, std::vector<u16> text, u32 palette = 0) { put(kSheet, item, still ? std::move(text) : std::vector<u16>{}, palette); };
        tell(kWords, words);
        tell(20, bank.string(car->maker));
        tell(22, bank.string(kCarNameFirstString + static_cast<u32>(id)));
        tell(kModel, bank.string(kCarModelFirstString + static_cast<u32>(id)), kLabel);
        for (i32 i = 0; i < 4; ++i) {
            tell(13 + i, bank.string(kFigureLabels[static_cast<std::size_t>(i)]), kLabel);
            tell(4 + i, bank.string(kLabels[static_cast<std::size_t>(i)]), kLabel);
        }
        CarFigures f = car_figures(bank, *car, rec);
        std::array<std::vector<u16>, 4> figures{std::move(f.displacement), std::move(f.weight), std::move(f.power), std::move(f.torque)};
        for (std::size_t i = 0; i < figures.size(); ++i) {
            if (car->record_state == kSecretState) figures[i] = format_text(bank.string(kSecretFigures[i]), {TextArg::num(0), TextArg::num(0), TextArg::num(0)});
            tell(i == 0 ? 12 : 16 + static_cast<i32>(i), std::move(figures[i]));
        }
        const std::vector<u16>& way = bank.string(race_direction(r) == 1 ? kUphill : kDownhill);
        tell(8, format_text(bank.string(kTwoStrings), {TextArg::str(bank.string(kCourseName + ConnectionText::course_order(r.course))), TextArg::str(way)}));
        tell(9, way);
        tell(10, format_text(bank.string(kTally), {TextArg::num(static_cast<int>(kRed)), TextArg::num(0), TextArg::num(std::min(p.won, kMostShown)), TextArg::num(static_cast<int>(kLosses)),
                                                   TextArg::num(static_cast<int>(kLabel)), TextArg::num(0), TextArg::num(std::min(p.lost, kMostShown))}));
        tell(11, bank.string(r.team >= 0 ? kTeamName + static_cast<u32>(r.team) : kNone));
    }

    void draw_behind(GameContext& ctx) override
    {
        if (!shown(kPlate) || past(driver()).known < kSeen) return;
        const std::vector<u8> rec = record(driver());
        const SaveState::GarageCar g = SaveState::record_car(rec);
        car_view_.show(ctx, *db_, g.car, g.colour >= 0 ? g.colour : -1, car_tuning(rec));
        car_view_.turn();
        car_view_.draw(ctx, 0, 0, 640, 448);
    }

    std::vector<u16> words(const TextBank& bank) const override { return bank.string(state_ == kRiding ? kChanged : kQuestion); }
    std::vector<u16> help(const TextBank&) const override { return {}; }
    u32 hints() const override
    {
        const ParkingBoard::Past p = past(driver());
        const bool cannot = (at_plate() && p.won <= 0) || (state_ == kProfile && p.known < kCompanion);
        return cannot ? HelpBar::kHintCancel : kQuestionHints;
    }

    std::optional<CarDatabase> db_;
    std::optional<RaceTables> tables_;
    std::optional<PresetCars> presets_;
    std::optional<RivalList> rivals_;
    FrameCursor list_frames_, choice_frames_;
    RowSlide row_slide_;
    CarView car_view_{"rival-car", kGarageStudioEntry};
    ListPlace at_, choice_;
    u32 orders_ = 0;
    int order_ = RivalList::kNumber;
    bool sorts_ = false;   // a choice was made, and is carried out as the choices go
    int plate_ = 0;        // whose plate and car it is: the cursor's, but for the first half of a slide
    int sliding_ = 0;      // its frame, from 1
    int line_ = 0, lines_ = 0; // of the words about them: the first shown, and how many can be
    float words_top_ = 0.0f;
};

} // namespace

std::unique_ptr<FrontEndPage> make_rival_info_page() { return std::make_unique<RivalInfoPage>(); }

} // namespace txrd2r
