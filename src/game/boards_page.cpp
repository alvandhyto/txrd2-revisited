// The BBS (front-end page 17): BE FREE and a board for each course (docs/specs/connection_net.md §6.3).
#include "formats/car_db.hpp"
#include "formats/race_table.hpp"
#include "game/connection_text.hpp"
#include "game/net_page.hpp"
#include "game/parts_motion.hpp"
#include "game/progress.hpp"

#include <array>
#include <optional>

namespace txrd2r {

namespace {

enum ScreenIndex : std::size_t { kBack, kKinds, kNameBar, kKindTitle, kCourses, kCourseTitle, kMap, kThreads, kPost, kArrows, kTitle };
enum State : int { kKind = 0, kCourse = 1, kThread = 2, kReading = 3, kAsk = 4 };
enum BoardKind : int { kBeFree = 0, kLong = 1, kShort = 2 };

constexpr int kLongCourses = 11, kCourseCount = 19, kCourseRows = 7, kPostRows = 6;
constexpr u32 kFirstKind = 3751, kKindHelp = 3754, kCourseHelp = 3762, kUnreadHelp = 3763, kOfCount = 3764, kQuestion = 3765, kCourseName = 734;
constexpr float kDimmed = 0.3f;

// The courses' list
constexpr i32 kCourseMark = 0, kCourseUp = 8, kCourseDown = 9, kCourseText = 10, kCourseMarks = 78, kCourseArrows = 79, kCourseFrames = 81;
constexpr i32 kDots = 21;
// The threads'
constexpr i32 kRootIcon = 28, kReplyIcon = 35, kRootIcons = 42, kReplyIcons = 43, kBranch = 44, kCountText = 97, kBranches = 109, kThreadFrames = 110,
              kThreadTitle = 112;
constexpr float kIndent = 8.0f;
// A post
constexpr i32 kSubject = 0, kWriter = 1, kDay = 2, kPage = 9, kIcon = 20, kPrevious = 21, kNext = 22, kWords = 23, kRivalHint = 24, kBattleHint = 25,
              kPostTitle = 27;

class BoardsPage final : public NetPage {
public:
    BoardsPage() : NetPage({19318, 19319, 19320, 19321, 19322, 19323, 19324, 19325, 19381, 19379}) {}

private:
    bool begin(GameContext& ctx, std::string* error) override
    {
        auto boards = MessageBoards::load(ctx.vfs, error);
        if (!boards) return false;
        boards_ = std::move(*boards);
        db_ = CarDatabase::load(ctx.vfs, error);
        tables_ = db_ ? RaceTables::load(ctx.vfs, error) : std::nullopt;
        progress_ = tables_ ? Progress::load(ctx.vfs, error) : std::nullopt;
        if (!progress_) return false;
        kind_frames_.attach(&view(kKinds), 32);
        course_frames_.attach(&view(kCourses), kCourseFrames);
        thread_frames_.attach(&view(kThreads), kThreadFrames);
        for (FrameCursor* f : {&kind_frames_, &course_frames_, &thread_frames_}) f->deactivate();
        if (fe_->previous_page == kRivalInfoPage) { // back to the post (0x282B64)
            const FrontEnd::BoardVisit& was = fe_->board_visit;
            kind_ = was.kind;
            if (kind_ != kBeFree) list_courses();
            at_course_ = {was.course_top, was.course_row};
            refresh();
            at_ = {was.top, was.row};
            target_ = at_.cursor();
            state_ = kReading;
        }
        left_edge_ = view(kThreads).property(view(kThreads).item_by_id(kSubject), 2);
        return true;
    }

    // ---- where it is ----
    bool open_course(int c) const { return (save_->unlocked_courses() >> c & 1u) != 0; }
    bool any_short() const
    {
        for (int c = kLongCourses; c < kCourseCount; ++c)
            if (open_course(c)) return true;
        return false;
    }
    void list_courses()
    {
        courses_.clear();
        for (int c = kind_ == kLong ? 0 : kLongCourses; c < (kind_ == kLong ? kLongCourses : kCourseCount); ++c)
            if (open_course(c)) courses_.push_back(c);
    }
    int course() const { return courses_[static_cast<std::size_t>(std::clamp(at_course_.cursor(), 0, static_cast<int>(courses_.size()) - 1))]; }
    int board() const { return kind_ == kBeFree ? 0 : course() + 1; }
    int count() const { return static_cast<int>(list_.size()); }
    const MessageBoards::Shown& post() const { return list_[static_cast<std::size_t>(at_.cursor())]; }
    void refresh() { list_ = boards_.list(*save_, board()); }
    bool can_answer() const { return !list_.empty() && post().post.challenge && post().state != MessageBoards::kAnswered; }
    // The next or the last thread's beginning, -1 if there is none. (0x282570, 0x282420)
    int thread_from(int here, int by) const
    {
        const int thread = list_[static_cast<std::size_t>(here)].post.thread;
        for (int i = here + by; i >= 0 && i < count(); i += by) {
            const MessageBoards::Post& p = list_[static_cast<std::size_t>(i)].post;
            if (p.thread != thread && p.depth == 0) return i;
        }
        return -1;
    }
    bool same_thread(int i) const { return i >= 0 && i < count() && list_[static_cast<std::size_t>(i)].post.thread == post().post.thread; }

    // ---- the pad ----
    void handle(MenuCode code) override
    {
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) {
            play_menu_sound(kMenuSoundBack);
            if (state_ == kAsk && answer_ == kYes) answer_ = kNo;
            else if (state_ == kKind) leave(kConnectionPage);
            else go(state_ == kThread && kind_ == kBeFree ? static_cast<int>(kKind) : state_ - 1);
            return;
        }
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        switch (state_) {
        case kKind:
            if (down != 0) {
                play_menu_sound(kMenuSoundCursor);
                do kind_ = (kind_ + 3 + down) % 3;
                while (kind_ == kShort && !any_short());
                kind_frames_.set(kind_, anim(FrameCursor::kPulseAnim));
            }
            return;
        case kCourse:
            if (down != 0) step(at_course_, down, static_cast<int>(courses_.size()), kCourseRows);
            return;
        case kThread: return threads(code, down);
        case kReading: return read(code);
        case kAsk:
            if (down != 0) {
                play_menu_sound(kMenuSoundCursor);
                answer_ = 1 - answer_;
            }
            return;
        default: return;
        }
    }
    void confirm()
    {
        if (state_ == kThread && list_.empty()) return play_menu_sound(kMenuSoundRefused);
        if (state_ == kReading && !can_answer()) return;
        play_menu_sound(kMenuSoundConfirm);
        switch (state_) {
        case kKind: go(kind_ == kBeFree ? kThread : kCourse); return;
        case kAsk: go(kReading); return;
        default: go(state_ + 1); return;
        }
    }
    void step(ListPlace& p, int by, int n, int rows)
    {
        const int to = p.cursor() + by;
        if (to < 0 || to >= n) return play_menu_sound(kMenuSoundRefused);
        play_menu_sound(kMenuSoundCursor);
        move_list(p, by, rows);
        target_ = at_.cursor();
    }
    void move_list(ListPlace& p, int by, int rows)
    {
        const bool courses = &p == &at_course_;
        const std::size_t s = courses ? kCourses : kThreads;
        if (p.step(by, rows)) {
            slide_.start(view(s), anim(courses ? (by > 0 ? 57 : 58) : (by > 0 ? 66 : 67)), by);
            courses ? blink(kCourses, kCourseArrows) : blink(kArrows, 4);
        }
        (courses ? course_frames_ : thread_frames_).set(p.row, anim(FrameCursor::kPulseAnim));
        if (courses) view(kMap).play(kPulseSlot, anim(63), true);
    }
    void threads(MenuCode code, int down)
    {
        if (list_.empty()) return;
        if (down != 0) return step(at_, down, count(), kPostRows);
        const int by = code == MenuCode::R2 ? 1 : code == MenuCode::L2 ? -1 : 0;
        if (by == 0) return;
        const int to = thread_from(at_.cursor(), by);
        play_menu_sound(to >= 0 ? kMenuSoundCursor : kMenuSoundRefused);
        if (to >= 0) target_ = to;
    }
    void read(MenuCode code)
    {
        int to = -1;
        switch (code) {
        case MenuCode::R1: to = same_thread(at_.cursor() + 1) ? at_.cursor() + 1 : -1; break;
        case MenuCode::L1: to = same_thread(at_.cursor() - 1) ? at_.cursor() - 1 : -1; break;
        case MenuCode::R2: to = thread_from(at_.cursor(), 1); break;
        case MenuCode::L2: to = thread_from(at_.cursor(), -1); break;
        case MenuCode::Start:
            if (post().post.driver < 0) return;
            play_menu_sound(kMenuSoundConfirm);
            fe_->rival_asked = post().post.driver;
            fe_->board_visit = {kind_, at_course_.top, at_course_.row, at_.top, at_.row};
            return leave(kRivalInfoPage);
        default: return;
        }
        play_menu_sound(to >= 0 ? kMenuSoundCursor : kMenuSoundRefused);
        if (to < 0) return;
        mark();
        at_.place(to, kPostRows, count());
        target_ = to;
        blink(kArrows, 4);
    }
    void mark()
    {
        MessageBoards::mark_read(*save_, board(), post().index);
        refresh();
    }

    // ---- states ----
    void close(int to) override
    {
        slide_.stop();
        for (FrameCursor* f : {&kind_frames_, &course_frames_, &thread_frames_}) f->deactivate();
        switch (state_) {
        case kKind:
            take(kKinds, 50);
            take(kKindTitle, 54);
            if (to >= 0) take(kNameBar, 52);
            return;
        case kCourse:
            take(kCourses, 56);
            take(kCourseTitle, 60);
            take(kMap, 62);
            return;
        case kThread:
            take(kThreads, 65);
            if (to != kReading) take(kTitle, 135);
            return;
        case kReading:
            if (to == kAsk) return;
            take(kPost, 69);
            return;
        case kAsk:
            if (answer_ == kYes) take(kPost, 69);
            return;
        default: return;
        }
    }
    void left(int to) override
    {
        if (state_ == kReading && to == kThread) mark();
        if (state_ != kAsk || answer_ != kYes) return;
        // 0x27E6A0: the player's reply comes with the events and is shown at once
        MessageBoards::mark_answered(*save_, board(), post().index);
        progress_->answered(*save_, *db_, *tables_, board());
        refresh();
        if (at_.cursor() + 1 < count()) {
            at_.row + 1 < kPostRows ? ++at_.row : ++at_.top;
            target_ = at_.cursor();
        }
    }
    void open(int from) override
    {
        switch (state_) {
        case kKind:
            bring(kKinds, 49);
            bring(kKindTitle, 53);
            set(kKindTitle, 0, 0, 2);
            if (from < 0) appear(kNameBar, 51); // CONNECTION NET's own is still there
            else bring(kNameBar, 51);
            kind_frames_.restart(kind_, anim(FrameCursor::kPulseAnim));
            return;
        case kCourse:
            if (from == kKind) {
                list_courses();
                at_course_ = {};
            }
            bring(kCourses, 55);
            bring(kCourseTitle, 59);
            set(kCourseTitle, 0, 0, kind_ == kLong ? 0 : 1);
            bring(kMap, 61);
            view(kMap).play(kPulseSlot, anim(63), true);
            blink(kCourses, kCourseArrows);
            course_frames_.restart(at_course_.row, anim(FrameCursor::kPulseAnim));
            return;
        case kThread:
            refresh();
            if (from != kReading) at_ = {};
            target_ = at_.cursor();
            bring(kThreads, 64);
            if (from != kReading) {
                bring(kTitle, 134);
                set(kTitle, 0, 0, 1);
            }
            appear(kArrows);
            blink(kArrows, 4);
            thread_frames_.restart(list_.empty() ? -1 : at_.row, anim(FrameCursor::kPulseAnim));
            return;
        case kReading:
            if (from < 0) {
                appear(kTitle, 134);
                set(kTitle, 0, 0, 1);
                appear(kArrows);
            }
            if (from != kAsk || answer_ == kYes) bring(kPost, 68);
            blink(kArrows, 4);
            return;
        case kAsk:
            answer_ = kYes;
            question_.open(fe_->anims);
            return;
        default: return;
        }
    }
    bool sliding() const override { return slide_.active() || (state_ == kThread && at_.cursor() != target_); }
    void move() override
    {
        kind_frames_.advance();
        course_frames_.advance();
        thread_frames_.advance();
        slide_.advance();
        if (state_ == kThread && steady() && !slide_.active() && at_.cursor() != target_) move_list(at_, target_ > at_.cursor() ? 1 : -1, kPostRows);
    }

    // ---- what the screens show ----
    void fill(const TextBank& bank) override
    {
        const bool still = steady();
        show(kArrows, 4, false);
        if (shown(kKinds)) {
            for (int k = 0; k < 3; ++k) {
                put(kKinds, 3 + k, bank.string(kFirstKind + static_cast<u32>(k)));
                show(kKinds, k, new_posts(k));
                view(kKinds).set_property(view(kKinds).item_by_id(3 + k), kOpacity, k == kShort && !any_short() ? kDimmed : 1.0f);
            }
            show(kKinds, 30, still);
        }
        put(kNameBar, 2, state_ == kKind && still ? bank.string(kFirstKind + static_cast<u32>(kind_)) : std::vector<u16>{});
        if (shown(kCourses)) fill_courses(bank, still);
        if (shown(kThreads)) fill_threads(bank, still);
        if (shown(kPost)) fill_post(bank, still);
    }
    bool new_posts(int kind) const
    {
        if (kind == kBeFree) return MessageBoards::unread(*save_, 0) > 0;
        for (int c = kind == kLong ? 0 : kLongCourses; c < (kind == kLong ? kLongCourses : kCourseCount); ++c)
            if (open_course(c) && MessageBoards::unread(*save_, c + 1) > 0) return true;
        return false;
    }
    void fill_courses(const TextBank& bank, bool still)
    {
        const int n = static_cast<int>(courses_.size());
        for (int r = 0; r <= kCourseRows; ++r) {
            const int i = slide_.entry(at_course_.top, r, kCourseRows);
            const bool there = i >= 0 && i < n;
            const int c = there ? courses_[static_cast<std::size_t>(i)] : 0;
            put(kCourses, kCourseText + r, there ? bank.string(kCourseName + ConnectionText::course_order(c)) : std::vector<u16>{});
            show(kCourses, kCourseMark + r, there && MessageBoards::unread(*save_, c + 1) > 0);
        }
        show(kCourses, kCourseMarks, still);
        show(kCourses, kCourseArrows, still && n > kCourseRows);
        show(kCourses, kCourseUp, at_course_.top > 0);
        show(kCourses, kCourseDown, at_course_.top + kCourseRows < n);
        for (int c = 0; c < kCourseCount; ++c) show(kMap, c, c == course());
        show(kMap, kDots, still);
    }
    void fill_threads(const TextBank& bank, bool still)
    {
        const int b = board();
        for (int r = 0; r <= kPostRows; ++r) {
            const int i = slide_.entry(at_.top, r, kPostRows);
            const bool there = i >= 0 && i < count();
            const MessageBoards::Shown p = there ? list_[static_cast<std::size_t>(i)] : MessageBoards::Shown{};
            const bool reply = there && p.post.depth > 0;
            put(kThreads, 3 * r, there ? ConnectionText::post_subject(bank, b, p.index) : std::vector<u16>{}, p.state == MessageBoards::kNew ? kUnreadPalette : 0);
            put(kThreads, 3 * r + 1, there ? ConnectionText::post_writer(bank, *save_, b, p.index, p.post) : std::vector<u16>{});
            put(kThreads, 3 * r + 2, there ? ConnectionText::day(bank, p.day) : std::vector<u16>{});
            for (i32 k = 0; k < 2; ++k)
                view(kThreads).set_property(view(kThreads).item_by_id(3 * r + k), 2, left_edge_ + (reply ? kIndent : 0.0f));
            show(kThreads, kRootIcon + r, there && !reply);
            show(kThreads, kReplyIcon + r, reply);
            show(kThreads, kBranch + r, reply);
            for (const i32 icon : {kRootIcon, kReplyIcon}) set(kThreads, icon + r, kPicture, p.post.challenge && p.state != MessageBoards::kAnswered ? 1 : 0);
        }
        show(kThreads, kBranch + kPostRows + 1, false);
        for (const i32 g : {kRootIcons, kReplyIcons, kBranches}) show(kThreads, g, still);
        put(kThreads, kCountText, format_text(bank.string(kOfCount), {TextArg::num(list_.empty() ? 0 : at_.cursor() + 1), TextArg::num(count())}));
        set(kThreads, kThreadTitle, 0, kind_ == kBeFree ? kCourseCount : course());
        place_thumb(kThreads, 91, 92, 94, static_cast<float>(at_.top) - (slide_.active() ? slide_.behind() : 0.0f), kPostRows, count());
        if (state_ == kThread && !list_.empty()) arrows(still && count() > kPostRows, at_.top > 0, at_.top + kPostRows < count());
    }
    void fill_post(const TextBank& bank, bool still)
    {
        if (list_.empty()) return;
        const int b = board();
        const MessageBoards::Shown& p = post();
        put(kPost, kSubject, ConnectionText::post_subject(bank, b, p.index), p.state == MessageBoards::kNew ? kUnreadPalette : 0);
        put(kPost, kWriter, ConnectionText::post_writer(bank, *save_, b, p.index, p.post));
        put(kPost, kDay, ConnectionText::day(bank, p.day));
        put(kPost, kPage, format_text(bank.string(kOfCount), {TextArg::num(at_.cursor() + 1), TextArg::num(count())}));
        put(kPost, kWords, ConnectionText::post_words(bank, b, p.index));
        set(kPost, kIcon, kPicture, can_answer() ? 1 : 0);
        show(kPost, kPrevious, same_thread(at_.cursor() - 1));
        show(kPost, kNext, same_thread(at_.cursor() + 1));
        show(kPost, kRivalHint, p.post.driver >= 0);
        show(kPost, kBattleHint, can_answer());
        set(kPost, kPostTitle, 0, kind_ == kBeFree ? kCourseCount : course());
        if (state_ == kReading || state_ == kAsk) arrows(false, false, false);
        if (state_ != kReading) return;
        show(kArrows, 2, still && thread_from(at_.cursor(), -1) >= 0);
        show(kArrows, 3, still && thread_from(at_.cursor(), 1) >= 0);
    }
    void arrows(bool any, bool up, bool down)
    {
        const bool still = steady() && !list_.empty();
        show(kArrows, 4, any);
        show(kArrows, 0, up);
        show(kArrows, 1, down);
        show(kArrows, 2, still && thread_from(at_.cursor(), -1) >= 0);
        show(kArrows, 3, still && thread_from(at_.cursor(), 1) >= 0);
    }

    std::vector<u16> words(const TextBank& bank) const override { return bank.string(kQuestion); }
    std::vector<u16> help(const TextBank& bank) const override
    {
        switch (state_) {
        case kKind: return bank.string(kKindHelp);
        case kCourse: return bank.string(kCourseHelp);
        case kThread: return format_text(bank.string(kUnreadHelp), {TextArg::num(MessageBoards::unread(*save_, board()))});
        default: return bank.string(kBlank);
        }
    }
    u32 hints() const override
    {
        if (state_ == kReading) return can_answer() ? kQuestionHints : HelpBar::kHintCancel;
        return state_ == kAsk ? kQuestionHints : kPlainHints;
    }

    MessageBoards boards_;
    std::optional<CarDatabase> db_;
    std::optional<RaceTables> tables_;
    std::optional<Progress> progress_;
    FrameCursor kind_frames_, course_frames_, thread_frames_;
    RowSlide slide_;
    std::vector<int> courses_;
    std::vector<MessageBoards::Shown> list_;
    ListPlace at_course_, at_;
    int kind_ = kBeFree, target_ = 0;
    float left_edge_ = 0.0f;
};

} // namespace

std::unique_ptr<FrontEndPage> make_boards_page() { return std::make_unique<BoardsPage>(); }

} // namespace txrd2r
