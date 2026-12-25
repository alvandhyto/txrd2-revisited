// The parts of a race's display that a touch screen's player can move (docs/dev/TOUCH.md "Button layout").
#pragma once

#include "base/bytes.hpp"

#include <array>

namespace txrd2r {

// The panel's two sides, the course guide, the course bar, the meters of the view from behind and the driver's, the bars of tyres and
// brakes, the mirror, and the port's FPS counter.
enum class HudPiece : u8 { Car, Race, Map, CourseBar, Meters, Dials, Bars, Mirror, Fps, None };
inline constexpr std::size_t kHudPieces = static_cast<std::size_t>(HudPiece::None);

// What moving does to a place of the 640x448 screen: (x scale + right, y scale + down).
struct HudMove {
    float right = 0, down = 0, scale = 1;
    bool hidden = false;
    // Lying on its side, with what was up at the right: (right - y scale kTurnAcross, down + x scale / kTurnAcross). Only strips turn.
    bool turned = false;
    static constexpr float kTurnAcross = 480.0f / 448; // the screen's 640 by 448 are 4:3

    float x_of(float x, float y) const { return right + scale * (turned ? -y * kTurnAcross : x); }
    float y_of(float x, float y) const { return down + scale * (turned ? x / kTurnAcross : y); }
};
using HudMoves = std::array<HudMove, kHudPieces>;

} // namespace txrd2r
