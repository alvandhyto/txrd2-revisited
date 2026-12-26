// The decals of CUTTING SHEET TUNE (docs/specs/dress_up_shop.md §3): 385 designs for the bonnet and 415 for the body, in
// thirteen categories, their names, which of them the player has, and the ready-made sets.
#pragma once

#include "base/bytes.hpp"
#include "formats/car_stickers.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class ExeImage;
class SaveState;
class TextBank;

inline constexpr int kDecalCategories = 13, kArtDecals = 10, kMakerDecals = 11, kPartMakerDecals = 12;
inline constexpr int kLowerLayerCategories = 11; // the makers' are for the topmost layer only

// One side's five layers, the last on top, and which of them have the LUSTER finish.
struct DecalSide {
    std::array<CarSticker, kStickersPerSheet> layer{};
    u8 luster = 0;
    bool any() const;
    bool operator==(const DecalSide&) const = default;
};
using CarDecals = std::array<DecalSide, 2>; // by StickerSheet

// In a car's record: 32 bytes a side, six a layer and the finish at +0x1E.
inline constexpr u32 kDecalsOfRecord = 0x7C, kDecalBytes = 64;
CarDecals read_decals(const std::vector<u8>& record);
void write_decals(const CarDecals& decals, std::vector<u8>& record);

int decal_category(int side, int design);
// Whether its colour can be changed, and whether the shop marks it as one that has a colour. (0x264790, 0x2648A0)
bool decal_recolours(int side, int design);
bool decal_marked(int side, int design);
// LUSTER is for a car with decals, but not with a car maker's. (0x264640)
bool luster_allowed(const CarDecals& decals);
// The designs of a category to choose from: some of ART's come from rivals who were beaten; `maker`: only that car maker's of
// MAKER-1, unless −1. (0x264180)
std::vector<int> decals_to_choose(int side, int category, int maker, const SaveState& save);
std::vector<u16> decal_name(const TextBank& bank, int side, int design); // 0x25B350

// The sets (0x264B00), read from the player's disc.
class DecalSets {
public:
    static std::optional<DecalSets> load(const ExeImage& exe, std::string* error);
    int count(int side) const { return static_cast<int>(sets_[static_cast<std::size_t>(side)].size()); }
    const std::array<i16, kStickersPerSheet>& designs(int side, int set) const { return sets_[static_cast<std::size_t>(side)][static_cast<std::size_t>(set)]; }

private:
    std::array<std::vector<std::array<i16, kStickersPerSheet>>, 2> sets_;
};

} // namespace txrd2r
