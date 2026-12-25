// Letters drawn from lines, for the pictures the port draws itself (key_pictures.*, metric_pictures.*, option_pictures.*). The art is our own.
#pragma once

#include <string_view>
#include <vector>

namespace txrd2r {

struct PicturePoint {
    float x, y;
};
struct PictureLine {
    PicturePoint a, b;
};

// The letters' grid: most are 4 across and all 6 down.
inline constexpr float kLetterDown = 6, kLetterGap = 1.9F;
// How wide a text is in the grid's units; 0 for none. It has capitals, digits and signs, and of the small letters k, m and h.
float text_across(std::string_view text);
// Its lines in a picture: the top left corner, and the pixels of a unit. `slant` moves the top to the right, in pixels a pixel.
// `arrows`: '<', '>', '^' and '_' are arrows.
std::vector<PictureLine> text_lines(std::string_view text, PicturePoint corner, float across, float down, float slant = 0, bool arrows = false);

float distance_to(const PictureLine& line, PicturePoint p);
float distance_to(const std::vector<PictureLine>& lines, PicturePoint p); // to the nearest; 1e9 without any

} // namespace txrd2r
