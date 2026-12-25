#include "menu/text_draw.hpp"

#include "base/log.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>

namespace txrd2r {

namespace {

// Codes that carry one argument word (text.md §3).
bool has_argument(u16 w) { return w == kTextPalette || w == kTextArgCode; }

// 0xFFDC - k, k = 0..5: a palette switch written in one word (text.md §3).
bool short_palette(u16 w, u32* palette)
{
    const i32 k = 0xFFDC - static_cast<i32>(w);
    if (k < 0 || k > 5) return false;
    *palette = static_cast<u32>(k);
    return true;
}

constexpr u32 kBorder = 1; // around each cell of the glyph texture

// Integer halving that rounds toward zero, as the original's layout code does.
i32 half(i32 v) { return v / 2; }

} // namespace

const TextBank* TextRenderer::bank()
{
    if (!bank_tried_) {
        bank_tried_ = true;
        std::string error;
        bank_ = TextBank::load(vfs_, &error, long_entry_);
        if (!bank_) TXRD2R_LOG_ERROR("text: %s", error.c_str());
    }
    return bank_ ? &*bank_ : nullptr;
}

const Font* TextRenderer::font(u32 slot)
{
    if (slot >= fonts_.size()) return nullptr;
    if (!font_tried_[slot]) {
        font_tried_[slot] = true;
        std::string error;
        fonts_[slot] = load_font_slot(vfs_, slot, &error);
        if (!fonts_[slot]) TXRD2R_LOG_ERROR("font slot %u: %s", slot, error.c_str());
    }
    return fonts_[slot] ? &*fonts_[slot] : nullptr;
}

const Texture* TextRenderer::atlas(u32 slot, u32 palette)
{
    const Font* f = font(slot);
    if (!f) return nullptr;
    palette = std::min<u32>(palette, static_cast<u32>(f->palettes.size()) - 1);
    const std::string key = "font" + std::to_string(slot) + "/" + std::to_string(palette);
    if (const Texture* t = renderer_.find_texture(key)) return t;
    // The cells lie edge to edge, and an enlarged glyph also takes from the pixels beside its cell: every cell gets a
    // clear border here, in the colour of its edge.
    const std::vector<u8> rgba = f->rgba(palette);
    const u32 columns = f->atlas_width / f->cell_width, rows = f->atlas_height / f->cell_height;
    const u32 across = f->cell_width + 2 * kBorder, down = f->cell_height + 2 * kBorder;
    std::vector<u8> spaced(static_cast<std::size_t>(columns) * across * rows * down * 4);
    for (u32 y = 0; y < rows * down; ++y)
        for (u32 x = 0; x < columns * across; ++x) {
            const u32 in_x = std::clamp(x % across, kBorder, f->cell_width + kBorder - 1) - kBorder;
            const u32 in_y = std::clamp(y % down, kBorder, f->cell_height + kBorder - 1) - kBorder;
            const std::size_t from = (static_cast<std::size_t>(y / down * f->cell_height + in_y) * f->atlas_width +
                                      x / across * f->cell_width + in_x) * 4;
            const std::size_t to = (static_cast<std::size_t>(y) * columns * across + x) * 4;
            std::copy_n(&rgba[from], 3, &spaced[to]);
            const bool border = in_x + kBorder != x % across || in_y + kBorder != y % down;
            spaced[to + 3] = border ? u8{0} : rgba[from + 3];
        }
    return renderer_.texture_from_rgba(key, columns * across, rows * down, spaced);
}

i32 TextRenderer::line_width(u32 slot, const std::vector<u16>& g, std::size_t begin, std::size_t end)
{
    const Font* f = font(slot);
    if (!f) return 0;
    i32 w = 0;
    for (std::size_t i = begin; i < end; ++i) {
        u32 pal;
        if (has_argument(g[i])) ++i;
        else if (g[i] >= 0xFF00 || short_palette(g[i], &pal)) continue;
        else w += f->advance(g[i]);
    }
    return w;
}

void TextRenderer::draw(const TextBox& box, const std::vector<u16>& g)
{
    const Font* f = font(box.slot);
    if (!f || box.opacity <= 0) return;

    // Lines (text.md §3: 0xFFFE).
    std::vector<std::pair<std::size_t, std::size_t>> lines;
    std::size_t start = 0;
    for (std::size_t i = 0; i < g.size(); ++i) {
        if (has_argument(g[i])) ++i;
        else if (g[i] == kTextNewLine) {
            lines.emplace_back(start, i);
            start = i + 1;
        }
    }
    lines.emplace_back(start, g.size());

    const i32 n = static_cast<i32>(lines.size());
    const i32 h = static_cast<i32>(f->cell_height);
    u32 palette = box.palette;
    const u8 a = static_cast<u8>(std::clamp(box.opacity, 0.0f, 1.0f) * 255.0f + 0.5f);

    for (i32 li = 0; li < n; ++li) {
        const auto [b, e] = lines[static_cast<std::size_t>(li)];
        const i32 full = line_width(box.slot, g, b, e), room = box.x1 - box.x0;
        const bool narrow = box.squeeze && full > room && room > 0;
        const i32 w = narrow ? room : full;
        const float squeeze = narrow ? static_cast<float>(room) / static_cast<float>(full) : 1.0f;
        // screen.md §2.5: horizontal flags 0x1 left, 0x2 centre, 0x4 right (0x8 spread: drawn left for now).
        i32 x = box.x0;
        i32 along = 0; // the line's width so far, unsqueezed
        if (box.align & 0x4) x = box.x1 - w;
        else if (box.align & 0x2) x = half(box.x0 + box.x1 - w);
        // Vertical flags 0x10 top, 0x40 bottom, 0x20 middle (0x80 spread: drawn top for now).
        i32 y = box.y0 + li * h;
        if (box.align & 0x40) y = box.y1 - (n - li) * h;
        else if (box.align & 0x20) y = half(box.y0 + box.y1 - n * h) + li * h;

        for (std::size_t i = b; i < e; ++i) {
            const u16 c = g[i];
            if (c == kTextPalette && i + 1 < e) {
                palette = g[++i];
                continue;
            }
            if (has_argument(c)) {
                ++i;
                continue;
            }
            u32 p;
            if (short_palette(c, &p)) {
                palette = p;
                continue;
            }
            if (c >= 0xFF00) continue; // placeholders need arguments; none are passed yet
            if (c < f->glyph_count && c != 0) {
                const Texture* tex = atlas(box.slot, palette);
                if (tex) {
                    const float u0 = static_cast<float>(f->cell_x(c) / f->cell_width * (f->cell_width + 2 * kBorder) + kBorder) / static_cast<float>(tex->width);
                    const float v0 = static_cast<float>(f->cell_y(c) / f->cell_height * (f->cell_height + 2 * kBorder) + kBorder) / static_cast<float>(tex->height);
                    const float u1 = u0 + static_cast<float>(f->cell_width) / static_cast<float>(tex->width);
                    const float v1 = v0 + static_cast<float>(f->cell_height) / static_cast<float>(tex->height);
                    const float fx = static_cast<float>(x) + squeeze * static_cast<float>(along), fy = static_cast<float>(y);
                    const float fw = squeeze * static_cast<float>(f->cell_width), fh = static_cast<float>(f->cell_height);
                    Vertex2D v[4] = {{fx, fy, u0, v0, {255, 255, 255, a}},
                                     {fx + fw, fy, u1, v0, {255, 255, 255, a}},
                                     {fx, fy + fh, u0, v1, {255, 255, 255, a}},
                                     {fx + fw, fy + fh, u1, v1, {255, 255, 255, a}}};
                    renderer_.draw_strip(tex, v, 4);
                }
            }
            along += f->advance(c);
        }
    }
}

} // namespace txrd2r
