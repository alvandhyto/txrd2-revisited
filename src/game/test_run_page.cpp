// Page 42: TUNE UP's TEST RUN (docs/specs/frontend.md §21): what kind of course (test course, a long or short mountain
// course, gymkhana), which one, the way round, the weather and the time of day, and "Enable shift assist?".
//
// PLACEHOLDERS, tracked in frontend.md §21: a course's movie starts once the cursor has rested on it. The Conquest events that open further courses aren't ported, so a game started here keeps the first two.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/course_picture.hpp"
#include "game/front_end.hpp"
#include "game/system_config.hpp"
#include "input/menu_code.hpp"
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

// §21.1 screens: the arrows and course pictures, the map, the two backdrops, the category bar and the three sheets
enum ScreenIndex : std::size_t { kCourses, kMap, kBackdrop, kBar, kCourseBackdrop, kCourseSheet, kTestSheet, kGymSheet,
                                 kScreenCount };
constexpr std::array<u32, kScreenCount> kEntries{19645, 19647, 19712, 19713, 19714, 19715, 19716, 19717};

// §21.2: the page's states, by the game's numbers. 7 to 9 are the question over 1, 4 or 5, and 6.
enum class State { Bar = 0, Test = 1, LongList = 2, ShortList = 3, Long = 4, Short = 5, Gymkhana = 6, AskTest = 7,
                   AskCourse = 8, AskGymkhana = 9 };
enum class Phase { Opening, Steady, Closing };

constexpr int kTestCourse = 19, kGymkhanaCourse = 20, kCourseCount = 19, kLongCourses = 11;
constexpr u32 kLongMask = 0x7FF, kShortMask = 0x7F800;
constexpr std::array<State, 4> kStateForItem{State::Test, State::LongList, State::ShortList, State::Gymkhana};

// Weather (0x31AEF0): 0 fine, 1 rain, 2 snow, 3 cloudy, 4 storm, 5 snowstorm, and their names. The six icons of the
// test course and gymkhana are in another order (0x350080); a mountain course has four, two of them its own (0x22AFC0).
constexpr std::array<u32, 6> kWeatherName{825, 826, 829, 827, 828, 830};
constexpr std::array<int, 6> kWeatherOfIcon{0, 3, 1, 2, 4, 5};
bool snows(int course) { return course == 8 || course == 9; }
int course_weather(int course, int icon)
{
    constexpr std::array<int, 4> plain{0, 3, 1, 4}, snowy{0, 3, 2, 5};
    return (snows(course) ? snowy : plain)[static_cast<std::size_t>(icon)];
}

// Strings
constexpr u32 kItemName = 3006, kItemHelp = 3010, kWayRound = 3014, kWayHelp = 3016, kWeatherHelp = 3017, kSlope = 819,
              kTime = 831, kTimeLabel = 933, kWeatherLabel = 999, kWayLabel = 1000, kCourseHelp = 3713,
              kAssistQuestion = 835, kSheetWayHelp = 961, kSheetWeatherHelp = 963, kSheetTimeHelp = 964;
constexpr u32 kLabelPalette = 4;

constexpr i32 kPictureProperty = 0, kOpacityProperty = 15;
constexpr float kDimmed = 0.3f;
constexpr u32 kPulse = 202, kArrowPulse = 583, kMapPulse = 564, kSlideRight = 558, kSlideLeft = 559;
constexpr std::size_t kEnterSlot = 0, kExitSlot = 1, kPulseSlot = 2, kSlideLeftSlot = 11, kSlideRightSlot = 12;

// Which of the page's choices a sheet's row changes
enum class Choice { Way, Icon, CourseIcon, Night };
struct Row {
    Choice choice;
    i32 frames; // the cursor's group, one frame per value
    i32 bar;    // the row's bar, pulsing while the cursor is on it
    i32 marks;  // the first of the items that mark the chosen value
    int values;
    i32 icons; // the group of the icons that dim when they can't be chosen, −1 none
    i32 label, value;
    u32 label_text, help;
};
struct Sheet {
    ScreenIndex screen;
    ScreenIndex backdrop;
    u32 enter; // its opening animation; the closing one is the next
    i32 bars, marks; // the groups shown only while the sheet is steady
    std::vector<Row> rows;
};
const Sheet& test_sheet()
{
    static const Sheet s{kTestSheet, kBackdrop, 854, 64, 62,
                         {{Choice::Way, 24, 50, 26, 2, -1, 0, 1, kWayLabel, kWayHelp},
                          {Choice::Icon, 25, 51, 28, 6, -1, 2, 3, kWeatherLabel, kWeatherHelp}}};
    return s;
}
const Sheet& course_sheet()
{
    static const Sheet s{kCourseSheet, kCourseBackdrop, 852, 77, 75,
                         {{Choice::Way, 28, 59, 31, 2, -1, 0, 1, kWayLabel, kSheetWayHelp},
                          {Choice::CourseIcon, 29, 60, 33, 4, 18, 2, 3, kWeatherLabel, kSheetWeatherHelp},
                          {Choice::Night, 30, 61, 37, 2, 19, 4, 5, kTimeLabel, kSheetTimeHelp}}};
    return s;
}
// The weather's six marks run over the two of the time of day, so storm and snowstorm have none, as in the game.
const Sheet& gymkhana_sheet()
{
    static const Sheet s{kGymSheet, kBackdrop, 856, 62, 60,
                         {{Choice::Icon, 24, 48, 26, 6, -1, 0, 1, kWeatherLabel, kSheetWeatherHelp},
                          {Choice::Night, 25, 49, 30, 2, 15, 2, 3, kTimeLabel, kSheetTimeHelp}}};
    return s;
}

// 0x1EE270 / 0x213900: the next index whose bit is set, going round; step 0 keeps an allowed index.
int next_allowed(u32 mask, int index, int step, int count)
{
    if (mask == 0) return index;
    if (step == 0) {
        if (mask >> index & 1) return index;
        step = 1;
    }
    do index = (index + step + count) % count;
    while (!(mask >> index & 1));
    return index;
}

class TestRunPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        entered_from_ = fe.previous_page;
        std::string error;
        std::vector<ScreenView> loaded;
        for (const u32 e : kEntries) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("test run screen %u: %s", e, error.c_str());
                return;
            }
            loaded.push_back(std::move(*v));
        }
        // §21.3: a car with a continuously variable gearbox can't do without the shift assist
        if (const auto db = CarDatabase::load(ctx.vfs, &error); db && save_) {
            const CarSpec* car = db->car(SaveState::record_car(fe.tuned_record(save_)).car);
            always_assist_ = car && car->lowest_ratio > 0.0f;
        }
        screens_ = std::move(loaded);
        hud_.load(ctx.vfs);
        question_.load(ctx.vfs, Dialog::Kind::YesNo);
        bar_frames_.attach(&screens_[kBar], 18);
        if (save_) unlocked_ = save_->unlocked_courses();
        open(State::Bar);
    }

    int state_number() const override { return static_cast<int>(state_); }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Steady && !sliding_ && !question_.busy() && !leaving_) handle(code);
        advance(ctx);
        fill(fe.text ? fe.text->bank() : nullptr);
        if (asking()) question_.frame(fe.text, assist_ ? 0 : 1, static_cast<int>(kAssistQuestion));
        // 0x353720: the short-cut hint only on the bar, coming from TUNE UP
        fe.help_hints = (state_ == State::Bar && entered_from_ == kTuneUpPage ? HelpBar::kHintShortcut : 0u) |
                        HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        if (state_ == State::Bar) {
            screens_[kBackdrop].draw(r, fe.text);
            screens_[kBar].draw(r, fe.text);
        } else if (listing()) {
            screens_[kCourseBackdrop].draw(r, fe.text);
            picture_.draw(r);
            screens_[kMap].draw(r, fe.text);
            screens_[kCourses].draw(r, fe.text);
        } else {
            screens_[sheet().backdrop].draw(r, fe.text);
            if (sheet().screen == kCourseSheet) picture_.draw(r);
            screens_[sheet().screen].draw(r, fe.text);
        }
        if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr);
        hud_.draw(r, fe.text);
        if (question_.shown()) question_.draw(r, fe.text);
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help(), fe.help_hints);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    u32 course_mask() const { return unlocked_ & (short_ ? kShortMask : kLongMask); }
    // 0x34F870: SHORT COURSE only once one is open
    u32 category_mask() const { return unlocked_ & kShortMask ? 0xF : 0xB; }
    bool listing() const { return state_ == State::LongList || state_ == State::ShortList; }
    bool asking() const { return state_ == State::AskTest || state_ == State::AskCourse || state_ == State::AskGymkhana; }
    const Sheet& sheet() const
    {
        switch (state_) {
        case State::Test:
        case State::AskTest: return test_sheet();
        case State::Gymkhana:
        case State::AskGymkhana: return gymkhana_sheet();
        default: return course_sheet();
        }
    }
    ScreenView& view() { return screens_[sheet().screen]; }
    int& row() { return rows_[sheet().screen - kCourseSheet]; }
    int rows() const { return static_cast<int>(sheet().rows.size()); }

    int& value(Choice c)
    {
        return c == Choice::Way ? way_ : c == Choice::Icon ? icon_ : c == Choice::CourseIcon ? course_icon_ : night_;
    }
    // §21.3: a short course only runs by day in fine weather, gymkhana only by day.
    u32 allowed(const Row& r) const
    {
        if (r.choice == Choice::CourseIcon && short_) return 1;
        if (r.choice == Choice::Night && (short_ || sheet().screen == kGymSheet)) return 1;
        return (1u << r.values) - 1;
    }

    // --- States (§21.2) ---
    void go(State s)
    {
        next_ = s;
        phase_ = Phase::Closing;
        // 0x351CC0: only the way back to the bar or to the list plays a sheet's exit, and only the way to a sheet the
        // bar's; the lists leave at once
        exit_ = nullptr;
        if (state_ == State::Bar) {
            bar_frames_.deactivate();
            if (s == State::Test || s == State::Gymkhana) exit_ = &screens_[kBar];
        } else if (!listing() && !asking()) {
            frames_.deactivate();
            if (s == State::Bar || s == State::LongList || s == State::ShortList) exit_ = &view();
        }
    }
    void confirm()
    {
        switch (state_) {
        case State::Bar:
            way_ = icon_ = course_icon_ = night_ = 0;
            short_ = item_ == 2;
            back_.push_back(state_);
            go(kStateForItem[static_cast<std::size_t>(item_)]);
            return;
        case State::LongList:
        case State::ShortList:
            back_.push_back(state_);
            go(state_ == State::LongList ? State::Long : State::Short);
            return;
        case State::Test:
        case State::Long:
        case State::Short:
        case State::Gymkhana:
            // GAME CONFIG's MISSION, AT or MT, is where the answer starts
            assist_ = always_assist_ || !fe_->config || fe_->config->game_switches.back() == 1;
            back_.push_back(state_);
            go(state_ == State::Test ? State::AskTest : state_ == State::Gymkhana ? State::AskGymkhana : State::AskCourse);
            return;
        case State::AskTest:
        case State::AskCourse:
        case State::AskGymkhana: break;
        }
        TestRun& run = fe_->test_run;
        run.course = state_ == State::AskTest ? kTestCourse : state_ == State::AskGymkhana ? kGymkhanaCourse : course_;
        // gymkhana has no way round to choose: the game sends the second one (0x34E5D0)
        run.direction = state_ == State::AskGymkhana ? 1 : way_;
        run.weather = state_ == State::AskCourse ? course_weather(course_, course_icon_)
                                                 : kWeatherOfIcon[static_cast<std::size_t>(icon_)];
        run.night = night_ != 0;
        run.shift_assist = assist_;
        run.custom = fe_->custom;
        TXRD2R_LOG_INFO("test run: course %d, direction %d, weather %d, %s, shift assist %s", run.course,
                        run.direction, run.weather, run.night ? "night" : "day", run.shift_assist ? "on" : "off");
        fe_->requested_page = kCarRunPage; // hands over to CAR_RUN
    }
    void back()
    {
        if (back_.empty()) {
            leaving_ = true;
            fe_->request_page(entered_from_ >= 0 ? entered_from_ : fe_->tuning_page(), true);
            return;
        }
        const State to = back_.back();
        back_.pop_back();
        go(to);
    }

    // 0x3523C0 and 0x352050: a state's entrance
    void open(State s)
    {
        const State from = state_;
        const bool first = !opened_;
        opened_ = true;
        state_ = s;
        phase_ = Phase::Opening;
        opening_.clear();
        const auto start = [&](ScreenIndex v, std::size_t slot, u32 n, bool loop) {
            screens_[v].play(slot, anim(n), loop);
            if (!loop && slot == kEnterSlot) opening_.push_back({v, slot});
        };
        if (s == State::Bar) {
            start(kBackdrop, kEnterSlot, 846, false);
            start(kBackdrop, kExitSlot, 847, true);
            start(kBar, kEnterSlot, 848, false);
            bar_frames_.restart(item_, anim(FrameCursor::kPulseAnim));
            return;
        }
        if (listing()) {
            start(kMap, kEnterSlot, 562, false);
            screens_[kMap].play(kPulseSlot, anim(kMapPulse), true);
            if (from == State::Bar && !first) {
                start(kCourseBackdrop, kEnterSlot, 850, false);
                screens_[kCourseBackdrop].play(kPulseSlot, anim(851), true);
                start(kCourses, kEnterSlot, 556, false);
            }
            ScreenView& v = screens_[kCourses];
            v.play(kPulseSlot, anim(kArrowPulse), true, v.item_by_id(8));
            course_ = shown_course_ = next_allowed(course_mask(), course_, 0, kCourseCount);
            sliding_ = false;
            return;
        }
        if (asking()) {
            question_.open(fe_->anims);
            return;
        }
        const Sheet& sh = sheet();
        const bool from_question = from == State::AskTest || from == State::AskCourse || from == State::AskGymkhana;
        if (!from_question) start(sh.screen, kEnterSlot, sh.enter, false);
        for (const Row& r : sh.rows) {
            for (const std::size_t c : view().children(view().item_by_id(r.frames))) view().set_visible(c, false);
            value(r.choice) = next_allowed(allowed(r), value(r.choice), 0, r.values);
        }
        if (sh.screen == kCourseSheet) {
            // the third and fourth weather are the course's own: rain and storm, or snow and snowstorm
            set_picture(view(), 13, snows(course_) ? 26 : 25);
            set_picture(view(), 14, snows(course_) ? 27 : 28);
            set_picture(view(), 71, course_);
        }
        select_row();
    }
    // the cursor on another row: that row's bar pulses and its values get the frame (0x350250)
    void select_row()
    {
        const Sheet& sh = sheet();
        for (const Row& r : sh.rows) view().set_visible(view().item_by_id(r.bar), false);
        frames_.deactivate();
        const Row& r = sh.rows[static_cast<std::size_t>(row())];
        const std::size_t bar = view().item_by_id(r.bar);
        view().set_visible(bar, true);
        view().play(kPulseSlot, anim(kPulse), true, bar);
        frames_.attach(&view(), r.frames);
        frames_.set(value(r.choice), anim(FrameCursor::kPulseAnim));
    }

    void advance(GameContext& ctx)
    {
        // the backdrops' loops, the cursors and what pulses
        if (listing() || sheet().screen == kCourseSheet) screens_[kCourseBackdrop].advance(kPulseSlot);
        if (state_ == State::Bar || (!listing() && sheet().backdrop == kBackdrop)) screens_[kBackdrop].advance(kExitSlot);
        if (state_ == State::Bar) bar_frames_.advance();
        else if (!listing() && !asking()) {
            view().advance(kPulseSlot);
            frames_.advance();
        }
        if (listing()) {
            if (sliding_ && !screens_[kCourses].advance(slide_slot_)) {
                sliding_ = false;
                shown_course_ = course_;
                ScreenView& v = screens_[kCourses];
                v.play(kPulseSlot, anim(kArrowPulse), true, v.item_by_id(8));
                screens_[kMap].play(kPulseSlot, anim(kMapPulse), true);
            }
            if (!sliding_) {
                screens_[kCourses].advance(kPulseSlot);
                screens_[kMap].advance(kPulseSlot);
            }
        }
        if (phase_ == Phase::Opening) {
            bool busy = false;
            for (const auto& [v, slot] : opening_) busy |= screens_[v].advance(slot);
            if (!busy && !question_.busy()) phase_ = Phase::Steady;
        } else if (phase_ == Phase::Closing) {
            const bool busy = asking() ? question_.close() : exit_ && playing_exit();
            if (!busy) open(next_);
        }
        run_movie(ctx);
    }
    bool playing_exit()
    {
        if (!exit_started_) {
            exit_->play(kExitSlot, anim(state_ == State::Bar ? 849 : sheet().enter + 1), false);
            exit_started_ = true;
        }
        if (exit_->advance(kExitSlot)) return true;
        exit_started_ = false;
        return false;
    }

    // --- Keys (§21.3) ---
    void handle(MenuCode code)
    {
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        if (code == MenuCode::Confirm) {
            play_menu_sound(kMenuSoundConfirm);
            confirm();
            return;
        }
        if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            back();
            return;
        }
        const auto moved = [](bool changed) { play_menu_sound(changed ? kMenuSoundCursor : kMenuSoundRefused); };
        if (state_ == State::Bar) {
            if (across == 0) return;
            const int to = next_allowed(category_mask(), item_, across, 4);
            moved(to != item_);
            item_ = to;
            bar_frames_.set(item_, anim(FrameCursor::kPulseAnim));
        } else if (listing()) {
            if (across == 0) return;
            const int to = next_allowed(course_mask(), course_, across, kCourseCount);
            moved(to != course_);
            if (to == course_) return;
            course_ = to;
            sliding_ = true;
            slide_slot_ = across > 0 ? kSlideRightSlot : kSlideLeftSlot;
            screens_[kCourses].play(slide_slot_, anim(across > 0 ? kSlideRight : kSlideLeft), false);
        } else if (asking()) {
            if (down == 0) return;
            moved(!always_assist_);
            if (!always_assist_) assist_ = !assist_;
        } else if (down != 0) {
            row() = (row() + down + rows()) % rows();
            moved(true);
            select_row();
        } else if (across != 0) {
            const Row& r = sheet().rows[static_cast<std::size_t>(row())];
            int& v = value(r.choice);
            const int to = next_allowed(allowed(r), v, across, r.values);
            moved(to != v);
            v = to;
            frames_.set(v, anim(FrameCursor::kPulseAnim));
        }
    }

    // --- What the screens show ---
    static void set_picture(ScreenView& v, i32 id, int picture)
    {
        v.set_property(v.item_by_id(id), kPictureProperty, static_cast<float>(picture));
    }
    static void dim(ScreenView& v, i32 group, u32 mask) // 0x222580
    {
        const auto items = v.children(v.item_by_id(group));
        for (std::size_t i = 0; i < items.size(); ++i)
            v.set_property(items[i], kOpacityProperty, mask >> i & 1 ? 1.0f : kDimmed);
    }
    void fill(const TextBank* bank)
    {
        const auto text = [&](ScreenView& v, i32 id, u32 string, u32 palette = 0) {
            if (bank) v.set_text(v.item_by_id(id), bank->string(string), palette);
        };
        const bool steady = phase_ == Phase::Steady;
        if (state_ == State::Bar) {
            dim(screens_[kBar], 17, category_mask());
            if (steady) text(screens_[kBar], 14, kItemName + static_cast<u32>(item_));
            return;
        }
        if (listing()) {
            fill_list(steady);
            return;
        }
        ScreenView& v = view();
        const Sheet& sh = sheet();
        // The value marks. Row by row, so where two rows' marks overlap the later row's stand (gymkhana).
        for (const Row& r : sh.rows)
            for (int i = 0; i < r.values; ++i) v.set_visible(v.item_by_id(r.marks + i), i == value(r.choice));
        v.set_visible(v.item_by_id(sh.bars), steady && !asking());
        v.set_visible(v.item_by_id(sh.marks), steady && !asking());
        for (const Row& r : sh.rows)
            if (r.icons >= 0) dim(v, r.icons, allowed(r));
        if (!steady && !asking()) return;
        for (const Row& r : sh.rows) {
            text(v, r.label, r.label_text, kLabelPalette);
            text(v, r.value, value_text(r));
        }
    }
    u32 value_text(const Row& r)
    {
        const int n = value(r.choice);
        switch (r.choice) {
        case Choice::Way: return (sheet().screen == kTestSheet ? kWayRound : kSlope) + static_cast<u32>(n);
        case Choice::Icon: return kWeatherName[static_cast<std::size_t>(kWeatherOfIcon[static_cast<std::size_t>(n)])];
        case Choice::CourseIcon: return kWeatherName[static_cast<std::size_t>(course_weather(course_, n))];
        case Choice::Night: break;
        }
        return kTime + static_cast<u32>(n);
    }
    // 0x3515A0: the course's name, outline and data, two of each for the slide; the map's spot
    void fill_list(bool steady)
    {
        ScreenView& v = screens_[kCourses];
        const std::array<int, 2> pair{sliding_ ? shown_course_ : course_, course_};
        for (i32 k = 0; k < 2; ++k) {
            const int c = pair[static_cast<std::size_t>(k)];
            set_picture(v, 4 + k, c);
            set_picture(v, 2 + k, 19 + c);
            // only the long courses have a data picture
            v.set_visible(v.item_by_id(6 + k), c < kLongCourses);
            if (c < kLongCourses) set_picture(v, 6 + k, 40 + c);
        }
        const bool still = steady && !sliding_;
        const u32 open = course_mask();
        // the arrows, unless there is only one short course
        v.set_visible(v.item_by_id(8), still && !(short_ && (open & (open - 1)) == 0));
        ScreenView& map = screens_[kMap];
        map.set_visible(map.item_by_id(21), still);
        for (i32 i = 0; i < kCourseCount; ++i) map.set_visible(map.item_by_id(i), still && i == course_);
    }
    int help() const
    {
        if (state_ == State::Bar) return static_cast<int>(kItemHelp) + item_;
        if (listing()) return static_cast<int>(kCourseHelp);
        const Sheet& sh = sheet();
        return static_cast<int>(sh.rows[static_cast<std::size_t>(rows_[sh.screen - kCourseSheet])].help);
    }

    // The course's movie (§21.4)
    void run_movie(GameContext& ctx)
    {
        if (listing() || (state_ != State::Bar && sheet().screen == kCourseSheet)) picture_.tick(ctx, course_, night_ != 0);
        else picture_.hide();
    }

    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> screens_;
    HudHeader hud_;
    Dialog question_;
    FrameCursor bar_frames_, frames_;
    MenuCodeReader reader_;
    State state_ = State::Bar, next_ = State::Bar;
    Phase phase_ = Phase::Opening;
    std::vector<State> back_;
    std::vector<std::pair<ScreenIndex, std::size_t>> opening_;
    ScreenView* exit_ = nullptr;
    bool exit_started_ = false, opened_ = false, leaving_ = false;
    int entered_from_ = -1;
    int item_ = 0, course_ = 0, shown_course_ = 0;
    int way_ = 0, icon_ = 0, course_icon_ = 0, night_ = 0; // the four choices, each an index
    std::array<int, 3> rows_{};                            // the cursor's row on each sheet
    u32 unlocked_ = SaveState::kFirstCourses;
    bool short_ = false, assist_ = true, always_assist_ = false;
    bool sliding_ = false;
    std::size_t slide_slot_ = kSlideRightSlot;
    CoursePicture picture_;
};

} // namespace

std::unique_ptr<FrontEndPage> make_test_run_page() { return std::make_unique<TestRunPage>(); }

} // namespace txrd2r
