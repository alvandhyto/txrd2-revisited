#include "game/car_setup.hpp"

#include "base/ee_math.hpp"
#include "game/parts.hpp"

#include <algorithm>
#include <cstddef>

namespace txrd2r {
namespace {

using ee::Real;
using physics::PhysicsSpec, physics::Vec3;

constexpr Real kZero = 0.0f, kHalf = 0.5f, kOne = 1.0f, kTwo = 2.0f, kG = 9.8f;

int signed_byte(const std::vector<u8>& r, std::size_t at) { return static_cast<signed char>(r[at]); }
int signed_word(const std::vector<u8>& r, std::size_t at) { return static_cast<i16>(r[at] | r[at + 1] << 8); }
Real real(int n) { return static_cast<float>(n); }

using Levels = std::array<float, 6>; // by a part's level, 0 (none) to 5
Real at(const Levels& t, int level) { return t[static_cast<std::size_t>(std::clamp(level, 0, 5))]; }

// parts.md §6: kilograms (or shares of a weight) and torque factors by level
constexpr std::array<float, 11> kEngineWeight{0, 4, 6, 8, 10, 10, 12, 12, 10, 10, 10}; // by engine level
constexpr std::array<float, 8> kEngineSize{0.8f, 1.0f, 1.4f, 1.15f, 1.55f, 1.55f, 1.8f, 1.0f}; // by cylinder layout
constexpr Levels kMufflerTorque{1, 1.01f, 1.02f, 1.03f, 1.04f, 1.05f}, kMufflerWeight{0, -0.02f, -0.04f, -0.08f, -0.15f, -0.2f};
constexpr Levels kTurboKitTorque{1, 1.007f, 1.015f, 1.022f, 1.03f, 1.037f}, kTurboKitWeight{0, 0.05f, 0.07f, 0.08f, 0.09f, 0.1f};
constexpr Levels kInterCoolerTorque{1, 1.006f, 1.012f, 1.018f, 1.024f, 1.03f}, kInterCoolerWeight{0, 0.01f, 0.02f, 0.03f, 0.04f, 0.05f};
constexpr Levels kTurbineTorque{1, 1.01f, 1.02f, 1.03f, 1.04f, 1.05f}, kTurbineWeight = kInterCoolerWeight;
constexpr Levels kAirCleanerTorque{1, 1.005f, 1.007f, 1.01f, 1.012f, 1.015f};
constexpr Levels kCoolingTorque{1, 1.003f, 1.006f, 1.009f, 1.012f, 1.015f}, kCoolingWeight = kMufflerWeight;
constexpr Levels kTransmissionWeight{0, 5, 10, 15, 12, 10}, kClutchWeight{0, 0, 1, 2, 3, 4}, kSuspensionWeight{0, 6, 8, 9, 10, 12};
constexpr Levels kBrakeWeight{0, -0.5f, -1, -1.5f, -2, -2.5f};
constexpr Levels kReinforceShare{0, 0.01f, 0.03f, 0.05f, 0.07f, 0.09f}, kWeightDownShare{0, 0.04f, 0.08f, 0.12f, 0.16f, 0.2f};
constexpr std::array<float, 3> kSetTorque{1.0f, 1.03f, 1.05f}; // by parts_set_status

// physics.md §6.1: what they do to the rest of the car
constexpr std::array<float, 11> kBoltOnBoost{1.5f, 1.65f, 1.8f, 1.95f, 2.1f, 2.25f, 2.4f, 2.55f, 2.7f, 2.85f, 3.0f};
constexpr Levels kFinalEfficiency{0, 0, 0.005f, 0.01f, 0.015f, 0.019f}, kGearEfficiency{0, 0.005f, 0.01f, 0.015f, 0.02f, 0.025f};
constexpr Levels kClutchTorque{0, 0.01f, 0.02f, 0.03f, 0.04f, 0.05f}, kReinforceTorque = kClutchTorque;
constexpr Levels kBrakeTorque{1, 1.08f, 1.18f, 1.28f, 1.38f, 1.5f}, kBrakeFade{0, 30, 75, 120, 180, 240};
constexpr Levels kStiffness{0, 0.04f, 0.08f, 0.12f, 0.16f, 0.2f};

constexpr int kSteps = 32; // of a torque curve
constexpr Real kStepRpm = 400.0f;

// The engine's level: the mean of its three parts' levels, by the table at 0x3E03E0.
int engine_level(const std::vector<u8>& r)
{
    const Real mean = real(r[0x0B] + r[0x0D] + r[0x0F]) / Real(3.0f);
    const int tenths = static_cast<int>((Real(10.0f) * mean).v);
    static constexpr std::array<u8, 51> kLevel{0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4,
                                               5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 8, 8, 8, 8, 8, 9, 9, 9, 9, 10};
    return kLevel[static_cast<std::size_t>(std::clamp(tenths, 0, 50))];
}

int set_status(const std::vector<u8>& r, std::size_t first, bool turbo)
{
    std::array<int, 6> b{};
    for (std::size_t k = 0; k < 6; ++k) b[k] = r[first + k];
    return parts_set_status(r[0x0A], b, turbo);
}

// A maker's character raises one side of the curve (parts.md §6): each value up to `limit` of its neighbour nearer the
// peak grows by `factor`, but not past that.
void raise(Real& value, Real neighbour, Real limit, Real factor)
{
    const Real most = limit * neighbour;
    if (!(value < most)) return;
    const Real grown = value * factor;
    value = grown < most ? grown : most;
}

Real power_at(Real rpm, Real torque) { return Real(3.14159274f) * (kTwo * (rpm * torque)) / kG / Real(4500.0f); }

} // namespace

FittedCar fit_parts(const CarSpec& car, const std::vector<u8>& r)
{
    const CarHandling& h = car.handling;
    const int level = engine_level(r);
    FittedCar f;
    f.car = &car;
    f.engine = &car.engines[static_cast<std::size_t>(level)];
    f.wheel_weight = {car.front.weight, car.rear.weight};
    f.yaw_inertia = h.inertia[1];
    f.track = {car.track_front, car.track_rear};
    for (std::size_t i = 0; i < 2; ++i) {
        f.lift[i] = h.lift[i];
        f.spring[i] = h.spring[i];
        f.anti_roll[i] = h.anti_roll[i];
        f.brake_torque[i] = h.brake_torque[i];
    }
    f.brake_heat_fade = h.brake_heat_fade;
    f.stiffness = h.stiffness;
    f.drag = car.drag;
    f.torque = f.engine->torque;
    for (std::size_t i = 0; i < f.curve.size(); ++i) f.curve[i] = f.engine->curve[i];
    f.idle_rpm = h.idle_rpm;
    f.torque_scale = f.engine->torque_scale;
    f.flywheel = f.engine->flywheel;
    f.final_efficiency = h.final_efficiency;
    for (std::size_t g = 0; g < f.shift_time.size(); ++g) {
        f.gear_efficiency[g] = h.gear_efficiency[g];
        f.shift_time[g] = h.shift_time[g];
    }
    f.boosted = f.engine->boosted;
    f.boost_top = f.engine->boost_top;

    const Real body = car.body_weight;
    const bool turbo = car.aspiration != 0, bolt_on = !turbo && r[0x11] != 0;
    f.torque = f.torque * kSetTorque[static_cast<std::size_t>(set_status(r, 0x0B, false))];
    // the weight the parts add over the front and the rear axle, kept apart as the game does
    Real front, rear;

    // Engine
    if (level > 0) {
        const Real size = car.cylinder_layout < kEngineSize.size() ? kEngineSize[car.cylinder_layout] : 2.0f;
        const Real w = size * kEngineWeight[static_cast<std::size_t>(level)];
        front = front + (turbo ? kHalf * w : w);
        f.idle_rpm = f.idle_rpm + (level >= 6 ? Real(150.0f) : level >= 3 ? Real(100.0f) : kZero);
    }
    // The muffler: kind L makes the curve fuller under its peak, kind H over it.
    Real below = kOne, above = kOne;
    if (const int l = r[0x1B]; l > 0) {
        f.torque = f.torque * at(kMufflerTorque, l);
        front = front + Real(15.0f) * at(kMufflerWeight, l);
    }
    if (Real& side = r[0x1A] == 1 ? above : below; r[0x1B] > 0) side = side + Real(0.05f) * real(r[0x1B]);

    // Turbo
    if (bolt_on) {
        f.torque = f.torque * (car.strong_bolt_on ? Real(1.3f) : Real(1.25f));
        front = front + Real(0.03f) * body;
        f.boosted = true;
        f.boost_top = kBoltOnBoost[static_cast<std::size_t>(level)];
    }
    if (turbo || bolt_on) {
        const int kit = r[0x12]; // the other three count no higher than the kit's level
        const auto part = [&](int l, const Levels& gain, Real unit, const Levels& weight) {
            if (l <= 0) return;
            f.torque = f.torque * at(gain, l);
            front = front + unit * at(weight, l);
        };
        part(kit, kTurboKitTorque, 5.0f, kTurboKitWeight);
        part(std::min<int>(r[0x13], kit), kInterCoolerTorque, 5.0f, kInterCoolerWeight);
        part(std::min<int>(r[0x15], kit), kTurbineTorque, 15.0f, kTurbineWeight);
        part(std::min<int>(r[0x17], kit), kAirCleanerTorque, 0.0f, kTurbineWeight);
        f.torque = f.torque * kSetTorque[static_cast<std::size_t>(set_status(r, 0x13, true))];
    }

    // Cooling module, transmission, clutch, suspension, brakes
    if (const int l = r[0x1E]; l > 0) {
        f.torque = f.torque * at(kCoolingTorque, l);
        front = front + Real(15.0f) * at(kCoolingWeight, l);
    }
    const Real gears = real(car.gears) / Real(5.0f);
    if (const int l = r[0x20]; l > 0) {
        const Real quicker = Real(0.120000005f) * real(l), least = 0.2f;
        for (std::size_t g = 1; g < f.shift_time.size(); ++g) {
            f.shift_time[g] = f.shift_time[g] - quicker;
            if (f.shift_time[g] < least) f.shift_time[g] = least;
        }
        f.final_efficiency = f.final_efficiency + at(kFinalEfficiency, l);
        front = front + gears * at(kTransmissionWeight, l);
    }
    if (const int l = r[0x21]; l > 0) {
        for (Real& e : f.gear_efficiency) e = e + at(kGearEfficiency, l);
        f.torque_scale = f.torque_scale + at(kClutchTorque, l);
        f.flywheel = f.flywheel - (kHalf * f.flywheel) * (real(l) / Real(5.0f));
        front = front + gears * at(kClutchWeight, l);
    }
    if (const int l = r[0x24]; l > 0) {
        const Real harder = kOne + Real(0.1f) * real(l), half = kHalf * at(kSuspensionWeight, l);
        for (std::size_t i = 0; i < 2; ++i) {
            f.spring[i] = f.spring[i] * harder;
            f.anti_roll[i] = f.anti_roll[i] * harder;
        }
        front = front - half;
        rear = rear - half;
    }
    if (const int l = r[0x25]; l > 0) {
        const Real each = kHalf * at(kBrakeWeight, l);
        for (std::size_t i = 0; i < 2; ++i) {
            f.brake_torque[i] = f.brake_torque[i] * at(kBrakeTorque, l);
            f.wheel_weight[i] = f.wheel_weight[i] + each;
        }
        const Real fade = f.brake_heat_fade + at(kBrakeFade, l), top = h.brake_heat_top;
        f.brake_heat_fade = fade < kZero ? kZero : top < fade ? top : fade;
    }

    // Shop wheels: 3 kg lighter each, and 1 kg heavier an inch up
    for (std::size_t i = 0; i < 2; ++i)
        if (r[0x2B + 4 * i] != 0) f.wheel_weight[i] = (f.wheel_weight[i] - Real(3.0f)) + real(signed_byte(r, 0x2C + 4 * i));

    // Body: shares of the car's weight, split by where its centre of gravity is
    const Real wheelbase = car.wheelbase;
    const Real rear_share = (kHalf * wheelbase + Real(car.gravity_centre)) / wheelbase, front_share = kOne - rear_share;
    if (const int l = r[0x27]; l > 0) {
        f.stiffness = f.stiffness + at(kStiffness, l);
        f.torque_scale = f.torque_scale + at(kReinforceTorque, l);
        const Real w = body * at(kReinforceShare, l);
        front = front + front_share * w;
        rear = rear + rear_share * w;
    }
    if (const int l = r[0x28]; l > 0) {
        f.stiffness = f.stiffness - at(kStiffness, l);
        const Real w = body * at(kWeightDownShare, l);
        front = front - rear_share * w;
        rear = rear - front_share * w;
    }

    // Dress up
    const Real less_drag = 0.975f;
    if (const int type = r[0x39]; type > 0) {
        static constexpr std::array<float, 5> kWing{0, 2, 4, 3, 3};
        const Real w = type < 5 ? kWing[static_cast<std::size_t>(type)] : 0.0f;
        rear = rear + ((car.has_stock_wing ? Real(-3.0f) : kZero) + w);
        f.drag = f.drag * less_drag;
        f.lift[1] = f.lift[1] + Real(162.38266f);
    }
    if (const int l = r[0x32]; l > 0) {
        front = front + (l == 1 ? Real(-11.0f) : l == 2 ? Real(-9.0f) : kZero);
        f.drag = f.drag * less_drag;
        f.lift[0] = f.lift[0] + Real(32.4765282f);
    }
    if (r[0x33] == 1) rear = rear + Real(-14.0f);
    else if (r[0x33] == 2) rear = rear + Real(-12.0f);
    if (r[0x31] != 0) {
        front = front + Real(1.5f);
        rear = rear + Real(1.5f);
    }
    if (r[0x35] != 0) {
        f.lift[0] = f.lift[0] + Real(75.7785721f);
        front = front + kOne;
    }
    if (r[0x38] != 0) { // FULL AERO
        f.track[0] = f.track[0] + Real(car.aero_track_front);
        f.track[1] = f.track[1] + Real(car.aero_track_rear);
        f.drag = f.drag * Real(0.925f);
        const Real w = Real(0.02f) * body;
        front = front + w * front_share;
        rear = rear + w * rear_share;
        f.lift[0] = f.lift[0] + Real(108.255104f);
        f.lift[1] = f.lift[1] + (r[0x39] > 0 ? Real(54.127552f) : Real(108.255104f));
    }

    f.body_weight = body + (front + rear);
    f.yaw_inertia = f.yaw_inertia * (f.body_weight / body);
    const auto cap = [](Real& v) { if (!(v <= kOne)) v = kOne; };
    for (Real& e : f.gear_efficiency) cap(e);
    cap(f.torque_scale);
    cap(f.stiffness);

    // The torque curve
    std::size_t peak = 0;
    for (std::size_t i = 1; i < f.curve.size() && peak == 0; ++i)
        if (f.curve[i] == kOne) peak = i;
    if (!(below <= kOne))
        for (std::size_t i = peak; i-- > 0;) raise(f.curve[i], f.curve[i + 1], 0.99f, below);
    if (!(above <= kOne))
        for (std::size_t i = peak + 1; i < f.curve.size(); ++i) raise(f.curve[i], f.curve[i - 1], 0.975f, above);
    return f;
}

MovedCurve move_peak(const TorqueCurve& curve, Real torque, Real rev_limit, int shift)
{
    std::array<Real, kSteps> rpm{}, y{};
    int count = 0, peak = 0;
    Real best;
    for (int i = 0; i < kSteps; ++i) {
        const auto k = static_cast<std::size_t>(i);
        rpm[k] = kStepRpm * real(i + 1);
        if (curve[k] < Real(0.01f)) { // past the end the curve goes on in a straight line, not below 0
            const Real on = i < 2 ? kZero : (y[k - 1] + y[k - 1]) - y[k - 2];
            y[k] = kZero < on ? on : kZero;
            continue;
        }
        ++count;
        y[k] = torque * curve[k];
        if (best < y[k]) { best = y[k]; peak = i; }
    }
    MovedCurve out;
    out.count = count;
    Real moved_to = kStepRpm * real(peak + 1) + Real(100.0f) * real(shift);
    if (moved_to < Real(800.0f)) moved_to = 800.0f;
    else if (rev_limit < moved_to) moved_to = rev_limit;
    out.torque_rpm = moved_to;

    // Both sides of the curve stretch or shrink with the peak.
    const Real before = moved_to - kStepRpm;
    std::array<Real, kSteps> x{};
    for (int i = 0; i < count; ++i) {
        Real v = before;
        if (i < peak) v = before * real(i) / real(peak);
        else if (i > peak) v = before + real(i - peak) * (kStepRpm * real(count) - before) / real(count - peak);
        x[static_cast<std::size_t>(i)] = v + kStepRpm;
    }
    for (int i = 0; i < count; ++i) {
        const auto k = static_cast<std::size_t>(i);
        Real t = y[k];
        for (std::size_t j = 1; j < static_cast<std::size_t>(count); ++j) {
            if (!(x[j - 1] <= rpm[k] && rpm[k] < x[j])) continue;
            t = y[j - 1] + (rpm[k] - x[j - 1]) / (x[j] - x[j - 1]) * (y[j] - y[j - 1]);
            break;
        }
        out.torque[k] = t;
        const Real p = power_at(rpm[k], t);
        out.horsepower[k] = p;
        if (out.power < p) { out.power = p; out.power_rpm = rpm[k]; }
    }
    return out;
}

namespace {

// How a clutch between the axles moves the torque (six ways, 0x398130): how strongly, by which curve.
constexpr std::array<float, 6> kShiftScale{0.015f, 0.0f, 0.0075f, 1.0f, 1.0f, 1.0f};
constexpr std::array<float, 16> kShiftFast{1, 1, 1, 0.9f, 0.8f, 0.71f, 0.65f, 0.57f, 0.5f, 0.45f, 0.4f, 0.35f, 0.3f, 0.25f, 0.21f, 0.2f};
constexpr std::array<float, 16> kShiftSlow{1, 1, 0.99f, 0.97f, 0.94f, 0.91f, 0.87f, 0.83f, 0.79f, 0.75f, 0.7f, 0.65f, 0.6f, 0.55f, 0.52f, 0.51f};

// How much weight a push straight up feels at a point of the car.
Real weight_felt(const physics::RigidBody& body, const Vec3& place)
{
    const Vec3 up{0.0f, 1.0f, 0.0f}, arm = place - body.position;
    const Vec3 turning = scaled(cross(arm, up), body.inverse_inertia);
    return kOne / dot(up * body.inverse_mass + cross(turning, arm), up);
}

struct Settled { // the figures SETTINGS moves, still in the database's units
    std::array<Real, 2> camber, toe, damper_in, damper_out, ride{}, lock_drive, lock_coast, lock_always;
    Real centre_height, side_brake, brake_slip, front_share, steer_speed, final_ratio, stepless_top;
    std::array<Real, 7> ratio;
};

// SETTINGS (0x1758E0): record +0x40 to +0x6B, frontend.md §19.2.
Settled apply_settings(FittedCar& f, const std::vector<u8>& r)
{
    const CarSpec& car = *f.car;
    const CarHandling& h = car.handling;
    const Real step = 1.14869833f; // the fifth root of two: five notches double a figure
    const auto notches = [&](std::size_t offset) { return ee::pow(step, real(signed_byte(r, offset))); };
    Settled s;

    if (r[0x39] > 0) // the wing's angle, at 103 m/s
        f.lift[1] = f.lift[1] - Real(103.0f) * (Real(103.0f) * (Real(0.04f) * -real(signed_byte(r, 0x6A)))) / kG;
    const std::array<const WheelSpec*, 2> tyre{&car.front, &car.rear};
    s.toe = {car.toe_front, car.toe_rear};
    s.camber = {car.camber_front, car.camber_rear};
    for (std::size_t i = 0; i < 2; ++i) {
        const Real wide = Real(1000.0f) * (kTwo * Real(tyre[i]->radius));
        s.toe[i] = s.toe[i] + Real(180.0f) * ee::asin(real(signed_byte(r, 0x58 + i)) / kTwo / wide) / Real(3.14159274f);
        s.camber[i] = s.camber[i] + Real(0.25f) * real(signed_byte(r, 0x5A + i));

        // A notch of either is a fiftieth of spring and stabilizer together.
        const Real both = f.spring[i] + f.anti_roll[i], notch = 0.02f;
        f.spring[i] = f.spring[i] + both * (notch * real(signed_byte(r, 0x5C + i)));
        if (f.spring[i] < kZero) f.spring[i] = kZero;
        f.anti_roll[i] = f.anti_roll[i] + both * (notch * real(signed_byte(r, 0x60 + i)));
        if (f.anti_roll[i] < kZero) f.anti_roll[i] = kZero;

        const auto damper = [&](float stock) {
            const Real d = Real(stock) * notches(0x5E + i);
            return d <= kOne ? d : kOne;
        };
        s.damper_in[i] = damper(h.damper_in[i]);
        s.damper_out[i] = damper(h.damper_out[i]);
    }
    const Real lower_front = Real(0.006f) * real(signed_byte(r, 0x62)), lower_rear = Real(0.006f) * real(signed_byte(r, 0x63));
    s.ride = {kZero - lower_front, kZero - lower_rear};
    s.centre_height = Real(h.centre_height) + kHalf * (lower_front + lower_rear);

    for (std::size_t i = 0; i < 2; ++i)
        f.brake_torque[i] = f.brake_torque[i] * (kOne + Real(0.1f) * (real(signed_byte(r, 0x64 + i)) - Real(5.0f)));
    s.side_brake = Real(h.side_brake_torque) * notches(0x66);
    s.brake_slip = Real(0.1f) * real(signed_byte(r, 0x57));

    const bool front_driven = h.drive != 1, rear_driven = h.drive != 0;
    s.front_share = h.front_share;
    if (front_driven && rear_driven && r[0x68] != 0) s.front_share = kOne - real(signed_byte(r, 0x69)) / Real(20.0f);

    for (std::size_t g = 0; g < s.ratio.size(); ++g) {
        const Real stock = ee::abs(g == 0 ? h.reverse_ratio : car.gear_ratios[g - 1]);
        s.ratio[g] = g == 0 ? stock : stock + real(signed_word(r, 0x40 + 2 * g)) / Real(1000.0f);
    }
    s.stepless_top = ee::abs(car.lowest_ratio) + real(signed_word(r, 0x50)) / Real(1000.0f);
    s.final_ratio = Real(car.final_ratio) + real(signed_word(r, 0x40)) / Real(1000.0f);

    for (std::size_t i = 0; i < 2; ++i) {
        s.lock_drive[i] = h.lock_drive[i];
        s.lock_coast[i] = h.lock_coast[i];
        s.lock_always[i] = h.lock_always[i];
        if (r[0x23] == 0 || !(i == 0 ? front_driven : rear_driven)) continue; // needs an LSD
        s.lock_always[i] = Real(16.0f) * real(signed_byte(r, 0x52 + i)) / kTwo;
        s.lock_drive[i] = kHalf * real(signed_byte(r, 0x54 + i)) / kTwo;
        s.lock_coast[i] = s.lock_drive[i] * (r[0x22] == 0 ? kZero : r[0x22] == 1 ? kHalf : kOne); // by its kind
    }
    s.steer_speed = Real(h.steer_speed) * notches(0x67);

    const MovedCurve moved = move_peak(f.curve, f.torque, f.engine->rev_limit, signed_byte(r, 0x6B));
    for (std::size_t i = 0; i < f.curve.size(); ++i) f.curve[i] = moved.torque[i] / f.torque;
    return s;
}

} // namespace

PhysicsSpec physics_spec(const CarSpec& car, const std::vector<u8>& r, const SetupExtra& extra)
{
    PhysicsSpec out;
    if (r.size() < 0xD8) return out;
    const CarHandling& h = car.handling;
    FittedCar f = fit_parts(car, r);
    const Settled s = apply_settings(f, r);
    const Real curve_end = f.torque; // the word after the curve, which the game's reading can touch
    const auto left = [](int loss) {
        const Real v = (Real(100.0f) - real(loss)) / Real(100.0f);
        return v < kZero ? kZero : kOne < v ? kOne : v;
    };
    f.torque = f.torque * left(extra.torque_loss);
    f.final_efficiency = f.final_efficiency * left(extra.drive_loss);
    const Real degree = 0.0174532924f, lift_unit = 0.00092774292f;

    out.mass = f.body_weight;
    out.wheelbase = car.wheelbase;
    out.brake_slip = {s.brake_slip, s.brake_slip};
    out.brake_heat_top = h.brake_heat_top;
    out.brake_heat_fade = extra.sure_footed ? out.brake_heat_top : f.brake_heat_fade;
    out.brake_torque = f.brake_torque;
    out.side_brake_torque = s.side_brake;
    out.drive = h.drive;
    out.front_share = s.front_share;
    const auto way = static_cast<std::size_t>(std::clamp(h.centre_clutch, 0, 5));
    out.shift_share = kOne / kG;
    out.shift_scale = kShiftScale[way];
    for (std::size_t i = 0; i < 16; ++i) out.shift_curve[i] = (way < 3 ? kShiftFast : kShiftSlow)[i];
    out.steer_rate = kOne / (Real(0.75f) * Real(h.steer_time) / Real(6.0f));
    out.steer_return = kOne / (Real(0.75f) * Real(h.return_time) / Real(6.0f));
    out.pedal_rate = kOne / Real(h.pedal_time);
    out.steer_top = Real(h.steer_top) * degree;
    out.steer_speed = s.steer_speed;
    out.hull_low = {h.hull_low[0], h.hull_low[1], h.hull_low[2]};
    out.hull_high = {h.hull_high[0], h.hull_high[1], h.hull_high[2]};
    out.hull_friction = h.hull_friction;
    out.own_friction = extra.sure_footed; // 0x171758
    out.front_area = Real(car.height) * Real(car.body_width);
    out.side_area = Real(h.length) * Real(car.height);
    out.drag = f.drag;
    out.lift_front = f.lift[0] * lift_unit;
    out.lift_rear = f.lift[1] * lift_unit;
    out.anti_dive = h.anti_dive;
    out.anti_squat = h.anti_squat;
    out.anti_lift = h.anti_lift;

    // Engine and gearbox (0x165B50)
    physics::EngineSpec& e = out.engine;
    e.gears = car.gears;
    e.unit = f.engine->unit;
    e.limit_rpm = f.engine->rev_limit;
    const Real limit = e.limit_rpm / e.unit;
    e.limit = limit < kZero ? kZero : kOne < limit ? kOne : limit;
    Real sum;
    for (std::size_t i = 0; i < f.curve.size(); ++i) {
        e.curve[i] = f.curve[i];
        sum = sum + f.curve[i];
    }
    e.curve[32] = curve_end * left(extra.torque_loss);
    e.torque = f.torque;
    e.inertia = Real(2e-05f) * (sum * f.torque);
    e.torque_scale = f.torque_scale;
    e.braking = f.engine->braking;
    e.flywheel = f.flywheel;
    e.gear_efficiency = f.gear_efficiency;
    e.shift_time = f.shift_time;
    e.final_inertia = h.final_inertia;
    e.final_efficiency = f.final_efficiency;
    e.ratio = s.ratio;
    e.stepless_top = s.stepless_top;
    e.final_ratio = s.final_ratio;
    e.boosted = f.boosted;
    e.full_boost = f.engine->full_boost;
    e.boost_share = f.engine->boost_share;
    e.boost_gain = kOne / Real(f.engine->boost_gain);
    e.boost_top = f.boost_top;
    e.blow_off = f.engine->blow_off;
    e.idle = f.idle_rpm / e.unit;

    // Axles, wheels and the weight on them (0x1650E0)
    const std::array<const WheelSpec*, 2> tyre{&car.front, &car.rear};
    std::array<Vec3, 2> hub; // of the right-hand wheel, before its size and camber
    for (std::size_t i = 0; i < 2; ++i) {
        physics::AxleSpec& a = out.axle[i];
        const WheelSpec& t = *tyre[i];
        a.radius = Real(t.radius) == kZero ? 0.3f : t.radius;
        a.camber_gain = h.camber_gain[i];
        a.camber = s.camber[i] * degree;
        a.toe = s.toe[i] * degree;
        a.tyre_grip = h.tyre_grip[i];
        a.wear_rate = t.wear_rate;
        a.worn_loss = t.worn_loss;
        a.grip_dry = t.grip_dry;
        a.grip_wet = t.grip_wet;
        a.rating_factor = t.rating_factor;
        a.rated_load = t.rated_load;
        a.inertia = a.radius * (f.wheel_weight[i] * a.radius);
        a.lock_drive = s.lock_drive[i];
        a.lock_coast = s.lock_coast[i];
        a.lock_always = s.lock_always[i];
        a.travel_max = Real(h.travel_max[i]) - s.ride[i];
        a.travel_min = Real(h.travel_min[i]) - s.ride[i];

        hub[i] = {kHalf * (i == 0 ? out.wheelbase : -out.wheelbase), s.ride[i], kHalf * -f.track[i]};
        const Real lean = ee::sin(a.camber);
        Vec3 place = hub[i];
        place.y = place.y - (a.radius + kHalf * Real(t.width) * lean);
        place.z = place.z - a.radius * lean;
        physics::WheelPlace &left_wheel = out.wheel[2 * i], &right_wheel = out.wheel[2 * i + 1];
        right_wheel.at = left_wheel.at = place;
        left_wheel.at.z = place.z * Real(-1.0f);
        const Real apart = ee::abs(left_wheel.at.z - right_wheel.at.z);
        left_wheel.side = kHalf * apart;
        right_wheel.side = kHalf * -apart;
        left_wheel.hub = right_wheel.hub = hub[i];
        left_wheel.hub.z = hub[i].z * Real(-1.0f);
    }
    Vec3 centre = out.wheel[0].at;
    for (std::size_t i = 1; i < 4; ++i) centre += out.wheel[i].at;
    centre *= 0.25f;
    centre += {car.gravity_centre, extra.sure_footed ? s.centre_height * Real(0.8f) : s.centre_height, h.centre_side};
    out.centre = out.centre_airborne = centre;

    const Real whole = out.mass + kTwo * (f.wheel_weight[0] + f.wheel_weight[1]);
    const auto resist = [&](Real factor) { return Real(0.8f) * (factor * whole); };
    out.inertia = {resist(h.inertia[0]), resist(f.yaw_inertia), resist(h.inertia[2])};
    out.whole_mass = whole;

    physics::RigidBody body;
    body.set_mass(out.mass);
    body.set_inertia(out.inertia);
    body.set_centre(centre);
    const auto not_nothing = [](Real v) { return v == kZero ? Real(0.01f) : v; };
    const Real to_rear = not_nothing(hub[1].x - centre.x), to_front = not_nothing(hub[0].x - centre.x);
    const Real between = not_nothing(hub[0].x - hub[1].x);
    for (std::size_t i = 0; i < 2; ++i) {
        physics::AxleSpec& a = out.axle[i];
        a.load = kHalf * (kG * (ee::abs((i == 0 ? to_rear : to_front) / between) * whole));
        a.corner_mass = weight_felt(body, {hub[i].x, hub[0].y, hub[i].z}); // the front's height for both
        a.one_over_mass = kOne / a.corner_mass;
        const Real newtons = 1000.0f; // from thousands of kg a metre
        a.spring = kG * (newtons * f.spring[i]);
        a.anti_roll = kG * (newtons * f.anti_roll[i]);
        const Real critical = physics::root(Real(4.0f) * a.corner_mass * a.spring);
        a.damper_in = s.damper_in[i] * critical;
        a.damper_out = s.damper_out[i] * critical;
        // No lower than where the spring carries nothing, and not above its middle.
        const Real loose = -a.load / a.spring;
        if (a.travel_min < loose) a.travel_min = loose;
        else if (kZero < a.travel_min) a.travel_min = kZero;
    }
    const Real held = (kOne - kHalf * (Real(0.25f) * whole * (out.axle[0].rated_load + out.axle[1].rated_load)));
    const auto scale = [&](float wanted) {
        const Real v = Real(wanted) / held;
        return v < kZero ? kZero : kOne < v ? kOne : v;
    };
    out.side_pull_scale = scale(h.side_scale);
    out.along_pull_scale = scale(h.along_scale);
    return out;
}

void take_aids(physics::Car& on_road, const CarSpec& car, const std::vector<u8>& r)
{
    if (r.size() < 0xD8) return;
    if (r[0x56] != 0) on_road.set_traction_control(true, Real(0.1f) * real(signed_byte(r, 0x56)));
    on_road.anti_lock = r[0x57] != 0;
    on_road.gauge_step = car.record_state == 2 ? 5 : r[0x1B];
    on_road.gauge_on = on_road.gauge_step >= 3;
}

} // namespace txrd2r
