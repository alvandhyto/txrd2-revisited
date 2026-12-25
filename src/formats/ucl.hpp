// UCL "uclpack" container holding NRV2B streams with a 32-bit little-endian bit buffer (docs/formats/ucl_nrv2b.md).
//
// Nearly every BUILD.DAT entry is stored this way. Written from the format description in the doc,
// not from any existing implementation.
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace txrd2r {

inline constexpr u8 kUclMagic[8] = {0x00, 0xE9, 0x55, 0x43, 0x4C, 0xFF, 0x01, 0x1A};
inline constexpr std::size_t kUclHeaderSize = 18;
// Method byte found in every container on the disc. Standard UCL would read it as "NRV2B, 8-bit bit buffer";
// the streams themselves use a 32-bit LE bit buffer (ucl_nrv2b.md §1).
inline constexpr u8 kUclMethodNrv2bTagged = 0x2B;

struct UclHeader {
    u32 flags = 0; // bit 0: Adler-32 of each decompressed block follows its header; bit 1: of each compressed block
    u8 method = 0;
    u8 level = 0;
    u32 block_size = 0; // largest decompressed block
};

bool is_ucl(ByteSpan data);
std::optional<UclHeader> parse_ucl_header(ByteSpan data);

// Decodes one raw NRV2B stream with a 32-bit LE bit buffer (no container). On success returns true and sets the
// number of input bytes consumed (up to and including the end marker) and output bytes produced.
bool nrv2b_le32_decode(ByteSpan src, std::span<u8> dst, std::size_t* src_used, std::size_t* dst_written);

// Unpacks a whole uclpack container. `expected_size` (0 = unknown) is checked against the total output.
// `container_size`, if not null, receives how many input bytes the container occupied, end marker included.
std::optional<std::vector<u8>> ucl_unpack(ByteSpan src, std::size_t expected_size, std::string* error,
                                          std::size_t* container_size = nullptr);

} // namespace txrd2r
