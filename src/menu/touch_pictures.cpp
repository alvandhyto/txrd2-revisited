#include "menu/touch_pictures.hpp"

#include "input/pad.hpp"
#include "menu/line_letters.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <string_view>

namespace txrd2r {

namespace {

using Id = TouchControl::Id;

struct Ink {
    float r, g, b, a;
};
constexpr Ink kPlate{20, 20, 24, 0.42f}, kPlateLit{180, 137, 12, 0.62f}, kRim{225, 225, 225, 0.75f}, kMark{240, 240, 240, 0.92f};

// Every picture is drawn in a space where a round control has the radius 1, and a longer one is `long_` wide to each side and 1 high.
float to_plate(PicturePoint p, float side) // distance to the edge, negative inside: a pill with round ends, or a circle
{
    return std::hypot(std::max(std::fabs(p.x) - (side - 1), 0.0f), p.y) - 1;
}

void arc(std::vector<PictureLine>& to, PicturePoint at, float rx, float ry, float from, float end)
{
    constexpr int kParts = 16;
    const auto point = [&](int i) {
        const float a = (from + (end - from) * static_cast<float>(i) / kParts) * std::numbers::pi_v<float> / 180;
        return PicturePoint{at.x + rx * std::cos(a), at.y + ry * std::sin(a)};
    };
    for (int i = 0; i < kParts; ++i) to.push_back({point(i), point(i + 1)});
}

std::vector<PictureLine> word(std::string_view text, float high)
{
    const float unit = high / kLetterDown, wide = text_across(text) * unit;
    return text_lines(text, {-wide / 2, -high / 2}, unit, unit);
}

std::vector<PictureLine> joined(std::initializer_list<PicturePoint> points)
{
    std::vector<PictureLine> lines;
    for (const PicturePoint* p = points.begin(); p + 1 < points.end(); ++p) lines.push_back({p[0], p[1]});
    return lines;
}

std::vector<PictureLine> mark_of(Id id)
{
    std::vector<PictureLine> m;
    switch (id) {
    case Id::Ok: return {{{-0.36f, -0.36f}, {0.36f, 0.36f}}, {{0.36f, -0.36f}, {-0.36f, 0.36f}}};
    case Id::Back: return joined({{0, -0.46f}, {0.45f, 0.32f}, {-0.45f, 0.32f}, {0, -0.46f}});
    case Id::L1: return word("L1", 0.9f);
    case Id::L2: return word("L2", 0.9f);
    case Id::R1: return word("R1", 0.9f);
    case Id::R2: return word("R2", 0.9f);
    case Id::Start: return word("START", 0.6f);
    case Id::Pause: return {{{-0.24f, -0.42f}, {-0.24f, 0.42f}}, {{0.24f, -0.42f}, {0.24f, 0.42f}}};
    case Id::Accel: // a pedal: wide at the top, with ribs
    case Id::Brake: {
        const float wide = id == Id::Accel ? 0.24f : 0.42f, high = id == Id::Accel ? 0.52f : 0.32f;
        m = joined({{-wide, -high}, {wide, -high}, {wide, high}, {-wide, high}, {-wide, -high}});
        for (const float y : {-high / 3, high / 3}) m.push_back({{-wide * 0.5f, y}, {wide * 0.5f, y}});
        return m;
    }
    case Id::SideBrake: // the warning lamp's sign: a P in a ring
        arc(m, {0, 0}, 0.55f, 0.55f, 0, 360);
        for (const PictureLine& l : word("P", 0.55f)) m.push_back(l);
        return m;
    case Id::ShiftUp: return joined({{-0.42f, 0.2f}, {0, -0.25f}, {0.42f, 0.2f}});
    case Id::ShiftDown: return joined({{-0.42f, -0.2f}, {0, 0.25f}, {0.42f, -0.2f}});
    case Id::View: // a camera
        m = joined({{-0.55f, -0.38f}, {0.2f, -0.38f}, {0.2f, 0.38f}, {-0.55f, 0.38f}, {-0.55f, -0.38f}});
        for (const PictureLine& l : joined({{0.2f, -0.1f}, {0.6f, -0.34f}, {0.6f, 0.34f}, {0.2f, 0.1f}})) m.push_back(l);
        return m;
    case Id::BackView: // round and back
        arc(m, {0, 0.05f}, 0.42f, 0.42f, -200, 20);
        for (const PictureLine& l : joined({{-0.66f, 0.0f}, {-0.4f, 0.32f}, {-0.12f, 0.04f}})) m.push_back(l);
        return m;
    case Id::Light:
    case Id::Passing: { // a lamp and its rays; the high beam's are level
        arc(m, {0.02f, 0}, 0.4f, 0.4f, -90, 90);
        m.push_back({{0.02f, -0.4f}, {0.02f, 0.4f}});
        const float fall = id == Id::Light ? 0.16f : 0;
        for (const float y : {-0.32f, 0.0f, 0.32f}) m.push_back({{-0.2f, y}, {-0.66f, y + fall}});
        return m;
    }
    case Id::DPad:
    case Id::Steer: break;
    }
    return m;
}

using Shade = std::function<void(PicturePoint, Ink&)>;

void lay_over(Ink& under, Ink ink, float share)
{
    const float a = ink.a * std::clamp(share, 0.0f, 1.0f), rest = under.a * (1 - a), whole = a + rest;
    if (whole <= 0) return;
    under = {(ink.r * a + under.r * rest) / whole, (ink.g * a + under.g * rest) / whole, (ink.b * a + under.b * rest) / whole, whole};
}

// `side`: the picture's half width in half heights. A pixel is `pixel` large there.
std::vector<u8> paint(int width, int height, float side, const Shade& shade)
{
    constexpr int kEach = 3; // points across a pixel
    if (width <= 0 || height <= 0) return {};
    std::vector<u8> rgba(4 * static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    std::size_t to = 0;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x, to += 4) {
            Ink sum{0, 0, 0, 0};
            for (int i = 0; i < kEach * kEach; ++i) {
                const float px = (static_cast<float>(x) + (static_cast<float>(i % kEach) + 0.5f) / kEach) / static_cast<float>(width);
                const float py = (static_cast<float>(y) + (static_cast<float>(i / kEach) + 0.5f) / kEach) / static_cast<float>(height);
                Ink ink{0, 0, 0, 0};
                shade({(2 * px - 1) * side, 2 * py - 1}, ink);
                sum = {sum.r + ink.r * ink.a, sum.g + ink.g * ink.a, sum.b + ink.b * ink.a, sum.a + ink.a};
            }
            if (sum.a <= 0) continue;
            for (std::size_t c = 0; c < 3; ++c) rgba[to + c] = static_cast<u8>(std::lround((c == 0 ? sum.r : c == 1 ? sum.g : sum.b) / sum.a));
            rgba[to + 3] = static_cast<u8>(std::lround(255 * sum.a / (kEach * kEach)));
        }
    return rgba;
}

constexpr float kEdge = 0.03f;   // free around a plate, so that its rim isn't cut
constexpr float kRimWide = 0.05f, kPen = 0.075f;

// How far a point is into the cross, as the distance to its edge.
float to_cross(PicturePoint p)
{
    constexpr float kArm = 0.34f;
    const float x = std::fabs(p.x), y = std::fabs(p.y);
    return std::min(std::max(x - 1, y - kArm), std::max(y - 1, x - kArm));
}

} // namespace

std::vector<u8> draw_touch_control(Id id, int width, int height, bool lit, u16 ways)
{
    if (id == Id::DPad) {
        const auto lights = [&](PicturePoint p) {
            if (std::max(std::fabs(p.x), std::fabs(p.y)) < 0.34f) return false;
            const u16 way = std::fabs(p.x) > std::fabs(p.y) ? (p.x < 0 ? kPadLeft : kPadRight) : (p.y < 0 ? kPadUp : kPadDown);
            return (ways & way) != 0;
        };
        std::vector<PictureLine> arrows;
        for (const auto& [x, y] : {std::pair{0.0f, -1.0f}, {0.0f, 1.0f}, {-1.0f, 0.0f}, {1.0f, 0.0f}}) {
            const PicturePoint tip{0.76f * x, 0.76f * y}, back{0.6f * x, 0.6f * y};
            for (const float s : {-0.15f, 0.15f}) arrows.push_back({tip, {back.x + s * y, back.y + s * x}});
        }
        return paint(width, height, 1, [&](PicturePoint p, Ink& ink) {
            p = {p.x * (1 + kEdge), p.y * (1 + kEdge)};
            const float edge = to_cross(p);
            if (edge > 0) return;
            lay_over(ink, lights(p) ? kPlateLit : kPlate, 1);
            if (edge > -kRimWide * 0.7f) lay_over(ink, kRim, 1);
            if (distance_to(arrows, p) < kPen / 2) lay_over(ink, kMark, 1);
        });
    }
    // The steering's track is a long pill; everything else has its own shape.
    const float side = id == Id::Steer ? 0.22f / 0.07f : id == Id::Start ? 0.085f / 0.045f : id == Id::L1 || id == Id::L2 || id == Id::R1 || id == Id::R2 ? 0.065f / 0.045f
        : id == Id::Pause || id == Id::View || id == Id::BackView || id == Id::Light || id == Id::Passing ? 0.055f / 0.045f : 1.0f;
    std::vector<PictureLine> mark = mark_of(id);
    if (id == Id::Steer)
        for (const float s : {-1.0f, 1.0f})
            for (const PictureLine& l : joined({{s * (side - 0.9f), -0.32f}, {s * (side - 0.55f), 0}, {s * (side - 0.9f), 0.32f}})) mark.push_back(l);
    const float pen = id == Id::Ok || id == Id::Back || id == Id::Accel || id == Id::Brake || id == Id::SideBrake || id == Id::ShiftUp || id == Id::ShiftDown ? kPen * 1.3f : kPen * 1.9f;
    const float rim = side > 1 ? kRimWide * 1.7f : kRimWide;
    return paint(width, height, side, [&](PicturePoint p, Ink& ink) {
        p = {p.x * (1 + kEdge), p.y * (1 + kEdge)};
        const float edge = to_plate(p, side);
        if (edge > 0) return;
        lay_over(ink, lit && id != Id::Steer ? kPlateLit : kPlate, 1);
        if (edge > -rim) lay_over(ink, kRim, 1);
        if (distance_to(mark, p) < pen / 2) lay_over(ink, kMark, 1);
    });
}

std::vector<u8> draw_steering_knob(int width, int height, bool lit)
{
    return paint(width, height, 1, [&](PicturePoint p, Ink& ink) {
        const float far = std::hypot(p.x, p.y) * (1 + kEdge);
        if (far > 1) return;
        lay_over(ink, lit ? Ink{200, 155, 25, 0.85f} : Ink{150, 150, 155, 0.6f}, 1);
        if (far > 1 - kRimWide * 1.4f) lay_over(ink, kRim, 1);
    });
}

} // namespace txrd2r
