// The port's own small texts over the picture: light letters on a dark rim, to be read over anything. In pixels of the 640x448 screen.
#pragma once

#include "base/bytes.hpp"

#include <string_view>
#include <vector>

namespace txrd2r {

inline constexpr int kRimmedTextHeight = 14;
int rimmed_text_width(std::string_view text);
// RGBA8, the text at the left; the letters are those of line_letters.hpp.
std::vector<u8> draw_rimmed_text(std::string_view text, int width, int height);

} // namespace txrd2r
