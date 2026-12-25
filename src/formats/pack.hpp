// "Pack": the game's simple multi-item container (docs/formats/pack.md). A count, a table of item offsets,
// then the items, each 16-byte aligned. Items can be TIM2 textures, XVI0 models, raw data or further packs.
//
// Entries carry no type marker, so we recognise a pack by its exact shape (pack.md §2). The game itself knows
// from context which entries are packs.
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

struct PackItem {
    u32 offset = 0;
    u32 size = 0; // up to the next item's offset, or to the end of the data for the last one
};

// Byte offset where the first item must start for a pack of `count` items (pack.md §1).
inline constexpr u32 pack_first_item_offset(u32 count) { return ((4 + 4 * count + 4 + 15) / 16) * 16 + 16; }

std::optional<std::vector<PackItem>> parse_pack(ByteSpan data);

// A short label for an item's contents: "tim2", "xvi0", "pack", "iecs" or "data".
const char* classify_item(ByteSpan item);

} // namespace txrd2r
