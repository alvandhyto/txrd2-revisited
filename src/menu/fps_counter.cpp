#include "menu/fps_counter.hpp"

#include "menu/line_letters.hpp"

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
    constexpr float kUnit = 1.3f, kPen = 1.5f, kRim = 1.6f;
    const std::vector<PictureLine> lines = text_lines(std::to_string(std::clamp(fps, 0, 999)) + " FPS", {3, 3}, kUnit, kUnit);
    std::vector<u8> rgba(std::size_t{4} * kFpsPictureWidth * kFpsPictureHeight);
    std::size_t to = 0;
    for (int y = 0; y < kFpsPictureHeight; ++y)
        for (int x = 0; x < kFpsPictureWidth; ++x, to += 4) {
            const float far = distance_to(lines, {static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f}) - kPen / 2;
            const float letter = std::clamp(0.5f - far, 0.0f, 1.0f), rim = std::clamp(0.5f - (far - kRim), 0.0f, 1.0f);
            const u8 grey = static_cast<u8>(std::lround(255 * (rim > 0 ? letter / rim : 0)));
            for (std::size_t c = 0; c < 3; ++c) rgba[to + c] = grey;
            rgba[to + 3] = static_cast<u8>(std::lround(255 * rim));
        }
    return rgba;
}

} // namespace txrd2r
