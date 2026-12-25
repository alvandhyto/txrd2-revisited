// Animation bank tests (docs/formats/anim.md). Unit tests use synthetic data; the disc test reads TXRD2R_DISC.

#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/anim.hpp"

#include <cstring>
#include <vector>

using namespace txrd2r;

namespace {

void put32(std::vector<u8>& v, u32 x)
{
    for (int i = 0; i < 4; ++i) v.push_back(static_cast<u8>(x >> (8 * i)));
}
void putf(std::vector<u8>& v, float f)
{
    u32 x;
    std::memcpy(&x, &f, 4);
    put32(v, x);
}

} // namespace

TXRD2R_TEST(anim_bank_layout)
{
    // Two animations: one with one key, one with none.
    std::vector<u8> d;
    put32(d, 2);
    put32(d, 0);
    put32(d, 12 + 32);
    // anim 0
    put32(d, 0); put32(d, 20); put32(d, 1);
    put32(d, 18); put32(d, 15); put32(d, 2); put32(d, 5); putf(d, 0.5f); putf(d, 0.25f); putf(d, -0.25f); put32(d, 0);
    // anim 1
    put32(d, 0); put32(d, 7); put32(d, 0);
    std::string err;
    const auto bank = AnimBank::decode(d, &err);
    REQUIRE(bank.has_value());
    REQUIRE(bank->size() == 2);
    const Anim* a = bank->get(0);
    REQUIRE(a && a->keys.size() == 1);
    CHECK(a->length == 20);
    CHECK(a->keys[0].item == 18 && a->keys[0].property == 15 && a->keys[0].shape == AnimShape::Hold);
    CHECK(a->keys[0].frame == 5 && a->keys[0].value == 0.5f && a->keys[0].tangent_out == -0.25f);
    CHECK(bank->get(1)->length == 7 && bank->get(1)->keys.empty());
    CHECK(bank->get(2) == nullptr);
    d[4 + 4] = 200; // second offset past the end
    CHECK(!AnimBank::decode(d, &err).has_value());
}

TXRD2R_TEST(anim_property_slots)
{
    // anim.md §3
    auto s = property_slot(ScreenItemType::Sprite, 15);
    REQUIRE(s.has_value());
    CHECK(s->word == 15 && s->kind == FieldKind::Float);
    CHECK(property_slot(ScreenItemType::Sprite, 7)->kind == FieldKind::Int);   // clip bottom
    CHECK(property_slot(ScreenItemType::Sprite, 23)->word == 23);              // palette
    CHECK(!property_slot(ScreenItemType::Group, 23).has_value());
    CHECK(property_slot(ScreenItemType::Polygon, 28)->word == 19);             // vertex 0 x
    CHECK(property_slot(ScreenItemType::Polygon, 45)->word == 23);             // vertex 1 y
    CHECK(property_slot(ScreenItemType::Polygon, 60)->kind == FieldKind::Unsigned);
    CHECK(property_slot(ScreenItemType::Polygon, 77)->word == property_slot(ScreenItemType::Polygon, 61)->word);
    CHECK(property_slot(ScreenItemType::Polygon, 93)->word == property_slot(ScreenItemType::Polygon, 61)->word);
    CHECK(property_slot(ScreenItemType::Text, 26)->word == 18);
}

// anim.md §1: the bank on the disc decodes completely; report how many keys name a property we map for some type.
TXRD2R_DISC_TEST(anim_bank_decodes)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const auto data = archive->read(kAnimBankEntry, &error);
    REQUIRE(data.has_value());
    const auto bank = AnimBank::decode(*data, &error);
    if (!bank) std::fprintf(stderr, "    %s\n", error.c_str());
    REQUIRE(bank.has_value());
    std::size_t keys = 0, mapped = 0;
    for (std::size_t i = 0; i < bank->size(); ++i)
        for (const AnimKey& k : bank->get(i)->keys) {
            ++keys;
            if (property_slot(ScreenItemType::Sprite, k.property) || property_slot(ScreenItemType::Polygon, k.property))
                ++mapped;
        }
    std::fprintf(stderr, "    %zu animations, %zu keys, %zu with a mapped property\n", bank->size(), keys, mapped);
    CHECK(bank->size() == 873);
    CHECK(keys == 17742);
}
