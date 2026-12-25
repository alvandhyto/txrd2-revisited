// The drawing of a keyboard beside KEYBOARD in BUTTON CONFIG's device list (docs/dev/APP.md "Keyboard"). An addition of the
// port: the original has drawings of its controller and its wheels only. The art is our own, drawn here from lines in their style.
#pragma once

#include "base/bytes.hpp"

#include <vector>

namespace txrd2r {

// As large as the game's drawings, one pixel to a screen unit.
inline constexpr int kKeyboardPictureWidth = 256, kKeyboardPictureHeight = 224;

// RGBA8.
std::vector<u8> draw_keyboard_picture();
// The same for TOUCH SCREEN: a phone with the steering's two buttons and a pedal (docs/dev/TOUCH.md).
std::vector<u8> draw_phone_picture();

} // namespace txrd2r
