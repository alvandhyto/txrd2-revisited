// A model of the PS2 Graphics Synthesizer's local memory layout (docs/formats/gs_memory.md).
//
// The GS stores pixels in 8 KiB pages made of 32 blocks of 256 bytes, and inside each block the pixels sit in a
// format-specific order. The same bytes read back in a different pixel format come out rearranged. Games use this to
// upload 4- and 8-bit textures as 16- or 32-bit images ("swizzled" data). Decoding such data means writing it the way
// the game uploads it and reading it the way the GS samples it, which is what this model does.
#pragma once

#include "base/bytes.hpp"

#include <vector>

namespace txrd2r {

// The GS pixel formats this model knows (values are the GS's own PSM codes).
enum class GsPsm : u8 {
    Ct32 = 0x00,
    Ct16 = 0x02,
    T8 = 0x13,
    T4 = 0x14,
};

// Bits per pixel of a format.
u32 gs_psm_bits(GsPsm psm);

// Address of pixel (x, y) in a buffer of width `bw` (in 64-pixel units, as in the GS registers), relative to the
// buffer's base, in units of the format's pixel size: words for Ct32, halfwords for Ct16, bytes for T8, nibbles
// for T4.
u32 gs_pixel_address(GsPsm psm, u32 x, u32 y, u32 bw);

// A piece of GS memory starting at a page boundary.
class GsMemory {
public:
    explicit GsMemory(std::size_t pages) : bytes_(pages * kPageBytes, 0) {}

    static constexpr std::size_t kPageBytes = 8192;

    // Pages needed for a rectangle (x, y, w, h) of `psm` in a buffer of width `bw`.
    static std::size_t pages_for(GsPsm psm, u32 x, u32 y, u32 w, u32 h, u32 bw);

    // Host-to-GS transfer: `src` holds w*h pixels row by row, packed at the format's size. Returns false if the
    // rectangle doesn't fit.
    bool write(GsPsm psm, u32 bw, u32 x, u32 y, u32 w, u32 h, ByteSpan src);

    // One pixel's raw value (an index for T8/T4, the colour word for Ct32/Ct16).
    u32 read(GsPsm psm, u32 bw, u32 x, u32 y) const;

private:
    std::vector<u8> bytes_;
};

} // namespace txrd2r
