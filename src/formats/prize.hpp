// The medals, shields and trophies that races are won for (docs/formats/prize_model.md): a model each, its pictures and
// the way the camera takes around it.
#pragma once

#include "base/bytes.hpp"
#include "formats/car_model.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class Vfs;

inline constexpr u32 kFirstPrizeEntry = 18821;
inline constexpr int kPrizes = 40;

// A camera's way, one place for each frame of 1/60 s.
struct CameraWay {
    struct Place {
        float across = 0; // the whole angle of view from side to side, radians
        std::array<float, 3> eye{}, target{}, up{0, 1, 0};
    };
    std::vector<Place> places;

    static std::optional<CameraWay> decode(ByteSpan data, std::string* error);
};

struct Prize {
    // Red, green, blue and the console's own alpha: 128 = full, up to 255.
    struct Picture {
        u32 width = 0, height = 0;
        std::vector<u8> rgba;
    };
    CarModel model;
    std::vector<Picture> pictures;
    CameraWay way;

    static std::optional<Prize> load(const Vfs& vfs, int number, std::string* error); // number 0-39
};

} // namespace txrd2r
