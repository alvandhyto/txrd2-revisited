#include "menu/fps_counter.hpp"

#include "menu/rimmed_text.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace txrd2r {

void FpsCounter::frame(u64 now)
{
    if (frames_ < 0 || now - last_ > kAway) {
        from_ = now;
        frames_ = 0;
        last_ = now;
        return;
    }
    last_ = now;
    ++frames_;
    const u64 past = now - from_;
    if (past < kEach) return;
    shown_ = static_cast<int>(std::lround(frames_ * 1e9 / static_cast<double>(past)));
    from_ = now;
    frames_ = 0;
}

std::vector<u8> draw_fps_picture(int fps)
{
    return draw_rimmed_text(std::to_string(std::clamp(fps, 0, 999)) + " FPS", kFpsPictureWidth, kFpsPictureHeight);
}

} // namespace txrd2r
