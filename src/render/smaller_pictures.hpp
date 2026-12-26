// The smaller copies of a surface's picture that the filter setting draws from a distance (docs/dev/APP.md "Graphics settings").
#pragma once

#include "base/bytes.hpp"

#include <vector>

namespace txrd2r {

struct PlainPicture {
    u32 w = 0, h = 0;
    std::vector<u8> rgba;
};

// Copies of `whole`, each half as large as the one before, `count` of them. `cut_out`: only what is more than half solid gets
// drawn, and as much of each copy is as of the picture itself, so that fences and leaves don't fade away with the distance.
std::vector<PlainPicture> smaller_pictures(const PlainPicture& whole, u32 count, bool cut_out);

} // namespace txrd2r
