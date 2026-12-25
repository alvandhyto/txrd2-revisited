#include "game/course_echo.hpp"

#include "disc/exe_image.hpp"

#include <algorithm>
#include <utility>

namespace txrd2r {

namespace {

constexpr u32 kStretchesOfRow3 = 0x3BFFB0, kStretchesOfRow15 = 0x3BFFC0; // pairs of places, a pair of zeros at the end
constexpr int kMostStretches = 8;
constexpr int kStep = 511;

} // namespace

std::vector<EchoStretch> echo_stretches(const ExeImage& exe, int row)
{
    std::vector<EchoStretch> out;
    if (row != 3 && row != 15) return out;
    u32 at = row == 3 ? kStretchesOfRow3 : kStretchesOfRow15;
    const auto place = [](u32 w) { return CoursePlace{static_cast<i16>(w & 0xFFFF), static_cast<i16>(w >> 16)}; };
    for (int i = 0; i < kMostStretches; ++i, at += 8) {
        const auto from = exe.word(at), to = exe.word(at + 4);
        if (!from || !to || (*from == 0 && *to == 0)) break;
        out.push_back({place(*from), place(*to)});
    }
    return out;
}

std::optional<int> CarEcho::frame(bool inside)
{
    const int before = std::exchange(level_, std::clamp(level_ + (inside ? kStep : -kStep), 0, kMostLevel));
    return before != level_ ? std::optional(level_) : std::nullopt;
}

std::optional<int> CarEcho::stop()
{
    return std::exchange(level_, 0) != 0 ? std::optional(0) : std::nullopt;
}

} // namespace txrd2r
