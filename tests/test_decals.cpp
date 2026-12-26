// The decals of DRESS UP SHOP (docs/specs/dress_up_shop.md §3) and a car's MAZIORA paint.
#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/text.hpp"
#include "game/decals.hpp"
#include "render/car_scene.hpp"
#include "save/save_state.hpp"
#include "test.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace txrd2r;

namespace {

CarDecals with(int side, int layer, int design)
{
    CarDecals d;
    d[static_cast<std::size_t>(side)].layer[static_cast<std::size_t>(layer)].design = design;
    return d;
}
bool holds(const std::vector<int>& v, int n) { return std::find(v.begin(), v.end(), n) != v.end(); }

} // namespace

TXRD2R_TEST(decals_in_a_record)
{
    std::vector<u8> record(216, 0xEE);
    CarDecals d = with(1, 4, 414);
    d[0].layer[0] = {13, 359, 200, 100};
    d[1].luster = 0x1F;
    write_decals(d, record);
    CHECK(read_decals(record) == d);
    CHECK(record[kDecalsOfRecord - 1] == 0xEE && record[kDecalsOfRecord + kDecalBytes] == 0xEE);
    CHECK(record[0x7C] == 359 - 256 && record[0x7D] == 1 && record[0x7E] == 200 && record[0x7F] == 100 && record[0x80] == 13 && record[0x81] == 0);
    CHECK(record[0x82 + 4] == 0xFF && record[0x82 + 5] == 0xFF); // nothing on the second layer
    CHECK(record[0x7C + 0x1E] == 0 && record[0x9C + 0x1E] == 0x1F);
    std::vector<u8> cut(100, 7);
    write_decals(d, cut);
    CHECK(cut == std::vector<u8>(100, 7));
}

TXRD2R_TEST(decal_categories_and_colours)
{
    CHECK(decal_category(0, 0) == 0 && decal_category(0, 13) == 0 && decal_category(0, 14) == 1 && decal_category(1, 142) == 4);
    CHECK(decal_category(0, 181) == kArtDecals && decal_category(1, 335) == kMakerDecals && decal_category(0, 384) == kPartMakerDecals);
    CHECK(!decal_recolours(0, -1) && decal_recolours(0, 0) && decal_recolours(1, 202));
    CHECK(!decal_recolours(1, 203 + 10) && decal_recolours(1, 203 + 11) && !decal_recolours(1, 335));
}

TXRD2R_TEST(luster_is_not_for_makers_decals)
{
    CHECK(!luster_allowed(CarDecals{}));
    CHECK(luster_allowed(with(0, 2, 5)) && luster_allowed(with(1, 4, 397)));
    CarDecals d = with(0, 2, 5);
    d[1].layer[4].design = 335;
    CHECK(!luster_allowed(d));
}

TXRD2R_TEST(decals_to_be_won)
{
    SaveState save;
    CHECK(decals_to_choose(0, 0, 3, save).size() == 14 && decals_to_choose(1, 3, 3, save).size() == 48);
    CHECK(decals_to_choose(1, kMakerDecals, 0, save) == (std::vector<int>{335, 336, 337, 338, 339, 340, 341, 342, 343, 344}));
    CHECK(decals_to_choose(1, kMakerDecals, 17, save).empty());
    CHECK(decals_to_choose(1, kMakerDecals, -1, save).size() == 62);
    // the body has 132 of ART, 45 of them from drivers
    CHECK(decals_to_choose(1, kArtDecals, 0, save).size() == 132 - 45);
    std::vector<u8> bytes = save.bytes();
    bytes[0x49CE + 6 * 16] = 1; // one win against the second's
    save.assign(std::move(bytes));
    CHECK(save.races_won_from(16) == 1);
    const std::vector<int> now = decals_to_choose(1, kArtDecals, 0, save);
    CHECK(now.size() == 132 - 44 && holds(now, 203 + 18) && !holds(now, 203 + 17));
    // on the bonnet the same one is seven places earlier
    CHECK(holds(decals_to_choose(0, kArtDecals, 0, save), 181 + 12));
}

TXRD2R_TEST(maziora_goes_with_the_angle)
{
    float c[3];
    maziora_paint(0, 0, -1, c); // seen straight on: green and blue
    CHECK(c[0] == 0 && c[1] == 0.3125f && c[2] == 0.3125f);
    maziora_paint(1, 0, 0, c); // from the side: red and green
    CHECK(c[0] == 0.3125f && c[1] == 0.3125f && c[2] == 0);
    const float d = std::sqrt(0.5f);
    maziora_paint(d, d, 0, c);
    CHECK(c[0] == 0.3125f && std::fabs(c[1] - 0.15625f) < 1e-5f && std::fabs(c[2] - 0.15625f) < 1e-5f);
}

TXRD2R_DISC_TEST(decals_on_disc)
{
    std::string error;
    const auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc.has_value());
    const auto exe = ExeImage::load(*iso, *disc, &error);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(exe.has_value() && archive);
    const Vfs vfs(*archive);

    const auto sets = DecalSets::load(*exe, &error);
    REQUIRE(sets.has_value());
    const int most[2] = {385, 415};
    for (int side = 0; side < 2; ++side) {
        CHECK(sets->count(side) > 10);
        for (int n = 0; n < sets->count(side); ++n) {
            int used = 0;
            for (const i16 d : sets->designs(side, n)) {
                CHECK(d >= -1 && d < most[side]);
                used += d >= 0;
            }
            CHECK(used > 0);
        }
    }

    const auto bank = TextBank::load(vfs, &error);
    REQUIRE(bank.has_value());
    const std::vector<u16> none = bank->string(3065); // the text of a design without a name
    for (int side = 0; side < 2; ++side)
        for (int d = 0; d < most[side]; ++d) {
            const auto name = decal_name(*bank, side, d);
            CHECK(name.size() > 1 && name != none);
        }

    // a design in its own colour is the design as it is on the disc
    const auto own = sticker_own_colour(vfs, StickerSheet::Bonnet, 1, &error);
    REQUIRE(own.has_value());
    CHECK(own->hue < 360);
    CarSticker plain[kStickersPerSheet], coloured[kStickersPerSheet];
    plain[0].design = coloured[0].design = 1;
    coloured[0].hue = own->hue, coloured[0].saturation = own->saturation, coloured[0].value = own->value;
    const auto a = compose_sticker_sheet(vfs, StickerSheet::Bonnet, plain, false, 0, 256, 256, &error);
    const auto b = compose_sticker_sheet(vfs, StickerSheet::Bonnet, coloured, false, 0, 256, 256, &error);
    REQUIRE(a.has_value() && b.has_value() && a->rgba.size() == b->rgba.size());
    int off = 0;
    for (std::size_t i = 0; i < a->rgba.size(); ++i) off = std::max(off, std::abs(a->rgba[i] - b->rgba[i]));
    CHECK(off <= 4);
}
