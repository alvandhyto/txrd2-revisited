// The PARTS SHOP's rules (docs/specs/parts.md §7).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_model.hpp"
#include "game/car_record.hpp"
#include "game/parts.hpp"
#include "game/parts_shop.hpp"
#include "game/new_day.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <string>
#include <vector>

using namespace txrd2r;

namespace {

// a save with one bare car and money
SaveState one_car(u32 money)
{
    SaveState save;
    save.start_conquest("TEST");
    std::vector<u8> rec(SaveState::kCarRecordBytes, 0);
    rec[8] = 1;
    save.add_car(rec);
    save.set_current_car(0);
    save.spend_money(save.money());
    save.add_money(money);
    return save;
}
u8 byte(const SaveState& save, u32 offset) { return save.garage_record(0)[offset]; }

} // namespace

TXRD2R_TEST(shop_lists)
{
    SaveState save = one_car(100);
    const int straight = encode_part(1, 0, 0, 2, 1), other_maker = encode_part(1, 0, 0, 3, 1), vee = encode_part(1, 0, 1, 2, 1);
    for (const int id : {straight, other_maker, vee, encode_part(17, 0, 0, 0, 1), encode_part(18, 0, 0, 0, 2)}) save.set_part_on_sale(id);
    const std::vector<u8> rec = save.garage_record(0);
    CHECK(parts_for_sale(save, rec, 0, 0, 2) == std::vector<int>{straight}); // the car's layout and the maker
    CHECK(parts_for_sale(save, rec, 0, 0, -1).size() == 2);
    CHECK(parts_for_sale(save, rec, 0, 1, 2).empty());
    CHECK(parts_for_sale(save, rec, 3, 2, -1).size() == 2); // every kind of LSD
    CHECK(sold_by_maker(0, 0) && sold_by_maker(1, 1) && !sold_by_maker(1, 0) && !sold_by_maker(2, 0));
    CHECK(rim_maker(0) == 1 && rim_maker(5) == 1 && rim_maker(6) == 2 && rim_maker(47) == 10 && rim_maker(54) == 11 && rim_maker(55) == 0);
}

TXRD2R_TEST(shop_purchase_check)
{
    SaveState save = one_car(100);
    const int one = encode_part(20, 0, 0, 0, 1), two = encode_part(20, 0, 0, 0, 2), three = encode_part(20, 0, 0, 0, 3);
    const auto check = [&](int section, int row, int part, u32 price) {
        return check_purchase(save, save.garage_record(0), section, row, part, price, true);
    };
    CHECK(check(3, 3, two, 101) == PurchaseCheck::NoMoney);
    CHECK(check(3, 3, two, 100) == PurchaseCheck::Fine);
    buy_and_fit(save, 3, 3, 40, fit_part_bytes(3, 3, two));
    CHECK(save.money() == 60 && byte(save, 0x24) == 2 && save.part_count(two) == 0);
    CHECK(check(3, 3, one, 10) == PurchaseCheck::LowerLevel);
    CHECK(check(3, 3, two, 10) == PurchaseCheck::SameLevel);
    CHECK(check(3, 3, three, 10) == PurchaseCheck::Fine);
    // an LSD of another kind isn't compared
    buy_and_fit(save, 3, 2, 0, fit_part_bytes(3, 2, encode_part(18, 0, 0, 0, 3)));
    CHECK(check(3, 2, encode_part(17, 0, 0, 0, 1), 10) == PurchaseCheck::Fine);
    CHECK(check(3, 2, encode_part(18, 0, 0, 0, 1), 10) == PurchaseCheck::LowerLevel);
    // the turbo's parts can't be above the kit
    CHECK(check(1, 1, encode_part(6, 0, 0, 0, 1), 10) == PurchaseCheck::AboveKit);
    save.set_garage_record_byte(0, 0x12, 1);
    CHECK(check(1, 1, encode_part(6, 0, 0, 0, 1), 10) == PurchaseCheck::Fine);
    // 99 are only too many of a part the car can't wear
    save.set_part_count(three, 99);
    CHECK(check(3, 3, three, 10) == PurchaseCheck::Fine);
    CHECK(check_purchase(save, save.garage_record(0), 3, 3, three, 10, false) == PurchaseCheck::TooMany);
    buy_part(save, three, 10);
    CHECK(save.part_count(three) == 99 && save.money() == 50);
}

TXRD2R_TEST(shop_fitting)
{
    SaveState save = one_car(1000);
    // what was in the row goes to the inventory
    const int two = encode_part(20, 0, 0, 0, 2), three = encode_part(20, 0, 0, 0, 3);
    buy_and_fit(save, 3, 3, 10, fit_part_bytes(3, 3, two));
    buy_and_fit(save, 3, 3, 10, fit_part_bytes(3, 3, three));
    CHECK(save.part_count(two) == 1 && save.part_count(three) == 0 && byte(save, 0x24) == 3 && save.money() == 980);
    // tyres for both axles cost two sets, and both old ones come back
    const int sports = encode_part(25, 0, 0, 0, 2), racing = encode_part(26, 0, 0, 0, 1);
    buy_and_fit(save, 5, 0, 100, fit_part_bytes(5, 0, sports));
    CHECK(save.money() == 780);
    buy_and_fit(save, 5, 1, 100, fit_part_bytes(5, 1, racing));
    CHECK(save.money() == 680 && save.part_count(sports) == 1 && byte(save, 0x29) == 1 && byte(save, 0x2D) == 0);
    // a turbo kit sends its three companions away
    fit_bolt_on_turbo(save, 80);
    CHECK(byte(save, kBoltOnTurboByte) == 1 && save.money() == 600);
    const int kit = encode_part(5, 0, 0, 0, 1), cooler = encode_part(6, 0, 0, 3, 1);
    buy_and_fit(save, 1, 0, 0, fit_part_bytes(1, 0, kit));
    buy_and_fit(save, 1, 1, 0, fit_part_bytes(1, 1, cooler));
    CHECK(byte(save, 0x13) == 1 && byte(save, 0x14) == 3);
    buy_and_fit(save, 1, 0, 0, fit_part_bytes(1, 0, encode_part(5, 0, 0, 0, 2)));
    CHECK(byte(save, 0x12) == 2 && byte(save, 0x13) == 0 && byte(save, 0x14) == 0);
    CHECK(save.part_count(kit) == 1 && save.part_count(cooler) == 1);
    take_bolt_on_turbo(save);
    CHECK(byte(save, kBoltOnTurboByte) == 0 && byte(save, 0x12) == 0 && save.money() == 450);
    CHECK(save.part_count(encode_part(5, 0, 0, 0, 2)) == 1);
}

TXRD2R_TEST(shop_selling)
{
    CHECK(selling_price(PartPrices({0, 5, 100, 1999}), 1) == 3);
    CHECK(selling_price(PartPrices({0, 5, 100, 1999}), 3) == 1199);
    SaveState save = one_car(1000);
    const int part = encode_part(14, 0, 0, 0, 2);
    save.set_part_count(part, 5);
    sell_owned(save, part, 3, 20);
    CHECK(save.part_count(part) == 2 && save.money() == 1060);
    // a fitted part goes with its settings
    buy_and_fit(save, 3, 0, 60, fit_part_bytes(3, 0, part));
    save.set_garage_record_byte(0, 0x40, 7);
    sell_fitted(save, 3, 0, 30);
    CHECK(byte(save, 0x20) == 0 && byte(save, 0x40) == 0 && save.money() == 1030 && save.part_count(part) == 2);
    // the original's: both axles at once bring nothing
    const int tire = encode_part(25, 0, 0, 0, 2);
    buy_and_fit(save, 5, 0, 0, fit_part_bytes(5, 0, tire));
    sell_fitted(save, 5, 0, 30);
    CHECK(save.money() == 1030 && byte(save, 0x2A) == 0 && byte(save, 0x2E) == 0);
    buy_and_fit(save, 5, 0, 0, fit_part_bytes(5, 0, tire));
    sell_fitted(save, 5, 2, 30);
    CHECK(save.money() == 1060 && byte(save, 0x2A) == 2 && byte(save, 0x2E) == 0);
    CHECK(has_settings(13) && has_settings(18) && has_settings(36) && !has_settings(21));
}

TXRD2R_DISC_TEST(shop_stock_of_a_new_game)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    const auto prices = PartPrices::load(vfs, &error);
    const auto paints = PaintTable::load(vfs, &error);
    REQUIRE(db && prices && paints);
    SaveState save;
    save.start_conquest("TEST");
    u32 opening = 1;
    REQUIRE(open_conquest(save, vfs, *db, opening, &error));
    CHECK(prices->of(kBoltOnTurbo) > 0);
    // everything on sale has a price, and every rim a maker; two of the eleven (8 and 10) aren't on the shop's list
    int rims = 0, listed = 0;
    for (int id = 0; id < kPartCount; ++id) {
        if (!save.part_on_sale(id)) continue;
        CHECK(prices->of(id) > 0);
        CHECK(decode_part(id).d > 0);
        rims += decode_part(id).category == 39;
    }
    CHECK(rims_for_sale(save, *paints, 0).empty());
    for (int maker = 1; maker <= 11; ++maker) listed += static_cast<int>(rims_for_sale(save, *paints, maker).size());
    CHECK(rims == listed);
}
