// Draws the touch controls over the game (docs/dev/TOUCH.md).
#pragma once

#include "input/touch.hpp"

namespace txrd2r {

class Renderer2D;

void draw_touch_controls(Renderer2D& r, const TouchControls& touch, int opacity); // of driving's controls, percent

} // namespace txrd2r
