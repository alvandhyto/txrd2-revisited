// The game's pictures with metric units in them (docs/dev/APP.md "Metric units"). An addition of the port: the disc only has
// the ones with miles and yards, so the signs and the scales of the dials are drawn here over what the game has there.
#pragma once

#include "base/bytes.hpp"

#include <vector>

namespace txrd2r {

// Changes picture `picture` of archive entry `entry`, RGBA8, if it shows an imperial unit. False if it shows none, which
// goes for most.
bool make_metric(u32 entry, u32 picture, u32 width, u32 height, std::vector<u8>& rgba);

// The most that each of the four speedometers shows, km/h.
inline constexpr float kMetricTopSpeeds[4] = {320, 360, 400, 440};

} // namespace txrd2r
