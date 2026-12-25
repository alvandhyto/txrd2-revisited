// VIEW CONFIG's FPS COUNTER, an addition of the port: how many pictures a second reach the screen (docs/dev/APP.md).
#pragma once

#include "base/bytes.hpp"

#include <vector>

namespace txrd2r {

class FpsCounter {
public:
    void frame(u64 now); // for each picture shown; nanoseconds
    int shown() const { return shown_; } // the last half second's; -1 before there is one

private:
    static constexpr u64 kEach = 500000000, kAway = 2 * kEach; // after a gap that long it starts over

    u64 from_ = 0, last_ = 0;
    int frames_ = -1, shown_ = -1;
};

// "60 FPS" as RGBA8, light on a dark rim. In pixels of the 640x448 screen, like the game's own pictures.
inline constexpr int kFpsPictureWidth = 64, kFpsPictureHeight = 14;
std::vector<u8> draw_fps_picture(int fps);

} // namespace txrd2r
