// Car records, what they are worth, and buying and parting with cars (docs/specs/frontend.md §12.2, §12.3, §22).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "game/car_record.hpp"
#include "game/parts.hpp"
#include "game/new_day.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <array>
#include <string>
#include <vector>

using namespace txrd2r;

TXRD2R_TEST(tuned_car_tiers)
{
    // the furthest open course decides, whatever is open before it
    CHECK(tuned_car_tier(0) == 0 && tuned_car_tier(0x3) == 0);
    CHECK(tuned_car_tier(0x4) == 1 && tuned_car_tier(0x1F) == 1);
    CHECK(tuned_car_tier(0x20) == 2 && tuned_car_tier(0xFF) == 2);
    CHECK(tuned_car_tier(0x100) == 3 && tuned_car_tier(0x3FF) == 3);
    CHECK(tuned_car_tier(0x400) == 4 && tuned_car_tier(0x7FF) == 4);
}

TXRD2R_DISC_TEST(car_records_and_prices)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    const auto prices = PartPrices::load(vfs, &error);
    const auto presets = PresetCars::load(vfs, &error);
    REQUIRE(db && prices && presets);

    // The dealer's four cars and their prices, first and last tier (the game's own routines give the same)
    constexpr std::array<std::array<u32, 4>, 2> kPrices{{{4685, 5818, 5688, 5176}, {10772, 10520, 16106, 9042}}};
    for (std::size_t tier = 0; tier < 2; ++tier) {
        const auto stock = tuned_car_stock(*presets, *db, tier == 0 ? 1u : 0x7FFu);
        REQUIRE(stock.size() == 4);
        for (std::size_t i = 0; i < 4; ++i)
            CHECK(car_price(*db, *prices, stock[i], PriceMode::Tuned, true) == kPrices[tier][i]);
    }

    // Bought, its record keeps the database's price; an ordinary car stays on sale
    SaveState save;
    save.start_conquest("TEST");
    u32 opening = 1;
    REQUIRE(open_conquest(save, vfs, *db, opening, &error));
    const auto tuned = tuned_car_stock(*presets, *db, 1)[0];
    const int id = SaveState::record_car(tuned).car;
    CHECK(buy_record(save, *db, tuned, true));
    CHECK(save.garage() == std::vector<int>{id} && save.current_car() == 0);
    const std::vector<u8> owned = save.garage_record(0);
    CHECK(car_price(*db, *prices, owned, PriceMode::Paid, false) == db->car(id)->price);
    CHECK(car_price(*db, *prices, owned, PriceMode::TradeIn, true) > car_price(*db, *prices, owned, PriceMode::TradeIn, false));

    // Its parts go back to the inventory, except the three the game lets go with the car
    const std::vector<int> fitted = fitted_parts(owned);
    CHECK(!fitted.empty());
    std::vector<int> before;
    for (const int p : fitted) before.push_back(save.part_count(p));
    strip_parts(save, 0);
    int back = 0;
    for (std::size_t i = 0; i < fitted.size(); ++i) back += save.part_count(fitted[i]) > before[i];
    CHECK(back > 0);
    CHECK(car_price(*db, *prices, save.garage_record(0), PriceMode::TradeIn, false) ==
          car_price(*db, *prices, owned, PriceMode::TradeIn, false));
    CHECK(buy_record(save, *db, new_car_record(*db, 1), false));
    leave_garage(save, *db, 0);
    CHECK(save.garage() == std::vector<int>{1});
}
