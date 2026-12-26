#include "menu/touch_pictures.hpp"

#include "input/pad.hpp"
#include "menu/line_letters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numbers>
#include <optional>
#include <string_view>

namespace txrd2r {

namespace {

using Id = TouchControl::Id;

struct Ink {
    float r, g, b, a;
};
// The colours of the menus' square icons, their round buttons and the help bar's signs (option_pictures.cpp).
constexpr Ink kDark{35, 31, 32, 1}, kPlate{192, 192, 192, 1}, kGold{180, 137, 12, 1}, kPaleGold{186, 152, 66, 1}, kEdge{12, 12, 12, 1};
constexpr Ink kCrossBlue{38, 78, 158, 1}, kTriangleGreen{40, 116, 52, 1};

// Every picture is drawn in a space where a control is 1 high to each side of its middle. `kTouchMargin` more is for the shadow.
constexpr float kShadowRight = 0.05f, kShadowDown = 0.08f, kShadowStrength = 0.45f;

// How far a point is outside a box with round corners, negative inside.
float to_box(PicturePoint p, float x0, float y0, float x1, float y1, float radius = 0)
{
    const float x = std::max(x0 - p.x, p.x - x1) + radius, y = std::max(y0 - p.y, p.y - y1) + radius;
    return std::hypot(std::max(x, 0.0f), std::max(y, 0.0f)) + std::min(std::max(x, y), 0.0f) - radius;
}
bool in_box(PicturePoint p, float x0, float y0, float x1, float y1, float radius = 0) { return to_box(p, x0, y0, x1, y1, radius) <= 0; }
bool in_ring(PicturePoint p, float x, float y, float from, float to)
{
    const float far = std::hypot(p.x - x, p.y - y);
    return far >= from && far <= to;
}
bool in_shape(PicturePoint p, std::initializer_list<PicturePoint> corners)
{
    bool in = false;
    const PicturePoint* b = corners.end() - 1;
    for (const PicturePoint* a = corners.begin(); a < corners.end(); b = a++)
        if ((a->y > p.y) != (b->y > p.y) && p.x < (b->x - a->x) * (p.y - a->y) / (b->y - a->y) + a->x) in = !in;
    return in;
}
bool on_line(PicturePoint p, PicturePoint a, PicturePoint b, float pen) { return distance_to(PictureLine{a, b}, p) <= pen / 2; }

std::vector<PictureLine> word(std::string_view text, float high)
{
    const float unit = high / kLetterDown, wide = text_across(text) * unit;
    return text_lines(text, {-wide / 2, -high / 2}, unit, unit);
}


// The drawing on a square of the driving controls: dark shapes with a little gold, as on the menus' icons.
std::optional<Ink> drawing_at(Id id, PicturePoint p)
{
    switch (id) {
    case Id::Accel: // the pedal on its arm
        if (in_box(p, -0.36f, -0.5f, 0.36f, 0.76f, 0.1f)) {
            for (const float y : {-0.3f, -0.04f, 0.22f, 0.48f})
                if (in_box(p, -0.23f, y, 0.23f, y + 0.12f, 0.04f)) return kGold;
            return kDark;
        }
        if (in_shape(p, {{-0.04f, -0.92f}, {0.16f, -0.92f}, {0.1f, -0.48f}, {-0.1f, -0.48f}})) return kDark;
        return std::nullopt;
    case Id::Brake: { // a disc and its calliper
        const float turn = std::atan2(p.y, p.x);
        if (in_ring(p, 0, 0, 0.36f, 0.86f) && turn > -1.0f && turn < 0.45f) return in_ring(p, 0, 0, 0.42f, 0.8f) ? kGold : kDark;
        if (in_ring(p, 0, 0, 0.31f, 0.74f)) {
            for (int i = 0; i < 12; ++i) {
                const float a = (static_cast<float>(i) + 0.25f) * std::numbers::pi_v<float> / 6, far = i % 2 ? 0.62f : 0.46f;
                if (in_ring(p, far * std::cos(a), far * std::sin(a), 0, 0.05f)) return kPlate;
            }
            return kDark;
        }
        if (in_ring(p, 0, 0, 0, 0.25f)) return in_ring(p, 0, 0, 0.1f, 1) ? kDark : kPlate;
        return std::nullopt;
    }
    case Id::SideBrake: // the lever
        if (on_line(p, {0.56f, -0.6f}, {0.62f, -0.67f}, 0.17f)) return kGold;
        if (on_line(p, {-0.06f, -0.02f}, {0.44f, -0.48f}, 0.05f)) return kPlate;
        if (on_line(p, {-0.1f, 0.02f}, {0.48f, -0.52f}, 0.27f) || on_line(p, {-0.45f, 0.4f}, {0.1f, -0.13f}, 0.15f)) return kDark;
        if (in_shape(p, {{-0.7f, 0.62f}, {-0.52f, 0.2f}, {-0.2f, 0.16f}, {0.2f, 0.62f}})) return kDark;
        if (in_box(p, -0.8f, 0.6f, 0.7f, 0.74f, 0.05f)) return kDark;
        return std::nullopt;
    case Id::Light:
    case Id::Passing: { // a lamp and its rays; the high beam's are level
        if (p.x >= 0.06f && std::hypot((p.x - 0.06f) / 0.66f, p.y / 0.58f) <= 1)
            return p.x <= 0.2f && p.x >= 0.12f && std::fabs(p.y) < 0.44f ? kPlate : kDark;
        const float fall = id == Id::Light ? 0.2f : 0;
        for (const float y : {-0.45f, -0.15f, 0.15f, 0.45f})
            if (on_line(p, {-0.12f, y - fall / 2}, {-0.68f, y + fall / 2}, 0.13f)) return kGold;
        return std::nullopt;
    }
    case Id::Hazards: { // the warning triangle, one in the other
        const auto triangle = [&](float size) { return in_shape(p, {{0, 0.12f - 0.84f * size}, {0.86f * size, 0.12f + 0.6f * size}, {-0.86f * size, 0.12f + 0.6f * size}}); };
        if (triangle(0.3f)) return kGold;
        if (triangle(0.56f)) return kPlate;
        return triangle(1) ? std::optional(kDark) : std::nullopt;
    }
    case Id::View: // a film camera
        if (in_box(p, -0.76f, 0.24f, 0.3f, 0.36f)) return kGold;
        if (in_box(p, -0.76f, -0.12f, 0.3f, 0.56f, 0.08f) || in_shape(p, {{0.3f, 0.12f}, {0.76f, -0.14f}, {0.76f, 0.56f}, {0.3f, 0.32f}})) return kDark;
        for (const auto& [x, y, r] : {std::array{-0.5f, -0.36f, 0.25f}, {0.04f, -0.38f, 0.29f}})
            if (in_ring(p, x, y, 0, r)) return in_ring(p, x, y, 0, 0.09f) ? kPlate : kDark;
        return std::nullopt;
    case Id::BackView: // the mirror with the road behind
        if (in_box(p, -0.68f, -0.24f, 0.68f, 0.3f, 0.12f)) {
            if (std::fabs(p.x) <= 0.03f + 0.06f * (p.y + 0.24f)) return kGold;
            return std::fabs(p.x) <= 0.1f + 0.75f * (p.y + 0.24f) ? kDark : kPlate;
        }
        if (in_box(p, -0.82f, -0.38f, 0.82f, 0.44f, 0.22f) || in_box(p, -0.09f, -0.7f, 0.09f, -0.3f)) return kDark;
        return std::nullopt;
    case Id::Pause:
        return in_box(p, -0.42f, -0.52f, -0.12f, 0.52f) || in_box(p, 0.12f, -0.52f, 0.42f, 0.52f) ? std::optional(kDark) : std::nullopt;
    case Id::ShiftUp:
    case Id::ShiftDown:
        if (id == Id::ShiftDown) p.y = -p.y;
        if (in_shape(p, {{0, -0.7f}, {0.62f, -0.04f}, {-0.62f, -0.04f}}) || in_box(p, -0.27f, -0.05f, 0.27f, 0.3f)) return kDark;
        if (in_box(p, -0.27f, 0.4f, 0.27f, 0.6f)) return kGold;
        return std::nullopt;
    case Id::SteerLeft:
    case Id::SteerRight:
        if (id == Id::SteerRight) p.x = -p.x;
        if (in_shape(p, {{-0.76f, 0}, {-0.06f, -0.66f}, {-0.06f, 0.66f}}) || in_box(p, -0.08f, -0.27f, 0.24f, 0.27f)) return kDark;
        if (in_box(p, 0.33f, -0.27f, 0.48f, 0.27f) || in_box(p, 0.58f, -0.27f, 0.68f, 0.27f)) return kGold;
        return std::nullopt;
    default: return std::nullopt;
    }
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
    constexpr int kEach = 4; // points across a pixel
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

// How far a point is into the d-pad's cross, as the distance to its edge.
float to_cross(PicturePoint p)
{
    constexpr float kArm = 0.36f, kRound = 0.06f;
    return std::min(to_box(p, -1, -kArm, 1, kArm, kRound), to_box(p, -kArm, -1, kArm, 1, kRound));
}

// A plate over its soft shadow. `edge`: how far a point is outside it.
void plate(PicturePoint p, Ink& ink, Ink fill, const std::function<float(PicturePoint)>& edge, float rim)
{
    const float away = edge({p.x - kShadowRight, p.y - kShadowDown});
    lay_over(ink, {0, 0, 0, kShadowStrength}, 1 - (away + 0.05f) / 0.12f);
    const float at = edge(p);
    if (at > 0) return;
    ink = fill;
    if (at > -rim) lay_over(ink, kEdge, 1);
}

} // namespace

std::vector<u8> draw_touch_control(Id id, int width, int height, bool lit, u16 ways)
{
    if (width <= 0 || height <= 0) return {};
    const float all = static_cast<float>(width) / static_cast<float>(height) * (1 + kTouchMargin), side = all - kTouchMargin;
    const auto picture = [&](const auto& shade) {
        return paint(width, height, all / (1 + kTouchMargin), [&](PicturePoint p, Ink& ink) { shade(PicturePoint{p.x * (1 + kTouchMargin), p.y * (1 + kTouchMargin)}, ink); });
    };
    if (id == Id::DPad)
        return picture([&](PicturePoint p, Ink& ink) {
            const bool up = std::fabs(p.y) > std::fabs(p.x);
            const u16 way = up ? (p.y < 0 ? kPadUp : kPadDown) : (p.x < 0 ? kPadLeft : kPadRight);
            const float out = std::max(std::fabs(p.x), std::fabs(p.y)), across = std::min(std::fabs(p.x), std::fabs(p.y));
            plate(p, ink, (ways & way) && out > 0.36f ? kPaleGold : kPlate, to_cross, 0.03f);
            if (out >= 0.5f && out <= 0.82f && across <= (0.82f - out) * 0.75f) ink = kDark; // the arrows
        });
    if (id == Id::Steer)
        return picture([&](PicturePoint p, Ink& ink) {
            plate(p, ink, kPlate, [&](PicturePoint q) { return to_box(q, -side, -1, side, 1, 1); }, 0);
            const float x = std::fabs(p.x);
            if (in_shape({x, p.y}, {{side - 0.4f, 0}, {side - 1.0f, -0.5f}, {side - 1.0f, 0.5f}})) ink = kDark;
        });
    // The menus' buttons are round and turn gold inside, like the menus' own; those of driving are squares like the menus' icons.
    const bool round = id == Id::Ok || id == Id::Back || id == Id::L1 || id == Id::L2 || id == Id::R1 || id == Id::R2 || id == Id::Start || id >= Id::Smaller;
    if (round) {
        std::vector<PictureLine> mark;
        float pen = 0.2f;
        Ink ink_of_mark = kEdge;
        if (id == Id::Ok) {
            mark = {{{-0.38f, -0.38f}, {0.38f, 0.38f}}, {{0.38f, -0.38f}, {-0.38f, 0.38f}}};
            ink_of_mark = kCrossBlue;
        } else if (id == Id::Back) {
            mark = {{{0, -0.5f}, {0.47f, 0.32f}}, {{0.47f, 0.32f}, {-0.47f, 0.32f}}, {{-0.47f, 0.32f}, {0, -0.5f}}};
            ink_of_mark = kTriangleGreen;
        } else if (id == Id::Start) {
            mark = word("START", 0.6f);
        } else if (id == Id::Skip) {
            mark = word("SKIP", 0.6f);
        } else if (id >= Id::Smaller) {
            mark = word(id == Id::Smaller ? "-" : id == Id::Bigger ? "+" : id == Id::Done ? "DONE" : id == Id::Turn ? "TURN" : id == Id::Hide ? (ways ? "SHOW" : "HIDE") : ways ? "SURE" : "RESET",
                        id <= Id::Bigger ? 1.1f : 0.6f);
        } else {
            mark = word(id == Id::L1 ? "L1" : id == Id::L2 ? "L2" : id == Id::R1 ? "R1" : "R2", 0.84f);
            pen = 0.24f;
        }
        return picture([&](PicturePoint p, Ink& ink) {
            plate(p, ink, kPlate, [&](PicturePoint q) { return to_box(q, -side, -1, side, 1, 1); }, 0);
            if (lit && to_box(p, -side, -1, side, 1, 1) < -0.12f) ink = kGold;
            if (distance_to(mark, p) < pen / 2) ink = ink_of_mark;
        });
    }
    return picture([&](PicturePoint p, Ink& ink) {
        plate(p, ink, lit ? kPaleGold : kPlate, [&](PicturePoint q) { return to_box(q, -side, -1, side, 1); }, 0.045f);
        if (const auto drawn = drawing_at(id, p)) ink = *drawn;
    });
}

std::vector<u8> draw_steering_knob(int width, int height, bool lit)
{
    return paint(width, height, 1, [&](PicturePoint p, Ink& ink) {
        p = {p.x * (1 + kTouchMargin), p.y * (1 + kTouchMargin)};
        plate(p, ink, kDark, [](PicturePoint q) { return std::hypot(q.x, q.y) - 1; }, 0);
        const float far = std::hypot(p.x, p.y);
        if (far < 0.74f) ink = lit ? kGold : Ink{120, 120, 122, 1};
        if (far < 0.24f) ink = kDark;
    });
}

std::vector<u8> draw_lying_bar_picture()
{
    constexpr Ink kSand{192, 158, 112, 0.745f}, kThinSand{192, 158, 112, 0.5f}, kLetter{191, 191, 191, 1};
    constexpr float kEnd = 14, kRim = 2, kMiddle = kLyingBarHigh / 2.0f; // pixels
    constexpr float kAcross = 1.8f, kDown = 1.5f, kPen = 1.9f, kOutline = 1.3f;
    const auto letter = [](std::string_view text, float x) {
        return text_lines(text, {x - text_across(text) * kAcross / 2, kMiddle - kLetterDown * kDown / 2}, kAcross, kDown);
    };
    const auto start = letter("S", kEnd / 2), goal = letter("G", kLyingBarWide - kEnd / 2);
    return paint(kLyingBarWide, kLyingBarHigh, static_cast<float>(kLyingBarWide) / kLyingBarHigh, [&](PicturePoint p, Ink& ink) {
        p = {p.x * kMiddle + kLyingBarWide / 2.0f, (p.y + 1) * kMiddle};
        const float out = to_box(p, kEnd, 0, kLyingBarWide - kEnd, kLyingBarHigh);
        if (out <= 0) ink = out > -kRim ? kSand : kThinSand;
        const float away = std::min(distance_to(start, p), distance_to(goal, p)) - kPen / 2;
        if (away < kOutline) ink = away <= 0 ? kLetter : kEdge;
    });
}

} // namespace txrd2r
