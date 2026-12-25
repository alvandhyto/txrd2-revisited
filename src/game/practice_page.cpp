// Page 26: practice over some sections of a course, from GO PASS (docs/specs/frontend.md §26): where it starts, where it
// ends, and "Enable shift assist?".
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "disc/exe_image.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/course_picture.hpp"
#include "game/front_end.hpp"
#include "game/race_session.hpp"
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
#include <bit>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace txrd2r {

namespace {

// §26.1 screens
enum ScreenIndex : std::size_t { kBackdrop, kLongMap, kShortMap, kLongPicker, kShortPicker, kMenu, kScreenCount };
constexpr std::array<u32, kScreenCount> kEntries{19688, 19689, 19690, 19686, 19691, 19692};

// §26.2: the page's states, by the game's numbers
enum class State { Start = 0, Goal = 1, Ends = 2, Menu = 3, Ask = 4 };
enum class Phase { Opening, Steady, Closing };
enum MenuItem { kStartPractice, kCourseData, kMenuItems };

constexpr int kPlaces = 10, kSections = kPlaces - 1; // of a long course
constexpr float kFirstX = 24, kPlaceWidth = 56;      // of the two markers, px

// Strings
constexpr u32 kStartHelp = 961, kGoalHelp = 962, kMenuName = 3042, kMenuHelp = 3044, kBlank = 814, kAssistQuestion = 835, kNumber = 806;

constexpr i32 kPicture = 0, kX = 2, kPolygonX = 28, kPolygonY = 44; // properties; the polygon's first vertex
constexpr std::size_t kEnterSlot = 0, kExitSlot = 1, kLoopSlot = 1, kLeftSlot = 0, kRightSlot = 1, kPickerSlot = 2, kPulseSlot = 3;
constexpr u32 kSlideLeft = 781, kSlideRight = 782;

// Items: the markers, which each have a bar that pulses, and the cursor's frames
struct Picker {
    i32 start, goal, frames;
    u32 enter, pulse, cursor; // animations
};
constexpr i32 kStartPulse = 1, kGoalPulse = 4;
constexpr Picker kLong{32, 33, 30, 788, 789, 790}, kShort{16, 17, 14, 792, 793, 794};

// The lengths of a course's sections, and how far each climbs, m: nine for the way down and nine for the way up. The page writes
// the first and draws its slope with the others. (0x31B660, 0x31B230)
constexpr u32 kLengths = 0x3DE640, kClimbs = 0x3DE9A0, kPerCourse = 2 * kSections;
constexpr u32 kShortLengths = 0x3DE960, kShortClimbs = 0x3DECC0, kPerShortCourse = 2;
constexpr float kMetresPerYard = 0.9144f;

float table_value(const ExeImage* exe, u32 table, u32 index)
{
    const auto word = exe ? exe->word(table + 4 * index) : std::nullopt;
    return word ? std::bit_cast<float>(*word) : 0.0f;
}
int shown_length(float metres, bool metric)
{
    const int whole = static_cast<int>(metres);
    return metric ? whole : static_cast<int>(static_cast<float>(whole) / kMetresPerYard);
}

class PracticePage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        ctx_ = &ctx;
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        std::string error;
        std::vector<ScreenView> loaded;
        for (const u32 e : kEntries) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("practice screen %u: %s", e, error.c_str());
                return;
            }
            loaded.push_back(std::move(*v));
        }
        // As in TEST RUN (§21.3): a car with a continuously variable gearbox can't do without the shift assist
        if (const auto db = CarDatabase::load(ctx.vfs, &error); db && save_ && save_->current_car() >= 0) {
            const CarSpec* car = db->car(save_->garage_car(save_->current_car()).car);
            always_assist_ = car && car->lowest_ratio > 0.0f;
        }
        course_ = std::clamp(ctx.go_pass_course, 0, CoursePicture::kCourses - 1);
        for (int i = 0; i < kSections && long_course(); ++i) {
            const u32 at = kPerCourse * static_cast<u32>(course_) + static_cast<u32>(i);
            const auto n = static_cast<std::size_t>(i);
            length_[n] = table_value(ctx.exe, kLengths, at);
            climb_[n] = table_value(ctx.exe, kClimbs, at);
            length_up_[n] = table_value(ctx.exe, kLengths, at + kSections);
        }
        if (!long_course()) {
            const u32 at = kPerShortCourse * static_cast<u32>(course_ - CoursePicture::kLongCourses);
            length_[0] = table_value(ctx.exe, kShortLengths, at);
            climb_[0] = table_value(ctx.exe, kShortClimbs, at);
        }
        goal_ = long_course() ? kPlaces - 1 : 1;
        hud_.load(ctx.vfs);
        question_.load(ctx.vfs, Dialog::Kind::YesNo);
        screens_ = std::move(loaded);
        frames_.attach(&picker(), items().frames);
        menu_frames_.attach(&screens_[kMenu], 36);
        if (fe.previous_page == kCourseDataPage) { // §26.2: back on the choice it was asked for with
            start_ = fe.course_visit.from;
            goal_ = fe.course_visit.to;
            item_ = kCourseData;
            open(State::Menu);
            return;
        }
        open(long_course() ? State::Start : State::Ends);
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Steady && !sliding_ && !question_.busy() && !leaving_) handle(code);
        advance();
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) fill(*bank);
        if (state_ == State::Ask) question_.frame(fe.text, assist_ ? 0 : 1, static_cast<int>(kAssistQuestion));
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        screens_[kBackdrop].draw(r, fe.text);
        map().draw(r, fe.text);
        picker().draw(r, fe.text);
        if (state_ == State::Menu) screens_[kMenu].draw(r, fe.text);
        if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr, ctx.go_pass_course);
        hud_.draw(r, fe.text);
        if (question_.shown()) question_.draw(r, fe.text);
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help(), fe.help_hints);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    bool long_course() const { return course_ < CoursePicture::kLongCourses; }
    const Picker& items() const { return long_course() ? kLong : kShort; }
    ScreenView& picker() { return screens_[long_course() ? kLongPicker : kShortPicker]; }
    ScreenView& map() { return screens_[long_course() ? kLongMap : kShortMap]; }
    float marker_x(int place) const { return kFirstX + kPlaceWidth * static_cast<float>(long_course() ? place : kSections * place); }
    void put_marker(i32 id, int place) { picker().set_property(picker().item_by_id(id), kX, marker_x(place)); }

    // --- States (§26.2) ---
    void go(State s)
    {
        next_ = s;
        phase_ = Phase::Closing;
        switch (state_) { // 0x2C37F0
        case State::Start: picker().set_visible(picker().item_by_id(kStartPulse), false); break;
        case State::Goal: picker().set_visible(picker().item_by_id(kGoalPulse), false); break;
        case State::Menu: menu_frames_.deactivate(); break;
        case State::Ends:
        case State::Ask: break;
        }
        if (state_ != State::Menu) frames_.deactivate();
    }
    void confirm() // 0x2C1E00
    {
        if (state_ == State::Menu && item_ == kCourseData) {
            play_menu_sound(kMenuSoundConfirm);
            fe_->course_visit = {.course = course_, .from = start_, .to = goal_, .corners = ctx_->go_pass_practice != 0};
            leaving_ = true;
            fe_->request_page(kCourseDataPage, true);
            return;
        }
        play_menu_sound(kMenuSoundConfirm);
        switch (state_) {
        case State::Start:
            if (goal_ == start_) goal_ += start_ < kPlaces / 2 ? 1 : -1;
            go(State::Goal);
            break;
        case State::Goal:
        case State::Ends: go(State::Menu); break;
        case State::Menu:
            // GAME CONFIG's MISSION, AT or MT, is where the answer starts
            assist_ = always_assist_ || !fe_->config || fe_->config->game_switches.back() == 1;
            go(State::Ask);
            break;
        case State::Ask: start_run(); return;
        }
    }
    void back()
    {
        play_menu_sound(kMenuSoundBack);
        switch (state_) {
        case State::Start:
        case State::Ends:
            leaving_ = true;
            fe_->request_page(kGoPassPage, true);
            break;
        case State::Goal: go(State::Start); break;
        case State::Menu: go(long_course() ? State::Goal : State::Ends); break;
        case State::Ask: go(State::Menu); break;
        }
    }
    void start_run() // 0x2C4A00
    {
        const RaceSetting day{save_ ? save_->weather() : 0, 0, save_ && save_->night(), assist_};
        const int kind = ctx_->go_pass_practice == 0 ? RaceSession::kClockKind : RaceSession::kBendsKind;
        ctx_->race = std::make_shared<RaceSession>(practice_run(course_, start_, goal_, kind, day));
        TXRD2R_LOG_INFO("practice: course %d, kind %d, from %d to %d", course_, kind, start_, goal_);
        leaving_ = true;
        fe_->request_page(kCarRunPage, true);
    }

    // 0x2C3D00: a state's entrance. What came in with the first one stays.
    void open(State s)
    {
        state_ = s;
        phase_ = Phase::Opening;
        opening_.clear();
        const auto start = [&](ScreenView& v, std::size_t slot, u32 n) {
            v.play(slot, anim(n), false);
            opening_.push_back({&v, slot});
        };
        ScreenView& v = picker();
        if (!std::exchange(opened_, true)) {
            start(screens_[kBackdrop], kEnterSlot, 785);
            screens_[kBackdrop].play(kLoopSlot, anim(786), true);
            start(map(), kEnterSlot, long_course() ? 787 : 791);
            start(v, kPickerSlot, items().enter);
        }
        switch (s) {
        case State::Start:
        case State::Ends:
            pick(kStartPulse);
            put_marker(items().goal, goal_);
            put_marker(items().start, start_);
            shown_ = start_;
            break;
        case State::Goal:
            pick(kGoalPulse);
            put_marker(items().goal, goal_);
            shown_ = goal_;
            break;
        case State::Menu:
            for (const i32 id : {kStartPulse, kGoalPulse}) v.set_visible(v.item_by_id(id), false);
            put_marker(items().goal, goal_);
            put_marker(items().start, start_);
            start(screens_[kMenu], kEnterSlot, 795);
            screens_[kMenu].play(kExitSlot, anim(796), false);
            menu_frames_.restart(item_, anim(FrameCursor::kPulseAnim));
            break;
        case State::Ask: question_.open(fe_->anims); break;
        }
    }
    // One of the markers is being moved: its bar pulses, and the frame is on its place.
    void pick(i32 bar)
    {
        ScreenView& v = picker();
        for (const i32 id : {kStartPulse, kGoalPulse}) v.set_visible(v.item_by_id(id), id == bar);
        v.play(kPulseSlot, anim(items().pulse), true, v.item_by_id(bar));
        frames_.restart(bar == kStartPulse ? start_ : goal_, anim(items().cursor));
    }

    void advance()
    {
        screens_[kBackdrop].advance(kLoopSlot);
        picker().advance(kPulseSlot);
        frames_.advance();
        menu_frames_.advance();
        if (sliding_) slide();
        if (phase_ == Phase::Opening) {
            bool busy = false;
            for (const auto& [v, slot] : opening_) busy |= v->advance(slot);
            if (!busy && !question_.busy()) phase_ = Phase::Steady;
        } else if (phase_ == Phase::Closing) {
            const bool busy = state_ == State::Ask ? question_.close() : state_ == State::Menu && screens_[kMenu].advance(kExitSlot);
            if (!busy) open(next_);
        }
    }

    // --- The markers (0x2C2350) ---
    int& moved() { return state_ == State::Goal ? goal_ : start_; }
    void start_slide()
    {
        sliding_ = true;
        slide_slot_ = moved() < shown_ ? kLeftSlot : kRightSlot;
        ScreenView& v = picker();
        v.play(slide_slot_, anim(slide_slot_ == kLeftSlot ? kSlideLeft : kSlideRight), false, marker());
    }
    std::size_t marker() { return picker().item_by_id(state_ == State::Goal ? items().goal : items().start); }
    // It slides by one place, also round the end, and then stands where it belongs.
    void slide()
    {
        ScreenView& v = picker();
        if (v.advance(slide_slot_)) {
            v.set_property(marker(), kX, marker_x(shown_) + v.property(marker(), kX));
            return;
        }
        v.set_property(marker(), kX, marker_x(moved()));
        sliding_ = false;
        const bool left = slide_slot_ == kLeftSlot;
        shown_ = moved();
        if (state_ != State::Goal || goal_ != start_) return;
        // The goal can't be the start: it goes on
        const bool on = left ? start_ <= 0 : start_ < kPlaces - 1;
        goal_ += on ? 1 : -1;
        frames_.set(goal_, anim(items().cursor));
        start_slide();
    }

    // --- Keys (§26.3) ---
    void handle(MenuCode code)
    {
        if (code == MenuCode::Confirm) {
            confirm();
            return;
        }
        if (code == MenuCode::Back) {
            back();
            return;
        }
        const int across = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        switch (state_) {
        case State::Start:
        case State::Goal:
            if (across == 0) return;
            moved() = (moved() + across + kPlaces) % kPlaces;
            play_menu_sound(kMenuSoundCursor);
            frames_.set(moved(), anim(items().cursor));
            start_slide();
            return;
        case State::Ends:
            if (across == 0) return;
            start_ = 1 - start_;
            goal_ = 1 - start_;
            play_menu_sound(kMenuSoundCursor);
            put_marker(items().start, start_);
            put_marker(items().goal, goal_);
            frames_.set(start_, anim(items().cursor));
            return;
        case State::Menu:
            if (down == 0) return;
            item_ = (item_ + down + kMenuItems) % kMenuItems;
            play_menu_sound(kMenuSoundCursor);
            menu_frames_.set(item_, anim(FrameCursor::kPulseAnim));
            return;
        case State::Ask:
            if (down == 0) return;
            play_menu_sound(always_assist_ ? kMenuSoundRefused : kMenuSoundCursor);
            if (!always_assist_) assist_ = !assist_;
            return;
        }
    }

    // --- What the screens show (§26.4; 0x2C2EA0, 0x2C27C0) ---
    void fill(const TextBank& bank)
    {
        const auto picture = [](ScreenView& v, i32 id, int n) { v.set_property(v.item_by_id(id), kPicture, static_cast<float>(n)); };
        const auto text = [&](ScreenView& v, i32 id, std::vector<u16> glyphs) { v.set_text(v.item_by_id(id), std::move(glyphs)); };
        const auto number = [&](int n) { return format_text(bank.string(kNumber), {TextArg::num(n)}); };
        picture(screens_[kBackdrop], 14, course_);
        for (i32 i = 0; i < kMenuItems; ++i) text(screens_[kMenu], i, bank.string(kMenuName + static_cast<u32>(i)));

        ScreenView& v = map();
        if (!long_course()) {
            picture(v, 0, course_ - CoursePicture::kLongCourses);
            text(v, 1, number(static_cast<int>(climb_[0])));
            text(v, 2, number(static_cast<int>(length_[0])));
            for (const i32 id : {5, 6}) slope(v, id, 0, 1, false);
            return;
        }
        const int low = std::min(start_, goal_), high = std::max(start_, goal_);
        picture(v, 10, 2 * course_);
        const auto to = [](const std::array<float, kSections>& of, int place) {
            float sum = 0;
            for (int i = 0; i < place; ++i) sum += of[static_cast<std::size_t>(i)];
            return sum;
        };
        for (i32 i = 0; i < kSections; ++i) {
            picture(v, i, 2 * course_ + 1);
            v.set_visible(v.item_by_id(i), low <= i && i < high);
        }
        text(v, 11, number(shown_length(to(climb_, high) - to(climb_, low), fe_->metric())));
        text(v, 12, number(shown_length(to(length_, high) - to(length_, low), fe_->metric())));
        const float all = std::max(to(length_up_, kSections), 1.0f);
        slope(v, 15, to(length_up_, low) / all, to(length_up_, high) / all, true);
        slope(v, 16, 0, 1, false);
    }
    // A triangle under the slope, from one share of the way to another. `lifted`: the heights go with it.
    static void slope(ScreenView& v, i32 id, float from, float to, bool lifted)
    {
        constexpr float kLeft = 3, kWide = 260, kFoot = 63, kHigh = 60;
        const std::size_t item = v.item_by_id(id);
        const auto x = [](float share) { return kLeft + kWide * share; };
        v.set_property(item, kPolygonX, x(from));
        v.set_property(item, kPolygonX + 1, x(to));
        v.set_property(item, kPolygonX + 2, x(to));
        if (!lifted) return;
        v.set_property(item, kPolygonY, kFoot - kHigh * from);
        v.set_property(item, kPolygonY + 1, kFoot - kHigh * to);
        v.set_property(item, kPolygonY + 2, kFoot - kHigh * from);
    }
    int help() const
    {
        switch (state_) {
        case State::Goal: return static_cast<int>(kGoalHelp);
        case State::Menu: return static_cast<int>(kMenuHelp) + item_;
        case State::Ask: return static_cast<int>(kBlank);
        case State::Start:
        case State::Ends: break;
        }
        return static_cast<int>(kStartHelp);
    }

    GameContext* ctx_ = nullptr;
    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> screens_;
    HudHeader hud_;
    Dialog question_;
    FrameCursor frames_, menu_frames_;
    MenuCodeReader reader_;
    State state_ = State::Start, next_ = State::Start;
    Phase phase_ = Phase::Opening;
    std::vector<std::pair<ScreenView*, std::size_t>> opening_;
    std::array<float, kSections> length_{}, climb_{}, length_up_{};
    int course_ = 0, start_ = 0, goal_ = 0; // places: 0 to 9, on a short course 0 and 1
    int shown_ = 0;                         // where the marker that slides comes from
    int item_ = 0;
    std::size_t slide_slot_ = kLeftSlot;
    bool sliding_ = false, opened_ = false, leaving_ = false;
    bool assist_ = true, always_assist_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_practice_page() { return std::make_unique<PracticePage>(); }

} // namespace txrd2r
