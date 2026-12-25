#include "formats/tim2.hpp"

#include "formats/gs_memory.hpp"

#include <algorithm>
#include <cstring>

namespace txrd2r {

namespace {

constexpr std::size_t kFileHeaderSize = 16;
constexpr std::size_t kPictureHeaderMin = 48;

void clut_color(const u8* clut, u8 format, u32 index, u8 out[4]);

} // namespace

void tim2_clut_color(const u8* clut, u8 format, u32 index, u8 out[4]) { clut_color(clut, format, index, out); }

namespace {

// One palette colour from the CLUT, in the CLUT's own format. Returns RGBA8.
void clut_color(const u8* clut, u8 format, u32 index, u8 out[4])
{
    switch (format) {
    case 1: { // 16-bit A1B5G5R5
        const u16 v = read_le16(clut + 2 * index);
        out[0] = static_cast<u8>((v & 31) * 255 / 31);
        out[1] = static_cast<u8>(((v >> 5) & 31) * 255 / 31);
        out[2] = static_cast<u8>(((v >> 10) & 31) * 255 / 31);
        out[3] = (v & 0x8000) ? 255 : 0;
        break;
    }
    case 2: // 24-bit RGB
        std::memcpy(out, clut + 3 * index, 3);
        out[3] = 255;
        break;
    default: // 32-bit RGBA
        std::memcpy(out, clut + 4 * index, 3);
        out[3] = ps2_alpha_to_8bit(clut[4 * index + 3]);
        break;
    }
}

std::size_t bits_per_pixel(u8 image_type)
{
    switch (image_type) {
    case 1: return 16;
    case 2: return 24;
    case 3: return 32;
    case 4: return 4;
    case 5: return 8;
    default: return 0;
    }
}

std::size_t clut_bytes_per_color(u8 format)
{
    switch (format) {
    case 1: return 2;
    case 2: return 3;
    case 3: return 4;
    default: return 0;
    }
}

// Rearrange the pixels of a swizzled 4- or 8-bit picture into row order, through the GS memory model: write them the
// way the game uploads them, read them the way the GS samples the texture (tim2.md §6).
bool unswizzle_indices(const Tim2Picture& pic, GsPsm upload, ByteSpan pixels, std::vector<u8>& indices)
{
    const GsPsm texture = pic.image_type == 4 ? GsPsm::T4 : GsPsm::T8;
    const u32 tbw = static_cast<u32>((pic.gs_tex0 >> 14) & 0x3F);
    // The upload uses half the width, height, position and buffer width of the texture.
    const u32 bw = tbw / 2, x = pic.gs_x / 2u, y = pic.gs_y / 2u, w = pic.width / 2, h = pic.height / 2;
    const std::size_t pages = std::max(GsMemory::pages_for(upload, x, y, w, h, bw),
                                       GsMemory::pages_for(texture, pic.gs_x, pic.gs_y, pic.width, pic.height, tbw));
    GsMemory mem(pages);
    if (!mem.write(upload, bw, x, y, w, h, pixels)) return false;
    indices.resize(static_cast<std::size_t>(pic.width) * pic.height);
    for (u32 yy = 0; yy < pic.height; ++yy)
        for (u32 xx = 0; xx < pic.width; ++xx)
            indices[static_cast<std::size_t>(yy) * pic.width + xx] =
                static_cast<u8>(mem.read(texture, tbw, pic.gs_x + xx, pic.gs_y + yy));
    return true;
}

} // namespace

u8 tim2_upload_psm(u8 picture_format, u32 width, u32 height)
{
    // The game's texture upload (0x151e9c) looks at the high nibble only, and falls back to a plain upload when the
    // size doesn't fit the format's block grid.
    switch (picture_format >> 4) {
    case 3: return (width % 16 == 0 && height % 16 == 0) ? 0x00 : 0xFF;
    case 1: return (width % 32 == 0 && height % 16 == 0) ? 0x02 : 0xFF;
    default: return 0xFF;
    }
}

std::vector<std::size_t> find_tim2(ByteSpan data)
{
    std::vector<std::size_t> out;
    for (std::size_t p = 0; p + kFileHeaderSize <= data.size(); p += 16)
        if (std::memcmp(&data[p], kTim2Magic, 4) == 0) out.push_back(p);
    return out;
}

std::optional<Tim2File> decode_tim2(ByteSpan d, std::string* error)
{
    auto fail = [&](const std::string& why) -> std::optional<Tim2File> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (d.size() < kFileHeaderSize || std::memcmp(d.data(), kTim2Magic, 4) != 0) return fail("not a TIM2 file");

    Tim2File file;
    file.version = d[4];
    file.alignment = d[5];
    const u16 count = read_le16(&d[6]);
    if (file.alignment > 1) return fail("unknown TIM2 alignment " + std::to_string(file.alignment));
    std::size_t pos = file.alignment == 1 ? 128 : kFileHeaderSize;

    for (u16 n = 0; n < count; ++n) {
        if (pos + kPictureHeaderMin > d.size()) return fail("picture header out of range");
        const u8* h = &d[pos];
        const u32 total_size = read_le32(h + 0);
        const u32 clut_size = read_le32(h + 4);
        const u32 image_size = read_le32(h + 8);
        const u16 header_size = read_le16(h + 12);

        Tim2Picture pic;
        pic.clut_colors = read_le16(h + 14);
        pic.mipmaps = h[17];
        pic.clut_type = h[18];
        pic.image_type = h[19];
        pic.width = read_le16(h + 20);
        pic.height = read_le16(h + 22);
        std::memcpy(&pic.gs_tex0, h + 24, 8); // little-endian host assumed, as everywhere else
        pic.picture_format = h[16];
        // The upper half of the TEX1 field holds the picture's position in its texture buffer (tim2.md §6.2).
        const u32 place = read_le32(h + 36);
        pic.gs_x = static_cast<u16>((place >> 22) & 0x3FF);
        pic.gs_y = static_cast<u16>((place >> 12) & 0x3FF);

        if (header_size < kPictureHeaderMin || static_cast<u64>(header_size) + image_size + clut_size != total_size)
            return fail("inconsistent picture sizes");
        if (pos + total_size > d.size()) return fail("picture data out of range");
        const std::size_t bpp = bits_per_pixel(pic.image_type);
        if (!bpp) return fail("unknown image type " + std::to_string(pic.image_type));
        if (pic.width == 0 || pic.height == 0) return fail("empty picture");

        const std::size_t stride = (pic.width * bpp + 7) / 8;
        if (static_cast<u64>(stride) * pic.height > image_size) return fail("image data smaller than its size");
        const u8* pixels = h + header_size;

        const bool indexed = pic.image_type == 4 || pic.image_type == 5;
        const u8 clut_format = pic.clut_type & 0x3F;
        const u32 palette_size = pic.image_type == 4 ? 16 : 256;
        const u8* clut = h + header_size + image_size;
        if (indexed) {
            const std::size_t cb = clut_bytes_per_color(clut_format);
            if (!cb) return fail("unknown palette format " + std::to_string(clut_format));
            // Every index the pixels can hold must have a colour; extra colours (more palettes) are allowed.
            if (pic.clut_colors < palette_size || static_cast<u64>(palette_size) * cb > clut_size)
                return fail("palette smaller than the pixel format needs");
        }
        // CSM1 256-colour palettes are stored in the GS's swizzled order (tim2.md §3).
        const bool csm1_swizzle = pic.image_type == 5 && !(pic.clut_type & 0x80);

        // Swizzled pixel data (tim2.md §6). A 32-bit upload of a 32-bit picture changes nothing.
        std::vector<u8> indices;
        const u8 upload = tim2_upload_psm(pic.picture_format, pic.width, pic.height);
        if (upload != 0xFF && !(upload == 0x00 && pic.image_type == 3)) {
            const bool fits = (pic.image_type == 5 && upload == 0x00) || (pic.image_type == 4 && upload == 0x02);
            if (!fits)
                return fail("swizzled upload format " + std::to_string(upload) + " for image type " +
                            std::to_string(pic.image_type));
            if (!unswizzle_indices(pic, static_cast<GsPsm>(upload), ByteSpan(pixels, image_size), indices))
                return fail("swizzled picture doesn't fit its texture buffer");
            pic.swizzled = true;
        }

        pic.rgba.resize(static_cast<std::size_t>(pic.width) * pic.height * 4);
        if (indexed) {
            pic.indices.resize(static_cast<std::size_t>(pic.width) * pic.height);
            pic.clut.assign(clut, clut + clut_size);
        }
        for (u32 y = 0; y < pic.height; ++y) {
            const u8* row = pixels + y * stride;
            for (u32 x = 0; x < pic.width; ++x) {
                u8* out = &pic.rgba[(static_cast<std::size_t>(y) * pic.width + x) * 4];
                switch (pic.image_type) {
                case 1: {
                    const u16 v = read_le16(row + 2 * x);
                    out[0] = static_cast<u8>((v & 31) * 255 / 31);
                    out[1] = static_cast<u8>(((v >> 5) & 31) * 255 / 31);
                    out[2] = static_cast<u8>(((v >> 10) & 31) * 255 / 31);
                    out[3] = (v & 0x8000) ? 255 : 0;
                    break;
                }
                case 2:
                    std::memcpy(out, row + 3 * x, 3);
                    out[3] = 255;
                    break;
                case 3:
                    std::memcpy(out, row + 4 * x, 3);
                    out[3] = ps2_alpha_to_8bit(row[4 * x + 3]);
                    break;
                case 4: {
                    const u8 b = row[x / 2];
                    const u32 i = pic.swizzled ? indices[static_cast<std::size_t>(y) * pic.width + x]
                                               : static_cast<u32>((x & 1) ? (b >> 4) : (b & 15));
                    pic.indices[static_cast<std::size_t>(y) * pic.width + x] = static_cast<u8>(i);
                    clut_color(clut, clut_format, i, out);
                    break;
                }
                case 5: {
                    const u32 i = pic.swizzled ? indices[static_cast<std::size_t>(y) * pic.width + x] : row[x];
                    pic.indices[static_cast<std::size_t>(y) * pic.width + x] =
                        static_cast<u8>(csm1_swizzle ? csm1_index(i) : i);
                    clut_color(clut, clut_format, csm1_swizzle ? csm1_index(i) : i, out);
                    break;
                }
                }
            }
        }
        file.pictures.push_back(std::move(pic));
        pos += total_size;
    }
    file.size = pos;
    return file;
}

} // namespace txrd2r
