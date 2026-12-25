// The contracts of the sponsors and the drives for them (docs/specs/sponsors.md), on made-up tables but for a car.
#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "game/car_record.hpp"
#include "game/career.hpp"
#include "game/race_session.hpp"
#include "game/sponsors.hpp"
#include "test.hpp"
#include "vfs/vfs.hpp"

#include <string>
#include <vector>

using namespace txrd2r;

namespace {

constexpr u32 kKnown = 0xCE4C, kEverSigned = 0xC20, kStickers = 0x6C;

RaceTables tables_with(int sponsor, int race_kind)
{
    RaceTables t;
    t.drivers.resize(529);
    t.sponsors.resize(SponsorBook::kSponsors);
    for (int i = 0; i < SponsorBook::kSponsors; ++i) t.sponsors[static_cast<std::size_t>(i)].sticker = i;
    DriverEntry& d = t.drivers[static_cast<std::size_t>(SponsorBook::kFirstDriver + sponsor)];
    d.race_kind = race_kind;
    d.course = 5;
    d.start_gate = 9;
    d.goal_gate = 4;
    return t;
}

int signed_in_all(const SaveState& save) { return save.bytes().at(kEverSigned); }

RaceSession test_of(int race_kind)
{
    const RaceTables t = tables_with(3, race_kind);
    return sponsor_test(t, SaveState(), SponsorBook::kFirstDriver + 3, {1, 2, 3}, {});
}

} // namespace

TXRD2R_TEST(sponsors_known_and_signed)
{
    SaveState save;
    std::vector<u8> bytes = save.bytes();
    bytes.at(kKnown) = 1 << 2;
    bytes.at(kKnown + 3) = 1 << 7;
    bytes.at(kKnown + 4) = 1 << 7;
    save.assign(bytes);
    SponsorBook book(save);
    CHECK((book.known() == std::vector<int>{2, 31, 39}));
    CHECK(book.contracts().empty());
    const int before = signed_in_all(save);
    book.sign(39);
    book.sign(2);
    book.sign(SponsorBook::kSponsors); // none
    CHECK((book.contracts() == std::vector<int>{2, 39}));
    CHECK(book.contract(39) && !book.contract(31));
    CHECK(signed_in_all(save) == before + 2);
    book.cancel(39, tables_with(0, 0));
    CHECK((book.contracts() == std::vector<int>{2}));
    CHECK(signed_in_all(save) == before + 2);
}

TXRD2R_DISC_TEST(sponsors_stickers_come_off_with_the_contract)
{
    std::string error;
    const auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    const auto cars = CarDatabase::load(Vfs(*archive), &error);
    REQUIRE(cars);
    SaveState save;
    REQUIRE(buy_record(save, *cars, new_car_record(*cars, 0), true));
    REQUIRE(buy_record(save, *cars, new_car_record(*cars, 1), true));
    for (int car = 0; car < 2; ++car) {
        save.set_garage_record_byte(car, kStickers + 1, 6);
        save.set_garage_record_byte(car, kStickers + 15, 6);
        save.set_garage_record_byte(car, kStickers + 2, 7);
    }
    SponsorBook(save).cancel(6, tables_with(0, 0));
    for (int car = 0; car < 2; ++car) {
        const std::vector<u8> record = save.garage_record(car);
        CHECK(record[kStickers + 1] == 0xFF);
        CHECK(record[kStickers + 15] == 0xFF);
        CHECK(record[kStickers + 2] == 7);
    }
}

TXRD2R_TEST(sponsors_test_is_driven_in_their_car)
{
    for (const int kind : {0, 3, 4}) CHECK(test_of(kind).rival == SponsorBook::kFirstDriver + 3);
    for (const int kind : {2, 5, 6, 7}) CHECK(test_of(kind).rival < 0);
    const RaceSession s = test_of(5);
    CHECK((s.own_record == std::vector<u8>{1, 2, 3}));
    CHECK(s.run.course == 5 && s.run.direction == 0);
    CHECK(s.start_gate == 9 && s.goal_gate == 4);
    const RaceSession lot = test_of(RaceSession::kGymkhanaKind);
    CHECK(lot.run.course == RaceSession::kGymkhanaLot && lot.run.direction == 1);
    CHECK(lot.start_gate == 0 && lot.goal_gate == 1);
}

TXRD2R_TEST(sponsors_test_is_settled_as_an_invitation)
{
    CHECK(test_of(0).terms() == RaceReport::Invitation);
    RaceSession race;
    CHECK(race.terms() == RaceReport::Organised);
    race.driver = 12;
    CHECK(race.terms() == RaceReport::Rival);
    race.practice = true;
    CHECK(race.terms() == RaceSession::kPracticeTerms);
}
