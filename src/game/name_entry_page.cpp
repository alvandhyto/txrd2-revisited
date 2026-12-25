// Page 0: the name entry of Conquest's NEW GAME (docs/specs/frontend.md §9).
//
// Screen 43 is the background, 44 the keyboard (frame group 109, one frame per key) and the name (groups 105 and
// 104: one sprite per letter and its reflection, the picture being the key's index), 45 the "Is this account name
// OK?" window. YES queues the Conquest opening movie and leaves for MOVIE, which comes back to page 12.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "game/front_end.hpp"
#include "game/new_day.hpp"
#include "input/menu_code.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "save/system_data.hpp"

#include <optional>
#include <string>

namespace txrd2r {

namespace {

constexpr u32 kBackground = 19653, kKeyboard = 19654, kQuestion = 19655; // screens 43, 44, 45
constexpr i32 kKeyFrames = 109, kAnswerFrames = 7;
constexpr i32 kLetters = 105, kReflections = 104;  // picture = key index; reflections + 64
constexpr i32 kQuestionBox = 6, kYesBox = 4, kNoBox = 5;
constexpr u32 kQuestionText = 2598, kYes = 711, kNo = 712;
constexpr i32 kPictureProperty = 0, kXProperty = 2, kWidthProperty = 8;
constexpr int kColumns = 13, kEndRow = 5, kMaxLength = 10, kSlide = 15;
constexpr const char* kDefaultName = "K_taro"; // 0x3C7E98

// frontend.md §9: the character of a key, 0 for Bs and End.
char key_char(int row, int col)
{
    if (row <= 1) return static_cast<char>('A' + kColumns * row + col);
    if (row <= 3) return static_cast<char>('a' + kColumns * (row - 2) + col);
    if (row == 4 && col < 10) return static_cast<char>('0' + col);
    if (row == 4 && col == 10) return '-';
    if (row == 4 && col == 11) return '_';
    return 0;
}

// The key a character comes from (the page keeps it per character, +0xF8).
bool key_of(char c, int* row, int* col)
{
    for (int r = 0; r < 5; ++r)
        for (int k = 0; k < kColumns; ++k)
            if (key_char(r, k) == c) {
                *row = r;
                *col = k;
                return true;
            }
    return false;
}

class NameEntryPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        for (const u32 e : {kBackground, kKeyboard, kQuestion}) {
            std::string error;
            auto v = ScreenView::load(ctx.vfs, e, &error);
            if (!v) {
                TXRD2R_LOG_ERROR("name entry screen %u: %s", e, error.c_str());
                return;
            }
            screens_.push_back(std::move(*v));
        }
        keys_.attach(&kb(), kKeyFrames);
        keys_.set_taps(FrameCursor::Taps::AtOnce);
        answers_.attach(&q(), kAnswerFrames);
        for (const std::size_t c : kb().children(kb().item_by_id(kLetters))) letters_.push_back(c);
        for (const std::size_t c : kb().children(kb().item_by_id(kReflections))) reflections_.push_back(c);
        if (!letters_.empty()) letter_width_ = kb().property(letters_[0], kWidthProperty);
        row_width_ = kb().property(kb().item_by_id(kLetters), kWidthProperty); // 0x203390 on the group
        open_keyboard(false);
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 3) return;
        const MenuCode code = reader_.next(ctx.pad);
        if (phase_ == Phase::Closing) close(fe);
        else if (phase_ == Phase::Opening) open();
        else if (asking_) answer(code, ctx, fe);
        else type(code, fe);
        animate();
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (screens_.size() != 3) return;
        screens_[0].draw(ctx.renderer, fe.text);
        kb().draw(ctx.renderer, fe.text);
        if (asking_) q().draw(ctx.renderer, fe.text);
    }

private:
    ScreenView& kb() { return screens_[1]; }
    ScreenView& q() { return screens_[2]; }
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    std::vector<u16> str(u32 id) const
    {
        const TextBank* b = fe_ && fe_->text ? fe_->text->bank() : nullptr;
        return b ? b->string(id) : std::vector<u16>{};
    }

    // frontend.md §4.7: a state closes, the next one opens, and only then the keys work.
    enum class Phase : u8 { Opening, Ready, Closing };
    enum class After : u8 { Keyboard, Question, Movie }; // what comes when the state has closed
    static constexpr std::size_t kOpenSlot = 0, kCloseSlot = 1, kLoopSlot = 2;

    // 0x323150, state 0: 43 plays 576; 44 plays 577 (578 coming back from the question), and 580 all the time. 579 waits for the
    // closing.
    void open_keyboard(bool from_question)
    {
        asking_ = false;
        phase_ = Phase::Opening;
        if (!from_question) screens_[0].play(kOpenSlot, anim(576), false);
        kb().play(kOpenSlot, anim(from_question ? 578 : 577), false);
        kb().play(kCloseSlot, anim(579), false);
        kb().play(kLoopSlot, anim(580), true);
        keys_.restart(row_ * kColumns + col_, anim(FrameCursor::kPulseAnim));
    }

    // 0x323150, state 1: 45 plays 581, and 582 when it closes; the answer starts at YES. Its texts come once it is open (0x323340).
    void open_question()
    {
        asking_ = true;
        phase_ = Phase::Opening;
        answer_ = 0;
        q().play(kOpenSlot, anim(581), false);
        q().play(kCloseSlot, anim(582), false);
        show_texts(false);
        answers_.restart(answer_, anim(FrameCursor::kPulseAnim));
    }

    void show_texts(bool on)
    {
        q().set_text(q().item_by_id(kQuestionBox), on ? str(kQuestionText) : std::vector<u16>{});
        q().set_text(q().item_by_id(kYesBox), on ? str(kYes) : std::vector<u16>{});
        q().set_text(q().item_by_id(kNoBox), on ? str(kNo) : std::vector<u16>{});
    }

    // 0x322FF0
    void open()
    {
        const bool background = !asking_ && screens_[0].advance(kOpenSlot);
        const bool screen = (asking_ ? q() : kb()).advance(kOpenSlot);
        if (background || screen) return;
        phase_ = Phase::Ready;
        if (asking_) show_texts(true);
    }

    void leave_for(After next)
    {
        phase_ = Phase::Closing;
        after_ = next;
        (asking_ ? answers_ : keys_).deactivate();
        if (asking_) show_texts(false);
    }

    // 0x322EB0: the keyboard is gone before the question comes, and the other way round.
    void close(FrontEnd& fe)
    {
        if ((asking_ ? q() : kb()).advance(kCloseSlot)) return;
        switch (after_) {
        case After::Keyboard: open_keyboard(true); break;
        case After::Question: open_question(); break;
        case After::Movie: fe.request_page(kMoviePage, false); break;
        }
    }

    // 0x323F70 and 0x323760 / 0x323650 in state 0.
    void type(MenuCode code, FrontEnd& fe)
    {
        switch (code) {
        case MenuCode::Left:
        case MenuCode::Right:
            // PLACEHOLDER [I]: the grid navigator's rules (0x23D9F0) aren't traced; left/right wrap in the row, End
            // takes no sideways moves.
            if (row_ == kEndRow) {
                play_menu_sound(kMenuSoundRefused);
                break;
            }
            col_ = (col_ + (code == MenuCode::Right ? 1 : kColumns - 1)) % kColumns;
            play_menu_sound(kMenuSoundCursor);
            break;
        case MenuCode::Up:
        case MenuCode::Down: {
            const int to = row_ + (code == MenuCode::Down ? 1 : -1);
            if (to < 0 || to > kEndRow) {
                play_menu_sound(kMenuSoundRefused);
                break;
            }
            row_ = to;
            play_menu_sound(kMenuSoundCursor);
            break;
        }
        case MenuCode::Start: row_ = kEndRow; break; // +0xD8 = 5
        case MenuCode::Confirm: press(); break;
        case MenuCode::Back:
            play_menu_sound(kMenuSoundBack);
            if (!name_.empty()) name_.pop_back();
            else fe.request_page(kMainMenuPage, false); // empty name: back to the main menu
            break;
        default: break;
        }
        if (phase_ == Phase::Ready) keys_.set(row_ == kEndRow ? kEndRow * kColumns : row_ * kColumns + col_, anim(FrameCursor::kPulseAnim));
    }

    void press()
    {
        play_menu_sound(kMenuSoundConfirm);
        if (row_ == kEndRow) {
            if (name_.empty()) name_ = kDefaultName;
            leave_for(After::Question);
            return;
        }
        if (row_ == 4 && col_ == 12) { // Bs
            if (!name_.empty()) name_.pop_back();
            return;
        }
        if (static_cast<int>(name_.size()) < kMaxLength) name_ += key_char(row_, col_);
    }

    // State 1: the answer, YES (0) or NO (1).
    void answer(MenuCode code, GameContext& ctx, FrontEnd& fe)
    {
        if (code == MenuCode::Up || code == MenuCode::Down || code == MenuCode::Left || code == MenuCode::Right) {
            answer_ ^= 1;
            play_menu_sound(kMenuSoundCursor);
        } else if (code == MenuCode::Back) {
            answer_ = 1; // 0x323650: back moves to NO
        } else if (code == MenuCode::Confirm) {
            if (answer_ == 1) {
                play_menu_sound(kMenuSoundBack);
                leave_for(After::Keyboard);
                return;
            }
            play_menu_sound(kMenuSoundConfirm);
            // 0x323760: the new game starts with this name, the Conquest opening plays, then page 12.
            // 0x23B390 (NEW GAME PLUS: 0x23B190 first, not traced): the flag and the name; see SaveState.
            if (ctx.system_data) {
                SaveState& save = ctx.system_data->state();
                ctx.system_data->forget_save();
                save.start_conquest(name_);
                std::string error;
                const auto db = CarDatabase::load(ctx.vfs, &error);
                u32 seed = static_cast<u32>(ctx.frame);
                if (!db || !open_conquest(save, ctx.vfs, *db, seed, &error)) TXRD2R_LOG_ERROR("first cars: %s", error.c_str());
            }
            fe.player_name = name_;
            fe.movie_after_page = 2; // MV0/02_CNQOP.PSS
            fe.return_page = 12;
            leave_for(After::Movie);
            return;
        }
        answers_.set(answer_, anim(FrameCursor::kPulseAnim));
    }

    // 0x322B20 / 0x322340: the letters, centred, sliding over 15 frames when the length changes.
    void animate()
    {
        const int len = static_cast<int>(name_.size());
        if (len != shown_len_) {
            from_len_ = shown_len_;
            shown_len_ = len;
            slide_ = kSlide;
        }
        if (slide_ > 0) --slide_;
        // 0x322340: centred in the group's width W: x = W/2 + (i - (len - 1)/2)·w, eased from the old length,
        // minus W/20.
        const float w = letter_width_, half = row_width_ / 2;
        for (std::size_t i = 0; i < letters_.size(); ++i) {
            const bool on = static_cast<int>(i) < len;
            kb().set_visible(letters_[i], on);
            if (i < reflections_.size()) kb().set_visible(reflections_[i], on);
            if (!on) continue;
            int r = 0, c = 0;
            key_of(name_[i], &r, &c);
            const float pic = static_cast<float>(r * kColumns + c);
            const float fi = static_cast<float>(i);
            const float now = half - 0.5f * static_cast<float>(len - 1) * w + fi * w;
            const float before = half - 0.5f * static_cast<float>(from_len_ - 1) * w + fi * w;
            const float x = (before * static_cast<float>(slide_) + now * static_cast<float>(kSlide - slide_)) /
                                static_cast<float>(kSlide) - row_width_ / 20.0f;
            kb().set_property(letters_[i], kPictureProperty, pic);
            kb().set_property(letters_[i], kXProperty, x);
            if (i < reflections_.size()) {
                kb().set_property(reflections_[i], kPictureProperty, pic + 64.0f);
                kb().set_property(reflections_[i], kXProperty, x);
            }
        }
        kb().advance(kLoopSlot);
        if (!asking_) keys_.advance();
        else answers_.advance();
    }

    FrontEnd* fe_ = nullptr;
    std::vector<ScreenView> screens_;
    FrameCursor keys_, answers_;
    std::vector<std::size_t> letters_, reflections_;
    float letter_width_ = 40.0f, row_width_ = 400.0f;
    MenuCodeReader reader_;
    std::string name_;
    int row_ = 0, col_ = 0, answer_ = 0;
    int shown_len_ = 0, from_len_ = 0, slide_ = 0;
    bool asking_ = false;
    Phase phase_ = Phase::Opening;
    After after_ = After::Keyboard;
};

} // namespace

std::unique_ptr<FrontEndPage> make_name_entry_page() { return std::make_unique<NameEntryPage>(); }

} // namespace txrd2r
