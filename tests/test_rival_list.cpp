#include "test.hpp"

#include "formats/car_db.hpp"
#include "formats/race_table.hpp"
#include "formats/text.hpp"
#include "game/rival_list.hpp"
#include "save/save_state.hpp"

using namespace txrd2r;

namespace {

struct Rivals {
    SaveState save;
    RaceTables tables;
    std::vector<u8> bytes;

    Rivals()
    {
        save.reset_conquest();
        tables.drivers.resize(8);
        for (int d = 0; d < 8; ++d) tables.drivers[static_cast<std::size_t>(d)].course = d % 3;
        tables.drivers[5].team = 2;
        tables.drivers[6].team = 0;
        bytes = save.bytes();
    }
    void meet(int driver, u8 won, u8 known)
    {
        const std::size_t at = 0x49CC + 6 * static_cast<std::size_t>(driver);
        bytes[at + 2] = won;
        bytes[at + 4] = known;
        save.assign(bytes);
    }
    std::vector<int> sorted(int order)
    {
        RivalList list(tables, CarDatabase{}, TextBank{}, std::vector<int>(8, -1));
        list.sort(save, order);
        std::vector<int> all;
        for (int i = 0; i < list.count(); ++i) all.push_back(list.driver(i));
        return all;
    }
};

} // namespace

TXRD2R_TEST(rival_list_puts_the_chosen_first)
{
    Rivals r;
    r.meet(3, 1, 2);
    r.meet(6, 2, 3);
    CHECK((r.sorted(RivalList::kNumber) == std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7}));
    CHECK((r.sorted(RivalList::kBeaten) == std::vector<int>{3, 6, 0, 1, 2, 4, 5, 7}));
    CHECK((r.sorted(RivalList::kUnbeaten) == std::vector<int>{0, 1, 2, 4, 5, 7, 3, 6}));
    CHECK((r.sorted(RivalList::kCompanion) == std::vector<int>{6, 0, 1, 2, 3, 4, 5, 7}));
    CHECK((r.sorted(RivalList::kTeam) == std::vector<int>{5, 6, 0, 1, 2, 3, 4, 7}));
    const std::vector<int> course = r.sorted(1);
    CHECK((std::vector<int>(course.begin(), course.begin() + 3) == std::vector<int>{1, 4, 7}));
}

TXRD2R_TEST(rival_list_offers_what_there_is)
{
    Rivals r;
    const u32 before = RivalList::orders(r.save);
    CHECK((before >> RivalList::kUnbeaten & 1u) == 0);
    CHECK((before >> RivalList::kBeaten & 1u) == 1);
    CHECK((before >> 10 & 1u) == 0);
    r.meet(3, 1, 2);
    CHECK((RivalList::orders(r.save) >> RivalList::kUnbeaten & 1u) == 1);
}

TXRD2R_TEST(a_borrowed_car_is_driven_until_another_is_chosen)
{
    SaveState save;
    save.reset_conquest();
    CHECK(!save.borrows_car());
    CHECK(save.driven_record().empty());
    std::vector<u8> car = empty_car_record();
    car[8] = 40;
    CHECK(save.add_car(car));
    car[8] = 77;
    save.borrow_car(car);
    CHECK(save.borrows_car() && save.current_car() == -1);
    CHECK(SaveState::record_car(save.driven_record()).car == 77 && SaveState::record_car(save.driven_record()).state == 3);
    save.set_driven_record_byte(0x52, 1);
    CHECK(save.driven_record()[0x52] == 1);
    save.set_current_car(0);
    CHECK(!save.borrows_car());
    CHECK(SaveState::record_car(save.driven_record()).car == 40);
}
