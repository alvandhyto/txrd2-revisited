// The front end's list widget (0x222350, 0x221C10, 0x221AA0; docs/specs/frontend.md §4.2, §4.7): every child of a
// group hidden but the one at the cursor, which pulses with a looping animation.
#pragma once

#include "menu/screen_view.hpp"

#include <vector>

namespace txrd2r {

class FrameCursor {
public:
    static constexpr std::size_t kSlot = 14; // the widget's animation track on its screen
    static constexpr u32 kPulseAnim = 583;   // opacity 1 → 0.3 and back over 30 frames

    // `slot`: the animation track, for a screen with two widgets.
    void attach(ScreenView* screen, i32 group_id, std::size_t slot = kSlot)
    {
        screen_ = screen;
        slot_ = slot;
        children_ = screen->children(screen->item_by_id(group_id));
        current_ = -1;
    }
    bool attached() const { return screen_ != nullptr; }

    // Moves the frame to `index`; nothing happens if it is already there.
    void set(int index, const Anim* pulse)
    {
        if (!screen_ || index == current_) return;
        show(index, pulse);
    }
    // The same, even when the index is unchanged: hides every child and starts the pulse again.
    void restart(int index, const Anim* pulse)
    {
        if (!screen_) return;
        show(index, pulse);
    }
    // 0x221AA0 with 0: when its state closes, every frame is hidden and the pulse stops.
    void deactivate()
    {
        if (!screen_) return;
        for (const std::size_t c : children_) screen_->set_visible(c, false);
        screen_->stop(slot_);
        current_ = -1;
    }
    void advance()
    {
        if (screen_) screen_->advance(slot_);
    }

private:
    void show(int index, const Anim* pulse)
    {
        for (const std::size_t c : children_) screen_->set_visible(c, false);
        current_ = index;
        if (index < 0 || static_cast<std::size_t>(index) >= children_.size()) return;
        const std::size_t child = children_[static_cast<std::size_t>(index)];
        screen_->set_visible(child, true);
        screen_->play(slot_, pulse, true, child); // the pulse runs on the child (0x203160)
    }

    ScreenView* screen_ = nullptr;
    std::size_t slot_ = kSlot;
    std::vector<std::size_t> children_;
    int current_ = -1;
};

} // namespace txrd2r
