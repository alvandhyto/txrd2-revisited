// The makers' strip and the big logo of the chosen maker (docs/specs/frontend.md §12.6).
#pragma once

#include "menu/screen_view.hpp"

#include <optional>
#include <vector>

namespace txrd2r {

class Renderer2D;
class TextRenderer;
class Vfs;

class MakerStrip {
public:
    void load(const Vfs& vfs);
    // `makers` are the makers' strings.
    void draw(Renderer2D& r, TextRenderer* text, const std::vector<int>& makers, int cursor);

private:
    std::optional<ScreenView> strip_, logo_;
    int first_ = 0; // the maker on the first tile
};

} // namespace txrd2r
