#include "formats/font.hpp"

#include "formats/tim2.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>

namespace txrd2r {

namespace {

// Slot 0 and 1 cell sizes, from the game's table (font.md §1).
constexpr u32 kTim2Cells[2][2] = {{32, 16}, {24, 16}};

u8 scale_alpha(u8 a) { return a >= 0x80 ? 255 : static_cast<u8>(a * 2); }

} // namespace

std::vector<u8> Font::rgba(std::size_t palette) const
{
    std::vector<u8> out(static_cast<std::size_t>(atlas_width) * atlas_height * 4, 0);
    if (palettes.empty()) return out;
    const auto& pal = palettes[std::min(palette, palettes.size() - 1)];
    for (std::size_t i = 0; i < indices.size(); ++i) std::copy_n(&pal[indices[i] * 4u], 4, &out[i * 4]);
    return out;
}

std::optional<Font> decode_tim2_font(ByteSpan data, u32 cell_width, u32 cell_height, std::string* error)
{
    auto tim = decode_tim2(data, error);
    if (!tim) return std::nullopt;
    if (tim->pictures.empty() || tim->pictures[0].image_type != 4) {
        if (error) *error = "font picture isn't 4-bit";
        return std::nullopt;
    }
    const Tim2Picture& p = tim->pictures[0];
    if ((p.clut_type & 0x3F) != 3 || cell_width == 0 || cell_height == 0 || p.width < cell_width) {
        if (error) *error = "unexpected font picture";
        return std::nullopt;
    }
    Font f;
    f.cell_width = cell_width;
    f.cell_height = cell_height;
    f.atlas_width = p.width;
    f.atlas_height = p.height;
    f.columns = p.width / cell_width;
    f.glyph_count = f.columns * (p.height / cell_height);
    f.indices = p.indices;
    for (std::size_t base = 0; base + 64 <= p.clut.size(); base += 64) {
        std::array<u8, 64> pal{};
        for (u32 c = 0; c < 16; ++c) tim2_clut_color(&p.clut[base], 3, c, &pal[c * 4]);
        f.palettes.push_back(pal);
    }
    return f;
}

std::optional<Font> decode_bitmap_font(ByteSpan d, std::string* error)
{
    auto fail = [&](const char* why) -> std::optional<Font> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (d.size() < 0x30 || read_le32(&d[0]) != 4) return fail("not a 4-bit bitmap font");
    const u32 glyph_w = read_le32(&d[0x08]), glyph_h = read_le32(&d[0x0C]);
    const u32 stored_w = read_le32(&d[0x10]), stored_h = read_le32(&d[0x14]);
    const u32 cells_at = read_le32(&d[0x20]), pal_at = read_le32(&d[0x24]);
    const u32 cell_bytes = read_le32(&d[0x28]), pal_bytes = read_le32(&d[0x2C]);
    if (!glyph_w || !glyph_h || stored_w < glyph_w || stored_h < glyph_h || pal_bytes != 64 ||
        cell_bytes != stored_w * stored_h / 2 || pal_at > cells_at || cells_at > d.size())
        return fail("inconsistent bitmap font header");

    Font f;
    f.cell_width = glyph_w;
    f.cell_height = glyph_h;
    f.glyph_count = static_cast<u32>((d.size() - cells_at) / cell_bytes);
    f.columns = 32;
    f.atlas_width = f.columns * glyph_w;
    f.atlas_height = ((f.glyph_count + f.columns - 1) / f.columns) * glyph_h;
    f.indices.assign(static_cast<std::size_t>(f.atlas_width) * f.atlas_height, 0);
    for (u32 g = 0; g < f.glyph_count; ++g) {
        const u8* cell = &d[cells_at + static_cast<std::size_t>(g) * cell_bytes];
        for (u32 y = 0; y < glyph_h; ++y)
            for (u32 x = 0; x < glyph_w; ++x) {
                const u8 b = cell[y * (stored_w / 2) + x / 2];
                f.indices[(static_cast<std::size_t>(f.cell_y(g)) + y) * f.atlas_width + f.cell_x(g) + x] =
                    (x & 1) ? (b >> 4) : (b & 15);
            }
    }
    for (u32 at = pal_at; at + 64 <= cells_at; at += 64) {
        std::array<u8, 64> pal{};
        for (u32 c = 0; c < 16; ++c) {
            std::copy_n(&d[at + c * 4], 3, &pal[c * 4]);
            pal[c * 4 + 3] = scale_alpha(d[at + c * 4 + 3]);
        }
        f.palettes.push_back(pal);
    }
    return f;
}

std::optional<std::array<std::vector<i16>, 4>> decode_glyph_widths(ByteSpan d, std::string* error)
{
    if (d.size() < 2) {
        if (error) *error = "width table too short";
        return std::nullopt;
    }
    const std::size_t per_slot = static_cast<std::size_t>(read_le16(&d[0])) + 1;
    if (d.size() < 2 + per_slot * 2 * 4) {
        if (error) *error = "width table too short";
        return std::nullopt;
    }
    std::array<std::vector<i16>, 4> out;
    for (std::size_t s = 0; s < 4; ++s)
        for (std::size_t i = 0; i < per_slot; ++i)
            out[s].push_back(static_cast<i16>(read_le16(&d[2 + (s * per_slot + i) * 2])));
    return out;
}

std::optional<Font> load_font_slot(const Vfs& vfs, u32 slot, std::string* error)
{
    if (slot >= kFontSlotEntries.size()) {
        if (error) *error = "no such font slot";
        return std::nullopt;
    }
    const auto data = vfs.load(kFontSlotEntries[slot], error);
    if (!data) return std::nullopt;
    auto font = slot < 2 ? decode_tim2_font(*data, kTim2Cells[slot][0], kTim2Cells[slot][1], error)
                         : decode_bitmap_font(*data, error);
    if (!font) return std::nullopt;
    const auto widths_data = vfs.load(kGlyphWidthsEntry, error);
    if (!widths_data) return std::nullopt;
    auto widths = decode_glyph_widths(*widths_data, error);
    if (!widths) return std::nullopt;
    font->widths = (*widths)[slot];
    return font;
}

} // namespace txrd2r
