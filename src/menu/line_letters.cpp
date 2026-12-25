#include "menu/line_letters.hpp"

#include <algorithm>
#include <cmath>

namespace txrd2r {

namespace {

// ---- the letters: lines through points of a grid 4 wide and 6 high, "xy" each; a space lifts the pen ----

struct Glyph {
    char c;
    const char* lines;
};
constexpr Glyph kGlyphs[] = {
    {'A', "0602204246 0444"}, {'B', "00063645443303 3342413000"}, {'C', "4130100105163645"}, {'D', "00062644422000"},
    {'E', "40000646 0333"}, {'F', "400006 0333"}, {'G', "413010010516364543 4323"}, {'H', "0006 4046 0343"},
    {'I', "2026 1030 1636"}, {'J', "4045361605"}, {'K', "0006 400346"}, {'L', "000646"}, {'M', "0600234046"},
    {'N', "06004640"}, {'O', "100105163645413010"}, {'P', "06003041423303"}, {'Q', "100105163645413010 2446"},
    {'R', "06003041423303 2346"}, {'S', "4130100102133344453616 1605"}, {'T', "0040 2026"}, {'U', "000516364540"},
    {'V', "002640"}, {'W', "0016233640"}, {'X', "0046 4006"}, {'Y', "002340 2326"}, {'Z', "00400646"},
    {'0', "100105163645413010 1432"}, {'1', "112026 1636"}, {'2', "01103041420646"}, {'3', "0110304142331333444536 361605"},
    {'4', "36300444"}, {'5', "400003334445361605"}, {'6', "4130100105163645443303"}, {'7', "004016"},
    {'8', "103041423313020110 1304051636454433"}, {'9', "43130201103041453616 1605"}, {'-', "1333"}, {'+', "0343 2125"},
    {'*', "2125 0244 0442"}, {'/', "0640"}, {'\\', "0046"}, {'.', "2626"}, {',', "2517"}, {';', "2222 2517"},
    {'\'', "2022"}, {'`', "1021"}, {'[', "30101636"}, {']', "10303616"}, {'=', "0242 0444"}, {'?', "01103041422324 2626"},
    {'k', "0006 4204 1446"}, {'m', "0206 0312223336 3342526366"}, {'h', "0006 0312324346"},
};
// The arrows' lines fill the same grid.
constexpr Glyph kArrows[] = {{'<', "0343 210325"}, {'>', "0343 214325"}, {'^', "2026 022042"}, {'_', "2026 042644"}};

const char* lines_of(char c, bool arrow)
{
    if (arrow) {
        for (const Glyph& g : kArrows)
            if (g.c == c) return g.lines;
        return "";
    }
    for (const Glyph& g : kGlyphs)
        if (g.c == c) return g.lines;
    return "";
}

float across_of(char c) { return c == 'm' ? 6.0F : c == '.' ? 1.0F : 4.0F; }

} // namespace

float text_across(std::string_view text)
{
    float sum = text.empty() ? 0 : kLetterGap * static_cast<float>(text.size() - 1);
    for (const char c : text) sum += across_of(c);
    return sum;
}

std::vector<PictureLine> text_lines(std::string_view text, PicturePoint corner, float across, float down, float slant, bool arrows)
{
    std::vector<PictureLine> out;
    float left = corner.x;
    for (const char c : text) {
        const float x0 = c == '.' ? left - 1.5F * across : left; // the point stands at 2 in its grid
        std::vector<PicturePoint> stroke;
        const auto put = [&] {
            for (std::size_t k = 0; k < stroke.size(); ++k) out.push_back({stroke[k ? k - 1 : 0], stroke[k]});
            stroke.clear();
        };
        for (const char* p = lines_of(c, arrows); *p; ++p) {
            if (*p == ' ') {
                put();
            } else {
                const float x = static_cast<float>(*p - '0');
                const float y = static_cast<float>(*++p - '0');
                stroke.push_back({x0 + x * across + (kLetterDown - y) * down * slant, corner.y + y * down});
            }
        }
        put();
        left += (across_of(c) + kLetterGap) * across;
    }
    return out;
}

float distance_to(const PictureLine& line, PicturePoint p)
{
    const auto& [a, b] = line;
    const float dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
    const float t = length > 0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / length, 0.0F, 1.0F) : 0;
    return std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy);
}

float distance_to(const std::vector<PictureLine>& lines, PicturePoint p)
{
    float near = 1e9F;
    for (const PictureLine& l : lines) near = std::min(near, distance_to(l, p));
    return near;
}

} // namespace txrd2r
