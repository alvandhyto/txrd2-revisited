// Two of a thing side by side, the one shown and the one that comes: another number plays an animation, after which the
// new one is the one shown and everything stands where it stood (0x221060, 0x220BF0).
#pragma once

#include "menu/screen_view.hpp"

namespace txrd2r {

struct Slide {
    static constexpr std::size_t kBackSlot = 11, kForwardSlot = 12;

    ScreenView* screen = nullptr;
    const Anim *forward = nullptr, *back = nullptr;
    int shown = 0, wanted = 0;
    std::size_t slot = kForwardSlot;

    void place(int n) { shown = wanted = n; }
    // Towards `n`: forward to a higher number, unless `step` says otherwise, as when a list goes round its end.
    void go(int n, int step = 0)
    {
        if (n == wanted) return;
        wanted = n;
        const bool on = step != 0 ? step > 0 : n > shown;
        slot = on ? kForwardSlot : kBackSlot;
        screen->play(slot, on ? forward : back, false);
    }
    void advance()
    {
        if (shown != wanted && !screen->advance(slot)) shown = wanted;
    }
    bool moving() const { return shown != wanted; }
    bool moving_forward() const { return moving() && slot == kForwardSlot; }
};

} // namespace txrd2r
