// Brakes, and the torque's way from the engine to the wheels (docs/specs/physics.md §5.4).
#include "physics/car.hpp"

namespace txrd2r::physics {

void Car::share_torque()
{
    const Real zero = 0.0f, one = 1.0f, half = 0.5f;
    Real front = spec.front_share;
    if (drive == Drive::kFront || drive == Drive::kRear)
        return;
    const Real front_spin = wheel[0].spin + wheel[1].spin, rear_spin = wheel[2].spin + wheel[3].spin;
    if (drive == Drive::kCentreClutch) {
        Real rear = one - front;
        if (gear > 0) {
            // More to the front the more the rear outruns it, by a curve over how hard the car corners.
            const Real apart = half * ee::abs(rear_spin - front_spin);
            Real corner = spec.shift_share * (ee::abs(side_pull) / total_mass);
            if (!(corner <= one))
                corner = one;
            const Real place = corner * Real(15.0f);
            const int i = static_cast<int>(place.v);
            Real part = spec.shift_curve[15];
            if (i != 15) {
                const auto k = static_cast<std::size_t>(i);
                const Real past = place - Real(static_cast<float>(i));
                part = past * spec.shift_curve[k + 1] + (one - past) * spec.shift_curve[k];
            }
            const Real moved = part * spec.shift_scale * apart;
            front = front + moved;
            rear = rear - moved;
            if (!(front <= half))
                front = half;
            if (rear < half)
                rear = half;
        }
        axle[0].share = front;
        axle[1].share = rear;
        return;
    }
    if (drive != Drive::kFixed && gear > 0) {
        const Real a = half * ee::abs(front_spin), b = half * ee::abs(rear_spin);
        const Real both = ee::abs(a) + ee::abs(b);
        front = both <= zero ? half : ee::abs(b) / both;
        if (half < front)
            front = half;
    }
    axle[0].share = front;
    axle[1].share = one - front;
}

void Car::set_slip_limits()
{
    for (Wheel& w : wheel)
        w.releases = 0;
    axle[0].slip_limit = spec.brake_slip[0];
    axle[1].slip_limit = spec.brake_slip[1];
}

void Car::control_brakes()
{
    anti_lock_active = false;
    for (Wheel& w : wheel)
        w.brake = in.brake;
    const Real zero = 0.0f;
    if (!anti_lock || Real(3.5999999f) * speed < Real(10.0f) || in.brake <= zero)
        return;
    for (std::size_t i = 0; i < 4; ++i) {
        Wheel& w = wheel[i];
        if (!w.grounded)
            continue;
        const Real most = Real(1.0f) - axle[i / 2].slip_limit;
        if (w.slip < zero && !(root(w.slip_side * w.slip_side + w.slip * w.slip) <= most)) {
            w.brake = zero;
            ++w.releases;
        } else {
            w.brake = in.brake;
        }
    }
}

void Car::press_brakes()
{
    const Real zero = 0.0f, one = 1.0f;
    for (Wheel& w : wheel)
        w.brake_work = w.brake_part = w.brake_torque = zero;
    if (zero == in.brake + in.side_brake)
        return;
    const Real front = spec.axle[0].load * spec.brake_torque[0];
    const Real rear = spec.axle[1].load * spec.brake_torque[1];
    const Real by_hand = in.side_brake * (spec.axle[1].load * spec.side_brake_torque);
    for (std::size_t i = 0; i < 4; ++i) {
        Wheel& w = wheel[i];
        const Real left = one - Real(0.800000012f) * brake_fade_now / Real(100.0f);
        if (i < 2) {
            w.brake_part = one;
            w.brake_torque = w.brake * (front * left);
        } else {
            const Real pedal_part = w.brake * (rear * left);
            w.brake_torque = pedal_part + by_hand;
            w.brake_part = pedal_part / w.brake_torque;
        }
    }
}

// What the brakes and the road do against the wheels of a driven axle.
namespace {

Real against(Wheel& w, Real radius)
{
    const Real zero = 0.0f;
    const Real way = zero == w.spin ? 0.0f : zero < w.spin ? -1.0f : 1.0f;
    w.torque = radius * (ee::abs(w.brake_torque) * way - w.force);
    return w.torque;
}

} // namespace

void Car::turn_drive_line()
{
    const EngineSpec& e = spec.engine;
    const Real zero = 0.0f, one = 1.0f, two = 2.0f, half = 0.5f;
    last_shaft_ref = shaft_ref;
    Real gearing = ratio, bite = zero; // how much of the clutch holds
    if (gear != 0 && !(zero == clutch)) {
        if (gear == -1)
            gearing = -gearing;
        bite = clutch * clutch;
    }
    const Real loose = one - bite;
    const Real turning_mass = e.inertia + e.flywheel;
    const Real twice = two * shaft;
    const auto wheels_against = [&](std::size_t a) {
        const Real r = spec.axle[a].radius;
        const Real left = against(wheel[2 * a], r);
        return zero + left + against(wheel[2 * a + 1], r);
    };
    Real engine_rate; // rad/s²
    if (drive == Drive::kFront || drive == Drive::kRear) {
        const std::size_t d = drive == Drive::kFront ? 0 : 1;
        const Real road = wheels_against(d);
        turn_free_axle(static_cast<int>(1 - d));
        const Real half_axle = half * axle[d].inertia;
        shaft = zero;
        const Real gap = (gearing * twice / two - engine_speed) / small_dt;
        const Real both = two * half_axle;
        const Real pull = (road + gearing * (engine_torque - turning_mass * gap))
            / (both + turning_mass * (gearing * gearing));
        engine_rate = gap + gearing * pull;
        turn_driven_axle(static_cast<int>(d), bite * pull + loose * (road / both));
    } else {
        const Real front = wheels_against(0), rear = wheels_against(1);
        const Real f = half * axle[0].inertia, r = half * axle[1].inertia, sf = axle[0].share, sr = axle[1].share;
        shaft = zero;
        const Real sum = (front + engine_torque * (gearing * sf)) / f + (rear + engine_torque * (gearing * sr)) / r;
        const Real ahead = (gearing * small_dt * sum + gearing * (twice * two)) - Real(4.0f) * engine_speed;
        engine_rate = ahead
            / (small_dt * (Real(4.0f) + turning_mass * (gearing * gearing * (sf / f + sr / r))));
        const Real sent = gearing * (engine_torque - turning_mass * engine_rate);
        turn_driven_axle(0, bite * ((front + sf * sent) / f) + loose * (front / f));
        turn_driven_axle(1, bite * ((rear + sr * sent) / r) + loose * (rear / r));
    }
    const Real rate = bite * engine_rate + loose * (engine_torque / turning_mass);
    Real now = engine_speed + rate * small_dt;
    engine_momentum = turning_mass * now;
    const Real per_turn = 0.104719758f;
    const Real slowest = per_turn * (e.idle * e.unit), fastest = per_turn * e.unit;
    now = now < slowest ? slowest : fastest < now ? fastest : now;
    revs = Real(9.54929638f) * now / e.unit;
    revs = revs < e.idle ? e.idle : e.limit < revs ? e.limit : revs;
    rpm = revs * e.unit;
    engine_speed = per_turn * (revs * e.unit);
    rpm_mean = (rpm_mean + Real(4.0f) * rpm) * Real(0.200000003f);
}

void Car::turn_free_axle(int a)
{
    const Real radius = spec.axle[static_cast<std::size_t>(a)].radius, zero = 0.0f;
    const Real inertia = Real(0.5f) * axle[static_cast<std::size_t>(a)].inertia;
    for (int i = 2 * a; i < 2 * a + 2; ++i) {
        Wheel& w = wheel[static_cast<std::size_t>(i)];
        w.spin = w.spin + -w.force * radius / inertia * small_dt;
        const Real before = w.spin;
        const Real brake = ee::abs(w.brake_torque), by = small_dt * (brake * radius / inertia);
        if (zero < w.spin)
            w.spin = w.spin <= by ? zero : w.spin - by;
        else
            w.spin = w.spin < -by ? w.spin + by : zero;
        w.inner_momentum = inertia * w.spin;
        if (!(brake <= zero))
            w.brake_work = ee::abs((w.spin - before) * inertia / small_dt / radius * w.brake_part);
    }
}

// Shares a pull between the two wheels through the differential, which holds them together up to a point.
void Car::turn_driven_axle(int a, Real pull)
{
    const auto ai = static_cast<std::size_t>(a);
    const AxleSpec& s = spec.axle[ai];
    const std::array<Wheel*, 2> w{&wheel[2 * ai], &wheel[2 * ai + 1]};
    const Real zero = 0.0f, half = 0.5f, inertia = half * axle[ai].inertia;
    if (ee::abs(pull) <= Real(0.00999999978f)) {
        for (Wheel* v : w) {
            if (zero == v->brake_torque)
                continue;
            v->spin = v->inner_momentum = zero;
            shaft = shaft == zero ? zero : shaft * Real(0.25f);
        }
        return;
    }
    const Real sent = pull * inertia;
    const Real holds = s.lock_always + (in.throttle <= zero ? s.lock_coast : s.lock_drive) * ee::abs(sent);
    const Real left = ee::abs(w[0]->shown_force), right = ee::abs(w[1]->shown_force);
    std::array<Real, 2> rate;
    if (zero == left && zero == right) {
        rate[0] = rate[1] = pull / Real(2.0f);
    } else {
        rate[0] = (w[0]->torque * left + right * sent - w[1]->torque * right) / inertia / (left + right);
        rate[1] = pull - rate[0];
    }
    std::array<Real, 2> through{rate[0] * inertia - w[0]->torque, rate[1] * inertia - w[1]->torque};
    const Real l = ee::abs(through[0]), r = ee::abs(through[1]);
    const bool more_left = !(l <= r);
    if ((more_left ? l - r : r - l) < holds) { // held together
        axle[ai].locked = true;
        rate[1] = (w[0]->spin + pull * small_dt - w[1]->spin) / (Real(2.0f) * small_dt);
        rate[0] = pull - rate[1];
    } else {
        const Real move = half * holds;
        const bool from_left = more_left ? !(through[0] <= zero) : through[0] <= zero;
        through[0] = from_left ? through[0] - move : through[0] + move;
        through[1] = from_left ? through[1] + move : through[1] - move;
        rate[0] = (through[0] + w[0]->torque) / inertia;
        rate[1] = (through[1] + w[1]->torque) / inertia;
    }
    // A brake can stop a wheel but not turn it back; what it did not take goes to the other wheel.
    std::array<bool, 2> stopped{};
    for (int round = 0; round < 2; ++round)
        for (std::size_t i = 0; i < 2; ++i) {
            if (stopped[i])
                continue;
            const Real spin_now = w[i]->spin, brake = s.radius * ee::abs(w[i]->brake_torque);
            Real next = spin_now + small_dt * rate[i];
            if (spin_now * next < zero || (zero == spin_now && !(brake / inertia <= ee::abs(rate[i])))) {
                stopped[i] = true;
                next = zero;
            }
            if (!stopped[i])
                continue;
            const Real rest = rate[i] - (next - spin_now) / small_dt;
            Real& other = rate[1 - i];
            const Real given = other * rest <= zero ? other + rest : other - rest;
            other = given * other <= zero ? zero : given;
        }
    for (std::size_t i = 0; i < 2; ++i) {
        const Real before = w[i]->spin, brake = s.radius * ee::abs(w[i]->brake_torque);
        w[i]->spin = stopped[i] ? zero : before + small_dt * rate[i];
        w[i]->inner_momentum = inertia * w[i]->spin;
        const Real taken = (w[i]->spin - before) * inertia / small_dt - (ee::abs(inertia * rate[i]) - brake);
        if (!(brake <= zero) && !(zero == before))
            w[i]->brake_work = ee::abs(taken / s.radius * w[i]->brake_part);
    }
    const Real mean = w[0]->spin + w[1]->spin;
    shaft = shaft == zero ? half * mean : half * (shaft + half * mean);
}

void Car::heat_brakes()
{
    const Real zero = 0.0f, cool = 20.0f;
    const Real cooling = Real(150.0f) * dt; // the original adds speed² times a number that is left at zero
    Real heat = zero;
    for (std::size_t i = 0; i < 4; ++i) {
        Wheel& w = wheel[i];
        if (!(in.brake <= zero) && !(spec.brake_torque[i / 2] <= zero))
            heat = Real(0.00999999978f) * (dt * (w.spin * (w.brake_work * spec.axle[0].radius)));
        w.brake_heat = w.brake_heat + heat;
        w.brake_heat = w.brake_heat - cooling * (w.brake_heat - cool) / (spec.brake_heat_top - cool);
        if (w.brake_heat < cool)
            w.brake_heat = cool;
        else if (spec.brake_heat_top < w.brake_heat)
            w.brake_heat = spec.brake_heat_top;
        if (in.brake <= zero || heat <= cooling || w.brake_heat <= spec.brake_heat_fade)
            continue;
        Real fade = brake_fade
            + Real(0.200000003f) * (w.brake_heat - spec.brake_heat_fade) / spec.brake_heat_top;
        if (fade < zero)
            fade = zero;
        else if (Real(100.0f) < fade)
            fade = 100.0f;
        brake_fade = fade;
    }
    Real fade = brake_fade - Real(0.5f) * dt;
    if (fade < zero)
        fade = zero;
    else if (Real(100.0f) < fade)
        fade = 100.0f;
    brake_fade = brake_fade_now = fade;
}

} // namespace txrd2r::physics
