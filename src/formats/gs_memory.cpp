#include "formats/gs_memory.hpp"

#include <algorithm>

namespace txrd2r {

namespace {

// Block numbers inside a page (gs_memory.md §2). Ct32 and T8 pages are 8 blocks wide and 4 tall; Ct16 and T4
// pages are 4 wide and 8 tall.
constexpr u8 kBlocks8x4[4][8] = {
    {0, 1, 4, 5, 16, 17, 20, 21},
    {2, 3, 6, 7, 18, 19, 22, 23},
    {8, 9, 12, 13, 24, 25, 28, 29},
    {10, 11, 14, 15, 26, 27, 30, 31},
};
constexpr u8 kBlocks4x8[8][4] = {
    {0, 2, 8, 10},  {1, 3, 9, 11},  {4, 6, 12, 14},  {5, 7, 13, 15},
    {16, 18, 24, 26}, {17, 19, 25, 27}, {20, 22, 28, 30}, {21, 23, 29, 31},
};

struct PageShape {
    u32 width_shift;  // page width = 1 << width_shift pixels
    u32 height_shift; // page height = 1 << height_shift pixels
};

PageShape page_shape(GsPsm psm)
{
    switch (psm) {
    case GsPsm::Ct32: return {6, 5};  // 64 x 32
    case GsPsm::Ct16: return {6, 6};  // 64 x 64
    case GsPsm::T8: return {7, 6};    // 128 x 64
    case GsPsm::T4: return {7, 7};    // 128 x 128
    }
    return {6, 5};
}

// Pages across a buffer of width bw (64-pixel units).
u32 pages_across(GsPsm psm, u32 bw)
{
    const u32 p = page_shape(psm).width_shift == 7 ? bw / 2 : bw;
    return std::max(p, 1u);
}

// Word inside a Ct32 column (8 x 2 pixels, 16 words): gs_memory.md §3.
constexpr u32 column32_word(u32 i, u32 r) { return (i >> 1) * 4 + (i & 1) + r * 2; }

// Rotating index used by the T8 and T4 column layouts: every other pair of rows starts half a group later, and
// which pair that is alternates between even and odd columns (gs_memory.md §3).
constexpr u32 column_rotate(u32 x, u32 r, u32 c) { return ((x & 7) + 4 * ((r >> 1) ^ (c & 1))) & 7; }

} // namespace

u32 gs_psm_bits(GsPsm psm)
{
    switch (psm) {
    case GsPsm::Ct32: return 32;
    case GsPsm::Ct16: return 16;
    case GsPsm::T8: return 8;
    case GsPsm::T4: return 4;
    }
    return 0;
}

u32 gs_pixel_address(GsPsm psm, u32 x, u32 y, u32 bw)
{
    const PageShape s = page_shape(psm);
    const u32 page = (x >> s.width_shift) + (y >> s.height_shift) * pages_across(psm, bw);
    switch (psm) {
    case GsPsm::Ct32: { // block 8 x 8, column 8 x 2
        const u32 block = kBlocks8x4[(y >> 3) & 3][(x >> 3) & 7];
        return page * 2048 + block * 64 + ((y >> 1) & 3) * 16 + column32_word(x & 7, y & 1);
    }
    case GsPsm::Ct16: { // block 16 x 8, column 16 x 2: two Ct32 columns' halfwords interleaved
        const u32 block = kBlocks4x8[(y >> 3) & 7][(x >> 4) & 3];
        return page * 4096 + block * 128 + ((y >> 1) & 3) * 32 + 2 * column32_word(x & 7, y & 1) + ((x >> 3) & 1);
    }
    case GsPsm::T8: { // block 16 x 16, column 16 x 4
        const u32 block = kBlocks8x4[(y >> 4) & 3][(x >> 4) & 7];
        const u32 c = (y >> 2) & 3, r = y & 3, j = column_rotate(x, r, c);
        return (page * 32 + block) * 256 + c * 64 + (r >> 1) + (r & 1) * 8 + ((x >> 3) & 1) * 2 + (j >> 1) * 16 +
               (j & 1) * 4;
    }
    case GsPsm::T4: { // block 32 x 16, column 32 x 4
        const u32 block = kBlocks4x8[(y >> 4) & 7][(x >> 5) & 3];
        const u32 c = (y >> 2) & 3, r = y & 3, j = column_rotate(x, r, c);
        return (page * 32 + block) * 512 + c * 128 + (r >> 1) + (r & 1) * 16 + ((x >> 3) & 3) * 2 + (j >> 1) * 32 +
               (j & 1) * 8;
    }
    }
    return 0;
}

std::size_t GsMemory::pages_for(GsPsm psm, u32 x, u32 y, u32 w, u32 h, u32 bw)
{
    if (w == 0 || h == 0) return 0;
    const PageShape s = page_shape(psm);
    return ((x + w - 1) >> s.width_shift) + ((y + h - 1) >> s.height_shift) * pages_across(psm, bw) + 1;
}

bool GsMemory::write(GsPsm psm, u32 bw, u32 x, u32 y, u32 w, u32 h, ByteSpan src)
{
    const u32 bits = gs_psm_bits(psm);
    const PageShape s = page_shape(psm);
    if (x + w > (pages_across(psm, bw) << s.width_shift)) return false; // would wrap around the buffer
    if (pages_for(psm, x, y, w, h, bw) * kPageBytes > bytes_.size()) return false;
    if (static_cast<u64>(w) * h * bits / 8 > src.size()) return false;
    std::size_t k = 0;
    for (u32 yy = 0; yy < h; ++yy) {
        for (u32 xx = 0; xx < w; ++xx, ++k) {
            const u32 a = gs_pixel_address(psm, x + xx, y + yy, bw);
            switch (psm) {
            case GsPsm::Ct32:
                for (int b = 0; b < 4; ++b) bytes_[a * 4 + b] = src[k * 4 + b];
                break;
            case GsPsm::Ct16:
                bytes_[a * 2] = src[k * 2];
                bytes_[a * 2 + 1] = src[k * 2 + 1];
                break;
            case GsPsm::T8:
                bytes_[a] = src[k];
                break;
            case GsPsm::T4: {
                const u8 v = (k & 1) ? (src[k / 2] >> 4) : (src[k / 2] & 15);
                u8& d = bytes_[a / 2];
                d = (a & 1) ? static_cast<u8>((d & 0x0F) | (v << 4)) : static_cast<u8>((d & 0xF0) | v);
                break;
            }
            }
        }
    }
    return true;
}

u32 GsMemory::read(GsPsm psm, u32 bw, u32 x, u32 y) const
{
    const u32 a = gs_pixel_address(psm, x, y, bw);
    switch (psm) {
    case GsPsm::Ct32: return read_le32(&bytes_[a * 4]);
    case GsPsm::Ct16: return read_le16(&bytes_[a * 2]);
    case GsPsm::T8: return bytes_[a];
    case GsPsm::T4: return (a & 1) ? (bytes_[a / 2] >> 4) : (bytes_[a / 2] & 15);
    }
    return 0;
}

} // namespace txrd2r
