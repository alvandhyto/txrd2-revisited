// Page 4: COURSE INFORMATION (docs/specs/course_data.md): a course's name, length and height over a model of it, section by
// section. The garage leads to a choice of course and way first; the parking areas, practice and the race entry show the
// run they are about.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/text.hpp"
#include "game/course_map.hpp"
#include "game/course_picture.hpp"
#include "game/front_end.hpp"
#include "input/menu_code.hpp"
#include "menu/cursor.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/help_bar.hpp"
#include "menu/hud_header.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>
#include <vector>

namespace txrd2r {

namespace {

// §1 screens
enum ScreenIndex : std::size_t { kPlate, kMap, kBackdrop, kKinds, kWays, kSheet, kPostsBackdrop, kPosts, kScreenCount };
constexpr std::array<u32, kScreenCount> kEntries{19645, 19647, 19384, 19385, 19386, 19387, 19388, 19389};

// §2: the page's states, by the game's numbers. Corners and Sections are the two views of the sheet.
enum class State { Kind = 0, Course = 1, Way = 2, Sections = 3, Corners = 4, Posts = 5 };
enum class Phase { Opening, Steady, Closing };
constexpr int kAllCourses = 19, kSectionItems = kCoursePlaces;
constexpr u32 kLongMask = (1u << kLongCourses) - 1, kShortMask = ((1u << kAllCourses) - 1) & ~kLongMask;
constexpr u32 kEverySection = (1u << kSectionItems) - 1;

// Strings
constexpr u32 kPlainName = 713, kSheetName = 734, kWayName = 819, kKindName = 3036, kKindHelp = 3038, kCourseHelp = 3040, kWayHelp = 3041,
              kLength = 3022, kHeight = 3023, kStartToGoal = 3024, kYards = 3025, kFull = 3026;
constexpr int kBlank = 814, kNoHelp = -1;
constexpr u32 kLabel = 4; // text palette
constexpr float kMetresPerYard = 0.9144f;

constexpr i32 kPictureProperty = 0, kOpacityProperty = 15;
constexpr float kDimmed = 0.3f;
constexpr u32 kPulse = FrameCursor::kPulseAnim, kArrowPulse = 584;
constexpr std::size_t kEnterSlot = 0, kExitSlot = 1, kLoopSlot = 2, kSecondSlot = 3, kBackSlot = 11, kForwardSlot = 12;
constexpr i32 kPlateArrows = 8, kMapPulse = 21, kSheetArrows = 27; // items

class CourseDataPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        ctx_ = &ctx;
        fe_ = &fe;
        save_ = ctx.system_data ? &ctx.system_data->state() : nullptr;
        back_page_ = fe.previous_page >= 0 ? fe.previous_page : kGaragePage;
        std::string error;
        std::vector<ScreenView> loaded;
        for (const u32 e : kEntries) {
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("course information screen %u: %s", e, error.c_str());
                leave();
                return;
            }
            loaded.push_back(std::move(*v));
        }
        screens_ = std::move(loaded);
        hud_.load(ctx.vfs);
        kind_frames_.attach(&screens_[kKinds], 12);
        way_frames_.attach(&screens_[kWays], 11);

        open_ = save_ ? save_->unlocked_courses() : SaveState::kFirstCourses;
        kinds_ = 1u | ((open_ & kShortMask) != 0 ? 2u : 0u);
        State first = State::Kind;
        if (!from_garage()) {
            const FrontEnd::CourseVisit& visit = fe.course_visit;
            course_ = std::clamp(visit.course, 0, static_cast<int>(kCourseOrder.size()) - 1);
            from_ = visit.from;
            to_ = visit.to;
            way_ = from_ < to_ ? 1 : 0;
            sections_ = 1;
            for (int i = std::min(from_, to_); i < std::max(from_, to_) && long_course(); ++i) sections_ |= 2u << i;
            first = visit.posts >= 0 ? State::Posts : visit.corners ? State::Corners : State::Sections;
        }
        open(first);
    }

    int state_number() const override { return static_cast<int>(state_); }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Steady && !sliding_ && !leaving_) handle(code);
        advance();
        if (state_ == State::Course || state_ == State::Way) picture_.tick(ctx, course_, false);
        if (sheet(state_) && map_) map_->frame();
        if (const TextBank* bank = fe.text ? fe.text->bank() : nullptr) fill(*bank);
        fe.help_hints = HelpBar::kHintOk | HelpBar::kHintCancel;
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.empty()) return;
        Renderer2D& r = ctx.renderer;
        const auto show = [&](ScreenIndex s) { screens_[s].draw(r, fe.text); };
        switch (state_) {
        case State::Kind:
            show(kBackdrop);
            show(kKinds);
            break;
        case State::Course:
            show(kBackdrop);
            picture_.draw(r);
            show(kPlate);
            show(kMap);
            break;
        case State::Way:
            show(kBackdrop);
            picture_.draw(r);
            show(kWays);
            show(kPlate);
            break;
        case State::Sections:
        case State::Corners:
            if (map_) map_->draw(r, {from_, to_, state_ == State::Corners, night_});
            show(kSheet);
            break;
        case State::Posts:
            show(kPostsBackdrop);
            show(kPosts);
            break;
        }
        if (!sheet(state_)) {
            if (save_) hud_.set(*save_, fe.text ? fe.text->bank() : nullptr);
            hud_.draw(r, fe.text);
        }
        if (fe.help_bar) fe.help_bar->draw(r, fe.text, help(), fe.help_hints);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    static bool sheet(State s) { return s == State::Sections || s == State::Corners; }
    bool from_garage() const { return back_page_ == kGaragePage; }
    bool long_course() const { return course_ < kLongCourses; }
    // Of the kind chosen: the mountain passes, or the others
    u32 courses() const { return open_ & (kind_ == 0 ? kLongMask : kShortMask); }

    // --- States (§2) ---
    void leave()
    {
        leaving_ = true;
        fe_->request_page(back_page_, true);
    }
    void go(State s, bool push)
    {
        if (push) back_.push_back(state_);
        next_ = s;
        phase_ = Phase::Closing;
        exit_.clear();
        switch (state_) { // 0x24A250
        case State::Kind: kind_frames_.deactivate(); break;
        case State::Course:
            exit_.push_back(kMap);
            if (s != State::Way) exit_.push_back(kPlate);
            break;
        case State::Way:
            way_frames_.deactivate();
            if (s == State::Course) exit_.push_back(kWays);
            break;
        case State::Sections:
        case State::Corners:
            if (sheet(s)) exit_.push_back(kSheet);
            break;
        case State::Posts: break;
        }
    }
    void go_back()
    {
        const State to = back_.back();
        back_.pop_back();
        go(to, false);
    }
    void out_of_sheet() // 0x2490EC, 0x249250
    {
        if (!from_garage()) {
            leave();
            return;
        }
        while (back_.size() > 1 && sheet(back_.back())) back_.pop_back();
        go_back();
    }
    void confirm() // 0x2491D0
    {
        play_menu_sound(kMenuSoundConfirm);
        switch (state_) {
        case State::Kind:
            course_ = step_enabled(courses(), 0, 0);
            shown_course_ = course_;
            sections_ = kind_ == 0 ? kEverySection : 1;
            section_ = 0;
            go(State::Course, true);
            return;
        case State::Course: go(State::Way, true); return;
        case State::Way: {
            const int top = long_course() ? kCoursePlaces - 1 : 1;
            from_ = way_ == 0 ? top : 0;
            to_ = way_ == 0 ? 0 : top;
            section_ = 0;
            go(State::Sections, true);
            return;
        }
        case State::Sections:
        case State::Corners: out_of_sheet(); return;
        case State::Posts: leave(); return;
        }
    }
    void back() // 0x249060
    {
        play_menu_sound(kMenuSoundBack);
        if (state_ == State::Course || state_ == State::Way) go_back();
        else if (sheet(state_)) out_of_sheet();
        else leave();
    }

    // 0x24A880: a state's entrance, and 0x24A4F0: what has to end before keys are taken
    void open(State s)
    {
        const std::optional<State> from = std::exchange(opened_, true) ? std::optional(state_) : std::nullopt;
        state_ = s;
        phase_ = Phase::Opening;
        opening_.clear();
        sliding_ = false;
        const auto start = [&](ScreenIndex v, std::size_t slot, u32 n) {
            screens_[v].play(slot, anim(n), false);
            opening_.emplace_back(v, slot);
        };
        const auto plate_in = [&] {
            start(kPlate, kEnterSlot, 556);
            screens_[kPlate].play(kExitSlot, anim(557), false);
        };
        switch (s) {
        case State::Kind:
            start(kKinds, kEnterSlot, 140);
            screens_[kKinds].play(kExitSlot, anim(141), false);
            start(kBackdrop, kEnterSlot, from ? 138 : 136);
            if (!from) screens_[kBackdrop].play(kLoopSlot, anim(139), true);
            kind_frames_.restart(kind_, anim(kPulse));
            break;
        case State::Course:
            shown_course_ = course_;
            if (from != State::Way) {
                start(kBackdrop, kEnterSlot, 137);
                plate_in();
            }
            start(kMap, kEnterSlot, 562);
            screens_[kMap].play(kExitSlot, anim(563), false);
            pulse_course();
            break;
        case State::Way:
            if (from != State::Course) plate_in();
            start(kWays, kEnterSlot, 142);
            screens_[kWays].play(kExitSlot, anim(143), false);
            way_frames_.restart(way_, anim(kPulse));
            break;
        case State::Sections:
        case State::Corners: open_sheet(from && sheet(*from), start); break;
        case State::Posts:
            start(kPostsBackdrop, kEnterSlot, 151);
            screens_[kPostsBackdrop].play(kLoopSlot, anim(152), true);
            start(kPosts, kEnterSlot, 153);
            picture(kPosts, 0, 22 + fe_->course_visit.posts);
            picture(kPosts, 12, 2 + fe_->course_visit.posts);
            break;
        }
    }
    template <typename Start> void open_sheet(bool from_other_view, const Start& start)
    {
        const bool corners = state_ == State::Corners;
        ScreenView& v = screens_[kSheet];
        if (!from_other_view) {
            start(kSheet, kEnterSlot, 144);
            start(kSheet, kSecondSlot, corners ? 145 : 146);
            shown_section_ = section_;
            load_map();
        }
        v.play(kExitSlot, anim(corners ? 149 : 150), false);
        pulse_sheet();
        if (from_garage()) return;
        // Only the garage lets one change the view: no L1 and R1, and the name of this view alone
        for (const i32 id : {23, 24}) v.set_visible(v.item_by_id(id), false);
        v.set_visible(v.item_by_id(21), corners);
        v.set_visible(v.item_by_id(22), !corners);
    }
    void load_map() // 0x210020's requests
    {
        night_ = save_ ? save_->night_marks(course_) : 0;
        if (map_course_ != course_) {
            std::string error = "no program to read its parts from";
            map_ = ctx_->exe ? CourseMap::load(ctx_->vfs, *ctx_->exe, course_, &error) : std::nullopt;
            if (!map_) TXRD2R_LOG_ERROR("course information: %s", error.c_str());
            map_course_ = course_;
        }
        if (map_) map_->look_at(section_);
    }

    void advance()
    {
        kind_frames_.advance();
        way_frames_.advance();
        for (const ScreenIndex v : {kBackdrop, kPostsBackdrop}) screens_[v].advance(kLoopSlot);
        if (state_ == State::Course) {
            if (sliding_ && !screens_[kPlate].advance(slide_slot_)) {
                sliding_ = false;
                shown_course_ = course_;
                pulse_course();
            }
            if (!sliding_) {
                screens_[kPlate].advance(kLoopSlot);
                screens_[kMap].advance(kLoopSlot);
            }
        } else if (sheet(state_)) {
            if (sliding_ && !screens_[kSheet].advance(slide_slot_)) {
                sliding_ = false;
                shown_section_ = section_;
                pulse_sheet();
            }
            if (!sliding_) screens_[kSheet].advance(kLoopSlot);
        }
        bool busy = false;
        if (phase_ == Phase::Opening) {
            for (const auto& [v, slot] : opening_) busy |= screens_[v].advance(slot);
            if (!busy) phase_ = Phase::Steady;
        } else if (phase_ == Phase::Closing) {
            for (const ScreenIndex v : exit_) busy |= screens_[v].advance(kExitSlot);
            if (!busy) open(next_);
        }
    }
    void pulse_course()
    {
        ScreenView& v = screens_[kPlate];
        v.play(kLoopSlot, anim(kArrowPulse), true, v.item_by_id(kPlateArrows));
        screens_[kMap].play(kLoopSlot, anim(564), true);
    }
    void pulse_sheet()
    {
        ScreenView& v = screens_[kSheet];
        v.play(kLoopSlot, anim(kArrowPulse), true, v.item_by_id(kSheetArrows));
    }

    // --- Keys (0x2494C0) ---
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
        if (from_garage() && sheet(state_) && (code == MenuCode::L1 || code == MenuCode::R1)) {
            const State to = code == MenuCode::L1 ? State::Corners : State::Sections;
            play_menu_sound(to == state_ ? kMenuSoundRefused : kMenuSoundCursor);
            if (to != state_) go(to, false);
            return;
        }
        const int step = code == MenuCode::Left ? -1 : code == MenuCode::Right ? 1 : 0;
        if (step == 0) return;
        const auto move = [&](int& value, u32 mask) {
            const CursorMove m = move_cursor(mask, value, step);
            play_menu_sound(m.kind == MoveKind::Stayed ? kMenuSoundRefused : kMenuSoundCursor);
            return std::exchange(value, m.index) != m.index;
        };
        const auto slide = [&](ScreenIndex v, u32 back, u32 forward) {
            sliding_ = true;
            slide_slot_ = step > 0 ? kForwardSlot : kBackSlot;
            screens_[v].play(slide_slot_, anim(step > 0 ? forward : back), false);
        };
        switch (state_) {
        case State::Kind:
            if (move(kind_, kinds_)) kind_frames_.set(kind_, anim(kPulse));
            return;
        case State::Course:
            if (move(course_, courses())) slide(kPlate, 559, 558);
            return;
        case State::Way:
            if (move(way_, 3)) way_frames_.set(way_, anim(kPulse));
            return;
        case State::Sections:
        case State::Corners:
            if (!move(section_, sections_)) return;
            slide(kSheet, 148, 147);
            if (map_) map_->look_at(section_);
            return;
        case State::Posts: return;
        }
    }

    // --- What the screens show (§3) ---
    void picture(ScreenIndex s, i32 id, int n) { screens_[s].set_property(screens_[s].item_by_id(id), kPictureProperty, static_cast<float>(n)); }
    void show(ScreenIndex s, i32 id, bool shown) { screens_[s].set_visible(screens_[s].item_by_id(id), shown); }
    void text(ScreenIndex s, i32 id, std::vector<u16> glyphs, u32 palette = 0) { screens_[s].set_text(screens_[s].item_by_id(id), std::move(glyphs), palette); }

    void fill(const TextBank& bank)
    {
        const bool still = phase_ == Phase::Steady && !sliding_;
        switch (state_) {
        case State::Kind: {
            const auto pictures = screens_[kKinds].children(screens_[kKinds].item_by_id(11));
            for (std::size_t i = 0; i < pictures.size(); ++i)
                screens_[kKinds].set_property(pictures[i], kOpacityProperty, (kinds_ >> i & 1u) != 0 ? 1.0f : kDimmed);
            if (phase_ != Phase::Opening) text(kKinds, 8, bank.string(kKindName + static_cast<u32>(kind_)));
            return;
        }
        case State::Course: fill_courses(still); return;
        case State::Way:
            fill_courses(false);
            if (phase_ != Phase::Opening) text(kWays, 8, bank.string(kWayName + static_cast<u32>(way_)));
            return;
        case State::Sections:
        case State::Corners: fill_sheet(bank, still); return;
        case State::Posts: return;
        }
    }
    // 0x249E30: as in GO PASS (frontend.md §23), but the map's spot stays while the page moves
    void fill_courses(bool still)
    {
        const std::array<int, 2> pair{shown_course_, course_};
        for (i32 k = 0; k < 2; ++k) {
            const int c = pair[static_cast<std::size_t>(k)];
            picture(kPlate, 2 + k, kAllCourses + c);
            picture(kPlate, 4 + k, c);
            show(kPlate, 6 + k, c < kLongCourses); // only these have a data picture
            if (c < kLongCourses) picture(kPlate, 6 + k, 40 + c);
        }
        const bool choice = still && (courses() & (courses() - 1)) != 0;
        show(kPlate, kPlateArrows, choice);
        show(kMap, kMapPulse, choice);
        for (i32 i = 0; i < kAllCourses; ++i) show(kMap, i, i == course_);
    }
    void fill_sheet(const TextBank& bank, bool still) // 0x249840
    {
        const auto order = kCourseOrder[static_cast<std::size_t>(course_)];
        text(kSheet, 0, bank.string(kSheetName + order));
        text(kSheet, 1, bank.string(kPlainName + order));
        text(kSheet, 2, bank.string(kWayName + static_cast<u32>(way_)), kLabel);
        text(kSheet, 3, bank.string(kLength), kLabel);
        text(kSheet, 5, bank.string(kHeight), kLabel);
        text(kSheet, 7, bank.string(kStartToGoal), kLabel);
        const auto yards = [&](float metres) {
            const float shown = fe_->metric() ? metres : metres / kMetresPerYard;
            auto t = format_text(bank.string(kYards), {TextArg::num(0), TextArg::num(static_cast<int>(shown)), TextArg::num(static_cast<int>(kLabel))});
            if (fe_->metric()) change_unit(t, "yd", "m");
            return t;
        };
        if (const ExeImage* exe = ctx_->exe) {
            const float all = way_length(*exe, course_, from_, to_);
            const int high = way_ == 0 ? section_ : section_ - 1, low = way_ == 0 ? section_ - 1 : section_; // where the section starts, and ends
            text(kSheet, 4, yards(section_ == 0 ? all : way_length(*exe, course_, high, low)));
            text(kSheet, 6, yards(way_climb(*exe, course_, from_, to_)));
            text(kSheet, 8, yards(all));
        }
        // They are numbered from the start, the places from the bottom.
        const auto name = [&](int section) { return bank.string(section == 0 ? kFull : way_ == 0 ? kFull + static_cast<u32>(kCoursePlaces - section) : kFull + static_cast<u32>(section)); };
        text(kSheet, 11, name(shown_section_));
        text(kSheet, 12, name(section_));
        show(kSheet, kSheetArrows, still && long_course());
    }
    int help() const
    {
        switch (state_) {
        case State::Kind: return static_cast<int>(kKindHelp) + kind_;
        case State::Course: return static_cast<int>(kCourseHelp);
        case State::Way: return static_cast<int>(kWayHelp);
        case State::Posts: return kBlank;
        case State::Sections:
        case State::Corners: break;
        }
        return kNoHelp;
    }

    GameContext* ctx_ = nullptr;
    FrontEnd* fe_ = nullptr;
    SaveState* save_ = nullptr;
    std::vector<ScreenView> screens_;
    HudHeader hud_;
    FrameCursor kind_frames_, way_frames_;
    MenuCodeReader reader_;
    CoursePicture picture_;
    std::optional<CourseMap> map_;
    int map_course_ = -1;
    State state_ = State::Kind, next_ = State::Kind;
    Phase phase_ = Phase::Opening;
    std::vector<State> back_;
    std::vector<std::pair<ScreenIndex, std::size_t>> opening_;
    std::vector<ScreenIndex> exit_;
    bool opened_ = false, sliding_ = false, leaving_ = false;
    std::size_t slide_slot_ = kForwardSlot;
    int back_page_ = kGaragePage;
    u32 open_ = 0, kinds_ = 1, sections_ = 1, night_ = 0; // a bit each: open courses, their kinds, sections that can be chosen, marks
    int kind_ = 0, course_ = 0, way_ = 0, section_ = 0;   // the cursors; way 0 is down, section 0 the whole run
    int shown_course_ = 0, shown_section_ = 0;            // where a slide comes from
    int from_ = kCoursePlaces - 1, to_ = 0;               // the run's places
};

} // namespace

std::unique_ptr<FrontEndPage> make_course_data_page() { return std::make_unique<CourseDataPage>(); }

} // namespace txrd2r
