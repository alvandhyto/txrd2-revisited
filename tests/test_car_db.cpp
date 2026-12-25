// Car database (formats/car_db.md) and the dealer's prices (specs/frontend.md §12.2).
#include "test.hpp"
#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "formats/text.hpp"
#include "vfs/vfs.hpp"

#include <memory>

using namespace txrd2r;

TXRD2R_TEST(dealer_price_sale_days)
{
    CHECK(dealer_price(1000, 1) == 1000);
    CHECK(dealer_price(1000, 21) == 970);  // 3 %
    CHECK(dealer_price(1000, 22) == 960);  // 4 %
    CHECK(dealer_price(1000, 23) == 960);
    CHECK(dealer_price(1000, 24) == 950);  // 5 %
    CHECK(dealer_price(1000, 25) == 920);  // 8 %
    CHECK(dealer_price(1000, 26) == 1000);
    CHECK(dealer_price(599, 49) == 581);   // day 49 is the 21st of the second month: 599 - 17.97, truncated
    CHECK(dealer_price(1000, 5000) == 1000); // capped at day 999, the 19th
}

TXRD2R_DISC_TEST(car_database_records)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso != nullptr);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive != nullptr);
    Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db.has_value());
    CHECK(db->size() == 264);
    CHECK(db->car(0)->short_name == "GARAIYA" && db->car(0)->maker == 0 && db->car(0)->price == 9480);
    CHECK(db->car(1)->short_name == "MIDGET" && db->car(1)->maker == 1 && db->car(1)->price == 599);
    // Every production car's maker names a maker string (0-21) and its price is set.
    const auto bank = TextBank::load(vfs, &error);
    REQUIRE(bank.has_value());
    for (int id = 0; id < kProductionCarCount; ++id) {
        CHECK(db->car(id)->maker <= 21 && db->car(id)->price > 0);
    }
    CHECK(text_to_ascii(bank->string(kCarNameFirstString + 1)) == "MIDGET II R type");
    CHECK(text_to_ascii(bank->string(kCarModelFirstString + 1)) == "K100P");
}

// frontend.md §12.2, 0x32E310 mode 5: half the price less +0xD0, then the wear table.
TXRD2R_TEST(trade_in_value_rules)
{
    CHECK(trade_in_value(599, 0.0f, 0) == 299);
    CHECK(trade_in_value(9480, 0.0f, 0) == 4740);
    CHECK(trade_in_value(1000, 3.0f, 0) == 400);     // wear 0-4: 20 % off of 500
    CHECK(trade_in_value(1000, 250.0f, 0) == 100);   // capped at 100: 80 % off, as the game's own routine gives
    CHECK(trade_in_value(1000, 0.0f, 600) == 1);     // never below 1
}

TXRD2R_TEST(used_car_price_rules)
{
    CHECK(used_car_price(3979, 1.0f, 4) == 3342);  // mode 2, wear 0-4: 16 % off (the RX-7 FD3S: 3,346 with parts)
    CHECK(used_car_price(1000, 100.0f, 5) == 300); // mode 2, the last step: 70 % off
    CHECK(used_car_price(1000, 1.0f, 2) == 800);   // states 2 and 3 use mode 3: 20 % off
    CHECK(used_car_price(1000, 250.0f, 3) == 200); // capped at 100: 80 % off
    CHECK(used_car_price(1000, 0.0f, 0) == 1000);  // nothing off without wear
}
