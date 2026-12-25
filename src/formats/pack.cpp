#include "formats/pack.hpp"

#include <algorithm>
#include <cstring>

namespace txrd2r {

namespace {
constexpr u32 kMaxItems = 4096;
} // namespace

std::optional<std::vector<PackItem>> parse_pack(ByteSpan d)
{
    if (d.size() < 8) return std::nullopt;
    const u32 count = read_le32(d.data());
    if (count == 0 || count > kMaxItems) return std::nullopt;
    const u32 first = pack_first_item_offset(count);
    if (first > d.size()) return std::nullopt;

    std::vector<PackItem> items(count);
    for (u32 i = 0; i < count; ++i) items[i].offset = read_le32(&d[4 + 4 * i]);
    if (items[0].offset != first) return std::nullopt;
    // Everything between the table and the first item is zero.
    if (!std::all_of(d.begin() + 4 + 4 * count, d.begin() + first, [](u8 b) { return b == 0; })) return std::nullopt;
    for (u32 i = 0; i < count; ++i) {
        const u32 off = items[i].offset;
        const u32 end = i + 1 < count ? items[i + 1].offset : static_cast<u32>(d.size());
        if (off % 16 || off > end || end > d.size()) return std::nullopt;
        items[i].size = end - off;
    }
    return items;
}

const char* classify_item(ByteSpan item)
{
    if (item.size() >= 4) {
        if (std::memcmp(item.data(), "TIM2", 4) == 0) return "tim2";
        if (std::memcmp(item.data(), "0IVX", 4) == 0) return "xvi0";
        if (std::memcmp(item.data(), "IECS", 4) == 0) return "iecs";
    }
    if (parse_pack(item)) return "pack";
    return "data";
}

} // namespace txrd2r
