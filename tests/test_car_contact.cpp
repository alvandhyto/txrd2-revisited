// Cars against cars (docs/specs/car_contact.md).
#include "test.hpp"

#include "disc/build_archive.hpp"
#include "disc/disc_id.hpp"
#include "disc/exe_image.hpp"
#include "disc/iso9660.hpp"
#include "formats/car_db.hpp"
#include "game/car_record.hpp"
#include "game/car_setup.hpp"
#include "game/course_cars.hpp"
#include "physics/car_contact.hpp"

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace txrd2r;

namespace {

// A box of 4 by 1 by 2 m sliding along x, without weight.
struct Slider {
    physics::RigidBody body;
    physics::Hull hull;

    Slider(float kg, float x, float z, float speed)
    {
        body.set_mass(kg);
        body.set_inertia({0.4f * kg, 2.0f * kg, 1.8f * kg});
        body.set_gravity({});
        body.set_position({x, 0.5f, z});
        body.set_velocity({speed, 0.0f, 0.0f});
        hull.low = {-2.0f, -0.5f, -1.0f};
        hull.high = {2.0f, 0.5f, 1.0f};
        hull.place(body);
    }
    void step()
    {
        body.step(1.0f / 60.0f);
        hull.advance(body, 0.0f);
    }
};

} // namespace

TXRD2R_TEST(car_contact_head_on)
{
    Slider light(1000, 0, 0, 10), heavy(3000, 6, 0.3F, -10);
    int side = 0, met = 0;
    for (int i = 0; i < 60; ++i) {
        light.step();
        heavy.step();
        const float gap = heavy.body.position.x.v - light.body.position.x.v;
        if (physics::meet(light.hull, light.body, heavy.hull, heavy.body, side)) {
            ++met;
            CHECK(light.hull.shifted.x.v < 0.0F && heavy.hull.shifted.x.v > 0.0F);
            CHECK(std::fabs(light.hull.shifted.x.v + 3 * heavy.hull.shifted.x.v) < 1e-3F); // the lighter one gives way more
            CHECK(heavy.body.position.x.v - light.body.position.x.v > gap);
            CHECK(!light.hull.touches.empty() && light.hull.touches[0].of == physics::Touch::Of::Car);
        }
        light.hull.take_pushes(light.body);
        heavy.hull.take_pushes(heavy.body);
        light.hull.shifted = heavy.hull.shifted = {};
    }
    CHECK(met > 0);
    const float after = light.body.velocity.x.v + 3 * heavy.body.velocity.x.v; // the way of both together stays
    CHECK(std::fabs(after + 20.0F) < 0.01F);
    CHECK(light.body.velocity.x.v < -5.0F && heavy.body.velocity.x.v < 0.0F);
    CHECK(side != 0 || heavy.body.position.x.v - light.body.position.x.v > 4.0F);
}

TXRD2R_TEST(car_contact_side_by_side)
{
    Slider a(1000, 0, 0, 20), b(1000, 12, 2.1F, -20); // 0.1 m between their sides
    int side = 0;
    for (int i = 0; i < 60; ++i) {
        a.step();
        b.step();
        CHECK(!physics::meet(a.hull, a.body, b.hull, b.body, side));
    }
    CHECK(a.body.position.x.v > b.body.position.x.v && a.hull.touches.empty());
}

// Three cars nose to tail on a course; the last one runs into the others.
TXRD2R_DISC_TEST(car_contact_on_a_course)
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    REQUIRE(iso);
    const auto disc = identify_disc(*iso, &error);
    REQUIRE(disc && disc->release);
    if (std::string(disc->release->id) != "us") return;
    const auto exe = ExeImage::load(*iso, *disc, &error);
    auto archive = BuildArchive::open(*iso, &error);
    REQUIRE(exe && archive);
    const auto cars = archive->read(2870, &error);
    REQUIRE(cars);
    const auto db = CarDatabase::decode(*cars, &error);
    const auto v = load_course_variant(*exe, 0, 0, &error);
    REQUIRE(db && v);
    const auto road_file = archive->read(static_cast<std::size_t>(v->road), &error);
    const auto line_file = archive->read(static_cast<std::size_t>(v->line), &error);
    REQUIRE(road_file && line_file);
    const auto road = decode_road(*road_file, &error);
    const auto line = decode_driving_line(*line_file, &error);
    REQUIRE(road && line);
    const CourseGround ground(*road);
    const CourseLine course(*line);

    std::vector<physics::Car> car(3);
    std::vector<std::unique_ptr<CourseCar>> on;
    CourseCars all;
    const auto record = new_car_record(*db, 78);
    for (std::size_t i = 0; i < car.size(); ++i) {
        car[i].probe = [](const physics::Vec3&, std::uint32_t) { return physics::Ground{}; }; // until it is on the course
        car[i].set_up(physics_spec(*db->car(78), record), true);
        on.push_back(std::make_unique<CourseCar>(ground, car[i], &course));
        on[i]->footing.fit_tyres(car[i], record, 0);
        StartPlace place;
        place.at = course.moved({0, 30}, static_cast<int>(2 * i));
        on[i]->start(place);
        all.add(*on[i]);
    }
    car[0].body.set_velocity(car[0].axes[0] * ee::Real(15.0f)); // the others stand still
    const auto gap = [&](std::size_t i) { return physics::length(car[i + 1].body.position - car[i].body.position).v; };
    int touched[3] = {};
    const physics::Vec3 first = car[2].body.position;
    for (int f = 0; f < 240; ++f) {
        for (std::size_t i = 0; i < car.size(); ++i) {
            car[i].in = {};
            car[i].easy_steering = true;
            car[i].in.throttle = i == 0 ? 1.0f : 0.0f;
        }
        all.frame();
        for (std::size_t i = 0; i < car.size(); ++i)
            for (const auto& t : car[i].touches) touched[i] += t.of == physics::Touch::Of::Car ? 1 : 0;
        CHECK(gap(0) > 1.5F && gap(1) > 1.5F); // never through each other
    }
    const float moved = physics::length(car[2].body.position - first).v;
    std::printf("  touches %d, %d, %d; the foremost car was knocked %.1f m\n", touched[0], touched[1], touched[2], double(moved));
    CHECK(touched[0] > 0 && touched[1] > 0 && touched[2] > 0 && moved > 1.0F);
}
