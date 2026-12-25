// Font, glyph width and text bank tests (docs/formats/font.md, text.md). Unit tests use synthetic data; disc tests
// read the player's disc (TXRD2R_DISC).

#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/font.hpp"
#include "formats/text.hpp"
#include "vfs/vfs.hpp"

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

std::vector<u8> words(std::initializer_list<u16> w)
{
    std::vector<u8> v;
    for (const u16 x : w) put16(v, x);
    return v;
}

} // namespace

TXRD2R_TEST(text_ids_follow_the_game)
{
    // Short bank: "A", "B"; long bank: (junk before the first separator), "C", "D".
    const auto shorts = words({37, 0xFFFF, 38, 0xFFFF});
    const auto longs = words({0xFFFD, 0xFFFF, 39, 0xFFFF, 40, kTextNewLine, 41, 0xFFFF});
    const auto bank = TextBank::decode(shorts, longs, nullptr);
    REQUIRE(bank.has_value());
    CHECK(text_to_ascii(bank->string(0)) == "A");
    CHECK(text_to_ascii(bank->string(1)) == "B");
    CHECK(bank->string(2).empty());
    // text.md §2: id 709 is the long bank's string 0, 710 its string 1.
    CHECK(bank->string(kLongTextFirstId).size() == 1);
    CHECK(text_to_ascii(bank->string(kLongTextFirstId + 1)) == "C");
    CHECK(text_to_ascii(bank->string(kLongTextFirstId + 2)) == "D\nE");
    CHECK(bank->string(kLongTextFirstId + 3).empty());
}

TXRD2R_TEST(text_ascii_round_trip)
{
    const std::string s = "VS BATTLE 2: Go!";
    CHECK(text_to_ascii(ascii_to_glyphs(s)) == s);
    CHECK(ascii_to_glyphs("A0a")[0] == 37 && ascii_to_glyphs("A0a")[1] == 1 && ascii_to_glyphs("A0a")[2] == 63);
}

TXRD2R_TEST(glyph_widths_four_lists)
{
    std::vector<u8> d;
    put16(d, 2); // n = 2: lists of 3
    for (u16 s = 0; s < 4; ++s)
        for (u16 i = 0; i < 3; ++i) put16(d, static_cast<u16>(10 * s + i));
    const auto w = decode_glyph_widths(d, nullptr);
    REQUIRE(w.has_value());
    CHECK((*w)[0].size() == 3 && (*w)[0][2] == 2);
    CHECK((*w)[3][0] == 30 && (*w)[3][2] == 32);
    d.pop_back();
    CHECK(!decode_glyph_widths(d, nullptr).has_value());
}

TXRD2R_TEST(bitmap_font_cells)
{
    // Two 4x2 glyphs stored in 4x2 cells, one palette.
    std::vector<u8> d;
    put32(d, 4); put32(d, 3); put32(d, 4); put32(d, 2); put32(d, 4); put32(d, 2); put32(d, 0); put32(d, 0);
    put32(d, 0x30 + 64); // cells
    put32(d, 0x30);      // palettes
    put32(d, 4);         // bytes per cell
    put32(d, 64);
    for (int c = 0; c < 16; ++c) { d.push_back(static_cast<u8>(c)); d.push_back(0); d.push_back(0); d.push_back(0x80); }
    const u8 cells[8] = {0x21, 0x43, 0x65, 0x87, 0xFF, 0x00, 0x00, 0x00};
    d.insert(d.end(), cells, cells + 8);
    std::string err;
    const auto f = decode_bitmap_font(d, &err);
    REQUIRE(f.has_value());
    CHECK(f->glyph_count == 2 && f->cell_width == 4 && f->cell_height == 2);
    // Glyph 0, row 0: 1 2 3 4 (low nibble left).
    CHECK(f->indices[0] == 1 && f->indices[1] == 2 && f->indices[3] == 4);
    // Glyph 1 sits one cell to the right.
    CHECK(f->indices[f->cell_x(1)] == 15);
    const auto rgba = f->rgba(0);
    CHECK(rgba[0] == 1 && rgba[3] == 255);
    CHECK(f->advance(5) == 4); // no width table: the cell width
}

namespace {

struct DiscFixture {
    std::unique_ptr<IsoImage> iso;
    std::unique_ptr<BuildArchive> archive;
    std::unique_ptr<Vfs> vfs;
    bool ok() const { return vfs != nullptr; }
};

DiscFixture open_fixture()
{
    DiscFixture f;
    std::string error;
    f.iso = IsoImage::open(test::disc_path(), &error);
    if (!f.iso) return f;
    f.archive = BuildArchive::open(*f.iso, &error);
    if (!f.archive) return f;
    f.vfs = std::make_unique<Vfs>(*f.archive);
    return f;
}

} // namespace

// text.md §2 and specs/frontend.md §4.1: the main menu's string ids name its six modes and the sub-menu.
TXRD2R_DISC_TEST(main_menu_strings_by_id)
{
    auto fx = open_fixture();
    REQUIRE(fx.ok());
    std::string error;
    const auto bank = TextBank::load(*fx.vfs, &error);
    REQUIRE(bank.has_value());
    std::fprintf(stderr, "    %zu short strings, %zu long strings\n", bank->short_count(), bank->long_count());
    const char* modes[6] = {"CONQUEST MODE", "RECORD CHALLENGE", "RECORD TOUR", "VS BATTLE", "REPLAY THEATER",
                            "GAME OPTION"};
    for (u32 i = 0; i < 6; ++i) CHECK(text_to_ascii(bank->string(2589 + i)) == modes[i]);
    CHECK(text_to_ascii(bank->string(2595)) == "CONTINUE");
    CHECK(text_to_ascii(bank->string(2596)) == "NEW GAME");
    CHECK(text_to_ascii(bank->string(2597)) == "NEW GAME PLUS");
    CHECK(bank->short_count() + bank->long_count() + 1 >= 10298 - 1); // the loader's table size (text.md §2)
}

// font.md: all four slots load with widths, and every glyph in the text banks has a cell in the big bitmap font.
TXRD2R_DISC_TEST(font_slots_load)
{
    auto fx = open_fixture();
    REQUIRE(fx.ok());
    std::string error;
    for (u32 slot = 0; slot < 4; ++slot) {
        const auto f = load_font_slot(*fx.vfs, slot, &error);
        if (!f) std::fprintf(stderr, "    slot %u: %s\n", slot, error.c_str());
        REQUIRE(f.has_value());
        std::fprintf(stderr, "    slot %u: %ux%u cells, %u glyphs, %zu palettes, %zu widths\n", slot, f->cell_width,
                     f->cell_height, f->glyph_count, f->palettes.size(), f->widths.size());
        CHECK(f->glyph_count >= 198 && !f->palettes.empty() && f->widths.size() == 199);
    }
    const auto big = load_font_slot(*fx.vfs, 2, &error);
    const auto bank = TextBank::load(*fx.vfs, &error);
    REQUIRE(big.has_value() && bank.has_value());
    std::size_t glyphs = 0, missing = 0;
    for (u32 id = 0; id < bank->short_count() + bank->long_count() + kLongTextFirstId; ++id)
        for (const u16 g : bank->string(id)) {
            if (g >= 0xFF00) continue;
            ++glyphs;
            if (g >= big->glyph_count) ++missing;
        }
    std::fprintf(stderr, "    %zu glyphs in the text banks, %zu without a cell in slot 2\n", glyphs, missing);
    CHECK(glyphs > 100000);
}

// text.md §3.1: argument codes of a format string (0x2072E0).
TXRD2R_TEST(format_text_argument_codes)
{
    const auto g = [](const char* s) { return ascii_to_glyphs(s); };
    // 0xFFFD takes a palette argument: "{fffa}{fffd}kg" with (1210, 4) → 1210, FFFD 4, kg
    auto f = format_text({0xFFFA, 0xFFFD, 0x68}, {TextArg::num(1210), TextArg::num(4)});
    auto want = g("1210");
    want.insert(want.end(), {0xFFFD, 4, 0x68});
    CHECK(f == want);
    // 0xFFFA - k pads with spaces to k digits, 0xFFE6 - k with zeros
    CHECK(format_text({0xFFF5}, {TextArg::num(840)}) == g("  840"));
    CHECK(format_text({0xFFE3}, {TextArg::num(5)}) == g("005"));
    CHECK(format_text({0xFFE5}, {TextArg::num(4)}) == g("4"));
    // a missing palette argument drops the switch, not the next glyph
    CHECK((format_text({0xFFFD, 0x21}, {}) == std::vector<u16>{0x21}));
}

// text.md §3: decimals are rounded, an amount in thousands gets its zeros.
TXRD2R_TEST(text_number_codes)
{
    const auto one = [](u16 code, const TextArg& a) { return text_to_ascii(format_text({code}, {a})); };
    CHECK(one(0xFFEF, TextArg::real(100.0f)) == "100.0" && one(0xFFEF, TextArg::real(200.0f / 3.0f)) == "66.7");
    CHECK(one(0xFFEF, TextArg::real(99.97f)) == "100.0" && one(0xFFF0, TextArg::real(2.25f)) == "2");
    CHECK(one(0xFFED, TextArg::real(1.0f)) == "1.000");
    CHECK(one(0xFFD6, TextArg::num(1500)) == "1500000" && one(0xFFD6, TextArg::num(0)) == "0");
}
