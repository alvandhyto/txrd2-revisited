// The load on each tyre, what it can hold, how it slides, and how it wears (docs/specs/physics.md §5.2).
#include "base/ee_math.hpp"
#include "physics/car.hpp"

namespace txrd2r::physics {

namespace {

// The published "magic formula" for tyres: stiffness, shape, peak, curvature.
struct TyreCurve {
    Real b, c, d, e;
    Real at(Real slip) const
    {
        const Real bent = ee::atan(b * slip);
        const Real x = b * ((e / b) * bent + (Real(1.0f) - e) * slip);
        return d * ee::sin(c * ee::atan(x));
    }
};
constexpr TyreCurve kAlong{26.6599998f, 1.5f, 1.0f, 0.643000007f};
constexpr TyreCurve kAside{7.11000013f, 1.40999997f, 1.0f, 0.0815000013f};
constexpr TyreCurve kLoad{5.4000001f, 1.85500002f, 1.0f, -0.207000002f};

Real within_one(Real v)
{
    const Real one = 1.0f;
    return v < -one ? -one : one < v ? one : v;
}

} // namespace

void Car::lean_on_drive()
{
    for (std::size_t i = 0; i < 4; ++i) {
        Wheel& w = wheel[i];
        if (!w.grounded)
            continue;
        Real lift = w.mean_force;
        if (i < 2)
            lift = -spec.anti_dive * (lift * dot(forward, w.heading));
        else
            lift = (lift < Real(0.0f) ? spec.anti_squat : spec.anti_lift) * lift;
        force[i] += up * lift;
        w.push = w.push + lift;
        // What the ground's slope does with the push turns the body.
        const Vec3 straight = Vec3{0.0f, 1.0f, 0.0f} * w.push;
        body.twist(straight - w.normal * dot(w.normal, straight), w.contact);
    }
}

void Car::take_loads()
{
    const Real zero = 0.0f;
    for (Wheel& w : wheel)
        w.load = wheels_down == 0 || !w.grounded || w.push < zero ? zero : w.push;
}

void Car::grip_tyres()
{
    const Real zero = 0.0f, one = 1.0f;
    for (int i = 0; i < 4; ++i) {
        Wheel& w = wheel[static_cast<std::size_t>(i)];
        if (!w.grounded) {
            w.grip = w.hold = zero;
            continue;
        }
        const AxleSpec& s = spec.axle[static_cast<std::size_t>(i / 2)];
        const Surface* ground = surface_under(i);
        w.surface_grip = ground ? ground->grip : one;
        const Real upright = one - ee::abs((lean + w.camber) / Real(1.57079637f));
        const Real made_for = s.rated_load * s.rating_factor;
        const Real part = Real(0.200000003f) * w.load / made_for;
        Real grip = upright * (w.surface_grip * (s.tyre_grip * kLoad.at(part)));
        if (grip < zero)
            grip = zero;
        w.grip = axle[static_cast<std::size_t>(i / 2)].grip * grip;
        w.hold = grip_factor * (w.grip * made_for);
    }
}

void Car::slide_tyres()
{
    const Real zero = 0.0f, one = 1.0f;
    // What the clutch lets slip weighs on the driven wheels.
    const Real coupled = Real(0.5f) * ((one - clutch) * clutch_drag);
    for (std::size_t i = 0; i < 2; ++i) {
        const bool driven = drive == Drive::kFront ? i == 0 : drive == Drive::kRear ? i == 1 : true;
        axle[i].inertia = driven ? spec.axle[i].inertia + coupled * axle[i].share : spec.axle[i].inertia;
    }
    for (int i = 0; i < 4; ++i) {
        Wheel& w = wheel[static_cast<std::size_t>(i)];
        const Vec3 tread{w.spin * spec.axle[static_cast<std::size_t>(i / 2)].radius, zero, zero};
        const Vec3 v = body.velocity_at(w.hub);
        const Vec3 road_speed{dot(v, w.heading), zero, dot(v, w.across)};
        const Real tread_size = length(tread), road_size = length(road_speed);
        const Real fast = tread_size < road_size ? road_size : tread_size;
        const Vec3 slide = road_speed - tread;
        w.slip_speed = length(slide);
        if (w.slip_speed == zero) {
            w.force = w.side_force = w.slip = w.slip_side = w.shown_force = zero;
            continue;
        }
        const Real least = Real(0.000600000028f) / small_dt;
        const Real sliding = least <= w.slip_speed ? w.slip_speed : least;
        const Real over = least <= ee::abs(fast) ? fast : least;
        w.slip = within_one((tread.x - road_speed.x) / over);
        w.slip_side = within_one((tread.z - road_speed.z) / over);
        w.slip_angle = ee::atan2(tread.z, tread.x) - ee::atan2(road_speed.z, road_speed.x);
        const Real slip = w.slip;
        if (road_speed.x < zero)
            w.slip = w.slip * Real(-1.0f);

        w.force = kAlong.at(slip) * (ee::abs(slide.x) / sliding);
        w.side_force = kAside.at(w.slip_side) * (ee::abs(slide.z) / sliding);
        const Real whole = one / root(w.side_force * w.side_force + w.force * w.force);
        if (whole <= one) {
            w.force = w.force * whole;
            w.side_force = w.side_force * whole;
        }
        w.force = w.force * w.hold;
        w.side_force = w.side_force * w.hold;

        const Surface* ground = surface_under(i);
        w.surface_drag = ground ? ground->drag : zero;
        const auto dragged = [&](Real f, Real s) {
            return zero + f - (w.hold * (s * ee::abs(s))) * w.surface_drag;
        };
        w.force = dragged(w.force, road_speed.x);
        w.side_force = dragged(w.side_force, road_speed.z);
        w.shown_force = w.force;
    }
}

void Car::gather_tyre_forces()
{
    for (std::size_t i = 0; i < 4; ++i) {
        Wheel& w = wheel[i];
        const Real part = small_dt / dt;
        w.mean_force = w.mean_force + w.force * part;
        w.mean_side = w.mean_side + w.side_force * part;
        force[i] += (w.heading * w.force + w.across * w.side_force) * part;
    }
}

void Car::resist_rolling()
{
    if (wheels_down == 0)
        return;
    const Real zero = 0.0f;
    for (std::size_t i = 0; i < 4; ++i) {
        Wheel& w = wheel[i];
        if (!w.grounded)
            continue;
        const Real torque = ee::abs(Real(0.0149999997f) * w.load * spec.axle[i / 2].radius);
        const Real by = small_dt * (torque / (axle[i / 2].inertia / Real(2.0f)));
        if (zero < w.spin) {
            w.spin = w.spin - by;
            if (w.spin < zero)
                w.spin = zero;
        } else if (w.spin < zero) {
            w.spin = w.spin + by;
            if (zero < w.spin)
                w.spin = zero;
        }
    }
}

void Car::wear_tyres()
{
    const Real zero = 0.0f, one = 1.0f;
    if (wear_mode == 0) {
        for (Wheel& w : wheel)
            w.wear = zero;
    } else {
        std::array<Real, 4> by{};
        for (int i = 0; i < 4; ++i) {
            Wheel& w = wheel[static_cast<std::size_t>(i)];
            if (!(w.wear < one))
                continue;
            const Surface* ground = surface_under(i);
            w.surface_wear = ground ? ground->wear : one;
            const Real rubbed = Real(9.99999975e-06f) * (w.slip_speed * w.load);
            Real d = Real(0.100000001f)
                * (w.surface_wear * (dt * (spec.axle[static_cast<std::size_t>(i / 2)].wear_rate * rubbed)));
            if (d < zero)
                d = zero;
            else if (Real(0.0500000007f) < d)
                d = 0.0500000007f;
            if (wear_mode == 2)
                d = d * Real(0.3125f);
            else if (wear_mode == 1)
                d = d * Real(0.15625f);
            by[static_cast<std::size_t>(i)] = d;
        }
        // All four wear alike, by the mean.
        const Real mean = (((by[0] + by[1]) + by[2]) + by[3]) / Real(4.0f);
        for (Wheel& w : wheel) {
            w.wear = w.wear + mean;
            if (!(w.wear <= one))
                w.wear = one;
        }
    }
    for (std::size_t i = 0; i < 2; ++i) {
        const Real worn = (wheel[2 * i].wear + wheel[2 * i + 1].wear) / Real(2.0f);
        Real loss = (worn * worn) * (worn * worn);
        if (worn_out)
            loss = zero;
        const AxleSpec& s = spec.axle[i];
        axle[i].grip = s.grip_wet * wetness + s.grip_dry * (one - wetness);
        if (grip_help && !(in.brake <= one))
            axle[i].grip = axle[i].grip * Real(1.25f);
        axle[i].grip = axle[i].grip * (one - s.worn_loss * loss);
    }
}

} // namespace txrd2r::physics
