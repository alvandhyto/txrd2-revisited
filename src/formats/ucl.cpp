#include "formats/ucl.hpp"

#include "base/checksum.hpp"

#include <cstring>

namespace txrd2r {

bool is_ucl(ByteSpan data) { return data.size() >= sizeof kUclMagic && std::memcmp(data.data(), kUclMagic, 8) == 0; }

std::optional<UclHeader> parse_ucl_header(ByteSpan data)
{
    if (data.size() < kUclHeaderSize || !is_ucl(data)) return std::nullopt;
    UclHeader h;
    h.flags = read_be32(&data[8]);
    h.method = data[12];
    h.level = data[13];
    h.block_size = read_be32(&data[14]);
    return h;
}

// Bitstream rules (ucl_nrv2b.md §2): flag bits are read MSB-first from 32-bit little-endian "bit words" that are
// fetched from the same input stream as literals and offset bytes, at the moment the first bit of a new word is
// needed.
bool nrv2b_le32_decode(ByteSpan src, std::span<u8> dst, std::size_t* src_used, std::size_t* dst_written)
{
    std::size_t ip = 0;
    std::size_t op = 0;
    u32 bit_word = 0;
    int bits_left = 0;
    u32 last_offset = 1;
    bool overrun = false;

    auto next_byte = [&]() -> u32 {
        if (ip >= src.size()) {
            overrun = true;
            return 0;
        }
        return src[ip++];
    };
    auto next_bit = [&]() -> u32 {
        if (bits_left == 0) {
            if (src.size() - ip < 4) {
                overrun = true;
                return 0;
            }
            bit_word = read_le32(&src[ip]);
            ip += 4;
            bits_left = 32;
        }
        --bits_left;
        return (bit_word >> bits_left) & 1;
    };

    for (;;) {
        // §3.1: a run of literals, each announced by a 1 bit.
        while (next_bit()) {
            if (overrun || op >= dst.size()) return false;
            const u32 b = next_byte();
            if (overrun) return false;
            dst[op++] = static_cast<u8>(b);
        }
        if (overrun) return false;

        // §3.2: match offset, as an Elias-gamma-like number of at least 2.
        u32 offset = 1;
        do {
            offset = offset * 2 + next_bit();
            if (overrun || offset > 0x00FFFFFFu + 3) return false;
        } while (!next_bit());
        if (overrun) return false;

        if (offset == 2) {
            offset = last_offset; // "same offset as the previous match"
        } else {
            offset = (offset - 3) * 256 + next_byte();
            if (overrun) return false;
            if (offset == 0xFFFFFFFFu) break; // §3.4: end of stream
            last_offset = ++offset;
        }

        // §3.3: match length.
        u32 length = next_bit();
        length = length * 2 + next_bit();
        if (length == 0) {
            length = 1;
            do {
                length = length * 2 + next_bit();
                if (overrun || length >= dst.size() + 2) return false;
            } while (!next_bit());
            length += 2;
        }
        if (overrun) return false;
        if (offset > 0xD00) ++length; // far matches are at least one byte longer
        const std::size_t count = static_cast<std::size_t>(length) + 1;

        if (offset > op || count > dst.size() - op) return false;
        // Byte-by-byte on purpose: overlapping copies (offset < count) repeat the pattern.
        for (std::size_t i = 0; i < count; ++i, ++op) dst[op] = dst[op - offset];
    }

    if (src_used) *src_used = ip;
    if (dst_written) *dst_written = op;
    return true;
}

std::optional<std::vector<u8>> ucl_unpack(ByteSpan src, std::size_t expected_size, std::string* error,
                                          std::size_t* container_size)
{
    auto fail = [&](const std::string& why) -> std::optional<std::vector<u8>> {
        if (error) *error = why;
        return std::nullopt;
    };
    const auto header = parse_ucl_header(src);
    if (!header) return fail("not a UCL container");
    // ucl_nrv2b.md §1: the header says 0x2B, which standard UCL calls NRV2B with an 8-bit bit buffer, but every
    // stream on the disc uses a 32-bit little-endian bit buffer. Decode what the disc actually contains.
    if (header->method != kUclMethodNrv2bTagged) return fail("unsupported UCL method " + std::to_string(header->method));
    if (header->flags & ~3u) return fail("unsupported UCL flags");

    std::vector<u8> out;
    out.reserve(expected_size);
    std::size_t pos = kUclHeaderSize;
    for (;;) {
        if (pos + 4 > src.size()) return fail("truncated block header");
        const u32 out_len = read_be32(&src[pos]);
        pos += 4;
        if (out_len == 0) break; // end of container
        if (out_len > header->block_size) return fail("block larger than declared block size");
        if (pos + 4 > src.size()) return fail("truncated block header");
        const u32 in_len = read_be32(&src[pos]);
        pos += 4;

        u32 sum_out = 0, sum_in = 0;
        if (header->flags & 1) {
            if (pos + 4 > src.size()) return fail("truncated checksum");
            sum_out = read_be32(&src[pos]);
            pos += 4;
        }
        if (header->flags & 2) {
            if (pos + 4 > src.size()) return fail("truncated checksum");
            sum_in = read_be32(&src[pos]);
            pos += 4;
        }
        if (in_len > src.size() - pos || in_len > out_len) return fail("block data out of range");
        const ByteSpan block_in = src.subspan(pos, in_len);
        if ((header->flags & 2) && adler32(block_in) != sum_in) return fail("compressed block checksum mismatch");

        const std::size_t base = out.size();
        out.resize(base + out_len);
        const std::span<u8> block_out(out.data() + base, out_len);
        if (in_len == out_len) {
            std::memcpy(block_out.data(), block_in.data(), in_len); // stored block
        } else {
            std::size_t used = 0, written = 0;
            if (!nrv2b_le32_decode(block_in, block_out, &used, &written)) return fail("corrupt NRV2B stream");
            if (used != in_len || written != out_len) return fail("NRV2B block size mismatch");
        }
        if ((header->flags & 1) && adler32(block_out) != sum_out) return fail("block checksum mismatch");
        pos += in_len;
    }
    if (expected_size && out.size() != expected_size) return fail("unpacked size differs from expected size");
    if (container_size) *container_size = pos;
    return out;
}

} // namespace txrd2r
