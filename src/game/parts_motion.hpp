// What moves on the PARTS SHOP's and the PARTS LIBRARY's screens (docs/specs/frontend.md §24.6 and §24.7): the lists that
// slide by a row, and the pages behind R1 HELP on the ENGINE and TURBO sheets.
#pragma once

#include "input/menu_code.hpp"
#include "menu/screen_view.hpp"

#include <array>
#include <optional>

namespace txrd2r {

class AnimBank;
class Renderer2D;
class TextBank;
class TextRenderer;
class Vfs;

// §24.6: when a list scrolls, its rows move by one with the old rows still on them; the row that comes in is on the
// item after the last one. The list's own animation (seven ticks) puts everything back at its end.
class RowSlide {
public:
    static constexpr std::size_t kSlot = 12;

    // `step`: 1 the list went down (or right), -1 up (or left).
    void start(ScreenView& view, const Anim* anim, int step)
    {
        if (!anim) return;
        view_ = &view;
        anim_ = anim;
        step_ = step;
        ticks_ = -1;
        view.play(kSlot, anim, false);
    }
    // To its end at once.
    void stop()
    {
        if (step_ == 0) return;
        view_->stop(kSlot);
        view_->finish(anim_);
        step_ = 0;
    }
    void advance()
    {
        if (step_ == 0) return;
        view_->advance(kSlot);
        ++ticks_;
        if (!view_->playing(kSlot)) step_ = 0;
    }
    bool active() const { return step_ != 0; }
    // How much of the row is still to come, for a scroll bar's thumb: from ±1 to 0.
    float behind() const
    {
        const float length = step_ != 0 ? static_cast<float>(anim_->length) : 1.0f;
        return static_cast<float>(step_) * (length - static_cast<float>(ticks_)) / length;
    }
    // Which of the list's entries the item of row r shows, `shown` rows from `top` on; -1: none.
    int entry(int top, int r, int shown) const
    {
        if (!active()) return r < shown ? top + r : -1;
        if (r == shown) return step_ > 0 ? top + shown - 1 : top;
        return top - step_ + r;
    }

private:
    ScreenView* view_ = nullptr;
    const Anim* anim_ = nullptr;
    int step_ = 0, ticks_ = 0;
};

// §24.7. Confirm turns the pages and closes the help after the last one; there is no other way out.
class PartsHelp {
public:
    enum class Topic { Engine, Turbo };

    bool load(const Vfs& vfs, std::string* error);
    void open(Topic topic, const AnimBank& anims);
    bool shown() const { return state_ != State::Closed; }
    void handle(MenuCode code); // with its sounds
    void advance();
    void fill(const TextBank& bank);
    void draw(Renderer2D& r, TextRenderer* text) const;

    int page() const { return page_; }
    static int pages(Topic topic);
    // The string of a page's first line.
    static u32 first_line(Topic topic, int page);

private:
    enum class State { Closed, Opening, Steady, Turning, Closing };

    ScreenView& view() { return *views_[static_cast<std::size_t>(topic_)]; }
    const ScreenView& view() const { return *views_[static_cast<std::size_t>(topic_)]; }

    std::array<std::optional<ScreenView>, 2> views_;
    const AnimBank* anims_ = nullptr;
    Topic topic_ = Topic::Engine;
    State state_ = State::Closed;
    int page_ = 0;
};

} // namespace txrd2r
