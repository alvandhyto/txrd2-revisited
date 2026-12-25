// The echo of the console's sound chip, in the room its sound library sets up (docs/dev/AUDIO.md).
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class ExeImage;

class Echo {
public:
    // A room as the sound library keeps it: sizes in units of 4 samples, factors of which 0x8000 is one.
    struct Room {
        std::array<u16, 32> words{};

        // From LIBSD.IRX on the player's disc.
        static std::optional<Room> load(const ExeImage& library, int mode, std::string* error);
    };

    void set_room(const Room& room);
    void clear() { memory_.clear(); }
    bool has_room() const { return !memory_.empty(); }

    // `in` and `out` are interleaved stereo at 48,000 Hz, 1 the loudest a sample can be; the echo × `gain` is added to `out`.
    void process(const float* in, float* out, int frames, float gain);

private:
    static constexpr std::size_t kTaps = 39;
    using Line = std::array<float, kTaps>; // the latest samples, as a ring

    void step(int left, int right, float& out_left, float& out_right); // once every two samples
    float filtered(const Line& line) const;

    Room room_;
    std::vector<i16> memory_; // turns by one place a step
    std::size_t now_ = 0;
    std::array<Line, 2> in_{}, out_{};
    std::size_t at_ = 0; // in the four lines
    bool rests_ = false; // every other sample
};

} // namespace txrd2r
