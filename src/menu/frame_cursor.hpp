// The front end's list widget (0x222350, 0x221C10, 0x221AA0; docs/specs/frontend.md §4.2, §4.7): every child of a
// group hidden but the one at the cursor, which pulses with a looping animation.
#pragma once

#include "menu/screen_view.hpp"

#include <utility>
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
        if (!screen_) return;
        screen_->advance(slot_);
        if (taps_ != Taps::None) offer(false);
    }

    // Tells a touch screen what can be chosen here (tap_targets.hpp). `over`: this is a window over the page.
    void offer(bool over) const // (Dialog's is one)
    {
        TapTargets* const taps = tap_targets();
        if (!taps || !screen_ || current_ < 0) return;
        std::vector<TapPlace> places;
        places.reserve(children_.size());
        for (const std::size_t c : children_) places.push_back(screen_->place_of(c));
        taps->offer(this, current_, std::move(places), over, over || taps_ == Taps::AtOnce);
    }

    // What a tap does: goes to a choice, and confirms it with a second tap; or both at once, for the keys of a keyboard. None: the
    // owner makes the offers.
    enum class Taps : u8 { GoThere, AtOnce, None };
    void set_taps(Taps taps) { taps_ = taps; }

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
    Taps taps_ = Taps::GoThere;
};

} // namespace txrd2r
