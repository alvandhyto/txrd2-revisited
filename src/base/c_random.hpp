// The game's rand() (0x141580): the C library's, with its seed at 0x396C70.
#pragma once

#include "base/bytes.hpp"

namespace txrd2r {

inline int next_random(u32& seed)
{
    seed = seed * 1103515245u + 12345u;
    return static_cast<int>((seed >> 16) & 0x7FFFu);
}

} // namespace txrd2r
