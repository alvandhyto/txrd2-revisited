// CRC-32 (IEEE, as used by PNG and zlib containers), Adler-32 (zlib, UCL) and CRC-16/CCITT-FALSE (the memory
// card data files, docs/formats/memcard.md §5).
#pragma once

#include "base/bytes.hpp"

namespace txrd2r {

u32 crc32(ByteSpan data, u32 crc = 0);
u32 adler32(ByteSpan data, u32 adler = 1);
// Polynomial 0x1021, most significant bit first, start 0xFFFF, no final XOR.
u16 crc16_ccitt(ByteSpan data, u16 crc = 0xFFFF);

} // namespace txrd2r
