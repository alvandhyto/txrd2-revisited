// Page 1: the memory card page, for GAME OPTION's LOAD / SAVE SYSTEM DATA (docs/specs/frontend.md §8).
//
// The page shows the save job's status (SystemDataJob) in window 401 over the background 385: a question with YES and
// NO, a message with OK, or progress with the turning mark, then goes back to the page it came from.
//
// Made with no page before it (HOMEMENU's first visit, at boot) it runs the autoload instead (frontend.md §8.5) and
// then hands over to MOVIE for the boot movies.
#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "formats/text.hpp"
#include "game/front_end.hpp"
#include "game/system_config.hpp"
#include "input/menu_code.hpp"
#include "menu/frame_cursor.hpp"
#include "menu/screen_view.hpp"
#include "menu/text_draw.hpp"
#include "render/renderer2d.hpp"
#include "save/system_data_job.hpp"

#include <optional>

namespace txrd2r {

namespace {

constexpr u32 kBackgroundEntry = 19509, kWindowEntry = 19525; // screens 385 and 401
constexpr u32 kBackgroundIn = 471, kBackgroundLoop = 472;
constexpr u32 kWindowIn = 528, kWindowOut = 529, kWindowLoopA = 530, kWindowLoopB = 531, kWindowText = 532;
// Our animation slots (the original's slot numbers in the comments).
constexpr std::size_t kSlotBgIn = 1, kSlotBgLoop = 3;                 // 385: 0, 1
constexpr std::size_t kSlotIn = 1, kSlotOut = 2, kSlotA = 3, kSlotB = 4, kSlotText = 5; // 401: 0, 1, 2, 3, 4
constexpr i32 kAnswerList = 66, kFrameYes = 24, kFrameNo = 25, kFrameOk = 26, kBusyMark = 60, kMessageBox = 64;
constexpr i32 kYesBox = 0, kNoBox = 1, kOkBox = 2;
constexpr i32 kTitle = 61, kTitlePicture = 20; // + the job's +0xE4: 0 LOAD, 1 SAVE SYSTEM DATA
constexpr i32 kPictureProperty = 0;          // anim.md §3
constexpr u32 kYes = 711, kNo = 712, kOk = 792;
constexpr int kCardSlot = 1; // card 0, shown as slot 1

SystemDataJob::Buttons buttons_of(MenuCode c)
{
    SystemDataJob::Buttons b;
    b.previous = c == MenuCode::Up || c == MenuCode::Left;
    b.next = c == MenuCode::Down || c == MenuCode::Right;
    b.confirm = c == MenuCode::Confirm;
    b.back = c == MenuCode::Back;
    return b;
}

class SystemDataPage final : public FrontEndPage {
public:
    void enter(GameContext& ctx, FrontEnd& fe) override
    {
        fe_ = &fe;
        // 0x36A5A0: with no page before it the page sends job 0, the autoload, titled LOAD SYSTEM DATA.
        at_boot_ = fe.previous_page < 0;
        back_ = at_boot_ ? kMainMenuPage : fe.previous_page;
        const int job = at_boot_ ? 0 : fe.system_data_job;
        fe.system_data_job = 0;
        std::string error;
        auto bg = ScreenView::load(ctx.vfs, kBackgroundEntry, &error);
        auto win = bg ? ScreenView::load(ctx.vfs, kWindowEntry, &error) : std::nullopt;
        if (!bg || !win || !ctx.system_data || !fe.config || job < 0 || job > 2) {
            TXRD2R_LOG_ERROR("memory card page: %s", !bg || !win ? error.c_str() : "no card or no job");
            leaving_ = true;
            return;
        }
        bg_.emplace(std::move(*bg));
        win_.emplace(std::move(*win));
        job_kind_ = static_cast<SystemDataJob::Job>(job);
        job_.emplace(*ctx.system_data, *fe.config, job_kind_, at_boot_);
        name_ = str(SystemDataJob::kSystemDataName);
        word_ = str(SystemDataJob::kSystemDataWord);

        // 0x36B4F0. Coming from page 22 the background is already in place there, so its entrance isn't replayed
        // (0x36B3E0 doesn't advance it). [I] ours runs it to its end at once.
        from_option_ = back_ == kOptionPage;
        bg_->play(kSlotBgIn, anim(kBackgroundIn), false);
        if (from_option_)
            while (bg_->advance(kSlotBgIn)) {
            }
        bg_->play(kSlotBgLoop, anim(kBackgroundLoop), true);
        win_->play(kSlotIn, anim(kWindowIn), false);
        win_->play(kSlotOut, anim(kWindowOut), false); // the close, held at its first frame
        list_.attach(&*win_, kAnswerList);
        list_.deactivate();
        opening_ = true;
        frame();
    }

    void tick(GameContext& ctx, FrontEnd& fe) override
    {
        if (leaving_) {
            if (!requested_) {
                requested_ = true;
                if (at_boot_) {
                    // 0x36BA80: from nowhere the page doesn't go back. It queues the boot movies (boot.md §4), sets the
                    // page to come back to (+0x6C) to the main menu and asks for page 53, which starts MOVIE.
                    fe.return_page = kMainMenuPage;
                    fe.request_page(kMoviePage, false);
                } else {
                    fe.request_page(back_, false);
                }
            }
            return;
        }
        if (closing_) {
            // 0x36B2C0: the answer list goes, the window plays its close.
            if (!win_->advance(kSlotOut)) leaving_ = true;
            frame_common();
            return;
        }
        if (opening_) {
            bool busy = win_->advance(kSlotIn);
            if (!from_option_) busy |= bg_->advance(kSlotBgIn);
            opening_ = busy;
        }
        const MenuCode code = reader_.next(ctx.pad);
        // 0x36BA80: the job runs every frame; the buttons reach it once the page is open.
        job_->step(opening_ ? SystemDataJob::Buttons{} : buttons_of(code));
        frame();
        // frontend.md §8.5 (0x36C3C8): NO to one of the autoload's questions ends the job with 3; the page sends job 0
        // again, with the confirm sound.
        if (job_->shown() == SystemDataJob::kCancelled) {
            job_.emplace(*ctx.system_data, *fe.config, job_kind_, at_boot_);
            play_menu_sound(kMenuSoundConfirm);
            frame();
            return;
        }
        // frontend.md §8.2: once the shown status is "finished", the page asks for the one it came from, with the
        // confirm sound (0x36C3A0); at boot it goes on to the movies, silently.
        if (job_->finished()) {
            static const char* const kJobNames[] = {"autoload", "load", "save"};
            TXRD2R_LOG_INFO("memory card: %s %s", kJobNames[static_cast<int>(job_->job())],
                            job_->succeeded() ? "done" : "ended");
            if (!at_boot_) play_menu_sound(kMenuSoundConfirm);
            closing_ = true;
            list_.deactivate();
        }
    }

    void draw(GameContext& ctx, FrontEnd& fe) override
    {
        if (!bg_ || !win_) return;
        bg_->draw(ctx.renderer, fe.text);
        win_->draw(ctx.renderer, fe.text);
    }

private:
    const Anim* anim(u32 n) const { return fe_ ? fe_->anim(n) : nullptr; }
    std::vector<u16> str(u32 id) const
    {
        const TextBank* b = fe_ && fe_->text ? fe_->text->bank() : nullptr;
        return b ? b->string(id) : std::vector<u16>{};
    }
    std::size_t item(i32 id) const { return win_->item_by_id(id); }

    void frame_common() { bg_->advance(kSlotBgLoop); }

    // 0x36A8D0: what the window shows for the shown status.
    void frame()
    {
        frame_common();
        const u8 shown = job_->shown();
        const auto kind = SystemDataJob::kind_of(shown);
        if (shown != last_shown_) {
            last_shown_ = shown;
            win_->play(kSlotA, anim(kWindowLoopA), true);
            win_->play(kSlotB, anim(kWindowLoopB), true);
            win_->play(kSlotText, anim(kWindowText), false);
            list_.deactivate();
            // 0x36AC04: the window's title picture follows the job (0x1EC4C0 on item 61).
            const bool save = job_->job() == SystemDataJob::Job::Save;
            win_->set_property(item(kTitle), kPictureProperty, static_cast<float>(kTitlePicture + (save ? 1 : 0)));
            const u32 m = SystemDataJob::message_of(shown, job_->job());
            win_->set_text(item(kMessageBox), format_text(str(m), SystemDataJob::message_args(m, name_, kCardSlot, word_)));
        }
        const bool question = kind == SystemDataJob::Kind::Question;
        const bool message = kind == SystemDataJob::Kind::Message;
        win_->set_visible(item(kFrameYes), question);
        win_->set_visible(item(kFrameNo), question);
        win_->set_visible(item(kFrameOk), message);
        if (!opening_) {
            const Anim* pulse = anim(FrameCursor::kPulseAnim);
            if (question) {
                win_->set_text(item(kYesBox), str(kYes));
                win_->set_text(item(kNoBox), str(kNo));
                list_.set(job_->answer() == 1 ? 0 : 1, pulse);
                win_->set_text(item(kOkBox), {});
            } else if (message) {
                win_->set_text(item(kOkBox), str(kOk));
                win_->set_text(item(kYesBox), {});
                win_->set_text(item(kNoBox), {});
                list_.set(2, pulse);
            } else {
                // [I] the answers' boxes are emptied when there is nothing to answer (the original only writes
                // them for questions and messages).
                for (const i32 b : {kYesBox, kNoBox, kOkBox}) win_->set_text(item(b), {});
                list_.deactivate();
            }
            list_.advance();
        }
        // The turning mark: while loading (slots 3, 4 run) and saving (slots 2, 4).
        const bool busy = shown == SystemDataJob::kLoading || shown == SystemDataJob::kSaving;
        win_->set_visible(item(kBusyMark), busy);
        if (shown == SystemDataJob::kLoading) win_->advance(kSlotB);
        if (shown == SystemDataJob::kSaving) win_->advance(kSlotA);
        if (busy) win_->advance(kSlotText);
    }

    FrontEnd* fe_ = nullptr;
    std::optional<ScreenView> bg_, win_;
    std::optional<SystemDataJob> job_;
    FrameCursor list_;
    MenuCodeReader reader_;
    std::vector<u16> name_, word_;
    SystemDataJob::Job job_kind_ = SystemDataJob::Job::Load;
    bool at_boot_ = false;
    int back_ = kOptionPage;
    int last_shown_ = -1;
    bool from_option_ = false, opening_ = false, closing_ = false, leaving_ = false, requested_ = false;
};

} // namespace

std::unique_ptr<FrontEndPage> make_system_data_page() { return std::make_unique<SystemDataPage>(); }

} // namespace txrd2r
