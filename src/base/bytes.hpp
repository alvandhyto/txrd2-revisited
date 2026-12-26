// Little/big-endian readers and the integer aliases used everywhere.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace txrd2r {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i8 = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;

using ByteSpan = std::span<const u8>;

inline u16 read_le16(const u8* p) { return static_cast<u16>(p[0] | (p[1] << 8)); }

inline u32 read_le32(const u8* p)
{
    return static_cast<u32>(p[0]) | (static_cast<u32>(p[1]) << 8) | (static_cast<u32>(p[2]) << 16) |
           (static_cast<u32>(p[3]) << 24);
}

inline u32 read_be32(const u8* p)
{
    return (static_cast<u32>(p[0]) << 24) | (static_cast<u32>(p[1]) << 16) | (static_cast<u32>(p[2]) << 8) |
           static_cast<u32>(p[3]);
}

} // namespace txrd2r
