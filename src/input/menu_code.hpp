// The per-frame menu code the front end reduces a controller to (docs/specs/input.md §3).
#pragma once

#include "base/bytes.hpp"
#include "input/pad.hpp"

namespace txrd2r {

// input.md §3: one code per frame, the first match in a fixed priority order.
enum class MenuCode : u32 {
    Up = 0x01,
    Down = 0x02,
    Left = 0x04,
    Right = 0x08,
    Confirm = 0x10, // Circle or Cross
    Back = 0x20,    // Triangle or Square
    Start = 0x40,
    Select = 0x80,
    L1 = 0x200,
    L2 = 0x400,
    L3 = 0x800,
    R1 = 0x1000,
    R2 = 0x2000,
    R3 = 0x4000,
    NotConnected = 0x80000,
    None = 0x100000,
};

// Turns PadStates into menu codes. Directions and shoulder buttons come from the "repeat" mask (input.md §2),
// the others from "pressed".
class MenuCodeReader {
public:
    MenuCode next(const PadState& pad);

    // PLACEHOLDER (input.md §2 [?]): the d-pad's repeat timing isn't traced. First press, then after kRepeatDelay
    // frames held, every kRepeatPeriod frames.
    static constexpr int kRepeatDelay = 20;
    static constexpr int kRepeatPeriod = 6;
    // PLACEHOLDER (input.md §1 [?]): the stick thresholds aren't decoded. A stick counts as a direction past this
    // distance from the centre (128).
    static constexpr int kStickThreshold = 64;

private:
    u32 repeat_mask(u32 held);

    int held_frames_[32] = {};
    bool first_ = true;
};

// The logical directions of input.md §1 as bits of this reader's own mask (not the original's bit numbers).
u32 menu_held_directions(const PadState& pad);

} // namespace txrd2r
