// The room two players meet in before a race over a network (docs/dev/ONLINE.md).
#include "test.hpp"
#include "test_wire.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "game/car_record.hpp"
#include "game/car_setup.hpp"
#include "game/course_cars.hpp"
#include "game/engine_sound.hpp"
#include "game/race_hud.hpp"
#include "game/versus_lobby.hpp"
#include "physics/car.hpp"
#include "render/car_scene.hpp"
#include "vfs/vfs.hpp"

#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace txrd2r;

namespace {

struct Disc {
    std::unique_ptr<IsoImage> iso;
    std::optional<ExeImage> exe;
    std::unique_ptr<BuildArchive> archive;
    std::optional<CarDatabase> db;
};

std::optional<Disc> open_disc()
{
    std::string error;
    Disc d;
    d.iso = IsoImage::open(test::disc_path(), &error);
    const auto disc = d.iso ? identify_disc(*d.iso, &error) : std::nullopt;
    if (!disc || !disc->release || std::string(disc->release->id) != "us") return std::nullopt;
    d.exe = ExeImage::load(*d.iso, *disc, &error);
    d.archive = BuildArchive::open(*d.iso, &error);
    const auto cars = d.archive->read(2870, &error);
    if (!d.exe || !cars) return std::nullopt;
    d.db = CarDatabase::decode(*cars, &error);
    if (!d.db) return std::nullopt;
    return d;
}

// A room and a friend's way to it. The car database has a car 40 and a car 78.
struct Room {
    net::Network net;
    VersusLobby host{std::make_unique<net::TestWire>(net, net::Address{0x64010203, 47624}), true, 7, 11};
    VersusLobby guest{std::make_unique<net::TestWire>(net, net::Address{0x64040506, 50000}), false, 7, 22};

    explicit Room(std::shared_ptr<const CarDatabase> db)
    {
        host.set_database(db);
        guest.set_database(db);
        host.introduce("Host");
        guest.introduce("Guest");
        host.choose_car(new_car_record(*db, 78), true);
        guest.choose_car(new_car_record(*db, 40), false);
        guest.link().call({0x64010203, 47624});
    }
    void run(u64 ms)
    {
        for (const u64 end = net.now + ms; net.now < end; net.now += 16) {
            host.tick(net.now);
            guest.tick(net.now);
        }
    }
};

std::shared_ptr<const CarDatabase> cars_on_disc()
{
    const auto disc = open_disc();
    return disc ? std::make_shared<const CarDatabase>(*disc->db) : nullptr;
}

} // namespace

TXRD2R_TEST(versus_settings_that_fit)
{
    VersusSettings s;
    CHECK(s.fits());
    s.weather = 1; // rain
    CHECK(s.fits());
    s.course = 8; // where it snows
    CHECK(!s.fits());
    s.weather = 5;
    CHECK(s.fits());
    s.course = 11; // a short one: fine and by day only
    CHECK(!s.fits());
    s.weather = 0;
    CHECK(s.fits());
    s.night = 1;
    CHECK(!s.fits());
    s = {};
    s.mode = 2; // a race for spirit needs contact
    s.contact = 0;
    CHECK(!s.fits());
    s.mode = kBattleModes;
    CHECK(!s.fits());
}

TXRD2R_DISC_TEST(versus_room_agrees_on_a_race)
{
    const auto db = cars_on_disc();
    if (!db) return;
    Room r(db);
    r.net.delay = 60, r.net.unsteady = 40, r.net.lost_of_100 = 20;
    r.run(3000);
    CHECK(r.host.here(1) && r.guest.here(0));
    CHECK(r.host.player(1).name == "Guest" && r.guest.player(0).name == "Host");
    CHECK(r.host.player(1).record == new_car_record(*db, 40) && !r.host.player(1).automatic);

    VersusSettings s;
    s.course = 3;
    s.mode = 1;
    r.host.choose(s);
    r.guest.choose({}); // not for a guest
    r.run(1500);
    CHECK(r.guest.settings() == s && r.host.settings() == s);

    // What is ready is ready for what was seen: a change takes it back.
    r.guest.set_ready(true);
    r.run(1500);
    CHECK(r.host.ready(1));
    s.night = 1;
    r.host.choose(s);
    r.run(1500);
    CHECK(!r.host.ready(1) && !r.guest.ready(1));
    r.guest.set_ready(true);
    r.host.set_ready(true);
    r.run(1500);
    CHECK(r.host.race_due() == 1 && r.guest.race_due() == 1);
    CHECK(r.guest.race_settings() == s && r.host.race_settings() == s);
    for (std::size_t i = 0; i < 2; ++i) CHECK(r.host.racer(i).record == r.guest.racer(i).record && r.host.racer(i).automatic == r.guest.racer(i).automatic);

    r.host.begin_race();
    r.guest.begin_race();
    CHECK(!r.host.race_due() && !r.guest.race_due());
    r.host.loaded();
    r.run(1500);
    CHECK(!r.host.both_loaded() && !r.guest.both_loaded());
    r.guest.loaded();
    r.run(1500);
    CHECK(r.host.both_loaded() && r.guest.both_loaded());

    VersusOutcome won;
    won.winner = 2;
    r.guest.end_race(won);
    r.run(1500);
    CHECK(r.host.other_left_race() && !r.guest.other_left_race());
    r.host.end_race(won);
    CHECK((r.host.wins() == std::array{0, 1}) && r.host.wins() == r.guest.wins());

    // Another one, with other cars
    r.host.choose_car(new_car_record(*db, 40), true);
    r.run(1500);
    r.host.set_ready(true);
    r.guest.set_ready(true);
    r.run(1500);
    CHECK(r.host.race_due() == 2 && r.guest.race_due() == 2 && r.guest.racer(0).record == new_car_record(*db, 40));
}

// The guest takes its readiness back and another car while the host's start is on its way: it drives the one that was agreed to.
TXRD2R_DISC_TEST(versus_room_keeps_to_the_car_agreed_to)
{
    const auto db = cars_on_disc();
    if (!db) return;
    Room r(db);
    r.net.delay = 100;
    r.run(2000);
    r.host.set_ready(true);
    r.guest.set_ready(true);
    while (!r.host.race_due()) r.run(16);
    r.guest.choose_car(new_car_record(*db, 78), true);
    r.run(1500);
    CHECK(r.guest.race_due() == 1);
    CHECK(r.guest.racer(1).record == new_car_record(*db, 40) && r.host.racer(1).record == new_car_record(*db, 40));
}

TXRD2R_DISC_TEST(versus_room_stays_open)
{
    const auto db = cars_on_disc();
    if (!db) return;
    Room r(db);
    r.run(2000);
    r.guest.set_ready(true);
    r.run(500);
    r.net.cut = true;
    r.run(15'000);
    CHECK(!r.host.here(1) && !r.host.ready(1) && !r.host.can_be_ready());
    CHECK(r.guest.link().state() == net::PeerLink::State::Lost);
    r.net.cut = false;
    r.guest.link().call({0x64010203, 47624});
    r.run(2000);
    CHECK(r.host.here(1) && r.guest.here(0));
    r.guest.set_ready(true);
    r.host.set_ready(true);
    r.run(1000);
    CHECK(r.host.race_due() && r.guest.race_due() && *r.host.race_due() == *r.guest.race_due());
}

// Whatever a machine says its car is made of, the other can load it. (To be run with the address sanitizer.)
TXRD2R_DISC_TEST(versus_takes_any_car)
{
    const auto disc = open_disc();
    if (!disc) return;
    const Vfs vfs(*disc->archive);
    u32 state = 5;
    const auto chance = [&] { return (state = state * 1103515245U + 12345U) >> 16 & 0x7FFF; };
    std::string error;
    int fit = 0;
    for (int n = 0; n < 60; ++n) {
        const int id = n % 2 ? 78 : 40;
        std::vector<u8> record = new_car_record(*disc->db, id);
        for (std::size_t i = 0; i < record.size(); ++i)
            if (i != 8 && i != 9 && (n < 30 || chance() % 8 == 0)) record[i] = static_cast<u8>(chance());
        if (!VersusLobby::record_fits(record, &*disc->db)) continue;
        ++fit;
        const CarSpec& spec = *disc->db->car(id);
        physics::Car car;
        car.probe = [](const physics::Vec3&, std::uint32_t) { return physics::Ground{}; };
        car.set_up(physics_spec(spec, record), true);
        take_aids(car, spec, record);
        CourseGround ground({});
        CarFooting(ground).fit_tyres(car, record, 0);
        static_cast<void>(EngineSound::load(*disc->exe, engine_kind(spec), engine_tune(spec, record), &error));
        const CarTuning tuning = car_tuning(record);
        static_cast<void>(build_car_scene(vfs, *disc->db, id, 0, &error, record[0] | record[1] << 8, &tuning, kGarageStudioEntry, CarUse::Driven));
        RaceHud::Setup setup;
        setup.car = &spec;
        setup.car_id = id;
        setup.record = &record;
        static_cast<void>(RaceHud::load(vfs, setup, &error));
    }
    std::printf("  %d of 60 taken\n", fit);
}
