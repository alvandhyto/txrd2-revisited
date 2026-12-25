#include "base/checksum.hpp"

#include <array>

namespace txrd2r {

namespace {

std::array<u32, 256> make_crc_table()
{
    std::array<u32, 256> table{};
    for (u32 n = 0; n < 256; ++n) {
        u32 c = n;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        table[n] = c;
    }
    return table;
}

std::array<u16, 256> make_crc16_table()
{
    std::array<u16, 256> table{};
    for (u32 n = 0; n < 256; ++n) {
        u32 c = n << 8;
        for (int k = 0; k < 8; ++k) c = (c & 0x8000) ? (c << 1) ^ 0x1021u : c << 1;
        table[n] = static_cast<u16>(c);
    }
    return table;
}

} // namespace

u32 crc32(ByteSpan data, u32 crc)
{
    static const auto table = make_crc_table();
    crc = ~crc;
    for (u8 b : data) crc = table[(crc ^ b) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

u32 adler32(ByteSpan data, u32 adler)
{
    u32 a = adler & 0xFFFF, b = adler >> 16;
    for (u8 c : data) {
        a = (a + c) % 65521u;
        b = (b + a) % 65521u;
    }
    return (b << 16) | a;
}

u16 crc16_ccitt(ByteSpan data, u16 crc)
{
    static const auto table = make_crc16_table();
    for (u8 b : data) crc = static_cast<u16>((crc << 8) ^ table[((crc >> 8) ^ b) & 0xFF]);
    return crc;
}

} // namespace txrd2r
