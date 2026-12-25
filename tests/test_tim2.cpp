// TIM2 decoder and PNG writer tests on synthetic data (no game data).

#include "test.hpp"

#include "base/checksum.hpp"
#include "base/png.hpp"
#include "formats/pack.hpp"
#include "formats/gs_memory.hpp"
#include "formats/tim2.hpp"

#include <cstring>
#include <vector>

using namespace txrd2r;

namespace {

void put16(std::vector<u8>& v, u16 x)
{
    v.push_back(static_cast<u8>(x));
    v.push_back(static_cast<u8>(x >> 8));
}

void put32(std::vector<u8>& v, u32 x)
{
    put16(v, static_cast<u16>(x));
    put16(v, static_cast<u16>(x >> 16));
}

// One-picture TIM2 with a 48-byte picture header.
std::vector<u8> make_tim2(u8 image_type, u8 clut_type, u16 w, u16 h, const std::vector<u8>& pixels,
                          const std::vector<u8>& clut, u16 clut_colors, u8 picture_format = 0, u64 tex0 = 0)
{
    std::vector<u8> f = {'T', 'I', 'M', '2', 4, 0};
    put16(f, 1);
    f.resize(16, 0);
    const u32 header = 48;
    put32(f, header + static_cast<u32>(pixels.size() + clut.size()));
    put32(f, static_cast<u32>(clut.size()));
    put32(f, static_cast<u32>(pixels.size()));
    put16(f, header);
    put16(f, clut_colors);
    f.push_back(picture_format);
    f.push_back(1);          // mip levels
    f.push_back(clut_type);
    f.push_back(image_type);
    put16(f, w);
    put16(f, h);
    for (int i = 0; i < 8; ++i) f.push_back(static_cast<u8>(tex0 >> (8 * i)));
    f.resize(16 + header, 0); // other GS registers left zero
    f.insert(f.end(), pixels.begin(), pixels.end());
    f.insert(f.end(), clut.begin(), clut.end());
    return f;
}

} // namespace

TXRD2R_TEST(checksums_known_values)
{
    const char* s = "123456789";
    const ByteSpan b(reinterpret_cast<const u8*>(s), 9);
    CHECK(crc32(b) == 0xCBF43926u);
    CHECK(adler32(b) == 0x091E01DEu);
}

TXRD2R_TEST(tim2_rgba32_alpha_scaling)
{
    const std::vector<u8> px = {10, 20, 30, 0x80, 1, 2, 3, 0x40};
    const auto f = make_tim2(3, 0, 2, 1, px, {}, 0);
    std::string err;
    const auto t = decode_tim2(f, &err);
    REQUIRE(t.has_value());
    REQUIRE(t->pictures.size() == 1);
    const auto& p = t->pictures[0];
    CHECK(p.width == 2 && p.height == 1);
    CHECK(p.rgba[0] == 10 && p.rgba[1] == 20 && p.rgba[2] == 30 && p.rgba[3] == 255);
    CHECK(p.rgba[7] == 0x80); // half-transparent stays half
    CHECK(t->size == f.size());
}

TXRD2R_TEST(tim2_indexed4_nibble_order)
{
    // 2x1 pixels in one byte: low nibble = left pixel.
    std::vector<u8> clut(16 * 4, 0);
    clut[1 * 4 + 0] = 200; clut[1 * 4 + 3] = 0x80; // index 1: red
    clut[2 * 4 + 1] = 100; clut[2 * 4 + 3] = 0x80; // index 2: green
    const auto f = make_tim2(4, 3, 2, 1, {0x21}, clut, 16);
    std::string err;
    const auto t = decode_tim2(f, &err);
    REQUIRE(t.has_value());
    const auto& p = t->pictures[0].rgba;
    CHECK(p[0] == 200 && p[1] == 0);
    CHECK(p[4] == 0 && p[5] == 100);
}

TXRD2R_TEST(tim2_indexed8_csm1_palette_order)
{
    CHECK(csm1_index(0) == 0);
    CHECK(csm1_index(8) == 16);
    CHECK(csm1_index(16) == 8);
    CHECK(csm1_index(24) == 24);
    CHECK(csm1_index(40) == 48);

    std::vector<u8> clut(256 * 4, 0);
    clut[16 * 4 + 0] = 77; // stored slot 16 holds logical colour 8 under CSM1
    clut[16 * 4 + 3] = 0x80;
    const auto csm1 = decode_tim2(make_tim2(5, 3, 1, 1, {8}, clut, 256), nullptr);
    REQUIRE(csm1.has_value());
    CHECK(csm1->pictures[0].rgba[0] == 77);

    const auto csm2 = decode_tim2(make_tim2(5, 0x83, 1, 1, {16}, clut, 256), nullptr); // linear palette
    REQUIRE(csm2.has_value());
    CHECK(csm2->pictures[0].rgba[0] == 77);
}

TXRD2R_TEST(tim2_rejects_bad_files)
{
    std::string err;
    CHECK(!decode_tim2(std::vector<u8>{'T', 'I', 'M'}, &err).has_value());
    auto f = make_tim2(3, 0, 2, 2, std::vector<u8>(16, 0), {}, 0);
    f[16 + 8] = 4; // image size no longer adds up to the total
    CHECK(!decode_tim2(f, &err).has_value());
    auto g = make_tim2(3, 0, 4, 4, std::vector<u8>(16, 0), {}, 0); // 4x4 needs 64 bytes
    CHECK(!decode_tim2(g, &err).has_value());
    auto h = make_tim2(4, 3, 2, 1, {0}, std::vector<u8>(8 * 4, 0), 8); // too few colours
    CHECK(!decode_tim2(h, &err).has_value());
}

TXRD2R_TEST(tim2_find_embedded)
{
    std::vector<u8> blob(64, 0);
    const auto f = make_tim2(3, 0, 1, 1, {1, 2, 3, 4}, {}, 0);
    blob.insert(blob.end(), f.begin(), f.end());
    blob[5] = 'T'; // unaligned junk must not count
    const auto at = find_tim2(blob);
    REQUIRE(at.size() == 1);
    CHECK(at[0] == 64);
}

TXRD2R_TEST(png_structure)
{
    const std::vector<u8> rgba(3 * 2 * 4, 0x7F);
    const auto png = encode_png_rgba(3, 2, rgba);
    REQUIRE(png.size() > 33);
    CHECK(std::memcmp(png.data(), "\x89PNG\r\n\x1a\n", 8) == 0);
    // Walk the chunks and verify every CRC.
    std::size_t pos = 8;
    int chunks = 0;
    bool saw_end = false;
    while (pos + 12 <= png.size()) {
        const u32 len = read_be32(&png[pos]);
        REQUIRE(pos + 12 + len <= png.size());
        const u32 crc = read_be32(&png[pos + 8 + len]);
        CHECK(crc == crc32(ByteSpan(&png[pos + 4], len + 4)));
        saw_end = std::memcmp(&png[pos + 4], "IEND", 4) == 0;
        pos += 12 + len;
        ++chunks;
    }
    CHECK(chunks == 3);
    CHECK(saw_end);
    CHECK(pos == png.size());
}

TXRD2R_TEST(pack_parsing)
{
    CHECK(pack_first_item_offset(1) == 32);
    CHECK(pack_first_item_offset(3) == 48);
    CHECK(pack_first_item_offset(7) == 64);
    CHECK(pack_first_item_offset(16) == 96);

    // Two items: 16 bytes at 32, 5 bytes at 48.
    std::vector<u8> p;
    put32(p, 2);
    put32(p, 32);
    put32(p, 48);
    p.resize(32, 0);
    p.insert(p.end(), 16, 0xAA);
    p.insert(p.end(), 5, 0xBB);
    const auto items = parse_pack(p);
    REQUIRE(items.has_value());
    REQUIRE(items->size() == 2);
    CHECK((*items)[0].offset == 32 && (*items)[0].size == 16);
    CHECK((*items)[1].offset == 48 && (*items)[1].size == 5);
    CHECK(std::string(classify_item(ByteSpan(p).subspan(32, 16))) == "data");

    auto q = p;
    q[20] = 1; // padding between table and first item must be zero
    CHECK(!parse_pack(q).has_value());
    auto r = p;
    r[4] = 16; // first item not where the layout puts it
    CHECK(!parse_pack(r).has_value());
    auto t = p;
    t[8] = 40; // not 16-byte aligned
    CHECK(!parse_pack(t).has_value());
}

TXRD2R_TEST(tim2_swizzled_indexed8)
{
    // 16x16 8-bit picture uploaded as 32-bit (tim2.md §6): build the stored bytes by reading the wanted T8 picture
    // back as an 8x8 Ct32 rectangle, then check the decoder restores the picture.
    std::vector<u8> want(16 * 16);
    for (std::size_t i = 0; i < want.size(); ++i) want[i] = static_cast<u8>(i);
    GsMemory mem(1);
    REQUIRE(mem.write(GsPsm::T8, 2, 0, 0, 16, 16, want));
    std::vector<u8> stored;
    for (u32 y = 0; y < 8; ++y)
        for (u32 x = 0; x < 8; ++x) put32(stored, mem.read(GsPsm::Ct32, 1, x, y));
    std::vector<u8> clut(256 * 4, 0);
    for (u32 i = 0; i < 256; ++i) clut[csm1_index(i) * 4] = static_cast<u8>(i); // red = logical index
    const u64 tex0 = 2ull << 14; // TBW 2
    const auto t = decode_tim2(make_tim2(5, 3, 16, 16, stored, clut, 256, 0x30, tex0), nullptr);
    REQUIRE(t.has_value());
    const auto& p = t->pictures[0];
    CHECK(p.swizzled);
    bool same = true;
    for (std::size_t i = 0; i < want.size(); ++i) same = same && p.rgba[i * 4] == want[i];
    CHECK(same);
}

TXRD2R_TEST(tim2_swizzled_indexed4)
{
    // 32x16 4-bit picture uploaded as 16-bit: a 16x8 Ct16 rectangle.
    std::vector<u8> want(32 * 16), packed(32 * 16 / 2, 0);
    for (std::size_t i = 0; i < want.size(); ++i) {
        want[i] = static_cast<u8>((i * 5 + i / 32) & 15);
        packed[i / 2] |= static_cast<u8>(want[i] << ((i & 1) * 4));
    }
    GsMemory mem(1);
    REQUIRE(mem.write(GsPsm::T4, 2, 0, 0, 32, 16, packed));
    std::vector<u8> stored;
    for (u32 y = 0; y < 8; ++y)
        for (u32 x = 0; x < 16; ++x) put16(stored, static_cast<u16>(mem.read(GsPsm::Ct16, 1, x, y)));
    std::vector<u8> clut(16 * 4, 0);
    for (u32 i = 0; i < 16; ++i) clut[i * 4] = static_cast<u8>(i);
    const auto t = decode_tim2(make_tim2(4, 3, 32, 16, stored, clut, 16, 0x10, 2ull << 14), nullptr);
    REQUIRE(t.has_value());
    CHECK(t->pictures[0].swizzled);
    bool same = true;
    for (std::size_t i = 0; i < want.size(); ++i) same = same && t->pictures[0].rgba[i * 4] == want[i];
    CHECK(same);

    // Not a multiple of 32 wide: the game uploads it plainly, so the decoder must not rearrange it.
    const auto plain = decode_tim2(make_tim2(4, 3, 16, 16, std::vector<u8>(128, 0), clut, 16, 0x10, 2ull << 14),
                                   nullptr);
    REQUIRE(plain.has_value());
    CHECK(!plain->pictures[0].swizzled);
}
