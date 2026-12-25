// The gear ratios SETTINGS' GEAR RATIO sheet works with (docs/specs/frontend.md §19.4), in thousandths.
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <vector>

namespace txrd2r {

struct CarSpec;

inline constexpr int kGearRows = 7;     // gears 1-6, then the final ratio
inline constexpr int kFinalRow = 6;

struct GearRange {
    int stock = 0;       // the car's own ratio
    int lo = 0, hi = 0;  // how far the sheet moves it
};
struct Gearing {
    int gears = 0;
    std::array<GearRange, kGearRows> rows{};
    bool has(int row) const { return row == kFinalRow || (row >= 0 && row < gears); }
};
// `adjustable`: a TRANSMISSION part is fitted (record +0x20); without one no ratio moves.
Gearing gearing(const CarSpec& car, bool adjustable);

// Where a garage record keeps a row's ratio, as a signed 16-bit difference from the stock one.
constexpr u32 gear_record_offset(int row) { return 0x40 + (row == kFinalRow ? 0u : 2u * static_cast<u32>(row + 1)); }

// The speed (mph) a gear reaches at the engine's rev limit, with the ratios in thousandths.
float gear_speed(const CarSpec& car, float rev_limit, int ratio, int final_ratio);
// The fastest the car as tuned can go on its stock ratios. The game computes it in km/h but compares it with mph.
float reachable_speed(const CarSpec& car, const std::vector<u8>& record);

} // namespace txrd2r
