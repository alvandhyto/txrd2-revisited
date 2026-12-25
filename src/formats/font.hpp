// Fonts: TIM2 picture fonts and bitmap fonts, and the glyph width table (docs/formats/font.md).
//
// Both kinds become the same thing here: a grid of glyph cells with 4-bit palette indices, plus palettes. A glyph
// number is a cell index (font.md §2). Colouring with a palette gives RGBA for drawing.
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

// Archive entries of the font slots (font.md §1).
inline constexpr std::array<u32, 4> kFontSlotEntries{19072, 19067, 19069, 19068};
inline constexpr u32 kGlyphWidthsEntry = 19073;

struct Font {
    u32 cell_width = 0, cell_height = 0;   // advance for glyphs without a width, and the line height
    u32 atlas_width = 0, atlas_height = 0; // the indices below, as one picture
    u32 columns = 0;                       // cells per atlas row
    u32 glyph_count = 0;
    std::vector<u8> indices;               // atlas_width * atlas_height palette indices (0..15)
    std::vector<std::array<u8, 64>> palettes; // 16 RGBA colours each, alpha already 0..255
    std::vector<i16> widths;               // per-glyph advance, may be shorter than glyph_count

    // Top-left texel of glyph `glyph` in the atlas.
    u32 cell_x(u32 glyph) const { return (glyph % columns) * cell_width; }
    u32 cell_y(u32 glyph) const { return (glyph / columns) * cell_height; }
    i32 advance(u32 glyph) const
    {
        return glyph < widths.size() ? widths[glyph] : static_cast<i32>(cell_width);
    }
    // The atlas coloured with palette `palette` (clamped to the ones that exist).
    std::vector<u8> rgba(std::size_t palette) const;
};

// A TIM2 picture font (slots 0, 1): cell size from the game's table.
std::optional<Font> decode_tim2_font(ByteSpan data, u32 cell_width, u32 cell_height, std::string* error);
// A bitmap font (19,068–19,071, font.md §3).
std::optional<Font> decode_bitmap_font(ByteSpan data, std::string* error);
// The width table (font.md §5): four lists, for slots 0..3.
std::optional<std::array<std::vector<i16>, 4>> decode_glyph_widths(ByteSpan data, std::string* error);

// Loads font slot 0..3 with its widths from the archive.
class Vfs;
std::optional<Font> load_font_slot(const Vfs& vfs, u32 slot, std::string* error);

} // namespace txrd2r
