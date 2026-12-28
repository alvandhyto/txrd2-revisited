// Pictures of menus that the port draws itself, for what the original's don't have (docs/dev/APP.md "Graphics settings",
// docs/specs/race_results.md §5d). The art is our own.
#pragma once

#include "base/bytes.hpp"

#include <vector>

namespace txrd2r {

// GRAPHICS' icon, RGBA8, `size` pixels each way: a screen with mountains and the sun on it.
std::vector<u8> draw_graphics_icon(int size);

// RETRY's icon after a race, RGBA8: two arrows going round, gold and grey like CONTINUE's.
std::vector<u8> draw_retry_icon(int size);

// Changes the picture of a section's tab (19,512) so that it says GRAPHICS: the band under the old words goes over them.
void write_graphics_tab(u32 width, u32 height, std::vector<u8>& rgba);

} // namespace txrd2r
