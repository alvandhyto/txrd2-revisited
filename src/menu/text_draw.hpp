// Draws the game's strings in its fonts (docs/formats/font.md, text.md, screen.md §2.5).
#pragma once

#include "formats/font.hpp"
#include "formats/text.hpp"
#include "render/renderer2d.hpp"

#include <array>
#include <optional>
#include <vector>

namespace txrd2r {

class Vfs;

// A rectangle to lay text out in, with the screen.md §2.5 alignment flags.
struct TextBox {
    i32 x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    u32 slot = 0;   // font slot 0..3
    u32 align = 0x11;
    float opacity = 1;
    u32 palette = 0; // the colour until the string switches it
    bool squeeze = false; // a line wider than the box is drawn narrower (the port's own pages)
};

class TextRenderer {
public:
    // `long_entry`: the bank of the long strings, which is another one in a race (text.md §1).
    TextRenderer(const Vfs& vfs, Renderer2D& renderer, u32 long_entry = kLongTextEntry) : vfs_(vfs), renderer_(renderer), long_entry_(long_entry) {}

    const TextBank* bank(); // loaded on first use; nullptr if the disc's text can't be read

    // Lays out and draws `glyphs` (a string from the bank, control codes included) in `box`.
    void draw(const TextBox& box, const std::vector<u16>& glyphs);

    // Width in pixels of one line of `glyphs` in a slot (control codes skipped), as the game measures it.
    i32 line_width(u32 slot, const std::vector<u16>& glyphs, std::size_t begin, std::size_t end);

private:
    const Font* font(u32 slot);
    const Texture* atlas(u32 slot, u32 palette);

    const Vfs& vfs_;
    Renderer2D& renderer_;
    u32 long_entry_;
    std::array<std::optional<Font>, 4> fonts_;
    std::array<bool, 4> font_tried_{};
    std::optional<TextBank> bank_;
    bool bank_tried_ = false;
};

} // namespace txrd2r
