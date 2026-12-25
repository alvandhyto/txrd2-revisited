#include "audio/echo.hpp"

#include "disc/exe_image.hpp"

#include <algorithm>
#include <cstdint>

namespace txrd2r {

namespace {

constexpr u32 kRooms = 0x4DE0, kRoomSize = 0x44; // in LIBSD.IRX: a word, then the room
constexpr int kModes = 10;
constexpr std::size_t kUnit = 4;

enum Word : std::size_t { // in the order of the chip's registers; L before R
    ApfSize1, ApfSize2, Iir, Comb1, Comb2, Comb3, Comb4, Wall, Apf1, Apf2,
    SameL, SameR, Comb1L, Comb1R, Comb2L, Comb2R, SameFromL, SameFromR, CrossL, CrossR,
    Comb3L, Comb3R, Comb4L, Comb4R, CrossFromL, CrossFromR, Apf1L, Apf1R, Apf2L, Apf2R, InL, InR
};
constexpr bool is_factor(std::size_t w) { return (w >= Iir && w <= Apf2) || w >= InL; }

// The chip's filter between its 48,000 samples a second and the echo's 24,000: every other tap but the middle one is 0.
constexpr std::array<int, 10> kSideTaps{-1, 2, -10, 35, -103, 266, -616, 1332, -2960, 10246};
constexpr int kMiddleTap = 0x4000;

i16 kept(int v) { return static_cast<i16>(std::clamp(v, -0x8000, 0x7FFF)); }

} // namespace

std::optional<Echo::Room> Echo::Room::load(const ExeImage& library, int mode, std::string* error)
{
    Room room;
    const bool found = mode > 0 && mode < kModes && library.read(kRooms + kRoomSize * static_cast<u32>(mode) + 4, room.words.data(), sizeof room.words);
    // Another version of the library would have something else there.
    if (!found || room.words[InL] != 0x8000 || room.words[InR] != 0x8000) {
        if (error) *error = "the rooms of the echo aren't in LIBSD.IRX where they should be";
        return std::nullopt;
    }
    return room;
}

void Echo::set_room(const Room& room)
{
    room_ = room;
    std::size_t units = 0;
    for (std::size_t w = 0; w < room.words.size(); ++w)
        if (!is_factor(w)) units = std::max<std::size_t>(units, room.words[w]);
    memory_.assign((units + 1) * kUnit, 0);
    now_ = at_ = 0;
    in_ = out_ = {};
    rests_ = false;
}

void Echo::step(int left, int right, float& out_left, float& out_right)
{
    const auto factor = [&](std::size_t w) { return static_cast<int>(static_cast<i16>(room_.words[w])); };
    const auto times = [&](int v, std::size_t w) { return static_cast<int>((static_cast<std::int64_t>(v) * factor(w)) >> 15); };
    const auto place = [&](std::size_t w) { return room_.words[w] * kUnit; };
    const auto cell = [&](std::size_t at) -> i16& { return memory_[(now_ + at) % memory_.size()]; };

    // What the walls give back, of the same side and of the other.
    const auto wall = [&](int in, std::size_t from, std::size_t to) {
        const int before = cell(place(to) + memory_.size() - 1);
        return kept(times(in + times(cell(place(from)), Wall) - before, Iir) + before);
    };
    const int in_left = times(left, InL), in_right = times(right, InR);
    const i16 same_left = wall(in_left, SameFromL, SameL), same_right = wall(in_right, SameFromR, SameR);
    const i16 cross_left = wall(in_left, CrossFromR, CrossL), cross_right = wall(in_right, CrossFromL, CrossR);
    cell(place(SameL)) = same_left;
    cell(place(SameR)) = same_right;
    cell(place(CrossL)) = cross_left;
    cell(place(CrossR)) = cross_right;

    const auto side = [&](std::size_t right_side) { // each of these words has its other side after it
        int v = 0;
        v += times(cell(place(Comb1L + right_side)), Comb1);
        v += times(cell(place(Comb2L + right_side)), Comb2);
        v += times(cell(place(Comb3L + right_side)), Comb3);
        v += times(cell(place(Comb4L + right_side)), Comb4);
        const auto spread = [&](std::size_t at, std::size_t size, std::size_t by) {
            const int old = cell(place(at) + memory_.size() - place(size));
            const i16 in = kept(v - times(old, by));
            cell(place(at)) = in;
            v = kept(times(in, by) + old);
        };
        spread(Apf1L + right_side, ApfSize1, Apf1);
        spread(Apf2L + right_side, ApfSize2, Apf2);
        return static_cast<float>(v);
    };
    out_left = side(0);
    out_right = side(1);
    now_ = (now_ + 1) % memory_.size();
}

float Echo::filtered(const Line& line) const
{
    const auto back = [&](std::size_t n) { return line[(at_ + kTaps - n) % kTaps]; };
    float sum = static_cast<float>(kMiddleTap) * back(kTaps / 2);
    for (std::size_t i = 0; i < kSideTaps.size(); ++i) sum += static_cast<float>(kSideTaps[i]) * (back(2 * i) + back(kTaps - 1 - 2 * i));
    return sum / 0x8000;
}

void Echo::process(const float* in, float* out, int frames, float gain)
{
    if (!has_room()) return;
    for (int f = 0; f < frames; ++f, in += 2, out += 2) {
        at_ = (at_ + 1) % kTaps;
        for (std::size_t c = 0; c < 2; ++c) {
            in_[c][at_] = std::clamp(in[c] * 0x8000, -32768.0f, 32767.0f);
            out_[c][at_] = 0;
        }
        if (!rests_) step(kept(static_cast<int>(filtered(in_[0]))), kept(static_cast<int>(filtered(in_[1]))), out_[0][at_], out_[1][at_]);
        rests_ = !rests_;
        // Half of the samples that go in are 0.
        for (std::size_t c = 0; c < 2; ++c) out[c] += 2 * filtered(out_[c]) / 0x8000 * gain;
    }
}

} // namespace txrd2r
