// What a car sounds like besides its engine (docs/specs/race_sound.md §5). The disc tests read TXRD2R_DISC.
#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/sound_bank.hpp"
#include "game/car_sounds.hpp"
#include "test.hpp"

#include <algorithm>

using namespace txrd2r;
using Bank = CarNote::Bank;

namespace {

struct Setting {
    physics::Car car;
    RaceCar racer;
    CarSounds sounds;
    bool driver = false;

    explicit Setting(int weather = 0) : sounds({127, {{60, {{0, 0}, {100, 1}}, {{0, 8191}}}}}, weather)
    {
        racer.car = &car;
        for (auto& a : car.spec.axle) a.radius = 0.5f;
        for (physics::Wheel& w : car.wheel) {
            w.grounded = true;
            w.heading = {0.0f, 0.0f, 1.0f};
            w.across = {1.0f, 0.0f, 0.0f};
        }
        car.wheels_down = 4;
    }
    std::vector<CarNote> frame() { return sounds.frame(racer, driver); }
    std::vector<CarNote> of(Bank bank, int program, int note = 60)
    {
        auto n = frame();
        std::erase_if(n, [&](const CarNote& c) { return c.bank != bank || c.program != program || c.note != note; });
        return n;
    }
};

} // namespace

TXRD2R_TEST(car_wind_by_speed)
{
    Setting s;
    CHECK(s.frame().empty());
    s.car.speed = 15.2777778f; // 55 km/h
    auto n = s.of(Bank::Road, 1);
    REQUIRE(n.size() == 1);
    CHECK(n[0].volume == 55 && !n[0].struck); // 62 × 0.9
    CHECK(n[0].bend == 62 * 16383 / 127);
    s.car.speed = 80.0f;
    n = s.of(Bank::Road, 1);
    CHECK(n.size() == 1 && (n[0].volume == 89 || n[0].volume == 90));
    Setting wet(1);
    wet.car.speed = 15.2777778f;
    n = wet.of(Bank::Road, 1);
    CHECK(n.size() == 1 && n[0].bend == 8192 + 1882);
}

TXRD2R_TEST(car_off_the_road)
{
    Setting s;
    s.car.speed = 20.0f;
    for (physics::Wheel& w : s.car.wheel) w.spin = 50.0f;
    s.car.wheel[0].surface = 8;
    auto n = s.of(Bank::Ground, 1);
    REQUIRE(n.size() == 1);
    CHECK(n[0].volume == 63 && n[0].channel == 19); // half of a wheel's least share
    CHECK(s.of(Bank::Road, 1).empty());             // no wind meanwhile
    s.car.wheel[0].surface = 0;
    for (int i = 0; i < 8; ++i) CHECK(s.of(Bank::Ground, 1).size() == 1);
    n = s.frame();
    CHECK(std::none_of(n.begin(), n.end(), [](const CarNote& c) { return c.bank == Bank::Ground; }));
    CHECK(s.of(Bank::Road, 1).size() == 1);
}

TXRD2R_TEST(car_tyres_squeal_and_fade)
{
    Setting s;
    s.car.body.velocity = {8.0f, 0.0f, 0.0f}; // sideways at 29 km/h: above 22, below 30
    auto n = s.of(Bank::Road, 0);
    REQUIRE(n.size() == 1);
    CHECK(n[0].volume >= 71 && n[0].volume <= 72);  // 95 × 0.85 × 0.9
    CHECK(n[0].bend == 8192 + 2730);
    for (int i = 0; i < 119; ++i) n = s.of(Bank::Road, 0);
    CHECK(n.size() == 1 && n[0].bend < 8192 + 4);
    s.car.body.velocity = {0.0f, 0.0f, 0.0f};
    int left = 0, last = 0;
    while (left < 100 && (n = s.of(Bank::Road, 0)).size() == 1) {
        CHECK(n[0].bend >= last);
        last = n[0].bend;
        ++left;
    }
    CHECK(left == 20); // a sixth of the 120 frames it went on
    CHECK(last > 8192 + 1000);

    s.car.body.velocity = {0.0f, 0.0f, 0.0f}; // spinning on the spot
    for (physics::Wheel& w : s.car.wheel) {
        w.spin = 40.0f;
        w.slip = 0.9f;
    }
    CHECK(s.of(Bank::Road, 0, 61).size() == 1);
    for (physics::Wheel& w : s.car.wheel) w.grounded = false;
    CHECK(s.frame().empty()); // at once in the air
}

TXRD2R_TEST(car_turbo)
{
    Setting s;
    s.car.boost = 1.1f;
    CHECK(s.of(Bank::Body, 10).size() == 1);
    for (int i = 0; i < 32; ++i) CHECK(s.of(Bank::Body, 10).size() == 1);
    CHECK(s.of(Bank::Body, 10).empty()); // too little to stay
    s.car.boost = 1.4f;
    auto n = s.of(Bank::Body, 10);
    REQUIRE(n.size() == 1);
    CHECK(n[0].volume == 13);
    const int first = n[0].bend;
    n = s.of(Bank::Body, 10);
    CHECK(n[0].bend == first + 32);
    s.car.gear = 2;
    s.car.blown_off = true;
    n = s.of(Bank::BlowOff, 0);
    REQUIRE(n.size() == 1);
    CHECK(n[0].struck && n[0].volume == 114);
    CHECK(s.of(Bank::BlowOff, 0).empty()); // once
    s.car.blown_off = false;
    for (int i = 0; i < 32; ++i) CHECK(s.of(Bank::BlowOff, 0).empty());
    s.car.blown_off = s.driver = true;
    CHECK(s.of(Bank::BlowOff, 0, 61).size() == 1);
}

TXRD2R_TEST(car_hits_joints_and_landings)
{
    Setting s;
    s.car.speed = 30.0f; // 108 km/h
    s.car.wheel[1].surface = 4;
    auto n = s.of(Bank::Body, 8);
    REQUIRE(n.size() == 1);
    CHECK(n[0].struck && (n[0].volume == 95 || n[0].volume == 96)); // 107 × 0.9
    CHECK(s.of(Bank::Body, 8).empty());
    s.car.wheel[1].surface = 0;
    s.car.wheel[3].surface = 4;
    CHECK(s.of(Bank::Body, 9).size() == 1);

    s.racer.touched_wall = true;
    s.car.touches = {{physics::Touch::Of::Wall, {}, {}, 100.0f}}; // 90 in all
    n = s.frame();
    CHECK(std::count_if(n.begin(), n.end(), [](const CarNote& c) { return c.bank == Bank::Body && c.program == 7 && !c.struck; }) == 1);
    CHECK(std::none_of(n.begin(), n.end(), [](const CarNote& c) { return c.bank == Bank::Body && c.struck; }));
    s.car.touches[0].blow = 4000.0f; // 3,600: the middle bang
    for (int i = 0; i < 4; ++i) CHECK(s.of(Bank::Body, 4).empty());
    n = s.of(Bank::Body, 4);
    REQUIRE(n.size() == 1);
    CHECK(n[0].struck && n[0].volume >= 96 && n[0].volume <= 97); // 108 × 0.9
    s.racer.touched_wall = false;
    for (int i = 0; i < 16 + 2; ++i) CHECK(s.of(Bank::Body, 7).size() == 1);
    CHECK(s.of(Bank::Body, 7).empty());
    s.racer.landed = true;
    s.racer.air_frames = 30;
    n = s.of(Bank::Body, 6);
    CHECK(n.size() == 1 && n[0].struck && n[0].volume >= 56 && n[0].volume <= 57);
    s.car.gauge_paid = true;
    CHECK(s.of(Bank::Body, 2).size() == 1);
}

TXRD2R_TEST(two_cars_that_touch_bang_once)
{
    Setting a, b;
    b.sounds.share_bangs(a.sounds);
    for (Setting* s : {&a, &b}) {
        s->racer.touched_car = true;
        s->car.touches = {{physics::Touch::Of::Car, {}, {}, 100.0f}};
    }
    CHECK(a.of(Bank::Body, 3).size() == 1);
    CHECK(b.of(Bank::Body, 3).empty());
    CHECK(b.of(Bank::Body, 3).size() == 1); // they still touch and the first one rests
}

TXRD2R_DISC_TEST(car_sounds_on_disc)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc);
    const auto exe = ExeImage::load(*iso, *disc, &error);
    REQUIRE(exe);
    CHECK(CarSounds::load(*exe, 0, &error));
    CHECK(CarSounds::load(*exe, 0, &error, false));
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(archive);
    // Every note asked for is there, and what is held goes on: it has a loop.
    const auto check = [&](Bank which, bool driver, int weather, int program, int note, bool held) {
        const auto files = car_sound_bank(which, driver, weather);
        const auto header = archive->read(files.header, &error), body = archive->read(files.body, &error);
        REQUIRE(header && body);
        const auto bank = SoundBank::decode(*header, body->size(), &error);
        REQUIRE(bank && static_cast<std::size_t>(program) < bank->programs.size());
        int found = 0;
        for (const BankSplit& s : bank->programs[static_cast<std::size_t>(program)].splits) {
            if (note < s.note_low || note > s.note_high) continue;
            const BankSample& sample = bank->samples.at(static_cast<std::size_t>(bank->sample_sets.at(static_cast<std::size_t>(s.sample_set)).at(0)));
            const BankVag& v = bank->vags.at(static_cast<std::size_t>(sample.vag));
            CHECK((decode_looped_vag(body->data() + v.offset, v.size).loop >= 0) == held);
            ++found;
        }
        CHECK(found > 0);
    };
    for (const bool driver : {false, true}) {
        for (int weather = 0; weather < 6; ++weather)
            for (int program = 0; program < 2; ++program) check(Bank::Road, driver, weather, program, 60, true);
        for (int weather = 0; weather < 6; weather += 3) check(Bank::Road, driver, weather, 0, 61, true); // tyres spin on the spot in the dry only
        for (const int program : {2, 3, 4, 5, 6, 8, 9}) check(Bank::Body, driver, 0, program, 60, false);
        for (const int program : {7, 10}) check(Bank::Body, driver, 0, program, 60, true);
        for (int program = 0; program < 4; ++program) check(Bank::Ground, driver, 0, program, 60, true);
        for (const int note : {60, 61}) check(Bank::BlowOff, driver, 0, 0, note, false);
    }
}
