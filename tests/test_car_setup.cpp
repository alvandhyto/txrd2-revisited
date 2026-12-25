// A car's figures for the road, from its database entry, parts and SETTINGS (docs/specs/physics.md §6).
#include "game/car_setup.hpp"

#include "disc/build_archive.hpp"
#include "disc/iso9660.hpp"
#include "game/car_record.hpp"
#include "test.hpp"
#include "vfs/vfs.hpp"

#include <cmath>
#include <vector>

using namespace txrd2r;

namespace {

std::optional<CarDatabase> database()
{
    std::string error;
    auto iso = IsoImage::open(test::disc_path(), &error);
    if (!iso) return std::nullopt;
    auto archive = BuildArchive::open(*iso, &error);
    if (!archive) return std::nullopt;
    const Vfs vfs(*archive);
    return CarDatabase::load(vfs, &error);
}

physics::Car on_flat_ground(const CarSpec& car, const std::vector<u8>& record)
{
    physics::Car c;
    c.probe = [](const physics::Vec3& p, std::uint32_t) { return physics::Ground{p.y}; };
    c.set_up(physics_spec(car, record), true);
    take_aids(c, car, record);
    return c;
}

} // namespace

TXRD2R_DISC_TEST(car_setup_stock_cars)
{
    const auto db = database();
    REQUIRE(db.has_value());
    for (int id = 0; id < static_cast<int>(db->size()); ++id) {
        const CarSpec& car = *db->car(id);
        const physics::PhysicsSpec s = physics_spec(car, new_car_record(*db, id));
        CHECK(s.mass.v == car.body_weight && s.engine.gears == car.gears);
        // the wheels carry the car, and first gear is the shortest
        const float carried = 2 * (s.axle[0].load.v + s.axle[1].load.v);
        CHECK(std::fabs(carried - 9.8f * s.whole_mass.v) < 1.0f);
        if (car.gears > 1) CHECK(s.engine.ratio[1].v > s.engine.ratio[static_cast<std::size_t>(car.gears)].v);
        CHECK(s.engine.limit.v > s.engine.idle.v && s.engine.limit.v <= 1.0f);
    }
}

TXRD2R_DISC_TEST(car_setup_parts_and_settings)
{
    const auto db = database();
    REQUIRE(db.has_value());
    constexpr int kCar = 78;
    const CarSpec& car = *db->car(kCar);
    const std::vector<u8> stock = new_car_record(*db, kCar);
    const physics::PhysicsSpec plain = physics_spec(car, stock);

    std::vector<u8> r = stock;
    r[0x24] = 5; // SUSPENSION
    CHECK(physics_spec(car, r).axle[0].spring.v > 1.49f * plain.axle[0].spring.v);
    r = stock;
    r[0x25] = 5; // BRAKE
    CHECK(physics_spec(car, r).brake_torque[0].v > 1.49f * plain.brake_torque[0].v);
    CHECK(physics_spec(car, r).brake_heat_fade.v == plain.brake_heat_fade.v + 240.0f);
    r = stock;
    r[0x20] = 5; // TRANSMISSION
    CHECK(physics_spec(car, r).engine.shift_time[1].v == 0.2f);
    r = stock;
    r[0x66] = 5; // HAND BRAKE WORK: five notches double it
    CHECK(std::fabs(physics_spec(car, r).side_brake_torque.v / plain.side_brake_torque.v - 2.0f) < 1e-4f);
    r = stock;
    r[0x62] = 5; // RIDE HEIGHT, front, 6 mm a notch
    CHECK(std::fabs(physics_spec(car, r).axle[0].travel_max.v - plain.axle[0].travel_max.v - 0.03f) < 1e-5f);
    SetupExtra extra;
    extra.torque_loss = 50;
    CHECK(physics_spec(car, stock, extra).engine.torque.v == plain.engine.torque.v * 0.5f);
}

TXRD2R_DISC_TEST(car_setup_drives)
{
    const auto db = database();
    REQUIRE(db.has_value());
    constexpr int kCar = 78;
    physics::Car c = on_flat_ground(*db->car(kCar), new_car_record(*db, kCar));
    CHECK(c.shift_spin[1].v > 0.0f && c.shift_spin[1].v < c.shift_spin[2].v);
    c.body.set_position({0.0f, 0.35f, 0.0f});
    for (int i = 0; i < 720; ++i) {
        c.in.throttle = i < 120 ? 0.0f : 1.0f;
        c.step(1.0f / 60.0f);
    }
    CHECK(c.gear > 1 && c.speed.v > 25.0f && c.speed.v < 103.0f);
    CHECK(std::fabs(c.body.position.z.v) < 1.0f && c.wheels_down == 4);
}
