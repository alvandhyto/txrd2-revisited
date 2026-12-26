// RECORD CHALLENGE (front-end page 30): its attacks, what each is run with, and the lists of best runs
// (docs/specs/record_challenge.md §2).
#include "formats/car_db.hpp"
#include "formats/race_table.hpp"
#include "game/net_page.hpp"
#include "game/race_records.hpp"
#include "game/race_session.hpp"
#include "game/record_lists.hpp"

#include <optional>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kBack, kIcons, kLines, kSheetBack, kChoices, kSheetTitle, kSheet, kParkSheet, kCategories, kRankBack, kTimes, kPoints,
                                 kCourses, kLevels };
// The game's numbers
enum State { kMenu = 0, kEnd = 1, kSave = 2, kPrepare = 3, kTimeRanks = 4, kPointRanks = 5, kParkRanks = 6, kAttack = 7, kCategory = 8, kNoCar = 9,
             kPark = 10, kParkCategory = 11, kNoParkCar = 12, kGo = 13, kFactory = 14, kNoCustomCars = 15, kExchange = 16, kNothingLeft = 17 };
enum Icon { kTimeIcon, kPointsIcon, kParkIcon, kFactoryIcon, kExchangeIcon, kOptionIcon, kExitIcon, kIconCount };
enum Line { kPreparation, kRanking };
enum Choice { kGoAttack, kCourseAndGhost, kCarSelect, kChoiceCount };

constexpr std::size_t kLightsSlot = 4;
constexpr int kRows = 3; // of a list, and a fourth that shows while they move

// Strings
constexpr u32 kIconName = 2599, kIconHelp = 2606, kEndQuestion = 2618, kSaveQuestion = 2619, kChoiceName = 2637, kBeginHelp = 2632, kCategoryName = 858,
              kCategoryHelp = 970, kNoCarText = 2645, kDown = 819, kPassword = 915, kEmptyPassword = 2685;
constexpr u32 kNoTime = 884, kNoPoints = 883, kNoHits = 882, kNoName = 881, kNothing = 880, kNoDrive = 879, kTimeFormat = 951, kHitsFormat = 940,
              kPointsFormat = 1021;
constexpr u32 kUnit = 4, kLabel = 4; // palettes

struct Lines { // the page's lists of two
    u32 first, second, help_first, help_second;
};

class RecordChallengePage final : public NetPage {
public:
    RecordChallengePage()
        : NetPage({19438, 19439, 19432, 19433, 19434, 19435, 19436, 19405, 19427, 19430, 19431, 19428, 19429}, 19437)
    {
    }

private:
    int home() const override { return kMainMenuPage; }
    bool with_header() const override { return false; }
    bool timed(int) const override { return true; }
    RecordChoice& chosen() { return fe_->record; }
    const RecordChoice& chosen() const { return fe_->record; }

    bool begin(GameContext& ctx, std::string* error) override
    {
        ctx_ = &ctx;
        tables_ = RecordTables::load(ctx.vfs, error);
        trials_ = RaceTables::load(ctx.vfs, error);
        cars_ = CarDatabase::load(ctx.vfs, error);
        if (!tables_ || !trials_ || !cars_) return false;
        book_.emplace(*save_);
        book_->prepare(*tables_);
        icons_.attach(&view(kIcons), 26);
        lines_.attach(&view(kLines), 19);
        choices_.attach(&view(kChoices), 14);
        categories_.attach(&view(kCategories), 15);
        rows_.attach(&view(kTimes), 92);
        point_rows_.attach(&view(kPoints), 74);
        for (FrameCursor* c : frames()) c->deactivate();
        course_.attach(view(kCourses), 0, 1, anim(237), anim(238), 0);
        level_.attach(view(kLevels), 0, 1, anim(237), anim(238), 0);

        icon_ = chosen().attack; // 0x2CED10
        switch (fe_->previous_page) {
        case kMainMenuPage: icon_ = kTimeIcon; break;
        case kSystemDataPage:
            icon_ = kExitIcon;
            break;
        case kOptionPage: icon_ = kOptionIcon; break;
        case kRecordFactoryPage:
            factory_ = fe_->record_line;
            icon_ = kFactoryIcon;
            state_ = kFactory;
            break;
        case kRecordExchangePage:
            exchange_ = fe_->record_line;
            icon_ = kExchangeIcon;
            state_ = kExchange;
            break;
        case kRecordCarPage:
        case kRecordCoursePage:
            state_ = sheet_state();
            choice_ = fe_->previous_page == kRecordCarPage ? kCarSelect : kCourseAndGhost;
            break;
        default: // from a race
            if (!chosen().car.empty()) state_ = kPrepare;
            break;
        }
        return true;
    }

    int sheet_state() const { return chosen().attack == RecordChoice::Gymkhana ? kPark : kAttack; }
    std::array<FrameCursor*, 6> frames() { return {&icons_, &lines_, &choices_, &categories_, &rows_, &point_rows_}; }
    bool listing() const { return state_ == kPrepare || state_ == kFactory || state_ == kExchange; }
    bool ranking() const { return state_ == kTimeRanks || state_ == kPointRanks || state_ == kParkRanks; }
    static bool window(int state) { return state == kEnd || state == kSave || state == kNoCar || state == kNoParkCar || state == kNoCustomCars || state == kNothingLeft; }
    bool ranks_by_time() const { return state_ == kTimeRanks || (state_ == kParkRanks && !park_points_); }
    int& line() { return state_ == kPrepare ? prepare_ : state_ == kFactory ? factory_ : exchange_; }

    // --- States (0x2CBD80 comes, 0x2CAF30 goes) ---
    void open(int from) override
    {
        const u32 pulse = FrameCursor::kPulseAnim;
        switch (state_) {
        case kMenu:
            if (from < 0) {
                bring(kBack, 260);
                view(kBack).play(2, anim(261), true);
            }
            show_icons(true);
            if (from != kEnd) bring(kIcons, 262);
            view(kIcons).finish(anim(263));
            icons_.restart(icon_, anim(pulse));
            break;
        case kEnd:
        case kSave: question_.open(fe_->anims); break;
        case kPrepare:
        case kFactory:
        case kExchange:
            if (from < 0) {
                appear(kBack, 260);
                view(kBack).play(2, anim(261), true);
                appear(kIcons, 263);
            }
            show_icons(false);
            if (from != kNoCustomCars && from != kNothingLeft) bring(kLines, 265);
            lines_.restart(line(), anim(pulse));
            vanish(kSheetBack);
            break;
        case kAttack:
        case kPark: {
            const bool park = state_ == kPark;
            if (from != kCategory && from != kParkCategory && from != kNoCar && from != kNoParkCar) bring_sheet_back();
            set(kSheetBack, 9, kPicture, park ? 14 : chosen().attack == RecordChoice::Points ? 9 : 16);
            set(kSheetTitle, 0, kPicture, chosen().attack);
            if (from != kNoCar && from != kNoParkCar) {
                bring(kChoices, 251);
                bring(kSheetTitle, 253);
                bring(park ? kParkSheet : kSheet, park ? 258 : 255);
                view(park ? kParkSheet : kSheet).play(kPulseSlot, anim(257), true, view(park ? kParkSheet : kSheet).item_by_id(park ? 72 : 90));
            }
            choices_.restart(choice_, anim(pulse));
            break;
        }
        case kCategory:
        case kParkCategory:
            bring(kCategories, 192);
            categories_.restart(category_ = chosen().category, anim(pulse));
            break;
        case kNoCar:
        case kNoParkCar:
        case kNoCustomCars:
        case kNothingLeft: message_.open(fe_->anims); break;
        case kTimeRanks:
        case kPointRanks:
        case kParkRanks: open_ranks(); break;
        case kGo: start_race(); break;
        default: break;
        }
    }
    static constexpr i32 kPicture = 0; // of a screen's item (docs/formats/anim.md §3)

    void show_icons(bool shown)
    {
        for (const i32 group : {25, 26, 27}) show(kIcons, group, shown);
    }
    void bring_sheet_back()
    {
        for (const std::size_t s : {std::size_t{kBack}, std::size_t{kIcons}}) vanish(s);
        bring(kSheetBack, 248);
        view(kSheetBack).play(2, anim(249), true);
        view(kSheetBack).play(kLightsSlot, anim(250), true);
    }
    void open_ranks()
    {
        for (const std::size_t s : {std::size_t{kBack}, std::size_t{kIcons}}) vanish(s);
        const bool time = state_ == kTimeRanks, park = state_ == kParkRanks;
        at_ = {};
        rank_course_ = 0;
        rank_way_ = 0;
        rank_category_ = RecordChoice::NormalCar;
        park_points_ = false;
        bring(kRankBack, 233);
        blink(kRankBack, 21);
        bring(park ? kLevels : kCourses, 235);
        (park ? level_ : course_).show(0);
        const std::size_t list = time ? kTimes : kPoints;
        bring(list, time ? 239 : 244);
        view(list).play(kPulseSlot, anim(243), true, view(list).item_by_id(time ? 90 : 72));
        rank_frames().restart(0, anim(FrameCursor::kPulseAnim));
        set(kRankBack, 2, kPicture, park ? 10 : 13);
        set(kRankBack, 15, kPicture, time ? 9 : park ? 8 : 6);
        if (!time) set(kPoints, 34, kPicture, 0);
    }
    FrameCursor& rank_frames() { return state_ == kTimeRanks ? rows_ : point_rows_; }
    std::size_t rank_list() const { return state_ == kTimeRanks ? kTimes : kPoints; }

    void close(int to) override
    {
        if (!window(to) || to == kEnd)
            for (FrameCursor* c : frames()) c->deactivate();
        switch (state_) {
        case kMenu:
            if (to == kPrepare || to == kFactory || to == kExchange) take_icons();
            break;
        case kPrepare:
        case kFactory:
        case kExchange:
            if (!window(to) && to >= 0) take(kLines, 266);
            break;
        case kAttack:
        case kPark:
            if (to != kPrepare && to != kCategory && to != kParkCategory) break;
            take(kChoices, 252);
            take(kSheetTitle, 254);
            take(state_ == kPark ? kParkSheet : kSheet, state_ == kPark ? 259 : 256);
            break;
        case kCategory:
        case kParkCategory:
            if (to >= 0) take(kCategories, 193);
            break;
        case kTimeRanks:
        case kPointRanks:
        case kParkRanks:
            take(kRankBack, 234);
            take(state_ == kTimeRanks ? kTimes : kPoints, state_ == kTimeRanks ? 240 : 245);
            take(state_ == kParkRanks ? kLevels : kCourses, 236);
            break;
        default: break;
        }
    }
    void take_icons()
    {
        // They shrink, but the bar with the name stays.
        view(kIcons).play(kIconsAway, anim(264), false);
        icons_leave_ = true;
    }
    static constexpr std::size_t kIconsAway = 5;
    void left(int to) override
    {
        if (ranking() && to == kPrepare) back_to_menu_screens();
        if (sheet_state() == state_ && to == kPrepare) back_to_menu_screens();
    }
    void back_to_menu_screens()
    {
        vanish(kSheetBack);
        appear(kBack);
        appear(kIcons);
    }

    // --- Keys ---
    void handle(MenuCode code) override
    {
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (ranking()) return handle_ranks(code, across, down);
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) return back();
        if (state_ == kMenu && across != 0) {
            move(icon_, across, kIconCount, icons_);
        } else if (listing() && down != 0) {
            move(line(), down, 2, lines_);
        } else if ((state_ == kAttack || state_ == kPark) && across != 0) {
            move(choice_, across, kChoiceCount, choices_);
        } else if ((state_ == kCategory || state_ == kParkCategory) && across != 0) {
            const int before = category_;
            do category_ = (category_ + across + 3) % 3;
            while (!has_cars(category_));
            play_menu_sound(category_ == before ? kMenuSoundRefused : kMenuSoundCursor);
            categories_.set(category_, anim(FrameCursor::kPulseAnim));
        } else if ((state_ == kEnd || state_ == kSave) && down != 0) {
            answer_ = 1 - answer_;
            play_menu_sound(kMenuSoundCursor);
        }
    }
    void move(int& cursor, int by, int n, FrameCursor& frames)
    {
        cursor = (cursor + by + n) % n;
        play_menu_sound(kMenuSoundCursor);
        frames.set(cursor, anim(FrameCursor::kPulseAnim));
    }
    bool has_cars(int category) const // 0x2C70A8
    {
        return category == RecordChoice::NormalCar || (category == RecordChoice::PlayersCar ? !save_->garage().empty() : !book_->custom_cars().empty());
    }

    void confirm() // 0x2C6BE0
    {
        play_menu_sound(kMenuSoundConfirm);
        switch (state_) {
        case kMenu:
            switch (icon_) {
            case kFactoryIcon: return go(kFactory);
            case kExchangeIcon: return go(kExchange);
            case kOptionIcon: return leave(kOptionPage);
            case kExitIcon: return ask(kEnd);
            default:
                prepare_ = kPreparation;
                chosen().start(icon_, !ctx_->config || ctx_->config->game_switches.back() != 0);
                return go(kPrepare);
            }
        case kEnd:
            if (answer_ == kNo) return go(kMenu);
            return ask(kSave);
        case kSave:
            if (answer_ == kNo) return leave(kMainMenuPage);
            fe_->system_data_job = 2;
            return leave(kSystemDataPage);
        case kPrepare:
            if (prepare_ == kPreparation) return go(sheet_state());
            return go(kTimeRanks + chosen().attack);
        case kAttack:
        case kPark:
            if (choice_ == kCourseAndGhost) return leave(kRecordCoursePage);
            if (choice_ == kCarSelect) return go(state_ == kPark ? kParkCategory : kCategory);
            if (chosen().car.empty()) return go(state_ == kPark ? kNoParkCar : kNoCar);
            return go(kGo);
        case kCategory:
        case kParkCategory: fe_->record_category = category_; return leave(kRecordCarPage);
        case kFactory: {
            const std::size_t made = book_->custom_cars().size();
            if (factory_ == 0 ? made >= RecordBook::kCustomCars : made == 0) return go(kNoCustomCars); // no room, or none yet
            fe_->record_line = factory_;
            return leave(kRecordFactoryPage);
        }
        case kExchange:
            if (!anything_left()) return go(kNothingLeft);
            fe_->record_line = exchange_;
            return leave(kRecordExchangePage);
        case kNoCar: return go(kAttack);
        case kNoParkCar: return go(kPark);
        case kNoCustomCars: return go(kFactory);
        case kNothingLeft: return go(kExchange);
        default: return;
        }
    }
    void ask(int state)
    {
        answer_ = kYes;
        go(state);
    }
    void back() // 0x2C6B20
    {
        play_menu_sound(kMenuSoundBack);
        switch (state_) {
        case kMenu: return ask(kEnd);
        case kEnd:
        case kSave: return go(kMenu);
        case kPrepare:
        case kFactory:
        case kExchange: return go(kMenu);
        case kAttack:
        case kPark: return go(kPrepare);
        case kCategory:
        case kParkCategory: return go(sheet_state());
        case kNoCar: return go(kAttack);
        case kNoParkCar: return go(kPark);
        case kNoCustomCars: return go(kFactory);
        case kNothingLeft: return go(kExchange);
        default: return;
        }
    }

    void handle_ranks(MenuCode code, int across, int down)
    {
        if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            return go(kPrepare);
        }
        if (code == MenuCode::R1) {
            play_menu_sound(kMenuSoundCursor);
            if (state_ == kParkRanks) park_points_ = !park_points_;
            else rank_way_ = 1 - rank_way_;
        } else if (code == MenuCode::R2) {
            play_menu_sound(kMenuSoundCursor);
            rank_category_ = (rank_category_ + 1) % 3;
        } else if (across != 0) {
            const bool park = state_ == kParkRanks;
            int& row = park ? rank_way_ : rank_course_;
            const int n = park ? RecordChoice::kLevels : RecordChoice::kCourses;
            row = (row + across + n) % n;
            play_menu_sound(kMenuSoundCursor);
            (park ? level_ : course_).set(row, across > 0);
        } else if (down != 0) {
            const int to = at_.cursor() + down;
            if (to < 0 || to >= RecordList::kLength) return play_menu_sound(kMenuSoundRefused);
            play_menu_sound(kMenuSoundCursor);
            if (at_.step(down, kRows)) {
                slide_ = down;
                const bool time = state_ == kTimeRanks;
                view(rank_list()).play(kRowsSlot, anim(down > 0 ? (time ? 241 : 246) : (time ? 242 : 247)), false);
            } else {
                rank_frames().set(at_.row, anim(FrameCursor::kPulseAnim));
            }
        }
    }
    static constexpr std::size_t kRowsSlot = 13;
    bool sliding() const override { return slide_ != 0 || course_.moving() || level_.moving(); }

    void move() override
    {
        for (FrameCursor* c : frames()) c->advance();
        course_.frame();
        level_.frame();
        if (icons_leave_) icons_leave_ = view(kIcons).advance(kIconsAway);
        if (slide_ != 0 && !view(rank_list()).advance(kRowsSlot)) slide_ = 0;
    }

    bool anything_left() const // of cars or courses to exchange points for
    {
        for (int n = 0; n < (exchange_ == 0 ? RecordBook::kCars : RecordBook::kCourses); ++n)
            if (exchange_ == 0 ? book_->offers_car(*tables_, n) : !book_->owns_course(n)) return true;
        return false;
    }
    void start_race()
    {
        const TrialEntry* trial = trials_->trial(RaceSession::kDriftKind, 0, chosen().way);
        const int limit = chosen().kind() == RaceSession::kDriftKind && trial ? time_of_frames(trial->frames) : 0;
        ctx_->race = std::make_shared<RaceSession>(record_run(chosen(), *tables_, *book_, limit));
        TXRD2R_LOG_INFO("record challenge: kind %d on course %d", ctx_->race->kind, ctx_->race->run.course);
        leave(kCarRunPage);
    }

    // --- What it shows ---
    std::vector<u16> number(int n) const { return format_text(bank()->string(kRecordNumber), {TextArg::num(n)}); }
    const TextBank* bank() const { return fe_->text->bank(); }

    void fill(const TextBank& bank) override
    {
        const auto points = number(book_->points());
        put(kBack, 17, points);
        put(kSheetBack, 10, points);
        put(kRankBack, 13, points);
        put(kIcons, 23, bank.string(kIconName + static_cast<u32>(icon_)));
        if (listing() || state_ == kNoCustomCars || state_ == kNothingLeft) {
            const Lines l = lines(state_);
            put(kLines, 0, bank.string(l.first));
            put(kLines, 1, bank.string(l.second));
        }
        put(kCategories, 11, bank.string(kCategoryName + static_cast<u32>(category_)));
        put(kChoices, 11, bank.string(kChoiceName + static_cast<u32>(choice_)));
        if (shown(kSheet)) fill_sheet(bank);
        if (shown(kParkSheet)) fill_park_sheet(bank);
        if (ranking()) fill_ranks(bank);
    }
    static Lines lines(int state)
    {
        switch (state) {
        case kFactory:
        case kNoCustomCars: return {2660, 2661, 2662, 2663};
        case kExchange:
        case kNothingLeft: return {2646, 2647, 2648, 2649};
        default: return {2613, 854, 2614, 2617};
        }
    }
    std::vector<u16> time_text(const TextBank& bank, int time) const
    {
        const int t = std::clamp(time, 0, 99 * 60000 + 59999);
        return format_text(bank.string(kTimeFormat), {TextArg::num(t / 60000), TextArg::num(t / 1000 % 60), TextArg::num(t % 1000)});
    }
    std::vector<u16> points_text(const TextBank& bank, int points, int palette) const
    {
        return format_text(bank.string(kPointsFormat), {TextArg::num(palette), TextArg::num(points), TextArg::num(palette != 0 ? palette : static_cast<int>(kUnit))});
    }
    std::vector<u16> best_text(const TextBank& bank) // of the list the run would come into
    {
        const RecordChoice& c = chosen();
        const auto list = c.by_time() ? book_->times(c.race_course(), c.way, c.category) : book_->scores(c.race_course(), c.way, c.category);
        const auto runs = list ? list->entries() : std::vector<RecordList::Entry>{};
        if (!c.by_time()) return points_text(bank, runs.empty() ? 0 : runs.front().value, 1);
        return time_text(bank, runs.empty() ? 99 * 60000 + 59999 : runs.front().value + runs.front().time);
    }
    int chosen_car() const { return chosen().car.empty() ? -1 : SaveState::record_car(chosen().car).car; }
    // Maker, model code, driven wheels and name
    void put_car(const TextBank& bank, std::size_t s, i32 first)
    {
        const CarSpec* spec = cars_->car(chosen_car());
        const auto id = static_cast<u32>(chosen_car());
        const std::array<u32, 4> names = spec ? std::array<u32, 4>{spec->maker, kCarModelFirstString + id, 841u + spec->drive, kCarNameFirstString + id}
                                              : std::array<u32, 4>{kNoName, kNoName, kNoDrive, kNoName};
        for (i32 i = 0; i < 4; ++i) put(s, first + i, bank.string(names[static_cast<std::size_t>(i)]));
    }
    void fill_sheet(const TextBank& bank) // 0x2CA320
    {
        const RecordChoice& c = chosen();
        const auto label = [&](i32 id, u32 text) { put(kSheet, id, bank.string(text), kLabel); };
        label(0, c.attack == RecordChoice::Points ? 2627 : 2640);
        label(2, 2623);
        label(4, 2624);
        label(6, 2625);
        label(8, 2626);
        label(10, 2628);
        label(12, 2629);
        label(14, 2630);
        label(19, 2631);
        const bool skies = c.course < RecordChoice::kLongCourses;
        put(kSheet, 1, best_text(bank), 1);
        put(kSheet, 3, course_name(bank, c.course));
        put(kSheet, 5, bank.string(kDown + static_cast<u32>(c.way)));
        put(kSheet, 7, bank.string(skies ? weather_name(c.race_weather()) : kNothing));
        put(kSheet, 9, bank.string(skies ? (c.night ? 832 : 831) : kNothing));
        put(kSheet, 11, bank.string(855u + static_cast<u32>(c.ghost)));
        put(kSheet, 13, bank.string(c.car.empty() ? kNoName : kCategoryName + static_cast<u32>(c.category)));
        put_car(bank, kSheet, 15);
        put(kSheet, 20, bank.string(c.shift_assist ? 2642 : 2641));
        for (i32 id = 51; id <= 59; ++id) show(kSheet, id, choice_ == (id <= 55 ? kCourseAndGhost : kCarSelect));
        show(kSheet, 90, steady() || state_ != kAttack);
    }
    void fill_park_sheet(const TextBank& bank) // 0x2C9C40
    {
        const RecordChoice& c = chosen();
        const auto label = [&](i32 id, u32 text) { put(kParkSheet, id, bank.string(text), kLabel); };
        label(0, c.for_points ? 2627 : 2640);
        label(2, 2623);
        label(4, 2625);
        label(6, 2628);
        label(8, 2629);
        label(10, 2630);
        label(15, 2631);
        put(kParkSheet, 1, best_text(bank), 1);
        put(kParkSheet, 3, format_text(bank.string(c.for_points ? 2644 : 2643), {TextArg::num(c.way + 1)}));
        put(kParkSheet, 5, bank.string(weather_name(c.race_weather())));
        put(kParkSheet, 7, bank.string(855u + static_cast<u32>(c.ghost)));
        put(kParkSheet, 9, bank.string(c.car.empty() ? kNoName : kCategoryName + static_cast<u32>(c.category)));
        put_car(bank, kParkSheet, 11);
        put(kParkSheet, 16, bank.string(c.shift_assist ? 2642 : 2641));
        for (i32 id = 41; id <= 47; ++id) show(kParkSheet, id, choice_ == (id <= 43 ? kCourseAndGhost : kCarSelect));
        show(kParkSheet, 72, steady() || state_ != kPark);
    }

    void fill_ranks(const TextBank& bank) // 0x2C9030, 0x2C8880, 0x2C7CB0
    {
        const bool time = ranks_by_time(), park = state_ == kParkRanks, wide = state_ == kTimeRanks;
        const std::size_t s = rank_list();
        put(kRankBack, 19, bank.string(kPassword), 1);
        put(kRankBack, 20, bank.string(kEmptyPassword)); // PLACEHOLDER: the code of the run under the cursor (0x2CD210) isn't made
        put(kRankBack, 18, bank.string(park ? 2621u + (park_points_ ? 1 : 0) : kDown + static_cast<u32>(rank_way_)));
        put(kRankBack, 17, bank.string(kCategoryName + static_cast<u32>(rank_category_)));
        show(kRankBack, 21, steady() && !sliding());
        show(s, wide ? 40 : 32, at_.top > 0);
        show(s, wide ? 41 : 33, at_.top + kRows < RecordList::kLength);
        const int course = park ? RecordBook::kPark : rank_course_;
        const auto list = time ? book_->times(course, rank_way_, rank_category_) : book_->scores(course, rank_way_, rank_category_);
        const auto runs = list ? list->entries() : std::vector<RecordList::Entry>{};
        // While they move the rows still show what they did; the fourth is the one that comes.
        const int top = at_.top - slide_;
        const i32 columns = wide ? 9 : 7;
        for (int row = 0; row <= kRows; ++row) {
            const int place = row < kRows ? top + row : slide_ < 0 ? top - 1 : top + kRows;
            const int rank = (place + RecordList::kLength) % RecordList::kLength;
            set(s, row, kPicture, 10 + rank);
            const i32 first = 4 + columns * row;
            const RecordList::Entry* run = rank < static_cast<int>(runs.size()) ? &runs[static_cast<std::size_t>(rank)] : nullptr;
            const auto text = [&](i32 column, u32 id) { put(s, first + column, bank.string(id)); };
            const auto units = [&](u32 id) { return format_text(bank.string(id), {TextArg::num(0), TextArg::num(static_cast<int>(kUnit))}); };
            const i32 rest = wide ? 4 : 2; // the first column of the sky, the time of day and the car
            if (!run) {
                for (i32 i = 0; i < rest; ++i) put(s, first + i, i == 1 ? units(kNoHits) : time ? bank.string(kNoTime) : units(kNoPoints));
                for (i32 i = 0; i < 5; ++i) text(rest + i, i < 2 ? kNothing : kNoName);
                continue;
            }
            if (wide) {
                put(s, first, time_text(bank, run->value));
                put(s, first + 2, time_text(bank, run->time));
                put(s, first + 3, time_text(bank, run->value + run->time));
            } else {
                put(s, first, time ? time_text(bank, run->value + run->time) : points_text(bank, run->value, 0));
            }
            put(s, first + 1, format_text(bank.string(kHitsFormat), {TextArg::num(0), TextArg::num(run->wall_hits), TextArg::num(static_cast<int>(kUnit))}));
            text(rest, weather_name(run->weather));
            text(rest + 1, run->night != 0 ? 832 : 831);
            const CarSpec* spec = cars_->car(run->car);
            const u32 maker = spec ? u32{spec->maker} : kNoName, code = kCarModelFirstString + static_cast<u32>(run->car);
            text(rest + 2, wide ? code : maker);
            text(rest + 3, wide ? maker : code);
            text(rest + 4, kCarNameFirstString + static_cast<u32>(run->car));
        }
    }

    std::vector<u16> words(const TextBank& bank) const override
    {
        switch (state_) {
        case kEnd: return bank.string(kEndQuestion);
        case kSave: return bank.string(kSaveQuestion);
        case kNoCar:
        case kNoParkCar: return bank.string(kNoCarText);
        case kNoCustomCars: return bank.string(factory_ == 0 ? 2683 : 2684);
        case kNothingLeft: return bank.string(exchange_ == 0 ? 2650 : 2651);
        default: return {};
        }
    }
    std::vector<u16> help(const TextBank& bank) const override
    {
        const auto attack = static_cast<u32>(chosen().attack);
        switch (state_) {
        case kMenu: return bank.string(kIconHelp + static_cast<u32>(icon_));
        case kPrepare: return bank.string(prepare_ == kPreparation ? lines(state_).help_first + attack : lines(state_).help_second);
        case kFactory: return bank.string(factory_ == 0 ? lines(state_).help_first : lines(state_).help_second);
        case kExchange: return bank.string(exchange_ == 0 ? lines(state_).help_first : lines(state_).help_second);
        case kAttack:
        case kPark: return bank.string(choice_ == kGoAttack ? kBeginHelp + attack : choice_ == kCourseAndGhost ? 2635 : 2636);
        case kCategory:
        case kParkCategory: return bank.string(kCategoryHelp + static_cast<u32>(category_));
        default: return bank.string(kBlank);
        }
    }
    u32 hints() const override { return window(state_) ? kQuestionHints : kPlainHints; }

    GameContext* ctx_ = nullptr;
    std::optional<RecordTables> tables_;
    std::optional<RaceTables> trials_;
    std::optional<CarDatabase> cars_;
    std::optional<RecordBook> book_;
    FrameCursor icons_, lines_, choices_, categories_, rows_, point_rows_;
    SlidingPicture course_, level_;
    int icon_ = 0, prepare_ = 0, factory_ = 0, exchange_ = 0, choice_ = 0, category_ = 0;
    ListPlace at_;
    int slide_ = 0; // the way the rows of a list move
    int rank_course_ = 0, rank_way_ = 0, rank_category_ = 0;
    bool park_points_ = false;
    bool icons_leave_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_record_challenge_page() { return std::make_unique<RecordChallengePage>(); }

} // namespace txrd2r
