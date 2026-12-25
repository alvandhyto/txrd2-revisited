#include "menu/metric_pictures.hpp"

#include "menu/line_letters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <numbers>
#include <string>

namespace txrd2r {

namespace {

struct Colour {
    float r = 0, g = 0, b = 0;
};

// A picture to paint on.
class Canvas {
public:
    Canvas(u32 width, u32 height, std::vector<u8>& rgba) : width_(static_cast<int>(width)), height_(static_cast<int>(height)), rgba_(rgba) {}
    int width() const { return width_; }
    int height() const { return height_; }
    u8* at(int x, int y) const { return &rgba_[4 * (static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x))]; }

    void over(int x, int y, Colour c, float share) const
    {
        const float s = std::clamp(share, 0.0F, 1.0F);
        if (s <= 0) return;
        u8* to = at(x, y);
        const float a = static_cast<float>(to[3]) / 255, whole = s + a * (1 - s);
        const auto mix = [&](u8 old, float fresh) {
            return static_cast<u8>(std::lround(std::clamp((fresh * s + static_cast<float>(old) * a * (1 - s)) / whole, 0.0F, 255.0F)));
        };
        to[0] = mix(to[0], c.r);
        to[1] = mix(to[1], c.g);
        to[2] = mix(to[2], c.b);
        to[3] = static_cast<u8>(std::lround(255 * whole));
    }
    // Lines `pen` pixels wide, on an edge `rim` wide in another colour.
    void draw(const std::vector<PictureLine>& lines, Colour c, float pen, float rim = 0, Colour edge = {}) const
    {
        for (int y = 0; y < height_; ++y)
            for (int x = 0; x < width_; ++x) {
                const float d = distance_to(lines, {static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F}) - pen / 2;
                if (rim > 0) over(x, y, edge, 0.5F + rim - d);
                over(x, y, c, 0.5F - d);
            }
    }
    // Light around lines.
    void glow(const std::vector<PictureLine>& lines, Colour c) const
    {
        for (int y = 0; y < height_; ++y)
            for (int x = 0; x < width_; ++x)
                over(x, y, c, 0.5F - distance_to(lines, {static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F}) / 6);
    }
    // The strongest colour in a rectangle.
    Colour brightest(int x0, int y0, int x1, int y1) const
    {
        int most = -1;
        Colour out;
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const u8* p = at(x, y);
                const int light = (p[0] + p[1] + p[2]) * p[3];
                if (light > most) most = light, out = {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
            }
        return out;
    }

private:
    int width_, height_;
    std::vector<u8>& rgba_;
};

// The letters' nought has a line through it, for the keys; the game's figures have not.
std::string figures_of(int n)
{
    std::string s = std::to_string(n);
    std::ranges::replace(s, '0', 'O');
    return s;
}

// ---- signs: a unit by itself ----

struct Sign {
    u32 entry;
    u32 picture;
    int x, y, w, h;        // what goes away
    const char* text;      // what comes, by its left side
    float left, top, wide, high; // where, in pixels
    int mirror;            // twice the middle of the disc behind it, whose other side fills the gap; 0 for none
};
constexpr Sign kSigns[] = {
    {19077, 31, 170, 95, 30, 13, "km/h", 172, 97.5F, 25.5F, 7.5F, 288},
    {19077, 32, 82, 95, 30, 13, "km/h", 84, 97.5F, 25.5F, 7.5F, 112},
    {19081, 2, 26, 15, 22, 17, "km", 26.5F, 18, 14.5F, 8, 0},
    {19086, 10, 0, 0, 32, 32, "km", 6, 10, 18, 9.5F, 0},
    {19086, 11, 0, 0, 32, 32, "m", 4.5F, 10, 11, 9.5F, 0},
    {19087, 3, 0, 0, 16, 16, "m", 3, 2.5F, 9, 8, 0},
};

void redraw(const Canvas& to, const Sign& s)
{
    const Colour fill = to.brightest(s.x, s.y, s.x + s.w, s.y + s.h);
    for (int y = s.y; y < s.y + s.h; ++y)
        for (int x = s.x; x < s.x + s.w; ++x) {
            const int other = s.mirror - 1 - x;
            if (s.mirror && other >= 0 && other < to.width()) std::copy_n(to.at(other, y), 4, to.at(x, y));
            else std::fill_n(to.at(x, y), 4, u8{0});
        }
    to.draw(text_lines(s.text, {s.left, s.top}, s.wide / text_across(s.text), s.high / kLetterDown), fill, 1.9F, 1.2F);
}

// ---- the sheets of the courses: how long and how high ----

constexpr u32 kSheets[] = {19413, 19645, 19663};
struct Way {
    float km;
    int metres;
};
// In the order of the pictures. The lengths are the game's own tables' (frontend.md §26.4), the heights those that the
// pictures have in yards, which differ from the tables in two courses.
constexpr Way kWays[] = {{4.11F, 238}, {6.55F, 465}, {7.99F, 454}, {5.70F, 410}, {3.54F, 263}, {3.43F, 313}, {5.08F, 344}, {7.05F, 401}, {11.44F, 622}, {6.06F, 412},
                         {7.36F, 154}, {1.53F, 153}, {1.08F, 20},  {1.76F, 107}, {1.99F, 90},  {1.09F, 30},  {2.33F, 121}, {2.63F, 77},  {1.44F, 59}};

void redraw_sheet(const Canvas& to, const Way& way)
{
    constexpr int kLeft = 83, kRight = 140;
    for (int y = 0; y < to.height(); ++y)
        for (int x = kLeft; x < std::min(kRight, to.width()); ++x) std::fill_n(to.at(x, y), 4, u8{0});
    const int hundredths = static_cast<int>(std::lround(way.km * 100));
    const std::string length = figures_of(hundredths / 100) + "." + figures_of(hundredths / 10 % 10) + figures_of(hundredths % 10);
    const auto write = [&](const std::string& number, const char* unit, float top) {
        constexpr float kAcross = 1.15F, kDown = 7.2F / kLetterDown;
        const PicturePoint corner{85.8F, top};
        to.draw(text_lines(number, corner, kAcross, kDown), {}, 2.2F);
        to.draw(text_lines(unit, {corner.x + (text_across(number) + 3) * kAcross, top}, kAcross, kDown), {}, 2.0F);
    };
    write(length, "km", 2);
    write(figures_of(way.metres), "m", 18);
}

// ---- the speedometer ----

constexpr u32 kFirstDial = 19187; // four by day and four by night
constexpr float kLeast = -181, kMost = 40; // degrees from straight up, as its needle goes (race_hud.md §2)

void redraw_dial(const Canvas& to, float top, bool night)
{
    constexpr float kMiddle = 56;
    // The maker's name stays, and at night the light in the middle.
    const auto stays = [](float x, float y) {
        return (x >= 32 && x < 88 && y >= 72 && y < 86) || (x >= 45 && x < 62 && y >= 86 && y < 88.5F) || std::hypot(x - kMiddle, y - kMiddle) < 20;
    };
    const Colour bright = to.brightest(0, 0, to.width(), 24), dim = to.brightest(43, 29, 69, 34);
    for (int y = 0; y < to.height(); ++y)
        for (int x = 0; x < to.width(); ++x)
            if (!stays(static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F) || y < 36) std::fill_n(to.at(x, y), 4, u8{0});

    const auto spot = [&](float kmh, float radius) {
        const float turn = (kLeast + (kMost - kLeast) * kmh / top) * std::numbers::pi_v<float> / 180;
        return PicturePoint{kMiddle + radius * std::sin(turn), kMiddle - radius * std::cos(turn)};
    };
    std::vector<PictureLine> small, large, figures;
    for (int kmh = 0; static_cast<float>(kmh) <= top; kmh += 10) {
        const auto v = static_cast<float>(kmh);
        if (kmh % 20) {
            small.push_back({spot(v, 47.5F), spot(v, 48)});
            continue;
        }
        large.push_back({spot(v, kmh % 40 ? 46.0F : 44.0F), spot(v, 48)});
        // The two that go furthest have a figure at every other one, so that those at the top don't meet.
        if (kmh % (top < 400 ? 40 : 80) && v < top) continue;
        constexpr float kAcross = 0.72F, kDown = 0.95F, kSlant = 0.2F;
        const std::string text = figures_of(kmh);
        const float wide = text_across(text) * kAcross, high = kLetterDown * kDown;
        const PicturePoint at = spot(v, 36.5F + (kmh == 0 ? 2.0F : 0.0F));
        const auto lines = text_lines(text, {at.x - wide / 2 - high * kSlant / 2, at.y - high / 2}, kAcross, kDown, kSlant);
        figures.insert(figures.end(), lines.begin(), lines.end());
    }
    if (night) {
        std::vector<PictureLine> lit = large;
        lit.insert(lit.end(), figures.begin(), figures.end());
        to.glow(lit, dim);
    }
    to.draw(small, dim, 1.4F);
    to.draw(large, bright, 1.5F);
    to.draw(figures, bright, 1.15F);
    to.draw(text_lines("km/h", {43, 30}, 25.0F / text_across("km/h"), 7.5F / kLetterDown), dim, 1.2F);
}

} // namespace

bool make_metric(u32 entry, u32 picture, u32 width, u32 height, std::vector<u8>& rgba)
{
    if (rgba.size() != std::size_t{4} * width * height) return false;
    const Canvas to(width, height, rgba);
    for (const Sign& s : kSigns)
        if (s.entry == entry && s.picture == picture) {
            if (s.x + s.w > to.width() || s.y + s.h > to.height()) return false;
            redraw(to, s);
            return true;
        }
    if (std::ranges::find(kSheets, entry) != std::end(kSheets) && picture < std::size(kWays) && width == 160 && height == 32) {
        redraw_sheet(to, kWays[picture]);
        return true;
    }
    if (entry >= kFirstDial && entry < kFirstDial + 8 && picture == 0 && width == 112 && height == 112) {
        redraw_dial(to, kMetricTopSpeeds[(entry - kFirstDial) % 4], entry >= kFirstDial + 4);
        return true;
    }
    return false;
}

} // namespace txrd2r
