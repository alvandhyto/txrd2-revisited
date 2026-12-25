// Engine, boost, gearbox and clutch (docs/specs/physics.md §5.3).
#include "physics/car.hpp"

#include <utility>

namespace txrd2r::physics {

namespace {

constexpr Real kTurnsToRadians = 0.104719758f; // of turns a minute

} // namespace

void Car::control_traction()
{
    traction_active = false;
    if (!traction_control)
        return;
    const Real asked = in.throttle, zero = 0.0f, one = 1.0f;
    const std::size_t from = spec.front_share < Real(0.5f) ? 2 : 0; // the axle with more of the torque
    const Real slip = (wheel[from].slip + wheel[from + 1].slip) / Real(2.0f);
    const Real turning = ee::abs(wheel[from].spin + wheel[from + 1].spin) / Real(2.0f);
    if (slip <= traction_slip || turning <= Real(30.0f)) {
        if (--traction_count < 0)
            traction_count = 0;
    } else {
        if (++traction_count > 29)
            traction_count = 29;
    }
    Real left = one - Real(0.0333333351f) * Real(static_cast<float>(traction_count));
    if (left < zero)
        left = zero;
    else if (one < left)
        left = one;
    in.throttle = in.throttle * left;
    if (!(asked == in.throttle))
        traction_active = true;
}

void Car::take_ratio(Real gear_ratio, Real gear_efficiency)
{
    ratio = ee::abs(gear_ratio * spec.engine.final_ratio);
    clutch_drag = 0.0f;
    clutch_sum = clutch_base;
    clutch_hold = clutch_base + clutch_extra;
    efficiency = gear_efficiency * spec.engine.final_efficiency;
}

// A car without steps keeps its engine where the pedal wants it.
void Car::slide_ratio()
{
    const EngineSpec& e = spec.engine;
    const Real zero = 0.0f, one = 1.0f;
    const Real low = e.ratio[1], top = e.stepless_top;
    if (gear <= 0) {
        stepless = low;
    } else {
        Real by_pedal = low;
        if (!(in.throttle == zero) || !(rpm < Real(2500.0f)))
            by_pedal = low + (one - in.throttle) * (top - low);
        Real wanted = by_pedal < top ? top : low < by_pedal ? low : by_pedal;
        if (one < shaft) {
            const Real by_limit = Real(0.860000014f) * (kTurnsToRadians * e.limit_rpm) / (shaft * e.final_ratio);
            if (by_limit <= by_pedal && !(by_limit < top))
                wanted = by_pedal < by_limit ? by_pedal : by_limit;
        }
        const Real idle = kTurnsToRadians * (e.idle * e.unit);
        if (!(Real(2.0f) * idle / ee::abs(shaft * e.final_ratio) <= wanted))
            wanted = one;
        const Real by = 1.00347173f;
        Real least = stepless / by, most = by * stepless;
        if (stepless <= zero)
            std::swap(least, most);
        stepless = wanted < least ? least : most < wanted ? most : wanted;
    }
    take_ratio(stepless, e.gear_efficiency[1]);
}

void Car::run_gearbox(bool manual)
{
    shifted = shifted_too = false;
    if (spec.engine.gears == 1)
        slide_ratio();
    change_gear(manual);
    in.shift_up = in.shift_down = in.clutch_held = false;
}

void Car::change_gear(bool manual)
{
    EngineSpec& e = spec.engine;
    const Real zero = 0.0f, one = 1.0f;
    const auto at = [](const auto& list, int i) { return list[static_cast<std::size_t>(i)]; };
    if (held) {
        gear = 0;
        clutch = zero;
        return;
    }
    if (!(in.reverse == zero) && gear == -1 && clutch == one)
        return;
    if (!(in.brake == zero) && !(in.throttle == zero) && gear == 0) {
        clutch = zero;
        return;
    }
    if (!(shift_time <= zero)) { // a shift is under way
        shift_time = shift_time - dt;
        if (rpm < Real(2000.0f) && in.throttle == zero && in.reverse == zero && last_gear == 0) {
            shift_time = zero;
            clutch = one;
            started = started_high = false;
            gear = 0;
            return;
        }
        if (shift_time <= zero) {
            shift_time = zero;
            clutch = one;
            started = started_high = false;
        } else if (last_gear == 0) {
            clutch = one - shift_time * per_shift[0];
            return;
        } else if (gear < last_gear) {
            if (!(engine_speed <= kTurnsToRadians * (Real(0.800000012f) * e.limit_rpm))) {
                clutch = one;
                shift_time = zero;
            }
            return;
        } else if (last_gear < gear) {
            if (engine_speed < shaft * ee::abs(at(e.ratio, gear) * e.final_ratio)) {
                clutch = one;
                shift_time = zero;
            }
            return;
        }
    }

    // How fast the driven wheels turn, and how much those that turn slip.
    const std::size_t from = drive == Drive::kRear ? 2 : 0, to = drive == Drive::kFront ? 2 : 4;
    Real turning = wheel[from].spin, slip = zero;
    int slipping = 0;
    for (std::size_t i = from + 1; i < to; ++i)
        turning = turning + wheel[i].spin;
    turning = turning / Real(static_cast<float>(to - from));
    for (std::size_t i = from; i < to; ++i)
        if (!(wheel[i].slip == Real(-1.0f))) {
            slip = slip + wheel[i].slip;
            ++slipping;
        }
    slip = slipping ? slip / Real(static_cast<float>(slipping)) : one;

    bool go_up = false, go_down = false;
    if (gear > 0 && !in.clutch_held && !manual && clutch == one) {
        go_up = !(turning <= at(shift_spin, gear)) && slip < Real(0.100000001f);
        go_down = turning < Real(0.800000012f) * at(shift_spin, gear - 1);
    }
    const auto let_in = [&] {
        clutch = clutch + Real(0.0500000007f);
        if (!(clutch < one))
            clutch = one;
    };
    if (!(in.brake == zero) && gear >= 2 && revs <= Real(2.0f) * e.idle && (manual || in.clutch_held))
        clutch = zero; // braking to a stop in a high gear
    else
        let_in();

    const auto put_in = [&](int g) {
        last_gear = gear;
        gear = g;
        gear_time = zero;
    };
    bool changed = false;
    if (go_up || (in.shift_up && gear > 0)) {
        if (gear < e.gears) {
            put_in(gear + 1);
            shift_wait = 0.200000003f;
            changed = true;
        }
    } else if (go_down || (in.shift_down && gear >= 2)) {
        put_in(gear - 1);
        shift_wait = 0.200000003f;
        changed = true;
    } else if (!(in.brake == zero) && !(in.throttle == zero) && gear == 0) {
        gear_time = clutch = zero;
    } else if (gear == 0 && !(in.throttle == zero)) {
        put_in(1);
        started = revs <= Real(0.5f) * e.limit;
        started_high = !started;
        changed = true;
    } else if ((local_velocity.x < one || gear == 0) && !(in.reverse == zero)) {
        if (gear != -1) {
            put_in(-1);
            changed = true;
        }
    } else if (clutch == one && gear != 0 && revs < Real(1.5f) * e.idle
               && (in.throttle == zero || (gear == -1 && in.reverse == zero))) {
        put_in(0);
        changed = true;
    } else if (local_velocity.x < Real(-1.0f) && gear == 1) {
        put_in(0);
        changed = true;
    }

    if (!changed) {
        if (drive == Drive::kFront || gear <= 0)
            return;
        if (!(in.side_brake <= zero))
            clutch = zero;
        else
            let_in();
        return;
    }
    if (started || started_high) {
        shift_time = started && last_gear == 0 ? Real(0.300000012f) : e.shift_time[0];
        per_shift[0] = one / shift_time;
    } else {
        clutch = zero;
        shift_time = gear == 0 ? zero : at(e.shift_time, last_gear);
        if (gear != 0)
            per_shift[static_cast<std::size_t>(last_gear)] = one / shift_time;
    }
    const int g = gear == -1 ? 0 : gear == 0 ? 1 : gear;
    take_ratio(at(e.ratio, g), at(e.gear_efficiency, g));
    shifted = shifted_too = true;
}

Real Car::torque_at(Real now) const
{
    const EngineSpec& e = spec.engine;
    const Real one = 1.0f, zero = 0.0f;
    if (!(now < one))
        return zero;
    if (now <= e.idle)
        now = e.idle;
    const Real place = now * Real(32.0f);
    const int i = static_cast<int>(static_cast<std::uint32_t>(place.v)) - 1;
    Real torque;
    if (i == 32) {
        torque = e.curve[32];
    } else {
        Real past = place - one;
        if (past < zero)
            past = zero;
        const Real part = past - Real(static_cast<float>(i));
        const auto k = static_cast<std::size_t>(i);
        torque = part * e.curve[k + 1] + (one - part) * e.curve[k];
    }
    return torque * (e.torque * boost_torque);
}

void Car::run_engine()
{
    const EngineSpec& e = spec.engine;
    const Real zero = 0.0f, one = 1.0f;
    Real given = gear == -1 ? in.reverse : in.throttle;
    if (cut_time <= zero) {
        if (revs < e.limit) {
            cut_time = zero;
            cutting = false;
        } else {
            cut_time = 0.0500000007f;
            cutting = true;
        }
    } else {
        cut_time = cut_time - dt;
        if (cut_time < zero)
            cutting = false;
        given = zero;
    }
    // While the gear changes the game works the pedal itself: up without throttle, down with it.
    if (!(one == clutch) && in.side_brake == zero && last_gear != 0 && gear != 0) {
        if (gear < last_gear)
            given = one;
        else if (last_gear < gear)
            given = zero;
    }
    pedal = given;
    const Real full = e.torque_scale * torque_at(revs);
    const Real braking = full * (e.braking * (one - given)) * (revs - e.idle) / (e.limit - e.idle);
    engine_torque = torque_factor * (full * given) - braking;
    drive_torque = engine_torque;
    if (gear == -1 && !(zero == clutch))
        drive_torque = drive_torque * Real(-1.0f);
}

void Car::run_boost()
{
    const EngineSpec& e = spec.engine;
    if (!e.boosted)
        return;
    const Real zero = 0.0f, one = 1.0f, least = 0.600000024f;
    Real asked = in.throttle, given = asked;
    if (gear == -1) {
        asked = in.reverse;
        given = clutch * asked;
    } else if (gear != 0) {
        if (gear != 1 && !(zero == shift_time))
            asked = zero;
        if ((last_gear != 0 && clutch < one) || cutting)
            given = zero;
    }
    const Real wind = e.boost_gain * (revs / e.idle);
    const Real made = wind * given;
    const auto between = [&](Real low) { return made < low ? low : e.boost_top < made ? e.boost_top : made; };
    if (asked == zero) {
        boost = between(least);
    } else {
        boost = between(one);
        if (asked == one) { // the pedal right down
            const Real floor = one + Real(0.699999988f) * (e.boost_top - one), full = one + wind;
            boost = full < floor ? floor : e.boost_top < full ? e.boost_top : full;
        }
        const Real high = revs / e.limit;
        if (!(high <= Real(0.800000012f)))
            boost = boost - boost * (Real(0.5f) * (high - Real(0.800000012f)));
    }
    boost_torque = one - e.boost_share * ((e.boost_top - boost) / (e.boost_top - least));
    boost_full = false;
    if (e.full_boost) {
        boost_torque = one;
        const Real most = Real(0.899999976f) * e.boost_top;
        if (!(most <= boost)) {
            boost = most;
            boost_full = true;
        }
        return;
    }
    blown_off = !(Real(1.60000002f) * ((wind - one) * (one - asked)) <= e.boost_top * e.blow_off);
    if (gear < last_gear && in.throttle == zero)
        blown_off = false;
}

} // namespace txrd2r::physics
