#include "menu/key_pictures.hpp"

#include "input/key_bindings.hpp"
#include "input/pad.hpp"
#include "menu/line_letters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace txrd2r {

namespace {

constexpr float kPen = 1.15F; // the width of a line, in the letters' grid

using Point = PicturePoint;

struct Name {
    std::string text;
    bool arrow = false;
    float width() const { return text_across(text); } // in grid units
};

Name name_of(u32 key, bool in_full)
{
    std::string s = in_full ? key_name(key) : key_short_name(key);
    const std::string few = key_short_name(key);
    if (!few.empty() && few[0] == '\x1') return {few.substr(1), true}; // an arrow says it better than its name
    return {std::move(s), false};
}

constexpr float kLetterShare = 0.53F; // of the key's height
constexpr float kSide = 3;            // beside the name, in screen units

float letter_size(int height) { return kLetterShare * static_cast<float>(height) / kLetterDown; }

// Distance outside a rectangle with round corners; negative inside.
float outside(Point p, float x0, float y0, float x1, float y1, float radius)
{
    const float dx = std::max({x0 + radius - p.x, p.x - (x1 - radius), 0.0F});
    const float dy = std::max({y0 + radius - p.y, p.y - (y1 - radius), 0.0F});
    if (dx > 0 || dy > 0) return std::hypot(dx, dy) - radius;
    return std::max({x0 - p.x, p.x - x1, y0 - p.y, p.y - y1});
}

struct Paint {
    float r = 0, g = 0, b = 0, a = 0;
    void over(float cr, float cg, float cb, float share)
    {
        const float s = std::clamp(share, 0.0F, 1.0F), whole = s + a * (1 - s);
        if (whole <= 0) return;
        r = (cr * s + r * a * (1 - s)) / whole;
        g = (cg * s + g * a * (1 - s)) / whole;
        b = (cb * s + b * a * (1 - s)) / whole;
        a = whole;
    }
};

// ---- where the game's pictures show a button ----

constexpr u16 kOk = kPadCross | kPadCircle, kBack = kPadTriangle | kPadSquare;

constexpr ButtonSpot kPillLeft[] = {{0, 0, 32, 24, kPadR1, false}};
constexpr ButtonSpot kPillRight[] = {{104, 0, 32, 24, kPadR1, false}};
constexpr ButtonSpot kOkPill[] = {{0, 0, 64, 24, kOk, false}};
constexpr ButtonSpot kOkPillLow[] = {{0, 3, 64, 25, kOk, false}};
constexpr ButtonSpot kBarSelect[] = {{0, 0, 56, 15, kPadSelect, false}};
constexpr ButtonSpot kBarOk[] = {{0, 0, 27, 15, kOk, false}};
constexpr ButtonSpot kBarCancel[] = {{2, 0, 27, 15, kBack, false}};
constexpr ButtonSpot kHelpR1[] = {{16, 0, 20, 16, kPadR1, false}};
constexpr ButtonSpot kColourCircle[] = {{123, 0, 16, 16, kPadCircle, false}};
constexpr ButtonSpot kColourCross[] = {{123, 0, 16, 16, kPadCross, false}};
constexpr ButtonSpot kColourDot[] = {{113, 0, 15, 16, kPadCircle, false}};
constexpr ButtonSpot kL2R2[] = {{18, 7, 22, 16, kPadL2, false}, {56, 7, 22, 16, kPadR2, false}};
constexpr ButtonSpot kSheetCategory[] = {{18, 4, 21, 16, kPadL1, true}, {177, 4, 21, 16, kPadR1, true}};
constexpr ButtonSpot kStart[] = {{0, 0, 38, 24, kPadStart, false}};
constexpr ButtonSpot kBackL1[] = {{16, 0, 20, 16, kPadL1, false}};
constexpr ButtonSpot kNextR1[] = {{48, 0, 20, 16, kPadR1, false}};
constexpr ButtonSpot kPageDown[] = {{7, 0, 21, 16, kPadR2, false}};
constexpr ButtonSpot kPageUp[] = {{20, 0, 21, 16, kPadL2, false}};
constexpr ButtonSpot kPageUpLeft[] = {{9, 0, 21, 16, kPadL2, false}};
constexpr ButtonSpot kBackThread[] = {{11, 0, 21, 16, kPadL2, false}};
constexpr ButtonSpot kNextThread[] = {{10, 0, 22, 16, kPadR2, false}};
constexpr ButtonSpot kL1R1[] = {{18, 3, 23, 17, kPadL1, false}, {41, 3, 24, 17, kPadR1, false}};
constexpr ButtonSpot kBackMail[] = {{17, 0, 21, 16, kPadL2, false}};
constexpr ButtonSpot kNextMail[] = {{9, 0, 21, 16, kPadR2, false}};
constexpr ButtonSpot kModeR1[] = {{13, 1, 23, 17, kPadR1, false}};
constexpr ButtonSpot kModeR2[] = {{13, 1, 23, 17, kPadR2, false}};
constexpr ButtonSpot kUpR1Help[] = {{22, 9, 21, 16, kPadR1, false}};
constexpr ButtonSpot kGearL1R1[] = {{19, 0, 21, 16, kPadL1, false}, {154, 0, 21, 16, kPadR1, false}};
constexpr ButtonSpot kBlueL1R1[] = {{12, 0, 20, 16, kPadL1, true}, {128, 0, 20, 16, kPadR1, true}};
constexpr ButtonSpot kPaleL1R1[] = {{15, 0, 21, 15, kPadL1, false}, {141, 0, 21, 15, kPadR1, false}};
constexpr ButtonSpot kPaleL2R2[] = {{14, 0, 21, 16, kPadL2, false}, {98, 0, 21, 16, kPadR2, false}};
constexpr ButtonSpot kNextAreaL2[] = {{0, 0, 22, 16, kPadL2, false}};
constexpr ButtonSpot kNextAreaR2[] = {{0, 0, 22, 16, kPadR2, false}};
constexpr ButtonSpot kCurveL2R2[] = {{63, 0, 21, 16, kPadL2, true}, {63, 96, 21, 16, kPadR2, true}};
constexpr ButtonSpot kPaleCurveL2R2[] = {{7, 14, 20, 16, kPadL2, false}, {7, 48, 20, 16, kPadR2, false}};
constexpr ButtonSpot kStickerKeys[] = {
    {0, 0, 50, 16, kOk, false}, {0, 16, 50, 16, kPadTriangle, false}, {0, 32, 50, 16, kPadSquare, false}, {0, 48, 50, 16, kPadStart, false}};

struct Shown {
    u32 entry;
    u16 picture;
    std::span<const ButtonSpot> spots;
};
constexpr Shown kShown[] = {
    {19116, 1, kBarSelect},     {19116, 2, kBarOk},         {19116, 3, kBarCancel},     {19117, 1, kBarSelect},
    {19117, 2, kBarOk},         {19117, 3, kBarCancel},
    {19303, 0, kPillLeft},      {19306, 0, kSheetCategory}, {19306, 4, kL2R2},          {19309, 2, kColourCircle},
    {19309, 3, kColourCross},   {19310, 2, kColourCircle},  {19310, 3, kColourCross},   {19312, 3, kBarSelect},
    {19312, 4, kBarOk},         {19312, 5, kBarCancel},     {19317, 1, kOkPill},        {19325, 21, kOkPill},
    {19325, 22, kStart},        {19325, 26, kBackL1},       {19325, 27, kNextR1},       {19342, 0, kPillLeft},
    {19345, 4, kHelpR1},        {19346, 0, kHelpR1},        {19352, 0, kOkPillLow},     {19380, 0, kPageDown},
    {19380, 1, kPageUp},        {19381, 0, kPageDown},      {19381, 1, kBackThread},    {19381, 2, kNextThread},
    {19381, 3, kPageUp},        {19382, 0, kPageDown},      {19382, 1, kPageUp},        {19387, 1, kL1R1},
    {19392, 8, kPageDown},      {19392, 9, kPageUpLeft},    {19393, 8, kPageDown},      {19393, 9, kPageUpLeft},
    {19399, 4, kPillLeft},      {19401, 1, kOkPill},        {19401, 4, kPillLeft},      {19401, 7, kBackMail},
    {19401, 8, kNextMail},      {19409, 1, kPillLeft},      {19427, 9, kModeR1},        {19427, 11, kModeR2},
    {19427, 12, kModeR1},       {19454, 5, kUpR1Help},      {19454, 11, kOkPill},       {19458, 2, kUpR1Help},
    {19469, 0, kHelpR1},        {19470, 0, kHelpR1},        {19471, 0, kHelpR1},        {19488, 0, kHelpR1},
    {19518, 3, kPillLeft},      {19518, 4, kPillRight},     {19519, 0, kPillLeft},      {19526, 2, kGearL1R1},
    {19526, 3, kPaleCurveL2R2}, {19528, 8, kCurveL2R2},     {19528, 12, kBlueL1R1},     {19534, 0, kPillLeft},
    {19540, 16, kPillLeft},     {19540, 18, kPageDown},     {19540, 19, kPageUpLeft},   {19544, 6, kPageDown},
    {19544, 7, kPageUpLeft},    {19547, 3, kPillLeft},      {19547, 8, kPageDown},      {19547, 9, kPageUpLeft},
    {19549, 2, kOkPill},        {19551, 10, kOkPill},       {19552, 9, kOkPill},        {19557, 4, kPillLeft},
    {19583, 1, kBarSelect},     {19583, 2, kBarOk},         {19583, 3, kBarCancel},     {19584, 1, kBarSelect},
    {19584, 2, kBarOk},         {19584, 3, kBarCancel},     {19613, 0, kPillLeft},      {19617, 1, kPageDown},
    {19617, 2, kPageUpLeft},    {19660, 5, kPaleL1R1},      {19660, 6, kPaleL2R2},      {19660, 7, kColourDot},
    {19660, 9, kStickerKeys},   {19664, 1, kHelpR1},        {19666, 2, kNextAreaL2},    {19666, 3, kNextAreaR2},
    {19697, 0, kHelpR1},
};

} // namespace

std::span<const ButtonSpot> button_spots(u32 entry, u32 picture)
{
    const auto it = std::lower_bound(std::begin(kShown), std::end(kShown), std::pair(entry, picture),
                                     [](const Shown& s, const auto& want) { return std::pair(s.entry, u32{s.picture}) < want; });
    return it != std::end(kShown) && it->entry == entry && it->picture == picture ? it->spots : std::span<const ButtonSpot>{};
}

int key_width(u32 key, int height)
{
    const Name name = name_of(key, true);
    return std::max(height, static_cast<int>(std::ceil(name.width() * letter_size(height) + 2 * kSide + 2)));
}

std::vector<u8> draw_key(u32 key, int width, int height)
{
    if (width <= 0 || height <= 0) return {};
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    const float room = w - 2 * kSide + 1, size = letter_size(height);
    Name name = name_of(key, true);
    if (name.width() * size > room / 0.8F) name = name_of(key, false);
    const float down = size, across = std::min(size, room / std::max(name.width(), 1.0F));
    const float left = (w - name.width() * across) / 2, top = (h - 1.5F - kLetterDown * down) / 2;
    const float pen = kPen * std::min(size, (size + across) / 2) / 2;

    const std::vector<PictureLine> lines = text_lines(name.text, {left, top}, across, down, 0, name.arrow);

    const float radius = std::min(3.0F, h / 5);
    std::vector<u8> rgba(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const Point p{static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F};
            const auto cover = [](float d) { return 0.5F - d; };
            Paint c;
            c.over(56, 58, 66, cover(outside(p, 0.25F, 0.25F, w - 0.25F, h - 0.25F, radius)));         // rim
            c.over(138, 139, 144, cover(outside(p, 1.25F, 1.25F, w - 1.25F, h - 1.25F, radius - 1)));  // its front
            const float light = 226 - 26 * p.y / h;
            c.over(light, light, light, cover(outside(p, 1.25F, 1.25F, w - 1.25F, h - 3, radius - 1))); // its top
            c.over(40, 42, 58, cover(distance_to(lines, p) - pen));
            u8* to = &rgba[(static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 4];
            const auto byte = [](float v) { return static_cast<u8>(std::clamp(v + 0.5F, 0.0F, 255.0F)); };
            to[0] = byte(c.r);
            to[1] = byte(c.g);
            to[2] = byte(c.b);
            to[3] = byte(c.a * 255);
        }
    return rgba;
}

} // namespace txrd2r
