#include "menu/option_pictures.hpp"

#include "menu/line_letters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>

namespace txrd2r {

namespace {

struct Colour {
    float r, g, b;
};
constexpr Colour kDark{35, 31, 32}, kLight{192, 192, 192}, kGold{180, 137, 12}; // as the icons beside it

bool in_box(PicturePoint p, float x0, float y0, float x1, float y1, float radius)
{
    if (p.x < x0 || p.x > x1 || p.y < y0 || p.y > y1) return false;
    const float dx = std::max({x0 + radius - p.x, p.x - (x1 - radius), 0.0F}), dy = std::max({y0 + radius - p.y, p.y - (y1 - radius), 0.0F});
    return std::hypot(dx, dy) <= radius;
}

// Under both slopes of a mountain with its top at (x, y), falling one down for each `flat` aside.
bool in_mountain(PicturePoint p, float x, float y, float flat) { return p.y - y >= std::fabs(p.x - x) / flat; }

// The icon's colour at a point of a 64x64 square.
std::optional<Colour> icon_at(PicturePoint p)
{
    if (in_box(p, 7, 11, 57, 43, 1)) {
        const bool snow = (in_mountain(p, 25, 21, 0.8F) && p.y < 26.5F) || (in_mountain(p, 43, 28, 0.8F) && p.y < 31.5F);
        if (snow) return kLight;
        if (in_mountain(p, 25, 18, 0.8F) || in_mountain(p, 43, 25, 0.8F)) return kDark;
        const float sun = std::hypot(p.x - 45, p.y - 18);
        if (sun <= 4.4F) return kGold;
        if (sun <= 5.6F) return kDark;
        return kLight;
    }
    const bool frame = in_box(p, 3, 7, 61, 47, 3), foot = in_box(p, 18, 54, 46, 58, 1.5F);
    const bool neck = p.y >= 47 && p.y <= 54 && std::fabs(p.x - 32) <= 4 + (p.y - 47) * 0.4F;
    if (frame || foot || neck) return kDark;
    return std::nullopt;
}

// GRAPHICS in lines, round like the tabs' letters: 0 to 1 down, in the same unit across, from x = 0.
std::vector<PictureLine> tab_word()
{
    std::vector<PictureLine> lines;
    float left = 0;
    const auto line = [&](float x0, float y0, float x1, float y1) { lines.push_back({{left + x0, y0}, {left + x1, y1}}); };
    // Part of an ellipse, in degrees from the right and downwards.
    const auto bow = [&](float x, float y, float rx, float ry, float from, float to) {
        constexpr int kParts = 12;
        const auto at = [&](int i) {
            const float a = (from + (to - from) * static_cast<float>(i) / kParts) * std::numbers::pi_v<float> / 180;
            return PicturePoint{left + x + rx * std::cos(a), y + ry * std::sin(a)};
        };
        for (int i = 0; i < kParts; ++i) lines.push_back({at(i), at(i + 1)});
    };
    const auto next = [&](float width) { left += width + 0.36F; };
    const auto stem = [&] { line(0, 0, 0, 1); };
    const auto head = [&](float width, float foot) { // of R and P
        stem();
        line(0, 0, width - foot / 2, 0);
        bow(width - foot / 2, foot / 2, foot / 2, foot / 2, -90, 90);
        line(width - foot / 2, foot, 0, foot);
    };
    const auto a = [&] {
        line(0, 1, 0.45F, 0);
        line(0.45F, 0, 0.9F, 1);
        line(0.17F, 0.64F, 0.73F, 0.64F);
    };
    // G
    bow(0.52F, 0.5F, 0.52F, 0.5F, -48, -318);
    line(0.9F, 0.86F, 0.9F, 0.55F);
    line(0.9F, 0.55F, 0.62F, 0.55F);
    next(0.92F);
    // R
    head(0.5F, 0.5F);
    line(0.24F, 0.5F, 0.6F, 1);
    next(0.55F);
    a();
    next(0.86F);
    // P
    head(0.52F, 0.54F);
    next(0.52F);
    // H
    stem();
    line(0.7F, 0, 0.7F, 1);
    line(0, 0.47F, 0.7F, 0.47F);
    next(0.7F);
    // I
    stem();
    next(0);
    // C
    bow(0.52F, 0.5F, 0.52F, 0.5F, -48, -312);
    next(0.82F);
    // S
    bow(0.27F, 0.25F, 0.25F, 0.25F, -35, -230);
    line(0.11F, 0.44F, 0.45F, 0.57F);
    bow(0.27F, 0.75F, 0.27F, 0.25F, -48, 140);
    return lines;
}

// An arrow round the middle of the square, clockwise from the angle `from` to `to` (degrees, from the right and downwards), its head at the end.
std::vector<PictureLine> round_arrow(float from, float to)
{
    constexpr float kMiddle = 32, kRadius = 19.5F, kHead = 12.5F;
    constexpr int kParts = 16;
    constexpr float kDegree = std::numbers::pi_v<float> / 180;
    const auto at = [](float degrees) {
        return PicturePoint{kMiddle + kRadius * std::cos(degrees * kDegree), kMiddle + kRadius * std::sin(degrees * kDegree)};
    };
    std::vector<PictureLine> lines;
    for (int i = 0; i < kParts; ++i) {
        const float step = (to - from) / kParts;
        lines.push_back({at(from + step * static_cast<float>(i)), at(from + step * static_cast<float>(i + 1))});
    }
    const PicturePoint tip = at(to);
    const float back = to - 90 - 8; // the way it came; a little inwards, as the arc bends
    for (const float side : {-45.0F, 45.0F})
        lines.push_back({tip, {tip.x + kHead * std::cos((back + side) * kDegree), tip.y + kHead * std::sin((back + side) * kDegree)}});
    return lines;
}

// `colour_at`: of a point of a 64x64 square, if it has one.
template <typename ColourAt>
std::vector<u8> draw_icon(int size, ColourAt colour_at)
{
    constexpr int kEach = 4; // points across a pixel
    if (size <= 0) return {};
    std::vector<u8> rgba(4 * static_cast<std::size_t>(size) * static_cast<std::size_t>(size));
    const float step = 64.0F / static_cast<float>(size * kEach);
    std::size_t to = 0;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x, to += 4) {
            Colour sum{};
            int filled = 0;
            for (int i = 0; i < kEach * kEach; ++i) {
                const PicturePoint p{(static_cast<float>(x * kEach + i % kEach) + 0.5F) * step,
                                     (static_cast<float>(y * kEach + i / kEach) + 0.5F) * step};
                const auto c = colour_at(p);
                if (!c) continue;
                sum = {sum.r + c->r, sum.g + c->g, sum.b + c->b};
                ++filled;
            }
            const float n = static_cast<float>(std::max(filled, 1));
            const Colour mean = filled ? Colour{sum.r / n, sum.g / n, sum.b / n} : kDark;
            rgba[to] = static_cast<u8>(std::lround(mean.r));
            rgba[to + 1] = static_cast<u8>(std::lround(mean.g));
            rgba[to + 2] = static_cast<u8>(std::lround(mean.b));
            rgba[to + 3] = static_cast<u8>(255 * filled / (kEach * kEach));
        }
    return rgba;
}

} // namespace

std::vector<u8> draw_graphics_icon(int size) { return draw_icon(size, icon_at); }

std::vector<u8> draw_retry_icon(int size)
{
    constexpr Colour kBlack{0, 0, 0}, kGrey{134, 134, 134}, kArrowGold{181, 135, 9}; // CONTINUE's
    constexpr float kPen = 3.6F, kRim = 5.6F; // half the width of a line, without and with its black edge
    const std::vector<PictureLine> gold = round_arrow(188, 318), grey = round_arrow(8, 138);
    return draw_icon(size, [&](PicturePoint p) -> std::optional<Colour> {
        const float to_gold = distance_to(gold, p), to_grey = distance_to(grey, p);
        if (to_grey <= kPen) return kGrey;
        if (to_gold <= kPen) return kArrowGold;
        if (std::min(to_grey, to_gold) <= kRim) return kBlack;
        return std::nullopt;
    });
}

void write_graphics_tab(u32 width, u32 height, std::vector<u8>& rgba)
{
    constexpr std::size_t kLeft = 86, kRight = 236, kTop = 3, kFoot = 20, kClear = 21; // the words, and a row under them
    constexpr PicturePoint kCorner{91.2F, 6.3F};
    constexpr float kHigh = 10.4F, kPen = 2.4F; // pixels
    const std::size_t w = width;
    if (w < kRight || height <= kClear || rgba.size() < 4 * w * height) return;
    std::vector<PictureLine> lines = tab_word();
    for (PictureLine& l : lines)
        for (PicturePoint* p : {&l.a, &l.b}) *p = {kCorner.x + kHigh * p->x, kCorner.y + kHigh * p->y};
    for (std::size_t y = kTop; y < kFoot; ++y)
        for (std::size_t x = kLeft; x < kRight; ++x) {
            const u8* clear = &rgba[4 * (kClear * w + x)];
            u8* to = &rgba[4 * (y * w + x)];
            const float d = distance_to(lines, {static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F}) - kPen / 2;
            const float share = std::clamp(0.5F - d, 0.0F, 1.0F), under = static_cast<float>(clear[3]) / 255 * (1 - share), whole = share + under;
            const std::array<float, 3> ink{kLight.r, kLight.g, kLight.b};
            for (std::size_t i = 0; i < 3; ++i) {
                const float sum = ink[i] * share + static_cast<float>(clear[i]) * under;
                to[i] = whole > 0 ? static_cast<u8>(std::lround(sum / whole)) : u8{0};
            }
            to[3] = static_cast<u8>(std::lround(255 * whole));
        }
}

} // namespace txrd2r
