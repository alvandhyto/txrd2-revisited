// What a car's sheet says of it, with the units beside the numbers (0x26CD7C, 0x2D6740): as the row under a car in the garage, a
// value the database has none of isn't told.
#pragma once

#include "base/bytes.hpp"

#include <vector>

namespace txrd2r {

struct CarSpec;
class TextBank;

struct CarFigures {
    std::vector<u16> displacement, weight, power, torque;
};
// `record`: the car's, with its parts.
CarFigures car_figures(const TextBank& bank, const CarSpec& car, const std::vector<u8>& record);
bool has_turbo(const CarSpec& car, const std::vector<u8>& record); // its own or one bolted on

// 0x3DF250: how the lists by car put the makers, by maker string id (0-19)
inline constexpr int kMakerRank[20] = {1, 3, 6, 7, 8, 9, 13, 14, 15, 0, 2, 4, 5, 10, 11, 12, 16, 17, 18, 19};

} // namespace txrd2r
