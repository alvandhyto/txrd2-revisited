#include "menu/rimmed_text.hpp"

#include "menu/line_letters.hpp"

#include <algorithm>
#include <cmath>

namespace txrd2r {

namespace {
constexpr float kUnit = 1.3f, kPen = 1.5f, kRim = 1.6f, kCorner = 3;
}

int rimmed_text_width(std::string_view text) { return static_cast<int>(std::ceil(text_across(text) * kUnit + 2 * kCorner)); }

std::vector<u8> draw_rimmed_text(std::string_view text, int width, int height)
{
    const std::vector<PictureLine> lines = text_lines(text, {kCorner, kCorner}, kUnit, kUnit);
    std::vector<u8> rgba(std::size_t{4} * static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    std::size_t to = 0;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x, to += 4) {
            const float far = distance_to(lines, {static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f}) - kPen / 2;
            const float letter = std::clamp(0.5f - far, 0.0f, 1.0f), rim = std::clamp(0.5f - (far - kRim), 0.0f, 1.0f);
            const u8 grey = static_cast<u8>(std::lround(255 * (rim > 0 ? letter / rim : 0)));
            for (std::size_t c = 0; c < 3; ++c) rgba[to + c] = grey;
            rgba[to + 3] = static_cast<u8>(std::lround(255 * rim));
        }
    return rgba;
}

} // namespace txrd2r
