#include "formats/car_stickers.hpp"

#include "vfs/vfs.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace txrd2r {

namespace {

constexpr std::size_t kLogoEntries[2] = {19, 20}; // 128×32 and 64×16, 4-bit
constexpr int kLogoWidth = 128, kLogoHeight = 32;

// A page of the bonnet / body sticker entries: the design at four sizes, one 8-bit TIM2 after the other.
struct SheetPages {
    std::size_t entry;
    u32 page;                  // bytes per page
    int first;                 // page of design 0
    std::array<u32, 5> picture; // where each size starts, and the end
};
constexpr SheetPages kPages[2] = {
    {16, 0x17800, 1, {0, 0x10800, 0x15000, 0x16800, 0x17800}}, // page 0 is the carbon weave
    {17, 0x2C800, 0, {0, 0x20800, 0x29000, 0x2B800, 0x2C800}},
};

constexpr int kStickerColours = 48, kCarbonColours = 16, kCarbonBase = 0xF0;

Tim2Picture blank_sheet(u32 width, u32 height)
{
    Tim2Picture p;
    p.width = width;
    p.height = height;
    p.image_type = 5;
    p.clut_type = 3;
    p.clut_colors = 256;
    p.indices.assign(static_cast<std::size_t>(width) * height, 0);
    p.clut.assign(256 * 4, 0); // in colour order, not CSM1 order: `indices` address it directly
    return p;
}

void colour_sheet(Tim2Picture& p)
{
    p.rgba.resize(p.indices.size() * 4);
    for (std::size_t i = 0; i < p.indices.size(); ++i)
        tim2_clut_color(p.clut.data(), p.clut_type, p.indices[i], &p.rgba[i * 4]);
}

std::optional<Tim2Picture> load_page(const Vfs& vfs, const SheetPages& s, int page, int lod, std::string* error)
{
    const auto l = static_cast<std::size_t>(std::max(0, lod - 1)); // levels 0 and 1 both take the largest
    const u64 at = static_cast<u64>(page) * s.page + s.picture[l];
    const std::size_t bytes = s.picture[l + 1] - s.picture[l];
    std::vector<u8> data(bytes);
    if (page < 0 || at + bytes > vfs.size(s.entry) || !vfs.load_range(s.entry, at, data.data(), bytes, error)) {
        if (error && error->empty()) *error = "sticker page " + std::to_string(page) + ": not in the archive entry";
        return std::nullopt;
    }
    auto tim = decode_tim2(data, error);
    if (!tim || tim->pictures.empty() || tim->pictures.front().image_type != 5 ||
        tim->pictures.front().clut.size() < 256 * 4 || (tim->pictures.front().clut_type & 0x3F) != 3 ||
        tim->pictures.front().indices.empty())
        return std::nullopt;
    return std::move(tim->pictures.front());
}

// One piece onto the sheet. `skip`: the see-through colour.
void add_piece(Tim2Picture& sheet, const Tim2Picture& src, int base, int colours, int skip, const CarSticker* recolour)
{
    // the source's palette in colour order
    std::array<std::array<u8, 4>, 256> pal{};
    for (u32 i = 0; i < 256; ++i) std::memcpy(pal[i].data(), &src.clut[static_cast<std::size_t>(csm1_index(i)) * 4], 4);
    // a colour past the piece's own share stands for the first one that is the same
    std::array<int, 256> to{};
    for (int i = 0; i < 256; ++i) {
        to[static_cast<std::size_t>(i)] = i;
        for (int k = 0; i >= colours && k < colours; ++k)
            if (k != skip && pal[static_cast<std::size_t>(k)] == pal[static_cast<std::size_t>(i)]) {
                to[static_cast<std::size_t>(i)] = k;
                break;
            }
    }
    const u32 step_x = src.width / sheet.width, step_y = src.height / sheet.height;
    for (u32 y = 0; y < sheet.height; ++y)
        for (u32 x = 0; x < sheet.width; ++x) {
            const u8 slot = src.indices[static_cast<std::size_t>(y * step_y) * src.width + x * step_x];
            const int c = to[csm1_index(slot)];
            if (c == skip) continue;
            u8& d = sheet.indices[static_cast<std::size_t>(y) * sheet.width + x];
            // over an earlier piece only the solid colours count
            if (d != 0 && pal[static_cast<std::size_t>(c)][3] < 0x40) continue;
            d = static_cast<u8>(c + base);
        }
    if (recolour && recolour->hue < kStickerOwnColours)
        recolour_sticker_palette(pal[0].data(), colours, skip, *recolour);
    for (int k = 0; k < colours; ++k)
        if (k != skip) std::memcpy(&sheet.clut[static_cast<std::size_t>(base + k) * 4], pal[static_cast<std::size_t>(k)].data(), 4);
}

} // namespace

Hsv8 rgb_to_hsv8(u8 r, u8 g, u8 b)
{
    const int hi = std::max({r, g, b}), d = hi - std::min({r, g, b});
    Hsv8 out;
    out.value = static_cast<u8>(hi);
    if (d == 0) return out;
    out.saturation = static_cast<u8>(d * 255 / hi);
    if (out.saturation == 0) return out;
    const int cr = hi - r * 60 / d, cg = hi - g * 60 / d, cb = hi - b * 60 / d;
    int h = r == hi ? cb - cg : g == hi ? cr + 120 - cb : cg + 240 - cr;
    if (h < 0) h += 360;
    out.hue = static_cast<u16>(h);
    return out;
}

void hsv8_to_rgb(const Hsv8& c, u8 out[3])
{
    const int s = c.saturation, v = c.value;
    const int h6 = c.hue * 6, f = h6 % 360;
    const u8 p = static_cast<u8>(v * (255 - s) / 255), q = static_cast<u8>(v * (255 - s * f / 360) / 255),
             t = static_cast<u8>(v * (255 - s * (360 - f) / 360) / 255), top = static_cast<u8>(v);
    const u8 sector[6][3] = {{top, t, p}, {q, top, p}, {p, top, t}, {p, q, top}, {t, p, top}, {top, p, q}};
    const u8* from = sector[std::min(h6 / 360, 5)];
    for (int i = 0; i < 3; ++i) out[i] = s == 0 ? top : from[i];
}

void recolour_sticker_palette(u8* palette, int count, int skip, const CarSticker& to)
{
    std::vector<Hsv8> hsv(static_cast<std::size_t>(count));
    int max_hue = 0, max_s = 0, min_s = 255, max_v = 0, min_v = 255, grey_hue = 0;
    for (int i = 0; i < count; ++i) {
        if (i == skip) continue;
        const u8* c = palette + i * 4;
        const Hsv8 h = hsv[static_cast<std::size_t>(i)] = rgb_to_hsv8(c[0], c[1], c[2]);
        if (c[3] == 0) continue; // see-through colours don't count for the ranges
        max_hue = std::max<int>(max_hue, h.hue);
        max_s = std::max<int>(max_s, h.saturation);
        min_s = std::min<int>(min_s, h.saturation);
        if (h.value > max_v) {
            max_v = h.value;
            if (h.saturation > 0) grey_hue = h.hue; // the brightest coloured entry's: greys turn with it
        }
        min_v = std::min<int>(min_v, h.value);
    }
    // Hue: the highest one lands on the asked-for hue, the others keep their distance to it. Saturation and value are
    // sliders: 0 takes the highest entry down to 0, 255 lifts the lowest one to 255, all entries moving together.
    const auto offset = [](int want, int hi, int lo) {
        const int range = std::max(1, hi + 255 - lo);
        return range * (want - ((hi * 255 / range) & 0xFF)) / 255;
    };
    const int ds = offset(to.saturation, max_s, min_s), dv = offset(to.value, max_v, min_v);
    const int dh = static_cast<int>(to.hue) - max_hue;
    for (int i = 0; i < count; ++i) {
        if (i == skip) continue;
        Hsv8 h = hsv[static_cast<std::size_t>(i)];
        if (h.saturation == 0) h.hue = static_cast<u16>(grey_hue);
        h.hue = static_cast<u16>((dh + h.hue + 360) % 360);
        h.saturation = static_cast<u8>(std::clamp(h.saturation + ds, 0, 255));
        h.value = static_cast<u8>(std::clamp(h.value + dv, 0, 255));
        hsv8_to_rgb(h, palette + i * 4);
    }
}

std::optional<Hsv8> sticker_own_colour(const Vfs& vfs, StickerSheet sheet, int design, std::string* error)
{
    const SheetPages& pages = kPages[sheet == StickerSheet::Bonnet ? 0 : 1];
    const auto page = load_page(vfs, pages, design + pages.first, 3, error); // the smallest: the colours are the same
    if (!page) return std::nullopt;
    // Where recolour_sticker_palette() moves nothing.
    int hue = 0, s_most = 0, s_least = 255, v_most = 0, v_least = 255;
    for (u32 i = 1; i < kStickerColours; ++i) {
        const u8* c = &page->clut[static_cast<std::size_t>(csm1_index(i)) * 4];
        if (c[3] == 0) continue;
        const Hsv8 h = rgb_to_hsv8(c[0], c[1], c[2]);
        hue = std::max<int>(hue, h.hue);
        s_most = std::max<int>(s_most, h.saturation), s_least = std::min<int>(s_least, h.saturation);
        v_most = std::max<int>(v_most, h.value), v_least = std::min<int>(v_least, h.value);
    }
    const auto rest = [](int most, int least) { return static_cast<u8>(most * 255 / std::max(1, most + 255 - least)); };
    return Hsv8{static_cast<u16>(hue), rest(s_most, s_least), rest(v_most, v_least)};
}

std::optional<Tim2Picture> compose_logo_sheet(const Vfs& vfs, const std::int8_t logos[kCarLogos], int lod,
                                              std::string* error)
{
    if (lod < 0 || lod > 1 || std::all_of(logos, logos + kCarLogos, [](std::int8_t id) { return id < 0; }))
        return std::nullopt;
    const auto data = vfs.load(kLogoEntries[lod], error);
    if (!data) return std::nullopt;
    const auto tim = decode_tim2(*data, error);
    if (!tim) return std::nullopt;
    const u32 w = static_cast<u32>(kLogoWidth >> lod), h = static_cast<u32>(kLogoHeight >> lod);
    Tim2Picture sheet = blank_sheet(w * 2, h * kCarLogos / 2);
    for (u32 i = 0; i < kCarLogos; ++i) {
        // no logo: the whole tile takes its first colour, whose palette stays clear [C: 0x150E30, same dump]
        for (u32 y = 0; y < h; ++y)
            std::memset(&sheet.indices[static_cast<std::size_t>((i / 2) * h + y) * sheet.width + (i & 1) * w],
                        static_cast<int>(16 * i), w);
        if (logos[i] < 0 || static_cast<std::size_t>(logos[i]) >= tim->pictures.size()) continue;
        const Tim2Picture& logo = tim->pictures[static_cast<std::size_t>(logos[i])];
        if (logo.width != w || logo.height != h || logo.image_type != 4 || logo.clut.size() < 16 * 4 || logo.indices.empty())
            continue;
        for (u32 y = 0; y < h; ++y)
            for (u32 x = 0; x < w; ++x)
                sheet.indices[static_cast<std::size_t>((i / 2) * h + y) * sheet.width + (i & 1) * w + x] =
                    static_cast<u8>((logo.indices[static_cast<std::size_t>(y) * w + x] & 15) + 16 * i);
        std::memcpy(&sheet.clut[static_cast<std::size_t>(i) * 16 * 4], logo.clut.data(), 16 * 4);
    }
    colour_sheet(sheet);
    return sheet;
}

std::optional<Tim2Picture> compose_sticker_sheet(const Vfs& vfs, StickerSheet sheet,
                                                 const CarSticker stickers[kStickersPerSheet], bool carbon, int lod,
                                                 u32 width, u32 height, std::string* error)
{
    if (lod < 0 || lod > 3 || width == 0 || height == 0) return std::nullopt;
    const SheetPages& pages = kPages[sheet == StickerSheet::Bonnet ? 0 : 1];
    Tim2Picture out = blank_sheet(width, height);
    bool any = false;
    const auto fits = [&](const Tim2Picture& p) { return p.width >= width && p.height >= height; };
    if (carbon && sheet == StickerSheet::Bonnet)
        if (const auto weave = load_page(vfs, pages, 0, lod, error); weave && fits(*weave)) {
            add_piece(out, *weave, kCarbonBase, kCarbonColours, 0xFF, nullptr);
            any = true;
        }
    for (int i = 0; i < kStickersPerSheet; ++i) {
        if (stickers[i].design < 0) continue;
        const auto design = load_page(vfs, pages, stickers[i].design + pages.first, lod, error);
        if (!design || !fits(*design)) continue;
        add_piece(out, *design, kStickerColours * i, kStickerColours, 0, &stickers[i]);
        any = true;
    }
    if (!any) return std::nullopt;
    colour_sheet(out);
    return out;
}

} // namespace txrd2r
