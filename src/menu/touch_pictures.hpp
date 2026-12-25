// Pictures of the touch controls (docs/dev/TOUCH.md). The art is our own, drawn here.
#pragma once

#include "input/touch.hpp"

#include <vector>

namespace txrd2r {

// Free around a control for its shadow, in its own half height.
inline constexpr float kTouchMargin = 0.18f;
// One control as RGBA8, `width` x `height` pixels with the margin. `lit`: while a finger is on it. `ways`: for the d-pad the directions
// that are pressed, for the editor's HIDE and RESET whether they have their second word.
std::vector<u8> draw_touch_control(TouchControl::Id id, int width, int height, bool lit, u16 ways = 0);
// The knob on the steering's track.
std::vector<u8> draw_steering_knob(int width, int height, bool lit);
// The course bar on its side, start at the left, as large and with the same place for the marks as the game's upright one.
inline constexpr int kLyingBarWide = 224, kLyingBarHigh = 16;
std::vector<u8> draw_lying_bar_picture();

} // namespace txrd2r
