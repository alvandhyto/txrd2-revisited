// Tapping what a menu offers (docs/dev/TOUCH.md). An addition of the port.
//
// The pages know nothing of it: they move their cursor with the pad, and the frame around the chosen thing (FrameCursor) says each
// frame what there is to choose and where. A tap on another choice becomes the d-pad's presses that lead there, one on the choice
// under the cursor becomes the confirm button.
#pragma once

#include "input/pad.hpp"

#include <vector>

namespace txrd2r {

struct TapPlace { // in the 640x448 space
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool empty() const { return x1 <= x0 || y1 <= y0; }
    bool holds(float x, float y, float slack) const { return x >= x0 - slack && x <= x1 + slack && y >= y0 - slack && y <= y1 + slack; }
};

class TapTargets {
public:
    void begin_frame() { offers_.clear(); } // before the game's tick
    // `who`: the same from frame to frame. `over`: a window over the page: only it can be tapped. `at_once`: one tap both chooses and
    // confirms. `confirm`: the button for a tap on the chosen one.
    void offer(const void* who, int current, std::vector<TapPlace> places, bool over, bool at_once, u16 confirm = kPadCross);
    void offer_anywhere(); // a message that waits for the confirm button

    void tap(float x, float y);
    void forget() { who_ = nullptr; confirm_ = false; } // another button was used
    u16 next_buttons(); // once a tick, from what was offered in the last one

private:
    struct Offer {
        const void* who;
        int current;
        std::vector<TapPlace> places;
        bool over, at_once;
        u16 confirm;
    };
    const Offer* find(const void* who) const;

    std::vector<Offer> offers_;
    const void* who_ = nullptr; // the way to a choice
    int wanted_ = 0, from_ = -1, wait_ = 0, steps_ = 0;
    bool then_confirm_ = false, other_way_ = false, gap_ = false;
    bool confirm_ = false;
    u16 confirm_with_ = kPadCross;
};

// The one in use; null without a touch screen.
TapTargets* tap_targets();
void set_tap_targets(TapTargets* targets);

} // namespace txrd2r
