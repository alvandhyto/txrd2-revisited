// Pictures of GAME OPTION that the port draws itself, for what the original's menu doesn't have (docs/dev/APP.md "Graphics
// settings"). The art is our own.
#pragma once

#include "base/bytes.hpp"

#include <vector>

namespace txrd2r {

// GRAPHICS' icon, RGBA8, `size` pixels each way: a screen with mountains and the sun on it.
std::vector<u8> draw_graphics_icon(int size);

// Changes the picture of a section's tab (19,512) so that it says GRAPHICS: the band under the old words goes over them.
void write_graphics_tab(u32 width, u32 height, std::vector<u8>& rgba);

} // namespace txrd2r
