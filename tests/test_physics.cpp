// The console's arithmetic and the solid the car's step moves (docs/specs/physics.md).
#include "base/ee_math.hpp"
#include "physics/car.hpp"
#include "physics/rigid_body.hpp"
#include "test.hpp"

using namespace txrd2r;
using namespace txrd2r::physics;

namespace {

bool near(Real a, float b, float by) { return std::fabs(a.v - b) <= by; }

} // namespace

TXRD2R_TEST(ee_arithmetic)
{
    const float up = std::ldexp(1.0f, -24), last = std::ldexp(1.0f, -23);
    CHECK(ee::add(1.0f, last + up) == 1.0f + last);           // cut off, not rounded up
    CHECK(ee::mul(1.0f + last, 1.0f + last) == 1.0f + 2 * last);
    CHECK(ee::div(1.0f, 3.0f) < 1.0f / 3.0f);
    CHECK(ee::div(2.0f, 0.0f) == ee::kMax && ee::div(-2.0f, 0.0f) == -ee::kMax);
    CHECK(ee::mul(1e30f, 1e30f) == ee::kMax);                  // no infinity
    CHECK(ee::mul(1e-30f, 1e-30f) == 0.0f);                    // no denormals
    CHECK(ee::add(1e-40f, 0.0f) == 0.0f);
    // One minus a quarter and a bit of the last place: only the vector unit still sees the bit.
    const float small = std::ldexp(1.0f, -25) * 1.5f;
    CHECK(ee::add(1.0f, -small) == 1.0f && ee::vector_add(1.0f, -small) == 1.0f - up);
}

TXRD2R_TEST(ee_functions)
{
    for (int i = -400; i <= 400; ++i) {
        const float a = static_cast<float>(i) * 0.25f;
        CHECK(near(ee::sin(a), std::sin(a), 3e-7f) && near(ee::cos(a), std::cos(a), 3e-7f));
        CHECK(near(ee::atan(a), std::atan(a), 3e-7f));
        CHECK(near(ee::atan2(a, -1.5f), std::atan2(a, -1.5f), 6e-7f));
        CHECK(ee::floor(a).v == std::floor(a));
        if (std::fabs(std::cos(a)) > 0.1f)
            CHECK(near(ee::tan(a), std::tan(a), 2e-5f));
    }
    CHECK(ee::atan2(0.0f, 0.0f).v == 0.0f && ee::bits(ee::atan2(1.0f, 0.0f).v) == 0x3FC90FDA);
}

TXRD2R_TEST(physics_turns)
{
    const Quat q = turn_about({0.0f, 1.0f, 0.0f}, 1.0f);
    Mat4 m = identity();
    set_turn(m, q);
    const Vec3 v = rotate({0.0f, 0.0f, 1.0f}, m), back = rotate_back(v, m);
    CHECK(near(v.x, std::sin(1.0f), 1e-6f) && near(v.z, std::cos(1.0f), 1e-6f) && near(back.z, 1.0f, 1e-6f));
    const Quat r = turn_of(m);
    CHECK(near(r.y, q.y.v, 1e-6f) && near(r.w, q.w.v, 1e-6f));
    Vec3 none;
    CHECK(normalize(none).v == 0.0f && none.x.v == 0.0f);
}

TXRD2R_TEST(rigid_body_falls_and_turns)
{
    RigidBody b;
    b.set_mass(1000.0f);
    b.set_inertia({400.0f, 1500.0f, 1400.0f});
    b.set_centre({0.0f, 0.5f, 0.0f});
    CHECK(near(b.position.y, 0.5f, 1e-6f) && near(b.origin.y, 0.0f, 1e-6f));
    for (int i = 0; i < 60; ++i)
        b.step(1.0f / 60.0f);
    CHECK(near(b.velocity.y, -9.8f, 1e-3f) && near(b.speed, 9.8f, 1e-3f) && b.position.y.v < -4.0f);

    b.set_velocity({});
    b.push({0.0f, 0.0f, 600.0f}, b.position + Vec3{1.0f, 0.0f, 0.0f}); // sideways of the centre: turns about y
    b.take_in_forces(1.0f);
    CHECK(near(b.velocity.z, 0.6f, 1e-5f) && near(b.spin.y, -0.4f, 1e-5f));
    b.set_spin({0.0f, 2.0f, 0.0f});
    CHECK(near(b.velocity_at(b.position + Vec3{1.0f, 0.0f, 0.0f}).z, 0.6f - 2.0f, 1e-4f));

    b.top_spin = 1.0f;
    b.top_speed = 5.0f;
    b.set_spin({0.0f, 2.0f, 0.0f});
    b.set_velocity({30.0f, 0.0f, 40.0f});
    CHECK(near(b.spin.y, 1.0f, 1e-5f) && near(b.velocity.x, 3.0f, 1e-5f) && near(b.speed, 5.0f, 1e-5f));

    RigidBody still;
    still.fixed = true;
    still.set_mass(10.0f);
    still.step(1.0f);
    CHECK(still.position.y.v == 0.0f && still.inverse_mass.v == 0.0f);
}

namespace {

// A made-up car with round figures.
Car made_up_car()
{
    Car c;
    PhysicsSpec& s = c.spec;
    const float mass = 1200.0f, corner = mass / 4;
    s.wheelbase = 2.6f;
    s.centre = {0.0f, 0.2f, 0.0f};
    s.centre_airborne = s.centre;
    s.brake_slip = {0.8f, 0.8f};
    s.brake_heat_top = 800.0f;
    s.brake_heat_fade = 400.0f;
    s.brake_torque = {0.35f, 0.2f};
    s.side_brake_torque = 0.4f;
    s.steer_top = 0.6f;
    s.steer_speed = 9.0f;
    for (AxleSpec& a : s.axle) {
        a.radius = 0.3f;
        a.corner_mass = corner;
        a.one_over_mass = 1.0f / corner;
        a.spring = 40000.0f;
        a.damper_in = a.damper_out = 3000.0f;
        a.travel_max = 0.1f;
        a.travel_min = -0.1f;
        a.load = corner * 9.8f;
        a.anti_roll = 1000.0f;
        a.rating_factor = 1000.0f;
        a.rated_load = 3.0f;
        a.tyre_grip = 1.2f;
        a.grip_dry = 1.0f;
        a.inertia = 2.0f;
        a.lock_always = 20.0f;
    }
    for (int i = 0; i < 4; ++i) {
        const Real z = i % 2 == 0 ? 0.7f : -0.7f;
        s.wheel[static_cast<std::size_t>(i)] = {{i < 2 ? 1.3f : -1.3f, 0.0f, z}, z};
    }
    EngineSpec& e = s.engine;
    e.gears = 4;
    e.unit = 10000.0f;
    e.limit_rpm = 7000.0f;
    e.limit = 0.7f;
    e.curve.fill(1.0f);
    e.torque = 200.0f;
    e.gear_efficiency.fill(0.01f);
    e.final_efficiency = 1.0f;
    e.inertia = 0.1f;
    e.torque_scale = 1.0f;
    e.braking = 0.2f;
    e.flywheel = 0.1f;
    e.ratio = {3.0f, 3.0f, 2.0f, 1.4f, 1.0f, 0.0f, 0.0f};
    e.final_ratio = 4.0f;
    e.idle = 0.08f;
    e.shift_time.fill(0.2f);
    s.front_area = 2.0f;
    s.side_area = 4.0f;
    s.drag = 0.3f;
    s.anti_dive = s.anti_squat = s.anti_lift = 0.1f;

    c.body.set_mass(mass);
    c.body.set_inertia({400.0f, 1600.0f, 1500.0f});
    c.body.set_centre(s.centre);
    c.body.set_position({0.0f, 0.2f, 0.0f});
    c.probe = [](const Vec3& p, std::uint32_t) { return Ground{p.y}; };
    c.automatic = true;
    c.shift_spin = {0.0f, 45.0f, 70.0f, 100.0f, 1000.0f, 1000.0f, 1000.0f, 1000.0f};
    c.small_steps = 10;
    c.small_dt = 1.0f / 600.0f;
    c.engine_speed = 80.0f;
    c.revs = 0.08f;
    for (Axle& a : c.axle)
        a.grip = 1.0f;
    return c;
}

void drive_for(Car& c, int steps)
{
    for (int i = 0; i < steps; ++i)
        c.step(1.0f / 60.0f);
}

} // namespace

TXRD2R_TEST(car_stands_goes_and_stops)
{
    Car c = made_up_car();
    drive_for(c, 120);
    CHECK(c.standing && c.gear == 0 && c.wheels_down == 4);
    CHECK(near(c.body.position.x, 0.0f, 1e-3f) && near(c.body.position.y, 0.2f, 0.02f));

    c.in.throttle = 1.0f;
    drive_for(c, 60);
    CHECK(!c.standing && c.gear == 1 && c.speed.v > 1.0f);
    drive_for(c, 540);
    CHECK(c.gear > 1 && c.speed.v > 20.0f && c.body.position.x.v > 50.0f);
    CHECK(near(c.body.position.z, 0.0f, 0.1f));
    const float fast = c.speed.v;

    c.in.throttle = 0.0f;
    c.in.brake = 1.0f;
    drive_for(c, 60);
    CHECK(c.speed.v < fast - 2.5f && c.wheel[0].brake_heat.v > 20.0f);
    drive_for(c, 900);
    CHECK(c.standing && c.speed.v < 0.1f);
}

TXRD2R_TEST(car_steers_and_shifts_by_hand)
{
    Car c = made_up_car();
    c.automatic = false;
    c.in.throttle = 0.6f;
    drive_for(c, 180);
    CHECK(c.gear == 1);
    c.in.shift_up = true;
    drive_for(c, 1);
    CHECK(c.gear == 2 && c.shifted && !c.in.shift_up && c.clutch.v == 0.0f);
    drive_for(c, 30);
    CHECK(c.clutch.v == 1.0f);

    Car left = c, right = c;
    left.in.steer = -0.3f;
    right.in.steer = 0.3f;
    drive_for(left, 60);
    drive_for(right, 60);
    CHECK(left.body.position.z.v * right.body.position.z.v < 0.0f);
    CHECK(near(left.body.position.z, -right.body.position.z.v, 0.05f));
    CHECK(left.yaw.v * right.yaw.v < 0.0f);
}
