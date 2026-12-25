// GS memory model tests (docs/formats/gs_memory.md). Synthetic data only.

#include "test.hpp"

#include "formats/gs_memory.hpp"
#include "formats/tim2.hpp"

#include <set>
#include <vector>

using namespace txrd2r;

namespace {

// Every address of one page is used exactly once.
bool page_is_permutation(GsPsm psm, u32 w, u32 h, u32 bw)
{
    std::set<u32> seen;
    for (u32 y = 0; y < h; ++y)
        for (u32 x = 0; x < w; ++x) seen.insert(gs_pixel_address(psm, x, y, bw));
    return seen.size() == w * h && *seen.begin() == 0 && *seen.rbegin() == w * h - 1;
}

} // namespace

TXRD2R_TEST(gs_pages_are_permutations)
{
    CHECK(page_is_permutation(GsPsm::Ct32, 64, 32, 1));
    CHECK(page_is_permutation(GsPsm::Ct16, 64, 64, 1));
    CHECK(page_is_permutation(GsPsm::T8, 128, 64, 2));
    CHECK(page_is_permutation(GsPsm::T4, 128, 128, 2));
}

TXRD2R_TEST(gs_known_addresses)
{
    // Column and block layouts from gs_memory.md §2-3.
    CHECK(gs_pixel_address(GsPsm::Ct32, 1, 0, 1) == 1);
    CHECK(gs_pixel_address(GsPsm::Ct32, 2, 0, 1) == 4);
    CHECK(gs_pixel_address(GsPsm::Ct32, 0, 1, 1) == 2);
    CHECK(gs_pixel_address(GsPsm::Ct32, 8, 0, 1) == 64);       // block 1
    CHECK(gs_pixel_address(GsPsm::Ct32, 0, 8, 1) == 2 * 64);   // block 2
    CHECK(gs_pixel_address(GsPsm::Ct32, 64, 0, 2) == 2048);    // next page
    CHECK(gs_pixel_address(GsPsm::Ct16, 8, 0, 1) == 1);
    CHECK(gs_pixel_address(GsPsm::Ct16, 1, 0, 1) == 2);
    CHECK(gs_pixel_address(GsPsm::Ct16, 0, 8, 1) == 128);      // block 1 sits below block 0
    CHECK(gs_pixel_address(GsPsm::T8, 1, 0, 2) == 4);
    CHECK(gs_pixel_address(GsPsm::T8, 8, 0, 2) == 2);
    CHECK(gs_pixel_address(GsPsm::T8, 0, 2, 2) == 33);
    CHECK(gs_pixel_address(GsPsm::T8, 0, 4, 2) == 96);
    CHECK(gs_pixel_address(GsPsm::T4, 1, 0, 2) == 8);
    CHECK(gs_pixel_address(GsPsm::T4, 8, 0, 2) == 2);
    CHECK(gs_pixel_address(GsPsm::T4, 0, 2, 2) == 65);
    CHECK(gs_pixel_address(GsPsm::T4, 0, 4, 2) == 192);
}

TXRD2R_TEST(gs_write_read_round_trip)
{
    // A Ct32 rectangle covers the same bytes as a T8 rectangle twice its width and height; the bytes read back as
    // T8 must be exactly the bytes written, in some order.
    std::vector<u8> src(32 * 16 * 4);
    for (std::size_t i = 0; i < src.size(); ++i) src[i] = static_cast<u8>(i * 7 + 3);
    GsMemory mem(GsMemory::pages_for(GsPsm::T8, 0, 0, 64, 32, 2));
    REQUIRE(mem.write(GsPsm::Ct32, 1, 0, 0, 32, 16, src));
    std::vector<int> counts(256, 0), want(256, 0);
    for (const u8 b : src) ++want[b];
    for (u32 y = 0; y < 32; ++y)
        for (u32 x = 0; x < 64; ++x) ++counts[mem.read(GsPsm::T8, 2, x, y)];
    CHECK(counts == want);
    CHECK(mem.read(GsPsm::Ct32, 1, 0, 0) == read_le32(src.data()));
    CHECK(!mem.write(GsPsm::Ct32, 1, 60, 0, 8, 1, src)); // runs past the buffer's right edge
}

TXRD2R_TEST(tim2_upload_format_rule)
{
    // tim2.md §6.1
    CHECK(tim2_upload_psm(0x30, 32, 16) == 0x00);
    CHECK(tim2_upload_psm(0x30, 24, 16) == 0xFF);
    CHECK(tim2_upload_psm(0x10, 32, 16) == 0x02);
    CHECK(tim2_upload_psm(0x10, 16, 16) == 0xFF);
    CHECK(tim2_upload_psm(0x1F, 64, 64) == 0x02); // low nibble ignored
    CHECK(tim2_upload_psm(0x20, 64, 64) == 0xFF);
    CHECK(tim2_upload_psm(0x00, 64, 64) == 0xFF);
}
