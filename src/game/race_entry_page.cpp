// Page 2: the entry sheet of the organised races and of the trials (docs/specs/frontend.md §25): the races of a kind that are
// held on a course, what they pay and ask for, their regulation, the paddock, and the start.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/car_model.hpp"
#include "formats/race_table.hpp"
#include "formats/text.hpp"
#include "game/car_view.hpp"
#include "game/career.hpp"
#include "game/car_record.hpp"
#include "game/front_end.hpp"
#include "game/lot_view.hpp"
#include "game/parts.hpp"
#include "game/prize_view.hpp"
#include "game/race_calendar.hpp"
#include "game/race_rules.hpp"
#include "game/race_session.hpp"
#include "game/sponsor_team.hpp"
#include "game/system_config.hpp"
#include "input/menu_code.hpp"
#include "menu/dialog.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/slide.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

namespace {

// §25.1 screens; the last two have a file for each course
enum ScreenIndex : std::size_t {
    kBackdrop, kRaceInfo, kTrialInfo, kTrialPicture, kEntryBar, kTrialBar, kSheetBack, kSheet, kNews, kStickerNews, kLevelNews,
    kSpec, kPaddockNames, kSpeech, kPlates, kPictures, kScreenCount
};
constexpr std::array<u32, kScreenCount> kEntries{19344, 19345, 19346, 19347, 19348, 19349, 19350, 19351, 19650, 19652, 19651,
                                                 19585, 19352, 19649, 19353, 19364};

// §25.2: the page's states, by the game's numbers.
enum class State {
    Races = 0, Bar = 1, RaceSheet = 2, Trials = 3, TrialBar = 4, TrialSheet = 5, Assist = 6, Violation = 7, GarageFull = 8,
    LowLevel = 9, Paddock = 10, Talk = 11, StickerWon = 12, CarWon = 13, CarTold = 14, PartWon = 15, LevelUp = 16
};
enum class Phase { Opening, Steady, Closing };
enum BarItem { kEntry, kToPaddock, kCourseData, kBarItems };
enum TrialItem { kTrialEntry, kTrialCourseData, kTrialItems };

constexpr int kKinds = 4, kNormal = 0, kTrialKind = 1, kMaster = 3; // GO PASS's kinds of race
constexpr int kPlaces = 5, kSheetRows = 4, kShownCars = 3, kTopLevel = 20;
constexpr int kDrivers = static_cast<int>(LotView::kPlaces), kNobody = -1, kTeamDriver = 2; // of Career::driver_class
constexpr int kRivalCar = 3, kNoMaker = 17; // a car record's state; a maker of the database

// Strings
constexpr std::array<u32, 3> kRaceName{676, 646, 636}; // by rank, plus the race's number
constexpr u32 kTrialName = 626, kNone = 881, kNoTime = 884, kNoPoints = 880, kNumber = 806, kSlash = 1029, kPts = 919, kPoints = 1021,
              kLevel = 3869, kTime = 951, kStickerName = 2502, kAttackFormat = 863, kAttack = 865, kAttackGymkhana = 873,
              kAttackDrift = 926, kKindText = 3823, kAdvanceText = 3826, kMasterText = 3856, kTrialText = 3866,
              kSpecialCar = 3816, kRivalCarText = 3817, kViolation = 3820, kLevelNeeded = 3821, kGarageFull = 3822, kAssistQuestion = 835,
              kListHelp = 3807, kBarName = 3808, kTrialBarName = 3811, kBarHelp = 3813, kTrialBarHelp = 3818, kBlank = 814,
              kDriverName = 1087, kNickname = 1728, kSpeechWords = 5406,
              kStickerNumber = 3870, kStickerDay = 3871, kLevelUp = 3872, kLevelNow = 3873, kCarAcquired = 3874, kPartAcquired = 3875;
constexpr u32 kDigits = 1, kLabels = 4, kFrom = 3; // text palettes

constexpr i32 kPictureProperty = 0, kOpacityProperty = 15;
constexpr u32 kPulse = FrameCursor::kPulseAnim, kArrowPulse = 584;
constexpr std::size_t kEnterSlot = 0, kExitSlot = 1, kLoopSlot = 2, kShineSlot = 3, kFadeSlot = 13;

std::vector<u16> operator+(std::vector<u16> a, const std::vector<u16>& b)
{
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

class RaceEntryPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        ctx_ = &ctx;
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        course_ = std::clamp(ctx.go_pass_course, 0, 10);
        kind_ = std::clamp(ctx.go_pass_race, 0, kKinds - 1);
        std::string error;
        db_ = CarDatabase::load(ctx.vfs, &error);
        tables_ = RaceTables::load(ctx.vfs, &error);
        paints_ = PaintTable::load(ctx.vfs, &error);
        presets_ = PresetCars::load(ctx.vfs, &error);
        team_ = SponsorTeam::load(ctx.vfs, &error);
        if (!db_ || !tables_ || !presets_ || !team_ || !save_) {
            TXRD2R_LOG_ERROR("race entry: %s", save_ ? error.c_str() : "no save");
            leave(kGoPassPage);
            return;
        }
        std::vector<ScreenView> loaded;
        for (std::size_t i = 0; i < kScreenCount; ++i) {
            const u32 entry = kEntries[i] + (i >= kPlates ? static_cast<u32>(course_) : 0u);
            auto v = ScreenView::load(ctx.vfs, entry, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("race entry screen %u: %s", entry, error.c_str());
                leave(kGoPassPage);
                return;
            }
            loaded.push_back(std::move(*v));
        }
        screens_ = std::move(loaded);
        hud_.load(ctx.vfs);
        message_.load(ctx.vfs, Dialog::Kind::Message);
        question_.load(ctx.vfs, Dialog::Kind::YesNo);
        bar_frames_.attach(&screens_[kEntryBar], 15);
        trial_frames_.attach(&screens_[kTrialInfo], 52);
        trial_bar_frames_.attach(&screens_[kTrialBar], 12);
        const auto slide = [&](Slide& s, ScreenIndex v, u32 forward, u32 back) { s = {&screens_[v], anim(forward), anim(back)}; };
        slide(names_, kRaceInfo, 100, 101);
        slide(plates_, kPlates, 125, 126);
        slide(trials_, kTrialInfo, 106, 107);
        slide(cars_, kSheet, 119, 120);
        slide(drivers_, kPaddockNames, 122, 123);
        slide(pictures_, kPictures, 128, 128);
        slide(trial_pictures_, kTrialPicture, 110, 110);
        pictures_.slot = trial_pictures_.slot = kFadeSlot;

        // §25.2: after a race the list stands on it, and what it left to tell comes first
        if (ctx.race) {
            const Purse& run = ctx.race->purse;
            const bool trial = ctx.race->kind == RaceSession::kGymkhanaKind || ctx.race->kind == RaceSession::kDriftKind;
            trial_kind_ = ctx.race->kind == RaceSession::kDriftKind ? 1 : 0;
            news_ = std::move(ctx.race->news);
            ctx.race.reset();
            list_races();
            if (trial) number_ = std::clamp(run.index, 0, RaceTables::kTrials - 1);
            else if (const auto it = std::find(held_.begin(), held_.end(), run.index); it != held_.end())
                number_ = static_cast<int>(it - held_.begin());
        } else {
            list_races();
        }
        if (kind_ != kTrialKind && held_.empty()) { // none is held any more
            leave(kGoPassPage);
            return;
        }
        if (fe.previous_page == kCourseDataPage) { // back on the bar it was asked for from
            number_ = std::clamp(fe.course_visit.number, 0, count() - 1);
            trial_kind_ = fe.course_visit.trial_kind;
            item_ = kCourseData;
            trial_item_ = kTrialCourseData;
            back_ = {list_state()};
            open(kind_ == kTrialKind ? State::TrialBar : State::Bar);
            return;
        }
        open(next_news().value_or(list_state()));
    }

    int state_number() const override { return static_cast<int>(state_); }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty() || leaving_) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Steady && !sliding() && !message_.busy() && !question_.busy()) handle(code);
        if (leaving_) return;
        advance();
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) {
            fill(*bank);
            if (message_.shown()) message_.frame(fe.text, 0, message(*bank));
        }
        if (question_.shown()) question_.frame(fe.text, assist_ ? 0 : 1, static_cast<int>(kAssistQuestion));
        if (state_ == State::CarWon || state_ == State::CarTold) car_view_.turn();
        if (state_ == State::StickerWon) prize_view_.frame();
        if (state_ == State::Paddock || state_ == State::Talk) paddock_.frame();
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        const auto show = [&](ScreenIndex s) { screens_[s].draw(r, fe.text); };
        // The pictures (layers 13 and 14) lie between the backdrop's two halves.
        const auto behind_and_before = [&](ScreenIndex pictures) {
            screens_[kBackdrop].draw_layers(r, 13, 15);
            show(pictures);
            screens_[kBackdrop].draw_layers(r, 0, 12);
        };
        const auto race_list = [&] {
            behind_and_before(kPictures);
            show(kPlates);
            show(kRaceInfo);
        };
        const auto trial_list = [&] {
            behind_and_before(kTrialPicture);
            show(kTrialInfo);
        };
        const State s = state_ == State::Assist ? back_.back() : state_;
        const bool telling = s >= State::Paddock;
        switch (s) {
        case State::Bar:
            race_list();
            show(kEntryBar);
            break;
        case State::Trials: trial_list(); break;
        case State::TrialBar:
            trial_list();
            show(kTrialBar);
            break;
        case State::RaceSheet:
        case State::TrialSheet:
            if (phase_ != Phase::Steady) s == State::RaceSheet ? race_list() : trial_list();
            show(kSheetBack);
            show(kSheet);
            break;
        case State::Paddock:
        case State::Talk:
            if (!paddock_.draw(ctx)) show(kBackdrop);
            show(kPaddockNames);
            if (s == State::Talk) show(kSpeech);
            break;
        case State::StickerWon:
            show(kNews);
            prize_view_.draw(ctx);
            show(kStickerNews);
            break;
        case State::CarWon:
        case State::CarTold:
            show(kNews);
            car_view_.draw(ctx, 0, 0, 640, 448);
            break;
        case State::PartWon: show(kNews); break;
        case State::LevelUp:
            show(kNews);
            show(kLevelNews);
            break;
        default: race_list(); break;
        }
        const TextBank* bank = fe.text ? fe.text->bank() : nullptr;
        if (!telling && s != State::RaceSheet && s != State::TrialSheet && !arriving() && bank) {
            const std::vector<u8> record = car();
            const int id = car_id(record);
            if (const CarSpec* spec = db_->car(id)) draw_car_spec_row(screens_[kSpec], *spec, id, *bank, r, fe.text, record);
        }
        hud_.set(*save_, bank, course_);
        hud_.draw(r, fe.text);
        if (message_.shown()) message_.draw(r, fe.text);
        if (question_.shown()) question_.draw(r, fe.text);
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help(), fe.help_hints);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    ScreenView& view(ScreenIndex s) { return screens_[s]; }

    // --- The races (§25.3) ---
    int rank() const { return kind_ == kNormal ? 0 : kind_ - 1; }
    State list_state() const { return kind_ == kTrialKind ? State::Trials : State::Races; }
    void list_races()
    {
        if (kind_ != kTrialKind) held_ = RaceCalendar(*save_, *tables_).held_on(course_, rank());
        first_ = RaceCalendar(*save_, *tables_).first_on(course_, rank());
    }
    int count() const { return kind_ == kTrialKind ? RaceTables::kTrials : static_cast<int>(held_.size()); }
    int race_number(int n) const { return held_[static_cast<std::size_t>(std::clamp(n, 0, count() - 1))]; }
    const RaceEntry& race() const { return *tables_->race(rank(), race_number(number_)); }
    int trial_race_kind() const { return trial_kind_ == 1 ? RaceSession::kDriftKind : RaceSession::kGymkhanaKind; }
    const TrialEntry& trial() const { return *tables_->trial(trial_race_kind(), trial_level(course_), number_); }
    // The race's picture and plate: each kind has its own among those of the course.
    int picture_of(int n) const { return (kind_ == kNormal ? 5 : kind_ == kMaster ? 4 : 0) + race_number(n) - first_; }
    bool won() const { return RaceCalendar(*save_, *tables_).won(rank(), race_number(number_)); }
    bool trial_won(int kind) const { return RaceCalendar(*save_, *tables_).trial_won(kind, course_, number_); }
    int level() const { return Career::level(RaceCalendar(*save_, *tables_).points()); }

    std::vector<u8> car() const { return save_->driven_record(); }
    static int car_id(const std::vector<u8>& record) { return record.size() > 9 ? record[8] | record[9] << 8 : -1; }
    bool car_fits() const
    {
        const std::vector<u8> record = car();
        const CarSpec* spec = db_->car(car_id(record));
        return spec && car_may_enter(race(), *spec, record);
    }
    // 0x24C040: the cars of the garage that may take part, all of them in a trial
    void list_cars()
    {
        fitting_.clear();
        const int all = static_cast<int>(save_->garage().size());
        for (int i = 0; i < all; ++i) {
            const std::vector<u8> record = save_->garage_record(i);
            const CarSpec* spec = db_->car(car_id(record));
            if (spec && (kind_ == kTrialKind || car_may_enter(race(), *spec, record))) fitting_.push_back(car_id(record));
        }
        cars_.place(0);
        car_places_ = std::max(1, static_cast<int>(fitting_.size()) - (kShownCars - 1));
    }
    void show_course()
    {
        play_menu_sound(kMenuSoundConfirm);
        FrontEnd::CourseVisit visit{.course = course_, .number = number_, .trial_kind = trial_kind_};
        if (kind_ == kTrialKind) {
            visit.posts = number_;
        } else {
            visit.from = race().start_gate;
            visit.to = race().goal_gate;
            visit.corners = race().kind == 1 || race().kind == 6;
        }
        fe_->course_visit = visit;
        leave(kCourseDataPage);
    }
    void start_race()
    {
        const RaceSetting day{save_->weather(), sponsor_pay(*tables_, car()), save_->night(), assist_};
        ctx_->race = std::make_shared<RaceSession>(
            kind_ == kTrialKind ? trial_race(trial(), trial_race_kind(), number_, course_, day)
                                : organised_race(race(), race_number(number_), won(), day));
        TXRD2R_LOG_INFO("race entry: course %d, kind %d, number %d", course_, ctx_->race->kind, ctx_->race->purse.index);
        leave(kCarRunPage);
    }

    // --- What a race left to tell (§25.2) ---
    std::optional<State> next_news()
    {
        while (!news_.empty()) {
            told_ = news_.front();
            news_.erase(news_.begin());
            if (told_.type == CareerNews::Level) return State::LevelUp;
            if (told_.type != CareerNews::Prize || !told_.second) continue; // not this page's
            if (told_.first == CareerNews::StickerWon) return State::StickerWon;
            if (told_.first == CareerNews::CarWon) return State::CarWon;
            if (told_.first == CareerNews::PartWon) return State::PartWon;
        }
        return std::nullopt;
    }

    // --- States (§25.2) ---
    bool arriving() const { return phase_ == Phase::Opening && first_state_; }
    bool sliding() const
    {
        return names_.moving() || pictures_.moving() || trials_.moving() || trial_pictures_.moving() || cars_.moving() || drivers_.moving();
    }
    void leave(int page)
    {
        leaving_ = true;
        fe_->request_page(page, true);
    }
    void go(State s, bool push)
    {
        if (push) back_.push_back(state_);
        next_ = s;
        phase_ = Phase::Closing;
        exit_.clear(); // 0x2501C0
        switch (state_) {
        case State::Races:
            if (s == State::Bar) exit_ = {{kRaceInfo, kExitSlot}};
            break;
        case State::Bar:
            bar_frames_.deactivate();
            if (s == State::Races) exit_ = {{kEntryBar, kExitSlot}};
            break;
        case State::Trials:
            trial_frames_.deactivate();
            if (s == State::TrialBar) exit_ = {{kTrialInfo, kExitSlot}};
            hold_trial_frame();
            break;
        case State::TrialBar:
            trial_bar_frames_.deactivate();
            if (s == State::Trials) exit_ = {{kTrialBar, kExitSlot}};
            break;
        case State::RaceSheet:
        case State::TrialSheet: exit_ = {{kSheetBack, kExitSlot}, {kSheet, kExitSlot}}; break;
        case State::Talk: exit_ = {{kSpeech, kExitSlot}}; break;
        default: break;
        }
    }
    void go_back()
    {
        const State to = back_.back();
        back_.pop_back();
        go(to, false);
    }
    // The frame of the chosen trial stays lit, without its pulse.
    void hold_trial_frame()
    {
        ScreenView& v = view(kTrialInfo);
        for (const i32 id : {8, 9}) v.set_property(v.item_by_id(id), kOpacityProperty, 1);
        v.set_visible(v.item_by_id(52), true);
        v.set_visible(v.item_by_id(8 + trial_kind_), true);
    }

    void confirm() // 0x24C7D0
    {
        if (state_ == State::Paddock && somebody(driver_) == kNobody) return; // without a sound
        play_menu_sound(kMenuSoundConfirm);
        switch (state_) {
        case State::Races:
            go(!car_fits()                                              ? State::Violation
               : race().reward_kind == 3 && save_->garage_full()        ? State::GarageFull
               : level() < race().level                                 ? State::LowLevel
                                                                        : State::Bar,
               true);
            return;
        case State::Bar:
        case State::TrialBar: {
            const CarSpec* spec = db_->car(car_id(car()));
            always_assist_ = spec && spec->lowest_ratio > 0.0f;
            assist_ = always_assist_ || !fe_->config || fe_->config->game_switches.back() == 1;
            go(State::Assist, true);
            return;
        }
        case State::Trials: go(State::TrialBar, true); return;
        case State::Assist: start_race(); return;
        case State::RaceSheet:
        case State::Violation:
        case State::GarageFull:
        case State::LowLevel: go_back(); return;
        case State::TrialSheet: return;
        case State::Paddock: go(State::Talk, true); return;
        case State::Talk: go_back(); return;
        case State::CarWon: go(State::CarTold, false); return;
        case State::StickerWon:
        case State::CarTold:
        case State::PartWon:
        case State::LevelUp: go(next_news().value_or(list_state()), false); return;
        }
    }
    void handle(MenuCode code)
    {
        const bool list = state_ == State::Races || state_ == State::Trials;
        const bool sheet = state_ == State::RaceSheet || state_ == State::TrialSheet;
        if (code == MenuCode::Confirm) {
            if (state_ == State::Bar && item_ == kToPaddock) {
                play_menu_sound(kMenuSoundConfirm);
                go(State::Paddock, true);
            } else if (state_ == State::Bar ? item_ == kCourseData : state_ == State::TrialBar && trial_item_ == kTrialCourseData) {
                show_course();
            } else {
                confirm();
            }
            return;
        }
        if (code == MenuCode::Back) {
            if (state_ >= State::StickerWon) return;
            play_menu_sound(kMenuSoundBack);
            if (list) leave(kGoPassPage);
            else go_back();
            return;
        }
        if (code == MenuCode::R1 && (list || sheet)) { // the regulation and the cars that may take part
            play_menu_sound(kMenuSoundConfirm);
            if (sheet) {
                go_back();
                return;
            }
            list_cars();
            go(state_ == State::Races ? State::RaceSheet : State::TrialSheet, true);
            return;
        }
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        const auto move = [&](int& value, int step, int all, bool round = false) {
            if (step == 0) return false;
            const int to = round ? (value + step + all) % all : std::clamp(value + step, 0, all - 1);
            const bool changed = to != value;
            play_menu_sound(changed ? kMenuSoundCursor : kMenuSoundRefused);
            value = to;
            return changed;
        };
        switch (state_) {
        case State::Races:
            if (!move(number_, across, count())) return;
            names_.go(number_);
            plates_.go(number_);
            fade(pictures_, picture_of(number_));
            return;
        case State::Trials:
            if (down != 0) {
                if (!move(trial_kind_, down, 2, true)) return;
                trial_frames_.set(trial_kind_, anim(kPulse));
                fade(trial_pictures_, 1 - trial_kind_);
            } else if (move(number_, across, count())) {
                trials_.go(number_);
            }
            return;
        case State::Bar:
            if (move(item_, across, kBarItems, true)) bar_frames_.set(item_, anim(kPulse));
            return;
        case State::TrialBar:
            if (move(trial_item_, across, kTrialItems, true)) trial_bar_frames_.set(trial_item_, anim(kPulse));
            return;
        case State::RaceSheet:
        case State::TrialSheet: {
            int first = cars_.wanted;
            if (move(first, down, car_places_)) cars_.go(first);
            return;
        }
        case State::Paddock:
            if (!move(driver_, across, kDrivers)) return;
            drivers_.go(driver_);
            paddock_.look_at(driver_);
            return;
        case State::Assist: {
            if (down == 0) return;
            const bool changed = !always_assist_;
            play_menu_sound(changed ? kMenuSoundCursor : kMenuSoundRefused);
            if (changed) assist_ = !assist_;
            return;
        }
        default: return;
        }
    }
    void fade(Slide& s, int picture)
    {
        s.go(picture);
        s.slot = kFadeSlot;
        s.screen->play(kFadeSlot, s.forward, false);
    }

    // 0x250D00 and 0x2506A0: a state's entrance
    void open(State s)
    {
        const State from = state_;
        first_state_ = !opened_;
        opened_ = true;
        state_ = s;
        phase_ = Phase::Opening;
        opening_.clear();
        const auto start = [&](ScreenIndex v, std::size_t slot, u32 n) {
            view(v).play(slot, anim(n), false);
            opening_.push_back({v, slot});
        };
        const auto arrows = [&](ScreenIndex v, i32 id) { view(v).play(kLoopSlot, anim(kArrowPulse), true, view(v).item_by_id(id)); };
        const bool anew = first_state_ || from >= State::StickerWon;
        switch (s) {
        case State::Races:
            if (anew) {
                start(kBackdrop, kEnterSlot, 95);
                start(kPictures, kEnterSlot, 127);
                start(kPlates, kEnterSlot, 124);
                start(kRaceInfo, kEnterSlot, 97);
            } else if (from == State::Bar) {
                start(kRaceInfo, kEnterSlot, 99);
            }
            if (anew || from == State::Bar) view(kBackdrop).play(kLoopSlot, anim(96), true);
            view(kRaceInfo).play(kExitSlot, anim(98), false);
            view(kRaceInfo).play(kShineSlot, anim(102), true);
            arrows(kRaceInfo, 45);
            names_.place(number_);
            plates_.place(number_);
            pictures_.place(picture_of(number_));
            break;
        case State::Bar:
            if (first_state_) {
                view(kRaceInfo).finish(anim(98));
                names_.place(number_);
                plates_.place(number_);
                pictures_.place(picture_of(number_));
            }
            view(kEntryBar).play(kExitSlot, anim(112), false);
            if (from != State::Assist) start(kEntryBar, kEnterSlot, 111);
            bar_frames_.restart(item_, anim(kPulse));
            break;
        case State::Trials:
            if (anew) {
                start(kBackdrop, kEnterSlot, 95);
                start(kTrialPicture, kEnterSlot, 109);
                start(kTrialInfo, kEnterSlot, 103);
                view(kBackdrop).play(kLoopSlot, anim(96), true);
            } else if (from == State::TrialBar) {
                start(kTrialInfo, kEnterSlot, 105);
            }
            view(kTrialInfo).play(kExitSlot, anim(104), false);
            view(kTrialInfo).play(kShineSlot, anim(108), true);
            arrows(kTrialInfo, 54);
            trial_frames_.restart(trial_kind_, anim(kPulse));
            trials_.place(number_);
            trial_pictures_.place(1 - trial_kind_);
            break;
        case State::TrialBar:
            if (first_state_) {
                view(kBackdrop).play(kLoopSlot, anim(96), true);
                view(kTrialInfo).finish(anim(104));
                trial_frames_.restart(trial_kind_, anim(kPulse));
                trials_.place(number_);
                trial_pictures_.place(1 - trial_kind_);
            }
            view(kTrialBar).play(kExitSlot, anim(114), false);
            if (from != State::Assist) start(kTrialBar, kEnterSlot, 113);
            trial_bar_frames_.restart(trial_item_, anim(kPulse));
            hold_trial_frame();
            break;
        case State::RaceSheet:
        case State::TrialSheet:
            start(kSheetBack, kEnterSlot, 115);
            start(kSheet, kEnterSlot, 117);
            view(kSheetBack).play(kExitSlot, anim(116), false);
            view(kSheet).play(kExitSlot, anim(118), false);
            arrows(kSheet, 75);
            break;
        case State::Paddock: {
            LotView::Records cars;
            for (int i = 0; i < kDrivers; ++i) cars[static_cast<std::size_t>(i)] = record_of(somebody(i));
            paddock_.show(*ctx_, *db_, LotSetting{.area = LotSetting::kPaddock}, cars);
            paddock_.look_at(driver_, from != State::Talk);
            drivers_.place(driver_);
            start(kPaddockNames, kEnterSlot, 121);
            break;
        }
        case State::Talk:
            view(kSpeech).play(kExitSlot, anim(572), false);
            start(kSpeech, kEnterSlot, 571);
            break;
        case State::Assist: question_.open(fe_->anims); break;
        case State::Violation:
        case State::GarageFull:
        case State::LowLevel: message_.open(fe_->anims); break;
        case State::StickerWon:
            start(kNews, kEnterSlot, 573);
            start(kStickerNews, kEnterSlot, 575);
            prize_view_.show(*ctx_, *told_.second);
            break;
        case State::CarWon:
            start(kNews, kEnterSlot, 573);
            car_view_.show(*ctx_, *db_, *told_.second, 0);
            break;
        case State::CarTold: message_.open(fe_->anims); break;
        case State::PartWon:
            start(kNews, kEnterSlot, 573);
            message_.open(fe_->anims);
            break;
        case State::LevelUp:
            start(kNews, kEnterSlot, 573);
            start(kLevelNews, kEnterSlot, 574);
            break;
        }
    }

    void advance()
    {
        view(kBackdrop).advance(kLoopSlot);
        bar_frames_.advance();
        trial_frames_.advance();
        trial_bar_frames_.advance();
        for (Slide* s : {&names_, &plates_, &trials_, &cars_, &pictures_, &trial_pictures_, &drivers_}) s->advance();
        if (phase_ == Phase::Steady) {
            const ScreenIndex shown = state_ == State::Races ? kRaceInfo : state_ == State::Trials ? kTrialInfo : kSheet;
            if (shown != kSheet) view(shown).advance(kShineSlot);
            view(shown).advance(kLoopSlot);
        }
        const auto run = [&](const std::vector<std::pair<ScreenIndex, std::size_t>>& all) {
            bool busy = false;
            for (const auto& [v, slot] : all) busy |= view(v).advance(slot);
            return busy;
        };
        if (phase_ == Phase::Opening) {
            const bool busy = run(opening_);
            if (!busy && !message_.busy() && !question_.busy()) {
                phase_ = Phase::Steady;
                first_state_ = false;
            }
        } else if (phase_ == Phase::Closing) {
            const bool busy = message_.shown() ? message_.close() : question_.shown() ? question_.close() : run(exit_);
            if (!busy) open(next_);
        }
    }

    // --- The paddock (§25.7) ---
    int somebody(int place) const { return save_->paddock(course_, rank())[static_cast<std::size_t>(place)]; }
    std::vector<u8> record_of(int driver) const
    {
        if (driver == kNobody) return {};
        return Career::driver_class(driver) == kTeamDriver ? save_->team_car() : presets_->record(*db_, driver);
    }
    void fill_paddock(const TextBank& bank)
    {
        ScreenView& v = view(kPaddockNames);
        const auto panel = [&](int place, i32 group, i32 name, i32 nickname) {
            const int driver = somebody(place);
            v.set_visible(v.item_by_id(group), driver != kNobody);
            if (driver == kNobody) return;
            put(kPaddockNames, name, bank.string(kDriverName + static_cast<u32>(driver)));
            put(kPaddockNames, nickname, bank.string(kNickname + static_cast<u32>(driver)), kLabels);
        };
        panel(drivers_.wanted, 9, 4, 3);
        panel(drivers_.shown, 8, 0, 1);
        v.set_visible(v.item_by_id(6), somebody(drivers_.wanted) != kNobody);
        v.set_property(v.item_by_id(7), kPictureProperty, static_cast<float>(course_ + 2));
        const int driver = somebody(driver_);
        if (state_ != State::Talk || driver == kNobody) return;
        ScreenView& speech = view(kSpeech);
        speech.set_property(speech.item_by_id(2), kPictureProperty, static_cast<float>(tables_->drivers[static_cast<std::size_t>(driver)].portrait + 1));
        if (phase_ == Phase::Opening) put(kSpeech, 0, {});
        else if (Career::driver_class(driver) == kTeamDriver) put(kSpeech, 0, team_->words(bank, *save_, SponsorTeam::line_of_day(*save_)));
        else put(kSpeech, 0, bank.string(kSpeechWords + static_cast<u32>(driver)));
    }

    // --- What the screens show (§25.4) ---
    void put(ScreenIndex s, i32 id, std::vector<u16> glyphs, u32 palette = 0) { view(s).set_text(view(s).item_by_id(id), std::move(glyphs), palette); }
    void clear(ScreenIndex s, i32 from, i32 to)
    {
        for (i32 id = from; id <= to; ++id) put(s, id, {});
    }
    void show(ScreenIndex s, i32 id, bool shown) { view(s).set_visible(view(s).item_by_id(id), shown); }
    void picture(ScreenIndex s, i32 id, int n) { view(s).set_property(view(s).item_by_id(id), kPictureProperty, static_cast<float>(n)); }

    static std::vector<u16> time_text(const TextBank& bank, int frames)
    {
        const int t = time_of_frames(frames);
        return format_text(bank.string(kTime), {TextArg::num(t / 60000), TextArg::num(t / 1000 % 60), TextArg::num(t % 1000)});
    }
    static std::vector<u16> points_text(const TextBank& bank, int n, u32 number_palette, u32 unit_palette)
    {
        return format_text(bank.string(kPoints), {TextArg::num(static_cast<int>(number_palette)), TextArg::num(n), TextArg::num(static_cast<int>(unit_palette))});
    }
    static std::vector<u16> level_text(const TextBank& bank, int n, int palette)
    {
        return format_text(bank.string(kLevel), {TextArg::num(palette), TextArg::num(n)});
    }
    static std::vector<u16> number_text(const TextBank& bank, int n) { return format_text(bank.string(kNumber), {TextArg::num(n)}); }

    void fill(const TextBank& bank)
    {
        if (kind_ == kTrialKind) fill_trials(bank);
        else fill_races(bank);
        if (state_ == State::Bar) put(kEntryBar, 12, bank.string(kBarName + static_cast<u32>(item_)));
        if (state_ == State::TrialBar) put(kTrialBar, 9, bank.string(kTrialBarName + static_cast<u32>(trial_item_)));
        if (state_ == State::RaceSheet || state_ == State::TrialSheet) fill_sheet(bank);
        if (state_ == State::Paddock || state_ == State::Talk) fill_paddock(bank);
        if (state_ == State::StickerWon) fill_sticker(bank);
        if (state_ == State::LevelUp) {
            put(kLevelNews, 20, bank.string(kLevelUp));
            put(kLevelNews, 21, level_now(bank), kFrom);
        }
    }
    std::vector<u16> level_now(const TextBank& bank) const { return format_text(bank.string(kLevelNow), {TextArg::num(told_.first.value_or(1))}); }

    // The reward's two lines: a sticker, or a part or car; only until it is won. `kNone` where there is nothing.
    std::pair<std::vector<u16>, std::vector<u16>> reward(const TextBank& bank) const
    {
        const RaceEntry& r = race();
        std::pair<std::vector<u16>, std::vector<u16>> out{bank.string(kNone), bank.string(kNone)};
        if (won()) return out;
        if (r.reward_kind == 1) out.first = bank.string(kStickerName + static_cast<u32>(r.reward));
        if (r.reward_kind == 2) out.second = part_value(bank, paints_ ? &*paints_ : nullptr, r.reward);
        if (r.reward_kind == 3) out.second = bank.string(kCarNameFirstString + static_cast<u32>(r.reward));
        return out;
    }

    void fill_races(const TextBank& bank) // 0x24F960, 0x24D5E0, 0x24D940
    {
        const RaceEntry& r = race();
        const u32 names = kRaceName[static_cast<std::size_t>(rank())];
        put(kRaceInfo, 4, {});
        clear(kRaceInfo, 0, 1);
        clear(kRaceInfo, 5, 24);
        clear(kRaceInfo, 51, 54);
        const bool list = state_ != State::Bar && state_ != State::Assist;
        if (!arriving()) {
            put(kRaceInfo, 0, bank.string(names + static_cast<u32>(race_number(names_.shown))));
            put(kRaceInfo, 1, bank.string(names + static_cast<u32>(race_number(number_))));
            const int now = level(), points = RaceCalendar(*save_, *tables_).points();
            put(kRaceInfo, 51, level_text(bank, now, 2), kDigits);
            put(kRaceInfo, 52, number_text(bank, points), kDigits);
            put(kRaceInfo, 53, bank.string(kSlash), kDigits);
            put(kRaceInfo, 54, now < kTopLevel ? points_text(bank, Career::points_for(now + 1), kDigits, kDigits) : bank.string(kNoPoints) + bank.string(kPts), kDigits);
            put(kRaceInfo, 4, points_text(bank, r.points, 0, kLabels));
            auto [sticker, thing] = reward(bank);
            put(kRaceInfo, 5, std::move(sticker));
            put(kRaceInfo, 6, std::move(thing));
            if (list && !(phase_ == Phase::Closing && next_ == State::Bar)) fill_purse(bank, r);
        }

        const bool duel = r.kind == 3 || r.kind == 4;
        for (const i32 first : {7, 13, 19, 28, 34})
            for (i32 i = 0; i < kPlaces; ++i) show(kRaceInfo, first + i, !duel);
        for (const i32 id : {12, 18, 24, 33, 39}) show(kRaceInfo, id, duel);
        show(kRaceInfo, 40, r.kind == 1);
        show(kRaceInfo, 43, won());
        picture(kRaceInfo, 27, r.reward_kind == 3 ? 0 : 2);

        const bool still = state_ == State::Races && phase_ == Phase::Steady && !sliding();
        show(kRaceInfo, 2, number_ > 0);
        show(kRaceInfo, 3, number_ + 1 < count());
        show(kRaceInfo, 45, still);
        show(kRaceInfo, 44, list);
        picture(kPlates, 0, picture_of(list ? plates_.shown : number_));
        picture(kPlates, 1, picture_of(number_));
        picture(kPictures, 0, pictures_.shown);
        picture(kPictures, 1, pictures_.wanted);
    }
    void fill_purse(const TextBank& bank, const RaceEntry& r)
    {
        const bool given = won() || kind_ == kNormal; // else the first win gives a thing in place of the money
        const auto money = [&](int thousands) { return cp_text(bank, static_cast<u32>(thousands), 0, kLabels); };
        if (r.kind == 3 || r.kind == 4) {
            put(kRaceInfo, 18, bank.string(kNoTime), kDigits);
            if (won()) put(kRaceInfo, 12, money(r.prizes[0]));
            else put(kRaceInfo, 12, bank.string(kNone), kLabels);
            return;
        }
        for (i32 i = 0; i < kPlaces; ++i) {
            const std::size_t place = static_cast<std::size_t>(i);
            put(kRaceInfo, 7 + i, i > 0 || given ? money(r.prizes[place]) : bank.string(kNone));
            if (r.kind == 1) put(kRaceInfo, 19 + i, number_text(bank, r.goals[place]), kDigits);
            else put(kRaceInfo, 13 + i, time_text(bank, r.goals[place]), kDigits);
        }
    }

    void fill_trials(const TextBank& bank) // 0x24EF60, 0x24EC00
    {
        const TrialEntry& t = trial();
        const bool drifting = trial_kind_ == 1, list = state_ != State::TrialBar && state_ != State::Assist;
        const auto name = [&](u32 id) { return format_text(bank.string(kAttackFormat), {TextArg::str(bank.string(id)), TextArg::str(bank.string(kAttack))}); };
        clear(kTrialInfo, 0, 1);
        clear(kTrialInfo, 22, 36);
        if (!arriving()) {
            put(kTrialInfo, 0, name(kAttackGymkhana));
            put(kTrialInfo, 1, name(kAttackDrift));
            for (i32 i = 0; i < kPlaces && list && !(phase_ == Phase::Closing && next_ == State::TrialBar); ++i) {
                const std::size_t place = static_cast<std::size_t>(i);
                put(kTrialInfo, 22 + i, cp_text(bank, static_cast<u32>(t.prizes[place]), 0, kLabels));
                if (drifting) put(kTrialInfo, 32 + i, number_text(bank, t.goals[place]), kDigits);
                else put(kTrialInfo, 27 + i, time_text(bank, t.goals[place]), kDigits);
            }
        }
        show(kTrialInfo, 47, drifting);
        show(kTrialInfo, 49, trial_won(RaceSession::kGymkhanaKind));
        show(kTrialInfo, 50, trial_won(RaceSession::kDriftKind));
        show(kTrialInfo, 55, list);
        show(kTrialInfo, 18, number_ > 0);
        show(kTrialInfo, 19, number_ + 1 < count());
        show(kTrialInfo, 54, state_ == State::Trials && phase_ == Phase::Steady && !sliding());
        constexpr int kFirstPlate = 16;
        picture(kTrialInfo, 20, kFirstPlate + trials_.shown);
        picture(kTrialInfo, 21, kFirstPlate + number_);
        picture(kTrialPicture, 0, trial_pictures_.shown);
        picture(kTrialPicture, 1, trial_pictures_.wanted);
    }

    void fill_sheet(const TextBank& bank) // 0x24E5F0, 0x24E250
    {
        const bool trials = kind_ == kTrialKind;
        const u32 number = static_cast<u32>(trials ? number_ : race_number(number_));
        clear(kSheet, 9, 11);
        clear(kSheet, 66, 69);
        if (trials) {
            put(kSheet, 67, bank.string(kTrialName + number));
            put(kSheet, 69, bank.string(kTrialText + static_cast<u32>(trial_kind_)));
            if (trial_kind_ == 1) put(kSheet, 66, time_text(bank, trial().frames));
            for (i32 id = 9; id <= 11; ++id) put(kSheet, id, bank.string(kNone));
            show(kSheet, 12, trial_kind_ == 1);
        } else {
            const RaceEntry& r = race();
            put(kSheet, 68, level_text(bank, r.level, 4), kLabels);
            put(kSheet, 67, bank.string(kRaceName[static_cast<std::size_t>(rank())] + number));
            const u32 text = kind_ == kNormal ? kKindText + (r.kind == 1 ? 0u : r.kind == 2 ? 1u : 2u) : (kind_ == kMaster ? kMasterText : kAdvanceText) + number;
            put(kSheet, 69, bank.string(text));
            if (r.kind == 1) put(kSheet, 66, time_text(bank, r.frames));
            put(kSheet, 9, points_text(bank, r.points, 0, kLabels));
            auto [sticker, thing] = reward(bank);
            put(kSheet, 10, std::move(sticker));
            put(kSheet, 11, std::move(thing));
            show(kSheet, 12, r.kind == 1);
            picture(kSheet, 15, r.reward_kind == 3 ? 1 : 3);
        }
        for (i32 row = 0; row < kSheetRows; ++row) {
            // the fourth row is the one that comes in, from above too
            const int at = row == kShownCars && cars_.shown > cars_.wanted ? cars_.shown - 1 : cars_.shown + row;
            const CarSpec* c = at >= 0 && at < static_cast<int>(fitting_.size()) ? db_->car(fitting_[static_cast<std::size_t>(at)]) : nullptr;
            if (!c) {
                clear(kSheet, 18 + 3 * row, 20 + 3 * row);
                continue;
            }
            const u32 id = static_cast<u32>(fitting_[static_cast<std::size_t>(at)]);
            put(kSheet, 18 + 3 * row, bank.string(c->maker));
            put(kSheet, 19 + 3 * row, bank.string(kCarNameFirstString + id));
            put(kSheet, 20 + 3 * row, bank.string(kCarModelFirstString + id), kLabels);
        }
        show(kSheet, 16, cars_.wanted > 0);
        show(kSheet, 17, cars_.wanted + 1 < car_places_);
        show(kSheet, 75, phase_ == Phase::Steady && !sliding());
    }
    void fill_sticker(const TextBank& bank) // 0x2527B8
    {
        constexpr int kNumberPalette = 5, kLastDay = 999;
        const int sticker = *told_.second;
        put(kStickerNews, 0, format_text(bank.string(kStickerNumber), {TextArg::num(kNumberPalette), TextArg::num(static_cast<int>(kLabels)), TextArg::num(sticker + 1)}));
        put(kStickerNews, 1, bank.string(kStickerName + static_cast<u32>(sticker)));
        if (kind_ != kTrialKind) put(kStickerNews, 2, bank.string(kRaceName[static_cast<std::size_t>(rank())] + static_cast<u32>(race_number(number_))), kFrom);
        put(kStickerNews, 4, format_text(bank.string(kStickerDay), {TextArg::num(0), TextArg::num(std::min(save_->day(), kLastDay)), TextArg::num(static_cast<int>(kLabels))}));
    }

    std::vector<u16> message(const TextBank& bank) const
    {
        const int won_id = told_.second.value_or(0);
        switch (state_) {
        case State::Violation: {
            const std::vector<u8> record = car();
            const CarSpec* spec = db_->car(car_id(record));
            const bool rival = record.size() > 0xC4 && record[0xC4] == kRivalCar;
            return bank.string(rival ? kRivalCarText : spec && spec->maker == kNoMaker ? kSpecialCar : kViolation);
        }
        case State::GarageFull: return bank.string(kGarageFull);
        case State::LowLevel: return format_text(bank.string(kLevelNeeded), {TextArg::num(race().level)});
        case State::CarTold: {
            const CarSpec* c = db_->car(won_id);
            const u32 id = static_cast<u32>(won_id);
            return format_text(bank.string(kCarAcquired), {TextArg::str(c ? bank.string(c->maker) : std::vector<u16>{}),
                                                           TextArg::str(bank.string(kCarNameFirstString + id)), TextArg::str(bank.string(kCarModelFirstString + id))});
        }
        case State::PartWon: return part_value(bank, paints_ ? &*paints_ : nullptr, won_id) + bank.string(kPartAcquired);
        default: return {};
        }
    }
    int help() const
    {
        switch (state_) {
        case State::Races:
        case State::Trials: return static_cast<int>(kListHelp);
        case State::Bar: return static_cast<int>(kBarHelp) + item_;
        case State::TrialBar: return static_cast<int>(kTrialBarHelp) + trial_item_;
        case State::Assist: return back_.back() == State::Bar ? static_cast<int>(kBarHelp) + item_ : static_cast<int>(kTrialBarHelp) + trial_item_;
        default: return state_ >= State::Paddock ? -1 : static_cast<int>(kBlank);
        }
    }

    GameContext* ctx_ = nullptr;
    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::optional<CarDatabase> db_;
    std::optional<RaceTables> tables_;
    std::optional<PaintTable> paints_;
    std::optional<PresetCars> presets_;
    std::optional<SponsorTeam> team_;
    std::vector<ScreenView> screens_;
    HudHeader hud_;
    Dialog message_, question_;
    CarView car_view_{"race prize"};
    PrizeView prize_view_;
    FrameCursor bar_frames_, trial_frames_, trial_bar_frames_;
    LotView paddock_;
    Slide names_, plates_, trials_, cars_, pictures_, trial_pictures_, drivers_;
    MenuCodeReader reader_;
    State state_ = State::Races, next_ = State::Races;
    Phase phase_ = Phase::Opening;
    std::vector<State> back_;
    std::vector<std::pair<ScreenIndex, std::size_t>> opening_, exit_;
    std::vector<CareerNews> news_;
    CareerNews told_;
    bool opened_ = false, first_state_ = false, leaving_ = false;
    int course_ = 0, kind_ = 0;           // GO PASS's choice
    std::vector<int> held_;               // the races of this rank here today, by their number in the rank
    int first_ = 0;                       // of the rank's races on this course
    int number_ = 0;                      // the place in that list, or the trial
    int trial_kind_ = 0;                  // 0 gymkhana, 1 drifting
    int item_ = 0, trial_item_ = 0;       // the bars' cursors
    int driver_ = 0;                      // the place in the paddock
    bool assist_ = true, always_assist_ = false;
    std::vector<int> fitting_;            // the sheet's cars
    int car_places_ = 1;                  // how far the sheet's list goes
};

} // namespace

std::unique_ptr<FrontEndPage> make_race_entry_page() { return std::make_unique<RaceEntryPage>(); }

} // namespace txrd2r
