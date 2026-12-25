// Minimal PNG writer (8-bit RGBA, no compression: zlib "stored" blocks). For research exports and screenshots,
// where simplicity beats file size.
#pragma once

#include "base/bytes.hpp"

#include <filesystem>
#include <vector>

namespace txrd2r {

std::vector<u8> encode_png_rgba(u32 width, u32 height, ByteSpan rgba);
bool write_png_rgba(const std::filesystem::path& path, u32 width, u32 height, ByteSpan rgba);

} // namespace txrd2r
