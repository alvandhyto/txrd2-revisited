#include "base/png.hpp"

#include "base/checksum.hpp"
#include "base/file.hpp"

#include <algorithm>

namespace txrd2r {

namespace {

void put_be32(std::vector<u8>& out, u32 v)
{
    for (int s = 24; s >= 0; s -= 8) out.push_back(static_cast<u8>(v >> s));
}

void put_chunk(std::vector<u8>& out, const char type[4], const std::vector<u8>& body)
{
    put_be32(out, static_cast<u32>(body.size()));
    const std::size_t crc_from = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), body.begin(), body.end());
    put_be32(out, crc32(ByteSpan(out.data() + crc_from, out.size() - crc_from)));
}

} // namespace

std::vector<u8> encode_png_rgba(u32 width, u32 height, ByteSpan rgba)
{
    // Raw scanlines, each prefixed with filter type 0 (none).
    const std::size_t stride = static_cast<std::size_t>(width) * 4;
    std::vector<u8> raw;
    raw.reserve((stride + 1) * height);
    for (u32 y = 0; y < height; ++y) {
        raw.push_back(0);
        raw.insert(raw.end(), rgba.begin() + static_cast<std::ptrdiff_t>(y * stride),
                   rgba.begin() + static_cast<std::ptrdiff_t>((y + 1) * stride));
    }

    // zlib stream: header, stored blocks of at most 65535 bytes, Adler-32 of the raw data.
    std::vector<u8> z = {0x78, 0x01};
    std::size_t pos = 0;
    do {
        const std::size_t n = std::min<std::size_t>(65535, raw.size() - pos);
        const bool last = pos + n == raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back(static_cast<u8>(n));
        z.push_back(static_cast<u8>(n >> 8));
        z.push_back(static_cast<u8>(~n));
        z.push_back(static_cast<u8>(~n >> 8));
        z.insert(z.end(), raw.begin() + static_cast<std::ptrdiff_t>(pos),
                 raw.begin() + static_cast<std::ptrdiff_t>(pos + n));
        pos += n;
    } while (pos < raw.size());
    put_be32(z, adler32(raw));

    std::vector<u8> out = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    std::vector<u8> ihdr;
    put_be32(ihdr, width);
    put_be32(ihdr, height);
    ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0}); // 8-bit, RGBA, deflate, adaptive filtering, no interlace
    put_chunk(out, "IHDR", ihdr);
    put_chunk(out, "IDAT", z);
    put_chunk(out, "IEND", {});
    return out;
}

bool write_png_rgba(const std::filesystem::path& path, u32 width, u32 height, ByteSpan rgba)
{
    if (rgba.size() != static_cast<std::size_t>(width) * height * 4) return false;
    return write_whole_file(path, encode_png_rgba(width, height, rgba));
}

} // namespace txrd2r
