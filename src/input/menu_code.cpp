#include "input/menu_code.hpp"

#include <utility>

namespace txrd2r {

namespace {

// Bits of the reader's own "held" mask: the d-pad and the left stick merged per direction (input.md §1, bits 2–5
// and 20–23), and the shoulder buttons.
enum HeldBit : u32 {
    kHeldUp = 1u << 0,
    kHeldDown = 1u << 1,
    kHeldLeft = 1u << 2,
    kHeldRight = 1u << 3,
    kHeldL1 = 1u << 4,
    kHeldL2 = 1u << 5,
    kHeldR1 = 1u << 6,
    kHeldR2 = 1u << 7,
};

} // namespace

u32 menu_held_directions(const PadState& pad)
{
    const int t = MenuCodeReader::kStickThreshold;
    u32 m = 0;
    if (pad.down(kPadUp) || pad.ly < 128 - t) m |= kHeldUp;
    if (pad.down(kPadDown) || pad.ly > 128 + t) m |= kHeldDown;
    if (pad.down(kPadLeft) || pad.lx < 128 - t) m |= kHeldLeft;
    if (pad.down(kPadRight) || pad.lx > 128 + t) m |= kHeldRight;
    return m;
}

u32 MenuCodeReader::repeat_mask(u32 held)
{
    u32 repeat = 0;
    for (int b = 0; b < 32; ++b) {
        const u32 bit = 1u << b;
        if (!(held & bit)) {
            held_frames_[b] = 0;
            continue;
        }
        const int n = held_frames_[b]++;
        if (n == 0 || (n >= kRepeatDelay && (n - kRepeatDelay) % kRepeatPeriod == 0)) repeat |= bit;
    }
    return repeat;
}

MenuCode MenuCodeReader::next(const PadState& pad)
{
    u32 held = menu_held_directions(pad);
    if (pad.down(kPadL1)) held |= kHeldL1;
    if (pad.down(kPadL2)) held |= kHeldL2;
    if (pad.down(kPadR1)) held |= kHeldR1;
    if (pad.down(kPadR2)) held |= kHeldR2;
    if (first_) { // a button that is down from the page before is no new press here
        first_ = false;
        constexpr std::pair<u32, u32> kKeys[]{{kPadUp, kHeldUp}, {kPadDown, kHeldDown}, {kPadLeft, kHeldLeft}, {kPadRight, kHeldRight},
                                              {kPadL1, kHeldL1}, {kPadL2, kHeldL2}, {kPadR1, kHeldR1}, {kPadR2, kHeldR2}};
        u32 fresh = 0;
        for (const auto& [button, bit] : kKeys)
            if (pad.just_pressed(static_cast<u16>(button))) fresh |= bit;
        for (int b = 0; b < 32; ++b)
            if ((held & ~fresh) >> b & 1u) held_frames_[b] = 1;
    }
    const u32 rep = repeat_mask(held);

    // input.md §3, in order; the first match wins.
    if (pad.just_pressed(kPadCircle | kPadCross)) return MenuCode::Confirm;
    if (pad.just_pressed(kPadTriangle | kPadSquare)) return MenuCode::Back;
    if (pad.just_pressed(kPadStart)) return MenuCode::Start;
    if (pad.just_pressed(kPadSelect)) return MenuCode::Select;
    if (rep & kHeldLeft) return MenuCode::Left;
    if (rep & kHeldRight) return MenuCode::Right;
    if (rep & kHeldUp) return MenuCode::Up;
    if (rep & kHeldDown) return MenuCode::Down;
    if (rep & kHeldL2) return MenuCode::L2;
    if (rep & kHeldR2) return MenuCode::R2;
    if (rep & kHeldL1) return MenuCode::L1;
    if (rep & kHeldR1) return MenuCode::R1;
    if (pad.just_pressed(kPadL3)) return MenuCode::L3;
    if (pad.just_pressed(kPadR3)) return MenuCode::R3;
    return MenuCode::None;
}

} // namespace txrd2r
