#include "game/boot.hpp"

#include "audio/menu_sound.hpp"
#include "audio/music_player.hpp"
#include "game/movie_player.hpp"
#include "render/renderer2d.hpp"

#include <memory>
#include <utility>

#include <string>

namespace txrd2r {

// specs/boot.md §3: the original's picture state machine, step for step.
void BootPictureSequence::tick(bool skip)
{
    if (finished()) return;
    const float steps = static_cast<float>(kBootFadeSteps);

    // §3.2: a skip during the fade-in turns it into a fade-out from the same brightness. During the hold it starts
    // the fade-out at once. At boot the pictures' entry doesn't look at the buttons (specs §4), so `skip` is false
    // there.
    if (skip && state_ == State::FadeIn) {
        counter_ = kBootFadeSteps - counter_;
        state_ = State::FadeOut;
    } else if (skip && state_ == State::Show) {
        counter_ = 0;
        state_ = State::FadeOut;
    }

    switch (state_) {
    case State::FadeIn:
        overlay_ = 1.0f - static_cast<float>(counter_) / steps;
        if (++counter_ > kBootFadeSteps) {
            counter_ = 0;
            state_ = State::Show;
        }
        break;
    case State::Show:
        overlay_ = 0.0f;
        // The hold ends when the counter passes (picture frames - 30).
        if (++counter_ > kBootPictures[index_].frames - kBootFadeSteps) {
            counter_ = 0;
            state_ = State::FadeOut;
        }
        break;
    case State::FadeOut:
        overlay_ = static_cast<float>(counter_) / steps;
        if (++counter_ > kBootFadeSteps) {
            counter_ = 0;
            state_ = State::Done;
        }
        break;
    case State::Done:
        overlay_ = 1.0f;
        ++index_;
        state_ = State::FadeIn;
        break;
    }
}

namespace {

// INITIALIZE hands over to HOMEMENU, whose first visit runs the autoload and then asks for MOVIE (specs §4).
// PLACEHOLDER: the original's own start-up work (0x22A3F0 loops over the two ports first) isn't implemented.
class InitializeMode final : public Mode {
public:
    void tick(GameContext&) override { modes().request(ModeId::HomeMenu); }
    void draw(GameContext&) override {}
};

const std::vector<MovieQueueEntry>& boot_movie_queue()
{
    // Built by page 1 at boot (0x36BE08, specs/boot.md §4). Buttons are logical Start, Circle, Cross (mask 0x1000182)
    // or Start alone (2); the first two entries don't look at them.
    static const std::vector<MovieQueueEntry> q{
        {false, {70}, false, false, kPadStart | kPadCircle | kPadCross, -1, 0x17}, // CRAVE.PSS
        {true, {0, 1, 2, 3, 4}, false, false, kPadStart, -1, 0x17},              // the boot pictures
        {false, {0, 1}, true, true, kPadStart | kPadCircle | kPadCross, 1, 4},  // 00_OP.PSS, 01_TITLE.PSS
    };
    return q;
}

// MOVIE: the movie task (0x3299A0) running the queue page 1 hands over (specs §4), then back to HOMEMENU, which
// opens the main menu. Movies fade in over 30 frames like the pictures (§3); a skip fades the movie out and ends
// its whole entry. Without a button the opening and the title movie play again and again.
class MovieMode final : public Mode {
public:
    TouchUse touch_use() const override
    {
        return entry_ < queue_->size() && (*queue_)[entry_].buttons_checked && !skipping_ ? TouchUse::Skip : TouchUse::Watch;
    }

    void enter(GameContext& ctx) override
    {
        if (ctx.music) ctx.music->play(-1); // the front end's stops when it hands over (0x20D190, music.md §3)
        // A page's movies (page 0's Conquest opening: Start skips, no loop; frontend.md §9), or the boot queue.
        if (!ctx.movie_request.empty()) {
            own_ = {{false, std::move(ctx.movie_request), true, false, kPadStart, -1, 0x17}};
            ctx.movie_request.clear();
            next_ = std::exchange(ctx.movie_next, ModeId::HomeMenu);
            queue_ = &own_;
        }
    }

    void tick(GameContext& ctx) override
    {
        const auto& q = *queue_;
        if (entry_ >= q.size()) return;
        const MovieQueueEntry& e = q[entry_];
        const bool pressed = e.buttons_checked && ctx.pad.just_pressed(e.skip_buttons);
        if (e.pictures) {
            pictures_.tick(pressed);
            if (pictures_.finished()) next_entry();
            return;
        }
        if (!movie_) {
            movie_ = std::make_unique<MoviePlayer>(ctx.vfs, kFirstMovieEntry + e.items[pos_], ctx.audio);
            fade_ = BootPictureSequence::State::FadeIn;
            counter_ = 0;
        }
        // 0x3299A0: a skip, once per item and not while black.
        if (pressed && !skipping_ && fade_ != BootPictureSequence::State::Done) {
            // 0x329D88: skipping the title movie plays a sound first. PLACEHOLDER: the call that follows it
            // (0x31E230) isn't traced.
            if (e.items[pos_] == e.sound_item) play_menu_sound(1); // menu sound 1 is system sound 4
            skipping_ = true;
            if (fade_ == BootPictureSequence::State::FadeIn) counter_ = kBootFadeSteps - counter_;
            else if (fade_ == BootPictureSequence::State::Show) counter_ = 0;
            fade_ = BootPictureSequence::State::FadeOut;
        }
        movie_->tick();
        const float steps = static_cast<float>(kBootFadeSteps);
        switch (fade_) {
        case BootPictureSequence::State::FadeIn:
            overlay_ = 1.0f - static_cast<float>(counter_) / steps;
            if (++counter_ > kBootFadeSteps) {
                counter_ = 0;
                fade_ = BootPictureSequence::State::Show;
            }
            break;
        case BootPictureSequence::State::Show: overlay_ = 0.0f; break;
        case BootPictureSequence::State::FadeOut:
            overlay_ = static_cast<float>(counter_) / steps;
            if (++counter_ > kBootFadeSteps) fade_ = BootPictureSequence::State::Done;
            break;
        case BootPictureSequence::State::Done: overlay_ = 1.0f; break;
        }
        // 0x329830: a skipped entry ends when its fade-out does; otherwise each movie runs to its end.
        if (skipping_ && fade_ == BootPictureSequence::State::Done) {
            next_entry();
            return;
        }
        if (movie_->finished()) {
            movie_.reset();
            if (++pos_ >= e.items.size()) {
                if (e.loop) pos_ = 0; // +0x28: the entry starts again
                else next_entry();
            }
        }
    }

    void draw(GameContext& ctx) override
    {
        auto& r = ctx.renderer;
        const auto& q = *queue_;
        if (entry_ >= q.size()) return;
        if (q[entry_].pictures) {
            if (pictures_.finished()) return;
            const BootPicture& p = kBootPictures[pictures_.index()];
            // Alpha in these pictures isn't opacity (tim2.md §5): draw them opaque.
            if (const Texture* l = r.texture({p.left_entry, 0, 0}, true)) r.draw(*l, 0, 0);
            if (const Texture* rt = r.texture({p.right_entry, 0, 0}, true)) r.draw(*rt, 320, 0);
            const auto a = static_cast<u8>(pictures_.overlay() * 255.0f + 0.5f);
            if (a) r.fill(0, 0, kScreenWidth, kScreenHeight, {0, 0, 0, a});
            return;
        }
        if (!movie_) return;
        movie_->draw(r);
        const auto a = static_cast<u8>(overlay_ * 255.0f + 0.5f);
        if (a) r.fill(0, 0, kScreenWidth, kScreenHeight, {0, 0, 0, a});
    }

private:
    void next_entry()
    {
        movie_.reset();
        pos_ = 0;
        skipping_ = false;
        if (++entry_ >= queue_->size()) modes().request(next_);
    }

    std::vector<MovieQueueEntry> own_;
    ModeId next_ = ModeId::HomeMenu;
    const std::vector<MovieQueueEntry>* queue_ = &boot_movie_queue();

    std::size_t entry_ = 0, pos_ = 0;
    std::unique_ptr<MoviePlayer> movie_;
    BootPictureSequence pictures_;
    BootPictureSequence::State fade_ = BootPictureSequence::State::FadeIn;
    int counter_ = 0;
    float overlay_ = 1.0f;
    bool skipping_ = false;
};

// TITLE: not on the boot path (the title movie is the movie queue's last item, specs §4); kept for --mode title.
// It loops the title movie and Start goes on to the main menu.
class TitleMode final : public Mode {
public:
    TouchUse touch_use() const override { return TouchUse::Skip; }

    void tick(GameContext& ctx) override
    {
        if (!movie_ || movie_->finished()) movie_ = std::make_unique<MoviePlayer>(ctx.vfs, kTitleMovieEntry, ctx.audio);
        movie_->tick();
        if (ctx.pad.just_pressed(kPadStart)) modes().request(ModeId::HomeMenu);
    }

    void draw(GameContext& ctx) override
    {
        if (movie_) movie_->draw(ctx.renderer);
    }

private:
    std::unique_ptr<MoviePlayer> movie_;
};

} // namespace

std::unique_ptr<Mode> make_initialize_mode() { return std::make_unique<InitializeMode>(); }
std::unique_ptr<Mode> make_movie_mode() { return std::make_unique<MovieMode>(); }

std::unique_ptr<Mode> make_title_mode() { return std::make_unique<TitleMode>(); }

} // namespace txrd2r
