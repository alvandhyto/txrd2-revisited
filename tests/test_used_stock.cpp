// The used dealer's cars and the first cars of a new game (docs/specs/frontend.md §13.3).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "game/car_record.hpp"
#include "game/new_day.hpp"
#include "game/used_stock.hpp"
#include "save/save_state.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <string>
#include <vector>

using namespace txrd2r;

TXRD2R_DISC_TEST(used_stock_days)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    const auto calendar = UsedCarCalendar::load(vfs, &error);
    const auto prices = PartPrices::load(vfs, &error);
    REQUIRE(db && calendar && prices);

    SaveState save;
    save.start_conquest("TEST");
    u32 opening = 1;
    REQUIRE(open_conquest(save, vfs, *db, opening, &error));
    int on_sale = 0;
    for (int id = 0; id < static_cast<int>(db->size()); ++id) on_sale += save.in_stock(id);
    CHECK(on_sale > 0 && on_sale < 190); // part of the cars only
    CHECK((save.unlocked_courses() & 3u) == 3u);

    u32 seed = 12345;
    next_used_stock(save, *db, *calendar, seed);
    const auto first = save.used_cars();
    CHECK(!first.empty() && first.size() <= 7);
    for (std::size_t i = 0; i < first.size(); ++i) {
        CHECK(save.in_stock(first[i].car) || save.in_special_stock(first[i].car) || first[i].kind >= 2);
        const std::vector<u8> r = save.used_record(static_cast<int>(i));
        CHECK(r[0xC4] == 0 && save.used_days(r[SaveState::kUsedPlace]) >= 1);
        CHECK(car_price(*db, *prices, r, PriceMode::Used, true) >= car_price(*db, *prices, r, PriceMode::Used, false));
    }
    // the same start gives the same cars
    SaveState again;
    again.start_conquest("TEST");
    opening = 1;
    REQUIRE(open_conquest(again, vfs, *db, opening, &error));
    u32 same = 12345;
    next_used_stock(again, *db, *calendar, same);
    CHECK(same == seed && again.bytes() == save.bytes());

    // a car stays some days, then another takes its place
    for (int day = 0; day < 40; ++day) {
        std::vector<int> days;
        for (int p = 0; p < SaveState::kUsedSlots; ++p) days.push_back(save.used_days(p));
        const auto before = save.used_cars();
        next_used_stock(save, *db, *calendar, seed);
        int stayed = 0;
        for (int p = 0; p < SaveState::kUsedSlots; ++p) stayed += save.used_days(p) == days[static_cast<std::size_t>(p)] - 1;
        CHECK(stayed > 0 || !before.empty());
        CHECK(save.used_cars().size() >= before.size());
    }

    // Bought, the record goes into the garage as it stood at the dealer's
    const std::vector<u8> r = save.used_record(0);
    CHECK(buy_record(save, *db, {r.begin(), r.begin() + SaveState::kCarRecordBytes}, true));
    const std::vector<u8> owned = save.garage_record(0);
    CHECK(std::equal(r.begin() + 0xC8, r.begin() + 0xD0, owned.begin() + 0xC8) && owned[8] == r[8] && owned[0x12] == r[0x12]);
    // and brings an eighth of its parts' price back when it is sold
    CHECK(car_price(*db, *prices, owned, PriceMode::Sale, true) >= car_price(*db, *prices, owned, PriceMode::Sale, false));
}

TXRD2R_DISC_TEST(old_save_brought_up_to_date)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const Vfs vfs(*archive);
    const auto db = CarDatabase::load(vfs, &error);
    REQUIRE(db);
    SaveState save; // as an older build of the port leaves it: started, nothing from the event lists
    save.start_conquest("TEST");
    bring_up_to_date(save, vfs, *db);
    const std::vector<u8> once = save.bytes();
    CHECK(!save.used_cars().empty());
    bring_up_to_date(save, vfs, *db);
    CHECK(save.bytes() == once); // only once
}
