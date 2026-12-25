// TIM2: Sony's PS2 texture format (docs/formats/tim2.md). Decodes the top mip level of every picture to RGBA8.
//
// TIM2 files appear both as whole archive entries and embedded at 16-byte-aligned offsets inside other entries.
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

enum class Tim2ImageType : u8 {
    Rgba16 = 1,   // A1B5G5R5
    Rgb24 = 2,
    Rgba32 = 3,
    Indexed4 = 4, // 16-colour palette, low nibble = left pixel
    Indexed8 = 5, // 256-colour palette
};

struct Tim2Picture {
    u32 width = 0;
    u32 height = 0;
    u8 image_type = 0;
    u8 clut_type = 0;      // bits 0-5: palette colour format (1/2/3 = 16/24/32-bit), bit 7: CSM2 (linear) palette
    u8 mipmaps = 0;
    u16 clut_colors = 0;   // may hold several palettes
    u64 gs_tex0 = 0;       // the GS register value the game would upload with it
    u8 picture_format = 0; // header byte +16; its high nibble selects a swizzled upload (tim2.md §6)
    bool swizzled = false; // pixels were stored in GS memory order and have been rearranged
    u16 gs_x = 0;          // where the game places the picture inside its texture buffer (tim2.md §6.2)
    u16 gs_y = 0;
    std::vector<u8> rgba;  // width * height * 4, alpha already scaled from the PS2 range (0x80 = opaque)
    // Indexed pictures only: for every pixel in row order, the slot it reads in the stored palette data (CSM1
    // order already applied for 8-bit), and that palette data, all palettes. Lets callers colour a picture with
    // another palette (fonts, font.md §4).
    std::vector<u8> indices;
    std::vector<u8> clut;
};

// RGBA8 of colour `index` of a palette (`format`: 1/2/3 = 16/24/32-bit). Alpha scaled from the PS2 range.
void tim2_clut_color(const u8* clut, u8 format, u32 index, u8 out[4]);

struct Tim2File {
    u8 version = 0;
    u8 alignment = 0;      // 0: pictures follow the 16-byte header; 1: 128-byte aligned
    std::vector<Tim2Picture> pictures;
    std::size_t size = 0;  // bytes the file occupies, header included
};

inline constexpr u8 kTim2Magic[4] = {'T', 'I', 'M', '2'};

std::optional<Tim2File> decode_tim2(ByteSpan data, std::string* error);

// Offsets of plausible TIM2 headers (magic at a 16-byte-aligned offset) anywhere in `data`.
std::vector<std::size_t> find_tim2(ByteSpan data);

// GS pixel format the game uploads a picture's data with (tim2.md §6.1): 0x00 (PSMCT32) or 0x02 (PSMCT16) for
// swizzled pictures, or the picture's own format (returned as 0xFF) for plain ones.
u8 tim2_upload_psm(u8 picture_format, u32 width, u32 height);

// PS2 alpha (0..0x80, 0x80 = opaque) to 8-bit alpha.
inline u8 ps2_alpha_to_8bit(u8 a) { return a >= 0x80 ? 255 : static_cast<u8>(a * 2); }

// Index mapping for CSM1 256-colour palettes: within each 32-entry block, entries 8-15 and 16-23 swap places.
inline u32 csm1_index(u32 i) { return (i & ~0x18u) | ((i & 0x08u) << 1) | ((i & 0x10u) >> 1); }

} // namespace txrd2r
