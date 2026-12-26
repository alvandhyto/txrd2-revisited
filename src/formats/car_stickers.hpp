// The pictures the game composes for a car's stickers (docs/formats/car_model.md §10 "Stickers"): the sheet of
// sixteen maker logos (body picture slot 5) and the two sheets that go over the paint, bonnet (slot 1) and body
// (slot 2). All parts come from the archive; the garage record says which.
#pragma once

#include "base/bytes.hpp"
#include "formats/tim2.hpp"

#include <optional>
#include <string>

namespace txrd2r {

class Vfs;

inline constexpr int kCarLogos = 16;       // record +0x6C … +0x7B
inline constexpr int kStickersPerSheet = 5;
inline constexpr u16 kStickerOwnColours = 360; // hue ≥ 360: the design's own palette

struct CarSticker {
    int design = -1; // −1 = none; else the page of the sheet's archive entry
    u16 hue = kStickerOwnColours;
    u8 saturation = 0, value = 0;
    bool operator==(const CarSticker&) const = default;
};

enum class StickerSheet { Bonnet, Body };

// [C: 0x1CBBF0 / 0x1CBDD0] the game's integer HSV: hue 0-359, saturation and value 0-255.
struct Hsv8 {
    u16 hue = 0;
    u8 saturation = 0, value = 0;
};
Hsv8 rgb_to_hsv8(u8 r, u8 g, u8 b);
void hsv8_to_rgb(const Hsv8& c, u8 out[3]);

// [C: 0x176D30] moves a palette (`count` RGBA entries, PS2 alpha) to the sticker's colour; entry `skip` is left out.
void recolour_sticker_palette(u8* palette, int count, int skip, const CarSticker& to);

// [C: 0x178CD0; the GT-R's sheet in the garage GS dump of 2026-12-20, texel for texel] logo ids (−1 = none) laid out two to a row,
// logo i with palette entries 16 i … 16 i + 15. `lod` 0 or 1 (the archive has the logos in two sizes); others: none.
std::optional<Tim2Picture> compose_logo_sheet(const Vfs& vfs, const std::int8_t logos[kCarLogos], int lod,
                                              std::string* error);

// [C: 0x17B270, 0x17CF50] a sheet of `width` × `height`: the carbon weave first when asked for (bonnet only), then the
// five stickers in order, sticker i with palette entries 48 i … 48 i + 47. nullopt when there is nothing to show.
std::optional<Tim2Picture> compose_sticker_sheet(const Vfs& vfs, StickerSheet sheet,
                                                 const CarSticker stickers[kStickersPerSheet], bool carbon, int lod,
                                                 u32 width, u32 height, std::string* error);

// The colour that leaves a design as it is: what the record gets for it and the sliders start at (specs/dress_up_shop.md §7).
std::optional<Hsv8> sticker_own_colour(const Vfs& vfs, StickerSheet sheet, int design, std::string* error);

} // namespace txrd2r
