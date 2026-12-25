// A car made ready to drive (docs/specs/physics.md §6.4).
#include "physics/car.hpp"

namespace txrd2r::physics {

void Car::set_up(const PhysicsSpec& figures, bool shifts_itself)
{
    const Real zero = 0.0f, one = 1.0f;
    spec = figures;
    automatic = shifts_itself;
    dt = 0.0166666675f;
    per_second = one / dt;
    small_steps = 10;
    small_dt = dt / Real(10.0f);
    total_mass = spec.whole_mass;
    facing = {one, zero, zero};
    clutch = direction = zero; // the first step sets both
    order = {};
    for (Wheel& w : wheel)
        w.camber_turn = {zero, zero, zero, zero};

    body = RigidBody();
    body.set_mass(total_mass);
    body.set_inertia(spec.inertia);
    body.set_centre(spec.centre);
    body.top_speed = 103.0f;
    body.top_spin = 4.0f;
    body.set_gravity({zero, -9.8f, zero});

    side_pull_scale = spec.side_pull_scale;
    along_pull_scale = spec.along_pull_scale;
    for (Axle& a : axle)
        a.grip = one;
    // The original looks for the shift speeds before it has noted which wheels drive, so it always takes the front ones.
    drive = Drive::kFront;
    find_shift_speeds();
    drive = static_cast<Drive>(spec.drive);
    if (spec.engine.gears == 1)
        stepless = spec.engine.ratio[1];
    for (std::size_t i = 0; i < per_shift.size(); ++i)
        per_shift[i] = one / spec.engine.shift_time[i];
    read_body();
    probe_ground();
    set_slip_limits();
    axle[0].share = spec.front_share;
    axle[1].share = one - spec.front_share;
}

void Car::set_traction_control(bool on, Real strength)
{
    const Real zero = 0.0f, one = 1.0f, slip = one - Real(0.899999976f) * strength;
    traction_control = on;
    traction_slip = slip < zero ? zero : one < slip ? one : slip;
}

// When the automatic gearbox goes up a gear: as soon as the next one pulls more, or close to the rev limit.
void Car::find_shift_speeds()
{
    const EngineSpec& e = spec.engine;
    const Real top_speed = 103.0f, final = e.final_ratio; // m/s
    const std::size_t driven = drive == Drive::kFront ? 0 : 1;
    const Real per_radius = Real(1.0f) / spec.axle[driven].radius;
    clutch_extra = drive == Drive::kFront || drive == Drive::kRear
        ? spec.axle[driven].inertia
        : Real(0.5f) * (spec.axle[0].inertia + spec.axle[1].inertia);
    clutch_base = final * (e.final_inertia * final);
    take_ratio(e.ratio[1], e.gear_efficiency[1]); // neutral has the first gear's

    shift_spin = {};
    const auto gears = static_cast<std::size_t>(e.gears);
    shift_spin[gears] = top_speed * per_radius;
    const Real high = Real(0.949999988f) * e.limit;
    for (std::size_t g = 1; g < gears; ++g) {
        const Real now = e.ratio[g] * final, next = e.ratio[g + 1] * final;
        const Real through_now = e.gear_efficiency[g] * e.final_efficiency;
        const Real through_next = e.gear_efficiency[g + 1] * e.final_efficiency;
        for (Real v = 0.0f; v < top_speed; v = v + Real(0.0277777798f)) {
            const Real spin_now = v * per_radius, turns = Real(9.54929638f) * spin_now / e.unit;
            if (high < turns * now
                || through_now * (now * torque_at(turns * now))
                    < Real(0.899999976f) * (through_next * (next * torque_at(turns * next)))) {
                shift_spin[g] = spin_now;
                break;
            }
        }
    }
}

} // namespace txrd2r::physics
