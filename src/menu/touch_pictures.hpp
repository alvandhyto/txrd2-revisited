// Pictures of the touch controls (docs/dev/TOUCH.md). The art is our own, drawn here.
#pragma once

#include "input/touch.hpp"

#include <vector>

namespace txrd2r {

// One control as RGBA8, `width` x `height` pixels. `lit`: while a finger is on it. For the d-pad, `ways` are the directions that are.
std::vector<u8> draw_touch_control(TouchControl::Id id, int width, int height, bool lit, u16 ways = 0);
// The knob on the steering's track.
std::vector<u8> draw_steering_knob(int width, int height, bool lit);

} // namespace txrd2r
