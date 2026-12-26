// MAIL (front-end page 19): the two boxes of letters (docs/specs/connection_net.md §6.4).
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

enum ScreenIndex : std::size_t { kBack, kList, kMenu, kArrows, kSheet, kTextArrows, kTitle };

// The original's numbers. The answers YES go to the next one.
enum State : int {
    kBoxes = 0,
    kLetters = 1,
    kReading = 2,
    kAskAccept = 3,
    kAccepted = 4,
    kDeleteMenu = 5,
    kAskOne = 6,
    kOneGone = 7,
    kPick = 8,
    kReadingPick = 9,
    kNonePicked = 10,
    kAskPicked = 11,
    kPickedGone = 12,
    kNonePickedReading = 13,
    kAskPickedReading = 14,
    kPickedGoneReading = 15,
    kAskAll = 16,
    kAllGone = 17,
    kAskThis = 18,
    kThisGone = 19,
};

constexpr int kRows = 6, kTextRows = 7, kMenuItems = 3;
constexpr int kLetterSound = 6; // over a letter that is new
constexpr u32 kFirstBox = 3775, kUnreadHelp = 3774, kFirstMenu = 3777, kFirstMenuHelp = 3780, kPickHelp = 3783, kOfCount = 3764;

// The list
constexpr i32 kIcon = 0, kSubject = 7, kPicked = 67, kBoxText = 100, kFirstBoxTab = 108, kCount = 119, kIcons = 131, kPickedMarks = 134, kDelete = 136,
              kTabs = 139;
// A letter
constexpr i32 kLetterCount = 12, kPrevious = 22, kNext = 23, kWords = 25, kLetterIcon = 26, kBattleHint = 27, kLetterDelete = 28, kLetterPicked = 29;
constexpr i32 kMenuFrames = 29, kTextArrowGroup = 2, kArrowGroup = 4;

bool over_letter(int s)
{
    switch (s) {
    case kReading:
    case kAskAccept:
    case kAccepted:
    case kReadingPick:
    case kNonePickedReading:
    case kAskPickedReading:
    case kPickedGoneReading:
    case kAskThis:
    case kThisGone: return true;
    default: return false;
    }
}
bool asks(int s) { return s == kAskAccept || s == kAskOne || s == kAskPicked || s == kAskPickedReading || s == kAskAll || s == kAskThis; }
bool tells(int s)
{
    return s == kAccepted || s == kOneGone || s == kNonePicked || s == kPickedGone || s == kNonePickedReading || s == kPickedGoneReading || s == kAllGone ||
           s == kThisGone;
}

class MailPage final : public NetPage {
public:
    MailPage() : NetPage({19399, 19400, 19382, 19401, 19383, 19379}) {}

private:
    bool begin(GameContext& ctx, std::string* error) override
    {
        db_ = CarDatabase::load(ctx.vfs, error);
        tables_ = db_ ? RaceTables::load(ctx.vfs, error) : std::nullopt;
        progress_ = tables_ ? Progress::load(ctx.vfs, error) : std::nullopt;
        words_ = progress_ ? ConnectionText::load(ctx.vfs, error) : std::nullopt;
        if (!words_) return false;
        frames_.attach(&view(kList), 133);
        menu_frames_.attach(&view(kMenu), kMenuFrames);
        frames_.deactivate();
        menu_frames_.deactivate();
        view(kList).play(kDeleteSlot, anim(181), true);
        view(kSheet).play(kDeleteSlot, anim(kLetterDeletePulse), true, view(kSheet).item_by_id(kLetterDelete));
        refresh();
        return true;
    }
    static constexpr std::size_t kDeleteSlot = 3;
    static constexpr u32 kLetterDeletePulse = 181;

    // ---- the box ----
    void refresh()
    {
        letters_ = Mailbox::letters(*save_, box_);
        picked_.assign(letters_.size(), false);
    }
    int count() const { return static_cast<int>(letters_.size()); }
    int cursor() const { return at_.cursor(); }
    const Mailbox::Letter& letter() const { return letters_[static_cast<std::size_t>(cursor())]; }
    const Mailbox::Info& info(const Mailbox::Letter& l) const { return progress_->letters()[static_cast<std::size_t>(l.id)]; }
    bool can_accept() const { return !letters_.empty() && letter().challenge() && letter().state != Mailbox::kAccepted; }
    bool any_picked() const { return std::find(picked_.begin(), picked_.end(), true) != picked_.end(); }
    void mark()
    {
        Mailbox::mark_read(*save_, box_, cursor());
        letters_ = Mailbox::letters(*save_, box_);
    }
    template <typename Which> void remove(Which&& which)
    {
        for (int i = count() - 1; i >= 0; --i)
            if (which(i)) Mailbox::remove(*save_, box_, i);
        refresh();
        // 0x289DC0: the window stays full
        const int to = std::clamp(cursor(), 0, std::max(count() - 1, 0));
        at_.top = std::clamp(at_.top, 0, std::max(count() - kRows, 0));
        at_.row = std::clamp(to - at_.top, 0, kRows - 1);
    }

    // ---- the pad ----
    void handle(MenuCode code) override
    {
        const int down = code == MenuCode::Up ? -1 : code == MenuCode::Down ? 1 : 0;
        const int page = code == MenuCode::L2 ? -1 : code == MenuCode::R2 ? 1 : 0;
        if (code == MenuCode::Confirm) return confirm();
        if (code == MenuCode::Back) return back();
        if (asks(state_)) {
            if (down == 0) return;
            play_menu_sound(kMenuSoundCursor);
            answer_ = 1 - answer_;
            return;
        }
        if (code == MenuCode::R1 && box_ == Mailbox::kNormal) return erase();
        switch (state_) {
        case kBoxes: {
            const int to = code == MenuCode::Left ? 0 : code == MenuCode::Right ? 1 : -1;
            if (to < 0) return;
            play_menu_sound(to != box_ ? kMenuSoundCursor : kMenuSoundRefused);
            if (to == box_) return;
            box_ = to;
            at_ = {};
            refresh();
            pulse_tab();
            return;
        }
        case kLetters:
        case kPick:
            if (down != 0) step(down);
            if (page != 0) turn(page);
            if (code == MenuCode::L1 && state_ == kPick) pick();
            return;
        case kReading:
        case kReadingPick:
            if (down != 0) scroll(down);
            if (page != 0) leaf(page);
            if (code == MenuCode::L1 && state_ == kReadingPick) pick();
            return;
        case kDeleteMenu:
            if (down == 0) return;
            play_menu_sound(item_ + down >= 0 && item_ + down < kMenuItems ? kMenuSoundCursor : kMenuSoundRefused);
            item_ = std::clamp(item_ + down, 0, kMenuItems - 1);
            menu_frames_.set(item_, anim(FrameCursor::kPulseAnim));
            return;
        default: return;
        }
    }
    void confirm()
    {
        switch (state_) {
        case kBoxes:
            if (letters_.empty()) return play_menu_sound(kMenuSoundRefused);
            return go_with(kMenuSoundConfirm, kLetters);
        case kLetters: return go_with(letter().state == Mailbox::kNew ? kLetterSound : kMenuSoundConfirm, kReading);
        case kPick: return go_with(letter().state == Mailbox::kNew ? kLetterSound : kMenuSoundConfirm, kReadingPick);
        case kReading:
            if (can_accept()) go_with(kMenuSoundConfirm, kAskAccept);
            return;
        case kReadingPick: return;
        case kDeleteMenu: return go_with(kMenuSoundConfirm, item_ == 0 ? kAskOne : item_ == 1 ? kPick : kAskAll);
        default: break;
        }
        play_menu_sound(kMenuSoundConfirm);
        if (asks(state_)) return go(answer_ == kYes ? state_ + 1 : asked_from());
        go(after_message());
    }
    void back()
    {
        play_menu_sound(kMenuSoundBack);
        if (asks(state_)) {
            if (answer_ == kYes) answer_ = kNo;
            else go(asked_from());
            return;
        }
        switch (state_) {
        case kBoxes: return leave(kConnectionPage);
        case kLetters: return go(kBoxes);
        case kReading: return go(kLetters);
        case kDeleteMenu: return go(kLetters);
        case kPick: return go(kDeleteMenu);
        case kReadingPick: return go(kPick);
        default: return go(after_message());
        }
    }
    void go_with(int sound, int state)
    {
        play_menu_sound(sound);
        go(state);
    }
    int asked_from() const
    {
        switch (state_) {
        case kAskPicked: return kPick;
        case kAskPickedReading: return kReadingPick;
        case kAskAccept:
        case kAskThis: return kReading;
        default: return kDeleteMenu;
        }
    }
    // What is left of the box says where a message about letters that are gone leads.
    int after_message() const
    {
        switch (state_) {
        case kAccepted: return kReading;
        case kNonePicked: return kPick;
        case kNonePickedReading: return kReadingPick;
        case kPickedGone:
        case kPickedGoneReading: return std::find(picked_.begin(), picked_.end(), false) != picked_.end() ? kLetters : kBoxes;
        case kAllGone: return kBoxes;
        default: return count() > 1 ? kLetters : kBoxes;
        }
    }
    void erase() // R1
    {
        switch (state_) {
        case kLetters:
            item_ = 0;
            return go_with(kMenuSoundConfirm, kDeleteMenu);
        case kReading: return go_with(kMenuSoundConfirm, kAskThis);
        case kPick: return go_with(kMenuSoundConfirm, any_picked() ? kAskPicked : kNonePicked);
        case kReadingPick: return go_with(kMenuSoundConfirm, any_picked() ? kAskPickedReading : kNonePickedReading);
        default: return;
        }
    }
    void pick()
    {
        play_menu_sound(kMenuSoundConfirm);
        picked_[static_cast<std::size_t>(cursor())] = !picked_[static_cast<std::size_t>(cursor())];
    }
    void step(int by)
    {
        if (cursor() + by < 0 || cursor() + by >= count()) return play_menu_sound(kMenuSoundRefused);
        play_menu_sound(kMenuSoundCursor);
        if (at_.step(by, kRows)) {
            slide_.start(view(kList), anim(by > 0 ? 179 : 180), by);
            blink(kArrows, kArrowGroup);
        }
        frames_.set(at_.row, anim(FrameCursor::kPulseAnim));
    }
    void turn(int by)
    {
        const int before = cursor();
        at_.page(by, kRows, count());
        play_menu_sound(cursor() != before ? kMenuSoundCursor : kMenuSoundRefused);
        frames_.set(at_.row, anim(FrameCursor::kPulseAnim));
        blink(kArrows, kArrowGroup);
    }
    void leaf(int by)
    {
        const int to = cursor() + by;
        if (to < 0 || to >= count()) return play_menu_sound(kMenuSoundRefused);
        play_menu_sound(letters_[static_cast<std::size_t>(to)].state == Mailbox::kNew ? kLetterSound : kMenuSoundCursor);
        mark();
        at_.place(to, kRows, count());
        line_ = 0;
        blink(kTextArrows, kTextArrowGroup);
    }
    void scroll(int by)
    {
        if (lines_ <= kTextRows) return;
        const int to = std::clamp(line_ + by, 0, lines_ - kTextRows);
        play_menu_sound(to != line_ ? kMenuSoundCursor : kMenuSoundRefused);
        if (to != line_) blink(kTextArrows, kTextArrowGroup);
        line_ = to;
    }

    // ---- states ----
    void pulse_tab()
    {
        for (i32 b = 0; b < Mailbox::kBoxes; ++b) set(kList, kFirstBoxTab + b, kOpacity, 1);
        if (state_ == kBoxes) view(kList).play(kPulseSlot, anim(FrameCursor::kPulseAnim), true, view(kList).item_by_id(kFirstBoxTab + box_));
        else view(kList).stop(kPulseSlot);
    }
    void close(int to) override
    {
        slide_.stop();
        frames_.deactivate();
        menu_frames_.deactivate();
        if (to < 0) {
            take(kList, 178);
            take(kTitle, 135);
            return;
        }
        if (state_ == kDeleteMenu) take(kMenu, 183);
        if (over_letter(to) != over_letter(state_)) over_letter(state_) ? take(kSheet, 185) : take(kList, 178);
    }
    void left(int to) override
    {
        const auto picked = [&](int i) { return static_cast<bool>(picked_[static_cast<std::size_t>(i)]); };
        switch (state_) {
        case kReading:
            if (to == kLetters) mark();
            return;
        case kReadingPick:
            if (to == kPick) mark();
            return;
        case kDeleteMenu:
            if (to == kLetters) picked_.assign(letters_.size(), false);
            return;
        case kAccepted:
            Mailbox::accept(*save_, box_, cursor());
            progress_->accepted(*save_, *db_, *tables_);
            letters_ = Mailbox::letters(*save_, box_);
            picked_.assign(letters_.size(), false);
            return;
        case kOneGone:
        case kThisGone: return remove([at = cursor()](int i) { return i == at; });
        case kPickedGone:
        case kPickedGoneReading: return remove(picked);
        case kAllGone: return remove([](int) { return true; });
        default: return;
        }
    }
    void open(int from) override
    {
        const bool sheet = over_letter(state_);
        if (sheet && !shown(kSheet)) {
            bring(kSheet, 184);
            line_ = 0;
        }
        if (!sheet && !shown(kList)) bring(kList, 177);
        if (!shown(kTitle)) {
            bring(kTitle, 134);
            set(kTitle, 0, 0, 2);
        }
        appear(kArrows);
        appear(kTextArrows);
        blink(kArrows, kArrowGroup);
        blink(kTextArrows, kTextArrowGroup);
        if (asks(state_)) {
            if (state_ != kAskPickedReading) answer_ = state_ == kAskAccept ? kYes : kNo;
            question_.open(fe_->anims);
            return;
        }
        if (tells(state_)) return message_.open(fe_->anims);
        switch (state_) {
        case kBoxes:
            if (from == kLetters) at_ = {};
            pulse_tab();
            return;
        case kLetters:
        case kPick:
            pulse_tab();
            frames_.restart(at_.row, anim(FrameCursor::kPulseAnim));
            return;
        case kDeleteMenu:
            bring(kMenu, 182);
            menu_frames_.restart(item_, anim(FrameCursor::kPulseAnim));
            return;
        default: return;
        }
    }
    bool sliding() const override { return slide_.active(); }
    void move() override
    {
        frames_.advance();
        menu_frames_.advance();
        slide_.advance();
        view(kList).advance(kDeleteSlot);
        view(kSheet).advance(kDeleteSlot);
        if (TapTargets* const taps = tap_targets(); taps && steady() && state_ == kBoxes) { // for a touch screen (docs/dev/TOUCH.md)
            std::vector<TapPlace> places;
            for (i32 b = 0; b < Mailbox::kBoxes; ++b) places.push_back(view(kList).place_of(view(kList).item_by_id(kFirstBoxTab + b)));
            taps->offer(&box_, box_, std::move(places), false, false);
        }
    }

    // ---- what the screens show ----
    void fill(const TextBank& bank) override
    {
        show(kTitle, 0, box_ == Mailbox::kImportant);
        show(kArrows, kArrowGroup, false);
        show(kTextArrows, kTextArrowGroup, false);
        show(kArrows, 2, false);
        show(kArrows, 3, false);
        if (shown(kList)) fill_list(bank);
        if (shown(kSheet) && !letters_.empty()) fill_sheet(bank);
        if (shown(kMenu))
            for (int i = 0; i < kMenuItems; ++i) put(kMenu, i, bank.string(kFirstMenu + static_cast<u32>(i)));
    }
    void fill_list(const TextBank& bank)
    {
        const bool still = steady(), choosing = state_ == kLetters || state_ == kPick;
        for (int r = 0; r <= kRows; ++r) {
            const int i = slide_.entry(at_.top, r, kRows);
            const bool there = i >= 0 && i < count();
            const Mailbox::Letter l = there ? letters_[static_cast<std::size_t>(i)] : Mailbox::Letter{};
            put(kList, kSubject + 3 * r, there ? ConnectionText::letter_subject(bank, l.id) : std::vector<u16>{}, l.state == Mailbox::kNew ? kUnreadPalette : 0);
            put(kList, kSubject + 3 * r + 1, there ? ConnectionText::letter_sender(bank, l.id, info(l)) : std::vector<u16>{});
            put(kList, kSubject + 3 * r + 2, there ? ConnectionText::day(bank, l.day) : std::vector<u16>{});
            show(kList, kIcon + r, there);
            set(kList, kIcon + r, kPicture, l.challenge() && l.state != Mailbox::kAccepted ? 1 : 0);
            show(kList, kPicked + r, there && picked_[static_cast<std::size_t>(i)]);
        }
        for (i32 b = 0; b < Mailbox::kBoxes; ++b) {
            put(kList, kBoxText + b, bank.string(kFirstBox + static_cast<u32>(b)));
            show(kList, kFirstBoxTab + b, b == box_);
        }
        put(kList, kCount, format_text(bank.string(kOfCount), {TextArg::num(count()), TextArg::num(Mailbox::kMost)}));
        show(kList, kPickedMarks, state_ == kPick || state_ == kNonePicked || state_ == kAskPicked || state_ == kPickedGone);
        show(kList, kDelete, box_ == Mailbox::kNormal);
        show(kList, kTabs, still);
        show(kList, kIcons, true);
        place_thumb(kList, 95, 96, 98, static_cast<float>(at_.top) - (slide_.active() ? slide_.behind() : 0.0f), kRows, count());
        const bool up = at_.top > 0, down = at_.top + kRows < count();
        show(kArrows, kArrowGroup, still && count() > kRows);
        show(kArrows, 0, up);
        show(kArrows, 1, down);
        show(kArrows, 2, still && choosing && down);
        show(kArrows, 3, still && choosing && up);
    }
    void fill_sheet(const TextBank& bank)
    {
        const bool reading = state_ == kReading || state_ == kReadingPick;
        const Mailbox::Letter& l = letter();
        const std::vector<u16> text = words_->letter_words(bank, *save_, l, info(l));
        lines_ = ConnectionText::lines(text);
        put(kSheet, 0, ConnectionText::letter_subject(bank, l.id), l.state == Mailbox::kNew ? kUnreadPalette : 0);
        put(kSheet, 1, ConnectionText::letter_sender(bank, l.id, info(l)));
        put(kSheet, 2, ConnectionText::day(bank, l.day));
        put(kSheet, kLetterCount, format_text(bank.string(kOfCount), {TextArg::num(count()), TextArg::num(Mailbox::kMost)}));
        put(kSheet, kWords, ConnectionText::from_line(text, line_, kTextRows));
        set(kSheet, kLetterIcon, kPicture, can_accept() ? 1 : 0);
        show(kSheet, kBattleHint, can_accept());
        show(kSheet, kLetterDelete, box_ == Mailbox::kNormal);
        show(kSheet, kLetterPicked, picked_[static_cast<std::size_t>(cursor())]);
        show(kSheet, kPrevious, cursor() > 0);
        show(kSheet, kNext, cursor() + 1 < count());
        show(kTextArrows, kTextArrowGroup, steady() && reading && lines_ > kTextRows);
        show(kTextArrows, 0, line_ > 0);
        show(kTextArrows, 1, line_ + kTextRows < lines_);
    }

    std::vector<u16> words(const TextBank& bank) const override
    {
        switch (state_) {
        case kAskAccept: return bank.string(3792);
        case kAccepted: return bank.string(3793);
        case kAskOne: return format_text(bank.string(3787), {TextArg::str(ConnectionText::letter_subject(bank, letter().id))});
        case kOneGone:
        case kThisGone: return bank.string(3788);
        case kNonePicked:
        case kNonePickedReading: return bank.string(3791);
        case kAskPicked:
        case kAskPickedReading: return bank.string(3785);
        case kPickedGone:
        case kPickedGoneReading: return bank.string(3789);
        case kAskAll: return bank.string(3786);
        case kAllGone: return bank.string(3790);
        case kAskThis: return bank.string(3784);
        default: return {};
        }
    }
    std::vector<u16> help(const TextBank& bank) const override
    {
        switch (state_) {
        case kBoxes:
        case kLetters: return format_text(bank.string(kUnreadHelp), {TextArg::num(Mailbox::unread(*save_, box_))});
        case kDeleteMenu: return bank.string(kFirstMenuHelp + static_cast<u32>(item_));
        case kPick:
        case kReadingPick: return bank.string(kPickHelp);
        default: return bank.string(kBlank);
        }
    }
    u32 hints() const override
    {
        if (state_ == kBoxes || state_ == kLetters) return kPlainHints;
        if (state_ == kReading || state_ == kReadingPick) return state_ == kReading && can_accept() ? kQuestionHints : HelpBar::kHintCancel;
        return kQuestionHints;
    }

    std::optional<CarDatabase> db_;
    std::optional<RaceTables> tables_;
    std::optional<Progress> progress_;
    std::optional<ConnectionText> words_;
    FrameCursor frames_, menu_frames_;
    RowSlide slide_;
    std::vector<Mailbox::Letter> letters_;
    std::vector<bool> picked_;
    ListPlace at_;
    int box_ = Mailbox::kImportant, item_ = 0, line_ = 0, lines_ = 0;
};

} // namespace

std::unique_ptr<FrontEndPage> make_mail_page() { return std::make_unique<MailPage>(); }

} // namespace txrd2r
