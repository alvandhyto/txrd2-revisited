#include "render/smaller_pictures.hpp"

#include <algorithm>
#include <array>

namespace txrd2r {
namespace {

// Half as large. Colours count by their alpha, so that nothing shows of what lies under the clear parts.
PlainPicture half(const PlainPicture& from)
{
    PlainPicture to{std::max(from.w / 2, 1u), std::max(from.h / 2, 1u), {}};
    to.rgba.resize(std::size_t{4} * to.w * to.h);
    for (u32 y = 0; y < to.h; ++y)
        for (u32 x = 0; x < to.w; ++x) {
            u32 colour[3]{}, plain[3]{}, alpha = 0;
            for (u32 k = 0; k < 4; ++k) {
                const u32 fx = std::min(2 * x + (k & 1), from.w - 1), fy = std::min(2 * y + (k >> 1), from.h - 1);
                const u8* p = &from.rgba[std::size_t{4} * (std::size_t{fy} * from.w + fx)];
                for (int c = 0; c < 3; ++c) colour[c] += u32{p[c]} * p[3], plain[c] += p[c];
                alpha += p[3];
            }
            u8* out = &to.rgba[std::size_t{4} * (std::size_t{y} * to.w + x)];
            for (int c = 0; c < 3; ++c) out[c] = static_cast<u8>(alpha ? (colour[c] + alpha / 2) / alpha : (plain[c] + 2) / 4);
            out[3] = static_cast<u8>((alpha + 2) / 4);
        }
    return to;
}

constexpr u32 kHalf = 127; // alpha above it is drawn

// By alpha, how much of a picture has more than that.
std::array<float, 256> shares_above(const PlainPicture& p)
{
    std::array<std::size_t, 256> texels{};
    for (std::size_t i = 3; i < p.rgba.size(); i += 4) ++texels[p.rgba[i]];
    std::array<float, 256> share{};
    std::size_t above = 0;
    for (std::size_t a = texels.size(); a-- > 0; above += texels[a]) share[a] = static_cast<float>(above) / static_cast<float>(p.rgba.size() / 4);
    return share;
}

// The alpha above which as much is left as `wanted`, the nearest to half.
u32 cut_for(const PlainPicture& p, float wanted)
{
    constexpr u32 kLeast = 16, kMost = 254;
    const auto share = shares_above(p);
    u32 cut = kHalf;
    while (cut > kLeast && share[cut] < wanted) --cut;
    while (cut < kMost && share[cut] > wanted && share[cut + 1] >= wanted) ++cut;
    return cut;
}

// Moves alpha `cut` to half and leaves 0 and 255 where they are: what is solid has to stay solid, or the test fails in the
// middle of it.
void move_to_half(PlainPicture& p, u32 cut)
{
    for (std::size_t i = 3; i < p.rgba.size(); i += 4) {
        const u32 a = p.rgba[i];
        p.rgba[i] = static_cast<u8>(a == 255 ? a : a <= cut ? a * kHalf / cut : kHalf + 1 + (a - cut) * (255 - kHalf - 1) / (255 - cut));
    }
}

} // namespace

std::vector<PlainPicture> smaller_pictures(const PlainPicture& whole, u32 count, bool cut_out)
{
    const float share = cut_out ? shares_above(whole)[kHalf] : 0;
    std::vector<PlainPicture> made, averages;
    for (u32 i = 0; i < count; ++i) {
        averages.push_back(half(i ? averages.back() : whole));
        made.push_back(averages.back());
        if (share > 0 && share < 1) move_to_half(made.back(), cut_for(made.back(), share));
    }
    return made;
}

} // namespace txrd2r
