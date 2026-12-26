// RECORD CHALLENGE: what the player owns there, the custom cars and the runs (docs/specs/record_challenge.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "game/car_record.hpp"
#include "game/race_hud.hpp"
#include "game/race_records.hpp"
#include "game/race_results.hpp"
#include "game/race_session.hpp"
#include "game/record_challenge.hpp"
#include "vfs/vfs.hpp"

#include <memory>
#include <optional>
#include <string>

using namespace txrd2r;

namespace {

struct Disc {
    std::unique_ptr<IsoImage> iso;
    std::unique_ptr<BuildArchive> archive;
    std::optional<Vfs> vfs;
    std::optional<CarDatabase> cars;
    std::optional<RecordTables> tables;
    std::string error;

    bool load()
    {
        iso = IsoImage::open(test::disc_path(), &error);
        archive = iso ? BuildArchive::open(*iso, &error) : nullptr;
        if (!archive) return false;
        vfs.emplace(*archive);
        cars = CarDatabase::load(*vfs, &error);
        tables = RecordTables::load(*vfs, &error);
        return cars && tables;
    }
};

RecordTables made_up_tables()
{
    RecordTables t;
    t.courses.resize(RecordBook::kPark + RecordBook::kParkTests);
    t.courses[4].price = 50;
    t.car_prices.assign(RecordBook::kCars, 0);
    t.car_prices[7] = 30;
    t.car_prices[9] = -1;
    return t;
}

int picture(const ScreenView& v, i32 item) { return static_cast<int>(v.property(v.item_by_id(item), 0)); }

} // namespace

TXRD2R_TEST(record_challenge_begins_with_what_is_free)
{
    SaveState save;
    RecordBook book(save);
    const RecordTables t = made_up_tables();
    book.prepare(t);
    CHECK(book.owns_car(0) && book.owns_car(263) && !book.owns_car(7) && !book.owns_car(9) && !book.owns_car(-1) && !book.owns_car(264));
    CHECK(book.owns_course(0) && !book.owns_course(4) && book.owns_course(18) && !book.owns_course(19));
    CHECK(book.offers_car(t, 7) && !book.offers_car(t, 0) && !book.offers_car(t, 9));
    book.add_points(100);
    book.exchange_car(7, 30);
    book.exchange_course(4, 50);
    CHECK(book.owns_car(7) && book.owns_course(4) && !book.offers_car(t, 7) && book.points() == 20);
    book.prepare(t); // once only
    CHECK(book.owns_car(7) && book.points() == 20);
    book.add_points(5000);
    CHECK(book.points() == 999);
}

TXRD2R_DISC_TEST(custom_cars_keep_their_order_and_slots)
{
    Disc d;
    REQUIRE(d.load());
    SaveState save;
    RecordBook book(save);
    book.prepare(*d.tables);
    CHECK(book.custom_cars().empty());
    for (int n = 0; n < RecordBook::kCustomCars; ++n) CHECK(book.add_custom_car(new_car_record(*d.cars, n)) == n);
    CHECK(book.add_custom_car(new_car_record(*d.cars, 40)) == -1);
    book.remove_custom_car(3);
    book.remove_custom_car(0);
    book.remove_custom_car(29);
    book.remove_custom_car(29); // is gone already
    std::vector<int> slots = book.custom_cars();
    REQUIRE(slots.size() == 27);
    CHECK(slots.front() == 1 && slots[1] == 2 && slots[2] == 4 && slots.back() == 28);
    // The slot freed last is taken first, and the car stands at the end.
    std::vector<u8> record = new_car_record(*d.cars, 40);
    record[0xBC] = 4;
    record[0xC2] = 17;
    CHECK(book.add_custom_car(record) == 29 && book.custom_cars().back() == 29);
    CHECK(book.custom_car(*d.cars, 29) == record);
    CHECK(SaveState::record_car(book.custom_car(*d.cars, 28)).car == 28);
    record[0xBC] = 2;
    book.write_custom_car(29, record);
    CHECK(book.custom_car(*d.cars, 29) == record && book.custom_cars().size() == 28);
}

TXRD2R_DISC_TEST(record_tables_of_the_disc)
{
    Disc d;
    REQUIRE(d.load());
    SaveState save;
    RecordBook book(save);
    book.prepare(*d.tables);
    int own = 0, offered = 0, courses = 0;
    for (int id = 0; id < RecordBook::kCars; ++id) own += book.owns_car(id), offered += book.offers_car(*d.tables, id);
    for (int n = 0; n < RecordBook::kCourses; ++n) courses += book.owns_course(n);
    CHECK(own > 0 && offered > 0 && courses > 0 && courses < RecordBook::kCourses);
    CHECK(!RecordTables::decode(ByteSpan{}, ByteSpan{}, &d.error));
}

TXRD2R_TEST(record_runs_by_the_choice)
{
    SaveState save;
    RecordBook book(save);
    const RecordTables t = made_up_tables();
    book.prepare(t);
    RecordChoice c;
    c.start(RecordChoice::Time, true);
    c.course = 2;
    RaceSession s = record_run(c, t, book, 0);
    CHECK(s.kind == RaceSession::kClockKind && s.run.course == 2 && s.start_gate == 9 && s.goal_gate == 0);
    c.way = 1;
    s = record_run(c, t, book, 0);
    CHECK(s.start_gate == 0 && s.goal_gate == 9 && s.run.direction == 1);
    c.course = 12; // a short one
    c.attack = RecordChoice::Points;
    s = record_run(c, t, book, 0);
    CHECK(s.kind == RaceSession::kBendsKind && s.goal_gate == 1);
    c.start(RecordChoice::Gymkhana, false);
    c.way = 6;
    s = record_run(c, t, book, 77);
    CHECK(s.kind == RaceSession::kGymkhanaKind && s.run.course == RecordBook::kPark && s.purse.index == 6 && s.time_limit == 77 && !s.run.shift_assist);
    c.for_points = true;
    CHECK(record_run(c, t, book, 0).kind == RaceSession::kDriftKind);
}

TXRD2R_DISC_TEST(record_run_results_on_disc)
{
    Disc d;
    REQUIRE(d.load());
    SaveState save;
    RecordBook book(save);
    book.prepare(*d.tables);
    using Choice = RaceResults::Choice;
    for (const int attack : {RecordChoice::Time, RecordChoice::Points, RecordChoice::Gymkhana})
        for (const int course : {2, 12})
            for (const bool points : {false, true})
                for (const int reason : {1, 3}) {
                    RecordChoice c;
                    c.start(attack, true);
                    if (attack != RecordChoice::Gymkhana) c.course = course;
                    c.for_points = points;
                    c.car = new_car_record(*d.cars, 0);
                    RaceSession s = record_run(c, *d.tables, book, 0);
                    s.report.emplace().time = 65432;
                    s.report->reason = reason;
                    s.report->kind = s.kind;
                    s.record_outcome.own.count = 1;
                    s.record_outcome.own.values[0] = 65432;
                    auto results = RaceResults::load(*d.vfs, s, c.race_course(), 1, 0, &d.error);
                    REQUIRE(results);
                    for (int f = 0; f < 30; ++f) results->frame(MenuCode::None);
                    results->frame(MenuCode::Confirm);
                    for (int f = 0; f < 60; ++f) results->frame(MenuCode::None);
                    CHECK(results->menu_open() && results->choice() == Choice::Retry);
                    results->frame(MenuCode::Right); // past the replay, its saving and the ghost's
                    CHECK(results->choice() == Choice::Exit);
                }
}

TXRD2R_DISC_TEST(record_run_tells_of_its_gates_on_disc)
{
    Disc d;
    REQUIRE(d.load());
    const std::vector<u8> record = new_car_record(*d.cars, 0);
    RaceHud::Setup setup;
    setup.car = d.cars->car(0);
    setup.record = &record;
    setup.kind = 2;
    setup.attack = true;
    setup.best.count = 2;
    setup.best.values = {30000, 31000};
    auto hud = RaceHud::load(*d.vfs, setup, &d.error);
    REQUIRE(hud);
    constexpr i32 kTold = 58, kWord = 21, kSign = 20;
    const auto told = [&] { return hud->panel().visible(hud->panel().item_by_id(kTold)); };
    RaceTally tally;
    const RaceHud::Values now;
    hud->frame(now, false, &tally);
    CHECK(!told());
    tally.times.push_back(29000);
    hud->frame(now, false, &tally);
    CHECK(told() && picture(hud->panel(), kWord) == 27 && picture(hud->panel(), kSign) == 10);
    for (int f = 0; f < 61; ++f) hud->frame(now, false, &tally);
    CHECK(!told());
}
