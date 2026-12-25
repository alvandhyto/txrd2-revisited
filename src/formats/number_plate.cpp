#include "formats/number_plate.hpp"

#include "vfs/vfs.hpp"

#include <array>
#include <cstdint>

namespace txrd2r {

namespace {

// car_model.md §10 "Number plate": the table at 0x3988B0, one row per plate type [C]
constexpr std::array<PlateStyle, kPlateTypeCount> kStyles = {{
    {-1, -1, 0, 15, 0, 0, 0, 0},
    {24, 21, 3, 15, 4, 16, 20, 32},
    {33, 21, 0, 15, 4, 16, 20, 32},
    {35, 21, 1, 15, 4, 16, 20, 32},
    {37, 21, 2, 15, 4, 16, 20, 32},
    {36, 22, 0, 2, 4, 16, 20, 32},
    {38, 23, 0, 2, 4, 16, 20, 32},
    {32, 21, 2, 15, 4, 16, 20, 32},
    {34, 21, 2, 15, 4, 16, 20, 32},
    {40, 21, 0, 15, 4, 16, 20, 32},
    {41, 21, 0, 15, 4, 16, 20, 32},
    {25, 21, 0, 15, 4, 16, 20, 32},
    {26, 21, 2, 15, 4, 16, 20, 32},
    {27, 21, 2, 15, 4, 16, 20, 32},
    {28, 21, 2, 15, 4, 16, 20, 32},
    {29, 21, 0, 15, 4, 16, 20, 32},
    {30, 21, 0, 15, 4, 16, 20, 32},
    {31, 21, 2, 15, 4, 16, 20, 32},
}};

std::optional<Tim2Picture> load_picture(const Vfs& vfs, int entry, std::string* error)
{
    const auto data = vfs.load(static_cast<std::size_t>(entry), error);
    if (!data) return std::nullopt;
    auto tim = decode_tim2(*data, error);
    if (!tim || tim->pictures.empty() || tim->pictures.front().image_type != 4 ||
        tim->pictures.front().indices.empty()) {
        if (error) *error = "plate entry " + std::to_string(entry) + ": not a 4-bit picture";
        return std::nullopt;
    }
    return std::move(tim->pictures.front());
}

} // namespace

const PlateStyle* plate_style(int type)
{
    return type > 0 && type < kPlateTypeCount ? &kStyles[static_cast<std::size_t>(type)] : nullptr;
}

int plate_draw_type(int type, bool lit)
{
    if (!lit && type == 6) return 4;
    if (!lit && type == 5) return 3;
    return type;
}

std::optional<Tim2Picture> compose_number_plate(const Vfs& vfs, int type, const u8 chars[kPlateChars], bool lit,
                                                std::string* error)
{
    const PlateStyle* style = plate_style(plate_draw_type(type, lit));
    if (!style) {
        if (error) *error = "plate type " + std::to_string(type) + ": none";
        return std::nullopt;
    }
    auto plate = load_picture(vfs, style->background, error);
    const auto font = load_picture(vfs, style->font, error);
    if (!plate || !font) return std::nullopt;
    const int pw = static_cast<int>(plate->width), ph = static_cast<int>(plate->height);
    const int fw = static_cast<int>(font->width), fh = static_cast<int>(font->height);
    const int per_row = fw / style->cell_w;

    // the six cells: cell c sits at ((c · w) mod sheet width, (c / cells per row) · h)
    for (int i = 0; i < kPlateChars; ++i) {
        const int c = static_cast<std::int8_t>(chars[i]);
        const int sx = (style->cell_w * c) % fw, sy = style->cell_h * (c / per_row);
        const int dx = style->x + i * style->cell_w;
        for (int y = 0; y < style->cell_h; ++y)
            for (int x = 0; x < style->cell_w; ++x) {
                const int fx = sx + x, fy = sy + y, px = dx + x, py = style->y + y;
                if (fx < 0 || fy < 0 || fx >= fw || fy >= fh || px >= pw || py >= ph) continue;
                const u8 v = font->indices[static_cast<std::size_t>(fy * fw + fx)] & 15;
                if (v >= style->threshold) plate->indices[static_cast<std::size_t>(py * pw + px)] = v;
            }
    }
    // palette slots threshold … 15 from the sheet's chosen palette (32-bit entries)
    const std::size_t from = static_cast<std::size_t>(style->palette) * 16 * 4;
    for (int k = style->threshold; k < 16; ++k) {
        const std::size_t d = static_cast<std::size_t>(k) * 4, s = from + d;
        if (d + 4 <= plate->clut.size() && s + 4 <= font->clut.size())
            for (int b = 0; b < 4; ++b) plate->clut[d + static_cast<std::size_t>(b)] = font->clut[s + static_cast<std::size_t>(b)];
    }
    const u8 format = static_cast<u8>(plate->clut_type & 0x3F);
    for (std::size_t p = 0; p < plate->indices.size(); ++p)
        tim2_clut_color(plate->clut.data(), format, plate->indices[p], &plate->rgba[p * 4]);
    return plate;
}

} // namespace txrd2r
