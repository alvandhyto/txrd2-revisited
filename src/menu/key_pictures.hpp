// Pictures of keys in place of the pad's buttons (docs/dev/APP.md "Key pictures"). An addition of the port: the art is our
// own, drawn here from lines, and with the extras off or a gamepad in use the game's buttons show.
#pragma once

#include "base/bytes.hpp"

#include <span>
#include <vector>

namespace txrd2r {

// Where a screen's picture shows a pad button, in the picture's pixels.
struct ButtonSpot {
    i16 x, y, w, h;
    u16 buttons;  // any of them does what the picture says
    bool on_top;  // the game's picture stays, and the key covers the whole spot; otherwise the picture is left out here
};
// The spots of picture `picture` of screen file `entry`, from left to right, and downwards where
// they stand above each other, which takes the same `x` and `w`; none for most pictures.
std::span<const ButtonSpot> button_spots(u32 entry, u32 picture);

// One key as RGBA8, one pixel to a screen unit like the game's own pictures, so that it is as soft as they are when the
// window is larger. The name is squeezed or shortened to fit.
std::vector<u8> draw_key(u32 key, int width, int height);
// The width a key of this height looks best with: square for one letter, wider for a name.
int key_width(u32 key, int height);

} // namespace txrd2r
