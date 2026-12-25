// A race between two players over a network (docs/dev/ONLINE.md): the part that both machines work out.
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "formats/course.hpp"
#include "formats/rival_course.hpp"
#include "game/car_record.hpp"
#include "game/car_setup.hpp"
#include "game/versus_race.hpp"
#include "physics/car.hpp"

#include <chrono>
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
    std::optional<CourseVariant> course;
    std::optional<std::vector<RoadArea>> road;
    std::optional<DrivingLine> line;
};

std::optional<Disc> open_course(int row, int variant)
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
    d.course = load_course_variant(*d.exe, row, variant, &error);
    if (!d.db || !d.course) return std::nullopt;
    const auto road = d.archive->read(static_cast<std::size_t>(d.course->road), &error);
    const auto line = d.archive->read(static_cast<std::size_t>(d.course->line), &error);
    if (!road || !line) return std::nullopt;
    d.road = decode_road(*road, &error);
    d.line = decode_driving_line(*line, &error);
    if (!d.road || !d.line) return std::nullopt;
    return d;
}

// One machine's race: down a whole course.
struct Machine {
    CourseGround ground;
    CourseLine line;
    std::array<physics::Car, 2> car;
    std::array<std::unique_ptr<CourseCar>, 2> on;
    std::array<RaceCar, 2> racer;
    CourseCars field;
    std::optional<RivalCourse> known;
    std::optional<RaceLine> way;
    std::optional<RaceReferee> referee;
    std::array<std::optional<RivalDriver>, 2> driver;
    std::optional<VersusRace> race;

    Machine(const Disc& d, int kind, std::array<int, 2> ids) : ground(*d.road), line(*d.line)
    {
        std::string error;
        StartOrder order;
        order.direction = 0;
        order.kind = kind;
        order.sort = kind <= 2 ? RaceRules::TwoPlayers : RaceRules::Conquest;
        order.cars = 2;
        const CourseGate &start = d.course->gates[2].back(), &goal = d.course->gates[3].front();
        const auto grid = start_grid(line, order, start.place, goal.place);
        way.emplace(line, order, start.place, goal.place);
        if (const auto file = d.archive->read(static_cast<std::size_t>(rival_course_entry(*d.exe, 0, 0)), &error))
            known = decode_rival_course(*file, &error);
        std::array<VersusRace::Entrant, 2> cars;
        for (std::size_t i = 0; i < 2; ++i) {
            const auto record = new_car_record(*d.db, ids[i]);
            const CarSpec* spec = d.db->car(ids[i]);
            car[i].probe = [](const physics::Vec3&, std::uint32_t) { return physics::Ground{}; };
            car[i].set_up(physics_spec(*spec, record), true);
            on[i] = std::make_unique<CourseCar>(ground, car[i], &line);
            on[i]->footing.fit_tyres(car[i], record, 0);
            on[i]->start(grid[i]);
            car[i].held = true;
            racer[i].car = &car[i];
            racer[i].on = on[i].get();
            racer[i].layout = spec->drive;
            way->put(racer[i]);
            field.add(*on[i]);
            RivalRace rival;
            rival.direction = 0;
            rival.cars = 2;
            driver[i].emplace(*way, known ? &*known : nullptr, rival, 0U, static_cast<int>(i));
            cars[i] = {&car[i], on[i].get(), &racer[i], &*driver[i]};
        }
        RaceRules rules;
        rules.sort = RaceRules::TwoPlayers;
        rules.kind = kind;
        rules.goals = d.course->gates[3];
        rules.corners = d.course->corners;
        referee.emplace(rules, *way, std::vector<const RaceCar*>{&racer[0], &racer[1]});
        race.emplace(cars, field, *way, *referee, false, 0);
    }
    // What the port's own drivers would press
    net::Rollback::Input press(std::size_t i)
    {
        DrivingControls c = race->started() ? driver[i]->drive(racer[i], &racer[1 - i]) : driver[i]->before_start(racer[i]);
        return c.pack();
    }
};

} // namespace

// The same race on every kind of computer: the checksum was the same on x86-64 and on ARM. If this fails on one of them only, two
// players with these two couldn't race each other.
TXRD2R_DISC_TEST(versus_race_is_the_same_everywhere)
{
    const auto disc = open_course(0, 0);
    if (!disc) return;
    Machine m(*disc, 2, {78, 40});
    double steps = 0, keeps = 0;
    int frames = 0;
    using Clock = std::chrono::steady_clock;
    while (frames < 3600) {
        const net::Rollback::Inputs in{m.press(0), m.press(1)};
        const auto a = Clock::now();
        m.race->keep(static_cast<std::size_t>(frames) % net::Rollback::kSlots);
        const auto b = Clock::now();
        m.race->step(in);
        const auto c = Clock::now();
        keeps += std::chrono::duration<double>(b - a).count();
        steps += std::chrono::duration<double>(c - b).count();
        ++frames;
    }
    std::printf("  %d frames, %.0f us a step, %.0f us to keep one\n", frames, 1e6 * steps / frames, 1e6 * keeps / frames);
    CHECK(m.race->checksum() == 0xF66472A2U);
}

// Two machines with a slow, unsteady line between them play the race that one alone works out from the same inputs.
TXRD2R_DISC_TEST(versus_race_over_a_slow_line)
{
    const auto disc = open_course(0, 0);
    if (!disc) return;
    constexpr int kFrames = 2100, kDelays[2] = {1, 2};
    std::vector<net::Rollback::Inputs> script;
    u32 wanted = 0;
    { // two that drive as they like, in a race for spirit, where they meet
        Machine alone(*disc, 0, {78, 40}), late(*disc, 0, {78, 40});
        for (int f = 0; f < kFrames; ++f) {
            script.push_back({alone.press(0), alone.press(1)});
            alone.race->step(script.back());
            net::Rollback::Inputs in{alone.race->idle(), alone.race->idle()};
            for (std::size_t i = 0; i < 2; ++i)
                if (f >= kDelays[i]) in[i] = script[static_cast<std::size_t>(f - kDelays[i])][i];
            late.race->step(in);
        }
        wanted = late.race->checksum();
    }
    Machine host(*disc, 0, {78, 40}), guest(*disc, 0, {78, 40});
    net::Rollback a(*host.race, 0, kDelays[0]), b(*guest.race, 1, kDelays[1]);
    struct Sent {
        int due;
        net::Bytes bytes;
    };
    std::vector<Sent> to_a, to_b;
    u32 luck = 1;
    const auto chance = [&] { return (luck = luck * 1103515245U + 12345U) >> 16 & 0x7FFF; };
    const auto send = [&](std::vector<Sent>& line, net::Bytes bytes, int now) {
        if (chance() % 10 != 0) line.push_back({now + 4 + static_cast<int>(chance() % 4), std::move(bytes)}); // 70 to 120 ms, a tenth lost
    };
    const auto deliver = [&](std::vector<Sent>& line, net::Rollback& to, int now) {
        for (auto it = line.begin(); it != line.end();) {
            if (it->due > now) { ++it; continue; }
            to.take(it->bytes);
            it = line.erase(it);
        }
    };
    int waited = 0, now = 0;
    for (; now < 3 * kFrames && (a.known() < kFrames || b.known() < kFrames); ++now) {
        deliver(to_a, a, now);
        deliver(to_b, b, now);
        const auto play = [&](net::Rollback& r, std::size_t own) {
            if (!r.ready()) ++waited;
            else if (r.frame() < kFrames) r.advance(script[static_cast<std::size_t>(r.frame())][own]);
        };
        play(a, 0);
        if (now > 7) play(b, 1); // it was a little slower to start
        send(to_b, a.packet(), now);
        send(to_a, b.packet(), now);
    }
    a.ready();
    b.ready();
    CHECK(a.known() == kFrames && b.known() == kFrames);
    CHECK(host.race->checksum() == wanted && guest.race->checksum() == wanted);
    CHECK(!a.apart() && !b.apart());
    std::printf("  %d frames in %d, %d and %d worked out again, %d waits\n", kFrames, now, a.redone(), b.redone(), waited);
    CHECK(now < kFrames + kFrames / 10);
}
