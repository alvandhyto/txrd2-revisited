#include "menu/keyboard_picture.hpp"

#include "menu/line_letters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <string_view>

namespace txrd2r {

namespace {

constexpr int kWidth = kKeyboardPictureWidth, kHeight = kKeyboardPictureHeight;

// The style, measured in the game's drawings of the controller and the wheel (19,511 pictures 4 and 5): outlines two pixels
// wide and details one, from a warm grey at the top to a plain one at the bottom, over a soft shadow to the lower right.
constexpr float kOutline = 2, kDetail = 1;
constexpr float kTopColour[3] = {161, 150, 143}, kBottomColour = 190;
constexpr int kShadowRight = 3, kShadowDown = 5;
constexpr float kShadowSpread = 2, kShadowStrength = 0.4F;

// The keyboard's place in the picture.
constexpr float kLeft = 9, kRight = 243, kTop = 67, kBottom = 173;
constexpr float kKeysLeft = kLeft + 5, kKeysTop = kTop + 7;
constexpr float kKeyAcross = 14, kKeyDown = 13; // from one key to the next: square on a 4:3 screen
constexpr float kFirstRowGap = 4;               // under the function keys
constexpr float kCableMiddle = (kLeft + kRight) / 2, kCableTop = 30;

using Sheet = std::vector<float>; // how much of each pixel is covered

float& at(Sheet& s, int x, int y) { return s[static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)]; }

// Draws a line of the given width wherever `distance` to it is small.
template <typename Distance>
void stroke(Sheet& s, float pen, const Distance& distance)
{
    for (int y = 0; y < kHeight; ++y)
        for (int x = 0; x < kWidth; ++x) {
            const PicturePoint p{static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F};
            float& to = at(s, x, y);
            to = std::max(to, std::clamp(pen / 2 + 0.5F - distance(p), 0.0F, 1.0F));
        }
}

void lines(Sheet& s, float pen, const std::vector<PictureLine>& all)
{
    stroke(s, pen, [&](PicturePoint p) { return distance_to(all, p); });
}

// A box with round corners; the line lies inside its edges.
void box(Sheet& s, float pen, float x0, float y0, float x1, float y1, float radius)
{
    const float half = pen / 2, r = radius - half;
    stroke(s, pen, [&](PicturePoint p) {
        const float dx = std::max(x0 + radius - p.x, p.x - (x1 - radius)), dy = std::max(y0 + radius - p.y, p.y - (y1 - radius));
        const float out = std::hypot(std::max(dx, 0.0F), std::max(dy, 0.0F)) + std::min(std::max(dx, dy), 0.0F);
        return std::abs(out - r);
    });
}

enum class Mark : u8 { None, Up, Down, Left, Right, W, A, S, D, Space };

std::span<const std::string_view> marked(Mark mark)
{
    static constexpr std::string_view kUp[] = {"..##..", ".#..#.", "#....#", "######"};
    static constexpr std::string_view kDown[] = {"######", "#....#", ".#..#.", "..##.."};
    static constexpr std::string_view kToLeft[] = {"..##", ".#.#", "#..#", ".#.#", "..##"};
    static constexpr std::string_view kToRight[] = {"##..", "#.#.", "#..#", "#.#.", "##.."};
    static constexpr std::string_view kW[] = {"#...#", "#...#", "#.#.#", "#.#.#", ".#.#."};
    static constexpr std::string_view kA[] = {".##.", "#..#", "####", "#..#", "#..#"};
    static constexpr std::string_view kS[] = {".###", "#...", ".##.", "...#", "###."};
    static constexpr std::string_view kD[] = {"###.", "#..#", "#..#", "#..#", "###."};
    switch (mark) {
    case Mark::Up: return kUp;
    case Mark::Down: return kDown;
    case Mark::Left: return kToLeft;
    case Mark::Right: return kToRight;
    case Mark::W: return kW;
    case Mark::A: return kA;
    case Mark::S: return kS;
    case Mark::D: return kD;
    case Mark::None:
    case Mark::Space: break;
    }
    return {};
}

struct Key {
    float wide;
    Mark mark = Mark::None; // the keys that drive a car to begin with stand out, like the controller's buttons
};

void key(Sheet& s, float x, float y, const Key& k)
{
    const float x0 = std::round(x) + 1, y0 = y + 1, x1 = std::round(x + k.wide * kKeyAcross) - 1, y1 = y + kKeyDown - 1; // whole pixels
    box(s, k.mark == Mark::None ? kDetail : kOutline, x0, y0, x1, y1, 2.5F);
    // What is on it, pixel by pixel: there is only room for eight across and seven down.
    const std::span<const std::string_view> rows = marked(k.mark);
    if (rows.empty()) return;
    const int left = static_cast<int>((x0 + x1 - static_cast<float>(rows[0].size())) / 2);
    const int top = static_cast<int>((y0 + y1 - static_cast<float>(rows.size())) / 2);
    for (std::size_t row = 0; row < rows.size(); ++row)
        for (std::size_t i = 0; i < rows[row].size(); ++i)
            if (rows[row][i] == '#') at(s, left + static_cast<int>(i), top + static_cast<int>(row)) = 1;
}

void draw_keys(Sheet& s)
{
    // Sixteen keys' widths in each row.
    static const std::array<std::vector<Key>, 6> rows = {{
        {{1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}},
        {{1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {2}, {1}},
        {{1.5F}, {1}, {1, Mark::W}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1.5F}, {1}},
        {{1.75F}, {1, Mark::A}, {1, Mark::S}, {1, Mark::D}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {2.25F}, {1}},
        {{2.25F}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1}, {1.75F}, {1, Mark::Up}, {1}},
        {{1.25F}, {1.25F}, {1.25F}, {6.25F, Mark::Space}, {1}, {1}, {1}, {1, Mark::Left}, {1, Mark::Down}, {1, Mark::Right}},
    }};
    float y = kKeysTop;
    for (const std::vector<Key>& row : rows) {
        float x = kKeysLeft;
        for (const Key& k : row) {
            key(s, x, y, k);
            x += k.wide * kKeyAcross;
        }
        y += kKeyDown + (&row == rows.data() ? kFirstRowGap : 0);
    }
}

void draw_case(Sheet& s)
{
    box(s, kOutline, kLeft, kTop, kRight, kBottom, 8);
    // The edge of its front, under the keys.
    lines(s, kDetail, {{{kLeft + 2, kBottom - 8.5F}, {kRight - 2, kBottom - 8.5F}}});
    // The cable, cut off at the top, and where it goes in.
    const float x0 = kCableMiddle - 5, x1 = kCableMiddle + 5;
    lines(s, kOutline, {{{x0, kCableTop}, {x0, kTop - 9}}, {{x1, kCableTop}, {x1, kTop - 9}}});
    lines(s, kDetail, {{{x0, kCableTop}, {x0 + 3, kCableTop + 1}}, {{x0 + 3, kCableTop + 1}, {x0 + 7, kCableTop - 1}}, {{x0 + 7, kCableTop - 1}, {x1, kCableTop}}});
    box(s, kOutline, kCableMiddle - 9, kTop - 10, kCableMiddle + 9, kTop + 2, 3);
}

// Spread over the pixels around, first along the rows, then along the columns.
Sheet blurred(const Sheet& from)
{
    constexpr int kReach = 6;
    std::array<float, 2 * kReach + 1> share{};
    float sum = 0;
    for (int i = -kReach; i <= kReach; ++i) {
        const float d = static_cast<float>(i) / kShadowSpread;
        sum += share[static_cast<std::size_t>(i + kReach)] = std::exp(-d * d / 2);
    }
    const auto pass = [&](const Sheet& in, int dx, int dy) {
        Sheet out(in.size());
        for (int y = 0; y < kHeight; ++y)
            for (int x = 0; x < kWidth; ++x)
                for (int i = -kReach; i <= kReach; ++i) {
                    const int fx = x + i * dx, fy = y + i * dy;
                    if (fx < 0 || fy < 0 || fx >= kWidth || fy >= kHeight) continue;
                    at(out, x, y) += in[static_cast<std::size_t>(fy) * kWidth + static_cast<std::size_t>(fx)] * share[static_cast<std::size_t>(i + kReach)] / sum;
                }
        return out;
    };
    return pass(pass(from, 1, 0), 0, 1);
}

// The lines in their colours, over their shadow.
std::vector<u8> coloured(Sheet& drawn)
{
    Sheet soft = blurred(drawn);

    std::vector<u8> rgba(drawn.size() * 4);
    const auto byte = [](float v) { return static_cast<u8>(std::clamp(v + 0.5F, 0.0F, 255.0F)); };
    for (int y = 0; y < kHeight; ++y)
        for (int x = 0; x < kWidth; ++x) {
            const float line = at(drawn, x, y);
            const float shadow = x >= kShadowRight && y >= kShadowDown ? kShadowStrength * at(soft, x - kShadowRight, y - kShadowDown) : 0;
            const float alpha = line + shadow * (1 - line);
            if (alpha <= 0) continue;
            const float down = std::clamp((static_cast<float>(y) - kCableTop) / (kBottom - kCableTop), 0.0F, 1.0F);
            u8* to = &rgba[(static_cast<std::size_t>(y) * kWidth + static_cast<std::size_t>(x)) * 4];
            for (int c = 0; c < 3; ++c) to[c] = byte((kTopColour[c] + (kBottomColour - kTopColour[c]) * down) * line / alpha); // the shadow is black
            to[3] = byte(alpha * 255);
        }
    return rgba;
}

} // namespace

std::vector<u8> draw_keyboard_picture()
{
    Sheet drawn(static_cast<std::size_t>(kWidth) * kHeight);
    draw_case(drawn);
    draw_keys(drawn);
    return coloured(drawn);
}

std::vector<u8> draw_phone_picture()
{
    Sheet s(static_cast<std::size_t>(kWidth) * kHeight);
    box(s, kOutline, 14, 58, 238, 166, 15);  // the phone on its side
    box(s, kDetail, 20, 64, 232, 160, 10);   // its screen
    box(s, kDetail, 25, 100, 30, 124, 2.5F); // the cutout
    for (const float x : {64.0F, 98.0F}) { // the steering's buttons, with an arrow to their own side
        box(s, kOutline, x - 14, 120, x + 14, 148, 1.5F);
        const float to = x < 80 ? -1 : 1;
        lines(s, kOutline, {{{x + 6 * to, 134}, {x - 4 * to, 127}}, {{x - 4 * to, 127}, {x - 4 * to, 141}}, {{x - 4 * to, 141}, {x + 6 * to, 134}}});
    }
    box(s, kOutline, 184, 114, 218, 148, 1.5F); // the accelerator
    box(s, kDetail, 195, 120, 207, 142, 2);
    for (const float y : {126.0F, 131.0F, 136.0F}) lines(s, kDetail, {{{198, y}, {204, y}}});
    box(s, kDetail, 158, 128, 178, 148, 1.5F); // the brake
    for (const float x : {176.0F, 204.0F}) box(s, kDetail, x - 8, 70, x + 8, 82, 1.5F);
    lines(s, kDetail, {{{128, 78}, {112, 154}}, {{136, 78}, {150, 154}}, {{132, 84}, {132, 96}}, {{132, 106}, {132, 120}}}); // a road
    return coloured(s);
}

} // namespace txrd2r
