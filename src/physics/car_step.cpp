// One step of a car (docs/specs/physics.md §4), and the parts of it that act on the body as a whole.
#include "physics/car.hpp"

#include <algorithm>

namespace txrd2r::physics {

void Car::begin(Real seconds)
{
    dt = seconds;
    per_second = Real(1.0f) / dt;
    force = {};
    for (Axle& a : axle)
        a.locked = false;
    ++steps;
}

void Car::hold_still()
{
    const Real zero = 0.0f;
    const auto touch = std::ranges::find_if(touches, [](const Touch& t) { return t.of != Touch::Of::Car; });
    if (held)
        standing = true;
    else if (!(speed < Real(1.0f)) || !(zero == in.throttle) || !(zero == in.reverse))
        standing = false;
    else if (touch != touches.end() && touch->blow < Real(70.0f)) {
        Vec3 to = touch->point - body.position;
        to.y = zero;
        standing = !(dot(to, up) < zero);
    }
    const bool wants_away = gear != 0 && (!(zero == in.reverse) || !(zero == in.throttle));
    if (!wants_away && wheels_down != 0 && ee::abs(speed) < Real(0.0799999982f))
        standing = true;
    if (!standing)
        return;
    last_gear = gear;
    gear = 0;
    for (Wheel& w : wheel)
        w.spin = w.inner_momentum = w.force = w.side_force = zero;
    body.set_velocity({zero, body.velocity.y, zero});
    body.angular_momentum = {};
    body.set_spin({});
}

void Car::push_air()
{
    const Real zero = 0.0f, half_air = 0.600000024f;
    const Real thick = spec.drag * air;
    const Real vx = local_velocity.x, vz = local_velocity.z;
    const auto against = [&](Real v, Real area) {
        const Real f = half_air * (thick * (v * v * area));
        return v <= zero ? f : f * Real(-1.0f);
    };
    force[4] += forward * against(vx, spec.front_area) + side * against(vz, spec.side_area);
    if (vx <= zero)
        return;
    const Real press = Real(0.5f) * (vx * vx);
    const Vec3 down = Vec3{-up.x, -up.y, -up.z} * press;
    const Vec3 on_front = down * spec.lift_front, on_rear = down * spec.lift_rear;
    Vec3 way = body.velocity;
    normalize(way);
    // Pressing the car down costs speed too.
    force[4] += Vec3{-way.x, -way.y, -way.z} * press * Real(2.0f) * (spec.lift_front + spec.lift_rear);
    force[1] += on_front;
    force[0] += on_front;
    force[3] += on_rear;
    force[2] += on_rear;
}

void Car::move_body()
{
    speed_squared = speed * speed;
    if (wheels_down != 0 && airborne) {
        airborne = false;
        body.set_centre(spec.centre);
    } else if (wheels_down == 0 && !airborne) {
        airborne = true;
        body.set_centre(spec.centre_airborne);
    }
    local_force = {};
    for (std::size_t i = 0; i < 4; ++i) {
        local_force += rotate_back(force[i], road);
        body.push(force[i], wheel[i].contact);
        if (dot(axes[1], {0.0f, 1.0f, 0.0f}) < Real(0.899999976f))
            body.set_spin(cross(axes[1], up)); // leaning far: only back upright
    }
    side_pull = local_force.z * side_pull_scale;
    along_pull = local_force.x * along_pull_scale;
    total_force = body.force;
    body.force += force[4];
    if (standing) {
        body.force += Vec3{-body.force.x, 0.0f, -body.force.z};
        total_force.x = total_force.z = 0.0f;
    }
    total_torque = body.torque;
    body.step(dt);
}

void Car::fill_gauge()
{
    const Real zero = 0.0f;
    const auto forget = [this] {
        gauge_paid = false;
        gauge_gain = 0.0f;
    };
    if (!gauge_on) {
        forget();
        gauge = zero;
        return;
    }
    const EngineSpec& e = spec.engine;
    const Real step = static_cast<float>(gauge_step);
    if (pedal <= Real(0.800000012f) || revs <= Real(0.5f) * e.limit || gear <= 0 || gauge_lost)
        gauge = gauge - dt;
    else if (!e.boosted)
        gauge = gauge + dt * step / Real(static_cast<float>(gear)) / Real(3.0f);
    else
        gauge = gauge + e.boost_top / Real(3.0f) * (dt * step / Real(static_cast<float>(gear)));
    const Real most = Real(5.0f) + Real(4.0f) * (dt * step);
    gauge = gauge < zero ? zero : most < gauge ? most : gauge;
    if (gauge < Real(5.0f)) {
        forget();
        if (gauge_lost)
            gauge = zero;
        gauge_lost = false;
        return;
    }
    if (last_pedal - pedal <= Real(0.200000003f) && !(shifted && last_gear != 0) && !gauge_lost) {
        forget();
        return;
    }
    const Real low = Real(0.699999988f) * e.limit;
    if (revs <= low || gear <= 0) {
        forget();
        gauge = zero;
        return;
    }
    gauge_paid = true;
    gauge_gain = step * ((revs - low) / e.limit) / Real(static_cast<float>(gear));
    gauge_lost = false;
    gauge = zero;
}

void Car::end()
{
    flag_97c = flag_97d = false;
    last_pedal = pedal;
}

void Car::step(Real seconds)
{
    begin(seconds);
    read_body();
    probe_ground();
    suspend();
    clearance = 1000.0f;
    for (const Wheel& w : wheel)
        if (!(clearance <= w.travel))
            clearance = w.travel;
    control_traction();
    run_gearbox(spec.engine.gears != 1 && !automatic);
    direction = gear == -1 ? -1.0f : 1.0f;
    steer_wheels();
    point_wheels();
    lean_on_drive();
    take_loads();
    grip_tyres();
    share_torque();
    run_engine();
    run_boost();
    hold_still();
    for (Wheel& w : wheel)
        w.mean_force = w.mean_side = 0.0f;
    set_slip_limits();
    for (std::uint32_t n = 0; n < small_steps; ++n) {
        control_brakes();
        press_brakes();
        slide_tyres();
        gather_tyre_forces();
        resist_rolling();
        turn_drive_line();
    }
    push_air();
    move_body();
    read_body();
    probe_ground();
    point_wheels();
    heat_brakes();
    fill_gauge();
    wear_tyres();
    turn_wheels();
    set_upright();
    end();
}

} // namespace txrd2r::physics
