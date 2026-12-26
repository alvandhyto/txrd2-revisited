#include "game/driving_controls.hpp"

#include <algorithm>

#include "physics/car.hpp"

namespace txrd2r {

namespace {

using ee::Real;

// Logical buttons (input.md §1) by what they do while driving; a button map leads other buttons to them.
enum Logical : int {
    kHazard = 0, kPauseButton = 1, kLeft = 4, kRight = 5, kView = 6, kReverse = 7, kAccel = 8, kBrakePedal = 9, kDown = 10, kUp = 11,
    kPass = 12, kHandBrake = 13, kLamp = 14, kBehind = 15, kStickUp = 18, kStickDown = 19, kStickLeft = 20, kStickRight = 21,
};
constexpr u32 bit(int logical) { return 1u << logical; }

struct Source {
    int logical;
    u16 button;
};
constexpr Source kSources[] = {
    {0, kPadSelect}, {1, kPadStart}, {2, kPadUp}, {3, kPadDown}, {4, kPadLeft}, {5, kPadRight}, {6, kPadTriangle},
    {7, kPadCircle}, {8, kPadCross}, {9, kPadSquare}, {10, kPadL1}, {11, kPadR1}, {12, kPadL2}, {13, kPadR2},
    {14, kPadL3}, {15, kPadR3},
};

struct KeySource {
    KeyFunction key;
    int logical;
};
constexpr KeySource kKeySources[] = {
    {KeyFunction::Accel, kAccel}, {KeyFunction::Brake, kBrakePedal}, {KeyFunction::SideBrake, kHandBrake},
    {KeyFunction::ShiftUp, kUp}, {KeyFunction::ShiftDown, kDown}, {KeyFunction::Back, kReverse},
    {KeyFunction::ViewChange, kView}, {KeyFunction::BackView, kBehind}, {KeyFunction::Passing, kPass},
    {KeyFunction::Light, kLamp}, {KeyFunction::Pause, kPauseButton}, {KeyFunction::Hazards, kHazard}, {KeyFunction::Left, kLeft},
    {KeyFunction::Right, kRight},
};

// How far a button or stick has to go for nothing, half and all of what it does. 0x3D6B70
struct Travel {
    float none, half, all;
};
constexpr Travel kAccelTravel{0.100000001f, 0.200000003f, 0.300000012f}, kBrakeTravel{0.100000001f, 0.5f, 0.899999976f},
    kHandBrakeTravel{0.100000001f, 0.400000006f, 0.699999988f}, kSideTravel{0.200000003f, 0.600000024f, 0.964999974f},
    kPedalStickTravel{0.300000012f, 0.649999976f, 0.850000024f}, kSteerStickTravel{0.300000012f, 0.649999976f, 0.949999988f};

const Real kZero = 0.0f, kHalf = 0.5f, kOne = 1.0f;

Real within(Real v, Real low, Real high) { return v < low ? low : high < v ? high : v; }
Real larger(Real a, Real b) { return a < b ? b : a; }

// The figure 0 to 255 every logical button has besides being up or down (0x14BFB0).
std::array<u8, kButtonMapSize> pressures(const PadState& pad)
{
    std::array<u8, kButtonMapSize> p{};
    for (const Source& s : kSources)
        if (pad.gamepad & s.button) p[static_cast<std::size_t>(s.logical)] = 255;
    if (pad.gamepad & kPadL2) p[12] = pad.l2;
    if (pad.gamepad & kPadR2) p[13] = pad.r2;
    // Each half of an axis: twice its way from 127.5
    const u8 axes[] = {pad.rx, pad.ry, pad.lx, pad.ly};
    for (std::size_t i = 0; i < 4; ++i) {
        const int v = axes[i];
        p[16 + 2 * i] = static_cast<u8>(v < 127 ? 255 - 2 * v : 0);
        p[17 + 2 * i] = static_cast<u8>(v < 128 ? 0 : 2 * v - 255);
    }
    return p;
}

} // namespace

template <int N> Real DrivingInput::Smoother<N>::next(Real value)
{
    std::copy_backward(last.begin(), last.end() - 1, last.end());
    last[0] = value;
    Real sum;
    for (const Real v : last) sum += v;
    return sum / Real(static_cast<float>(N));
}

bool DrivingInput::brakes_or_reverses(bool down, const physics::Car& car)
{
    constexpr int kSecondTap = 20;     // frames from one press to the next
    const Real reverse_goes_in = 1.0f; // m/s (physics.md)
    const bool standing = ee::abs(car.speed) < reverse_goes_in;
    since_tap_ = std::min(since_tap_ + 1, 1000);
    if (down && !brake_key_) {
        asks_back_ = standing || since_tap_ <= kSecondTap;
        since_tap_ = 0;
    }
    brake_key_ = down;
    asks_back_ = asks_back_ && down;
    return asks_back_ && (standing || car.gear == -1);
}

DrivingControls DrivingInput::frame(const PadState& pad, const PlayerControls& settings, const physics::Car& car)
{
    const ButtonMap& map = settings.maps[0];
    const auto pressure = pressures(pad);
    // A key is its function's button pressed all the way, whatever the pad's button map says.
    u32 keys = 0;
    for (const KeySource& k : kKeySources)
        if (pad.key_functions & key_function_bit(k.key)) keys |= bit(k.logical);
    if (brakes_or_reverses((keys & bit(kBrakePedal)) != 0, car)) keys = (keys & ~bit(kBrakePedal)) | bit(kReverse);
    const auto mapped = [&](u16 buttons) {
        u32 m = 0;
        for (const Source& s : kSources)
            if (buttons & s.button) m |= bit(map[static_cast<std::size_t>(s.logical)]);
        return m;
    };
    // The strongest of the buttons that stand for `logical` (0x22CB90), over its travel (0x1BFD60)
    const auto value = [&](int logical, const Travel& t) {
        Real x = keys & bit(logical) ? kOne : kZero;
        for (std::size_t b = 0; b < map.size(); ++b)
            if (map[b] == logical) x = larger(x, Real(static_cast<float>(pressure[b])) / Real(255.0f));
        if (x < Real(t.none)) return kZero;
        const Real v = x < Real(t.half) ? kHalf * ((x - Real(t.none)) / (Real(t.half) - Real(t.none)))
                                        : kHalf + kHalf * ((x - Real(t.half)) / (Real(t.all) - Real(t.half)));
        return within(v, kZero, kOne);
    };

    const u32 held = mapped(pad.gamepad) | keys;
    const u32 pressed = mapped(pad.gamepad_pressed) | (keys & ~keys_);
    keys_ = keys;
    // A press that counts only once it has lasted four frames (0x1BE720)
    std::copy_backward(held_.begin(), held_.end() - 1, held_.end());
    held_[0] = held;
    const u32 steady = held_[0] & held_[1] & held_[2] & held_[3];
    const u32 settled = steady & ~steady_;
    steady_ = steady;

    // 0x1BE8D0
    DrivingControls c;
    c.steer = kZero - larger(value(kLeft, kSideTravel), value(kStickLeft, kSteerStickTravel));
    c.steer = c.steer + larger(value(kRight, kSideTravel), value(kStickRight, kSteerStickTravel));
    c.throttle = value(kAccel, kAccelTravel);
    c.brake = value(kBrakePedal, kBrakeTravel);
    if (settings.stick_accel) {
        c.throttle = larger(c.throttle, value(kStickUp, kPedalStickTravel));
        c.brake = larger(c.brake, value(kStickDown, kPedalStickTravel));
    }
    c.side_brake = value(kHandBrake, kHandBrakeTravel);
    c.steer = within(c.steer, Real(-1.0f), kOne);

    const auto set = [&c](bool on, DrivingControls::Bit b) {
        if (on) c.buttons = static_cast<u16>(c.buttons | b);
    };
    set(kZero < c.throttle, DrivingControls::kThrottle);
    set(kZero < c.brake, DrivingControls::kBrake);
    set(kZero < c.side_brake, DrivingControls::kSideBrake);
    set(pressed & bit(kUp), DrivingControls::kShiftUp);
    set(pressed & bit(kDown), DrivingControls::kShiftDown);
    set(held & (bit(kUp) | bit(kDown)), DrivingControls::kClutch);
    set(settled & bit(kView), DrivingControls::kViewChange);
    set(settled & bit(kPauseButton), DrivingControls::kPause);
    set(held & bit(kBehind), DrivingControls::kBackView);
    set(pressed & bit(kLamp), DrivingControls::kLight);
    set(pressed & bit(kHazard), DrivingControls::kHazards);
    set(held & bit(kReverse), DrivingControls::kBack);
    set(held & bit(kPass), DrivingControls::kPassing);

    c.throttle = throttle_.next(c.throttle);
    c.brake = brake_.next(c.brake);
    if (!settings.analog_buttons) {
        c.throttle = c.has(DrivingControls::kThrottle) ? kOne : kZero;
        c.brake = c.has(DrivingControls::kBrake) ? kOne : kZero;
        c.side_brake = c.has(DrivingControls::kSideBrake) ? kOne : kZero;
    }

    const bool slow = !(c.buttons & (DrivingControls::kThrottle | DrivingControls::kBack))
        && Real(3.5999999f) * car.speed < Real(3.0f);
    still_ = slow || car.held ? std::min(still_ + 1, 60) : 0;
    if (still_ >= 60) c.brake = kOne;

    return DrivingControls::unpack(c.pack());
}

std::array<u8, 6> DrivingControls::pack() const
{
    const Real full = 255.0f;
    const auto byte = [](Real v) { return static_cast<u8>(static_cast<int>(static_cast<float>(v))); };
    // The bits the values say again are left out.
    const u16 kept = static_cast<u16>(buttons & ~(kThrottle | kBrake | kSteerLeft | kSteerRight | kSideBrake));
    return {static_cast<u8>(kept & 0xFF), static_cast<u8>(kept >> 8), byte(full * throttle), byte(full * brake),
            byte(full * side_brake), byte(Real(128.0f) + full * (steer / Real(2.0f)))};
}

DrivingControls DrivingControls::unpack(const std::array<u8, 6>& f)
{
    const auto share = [](int v) { return Real(static_cast<float>(v)) / Real(255.0f); };
    DrivingControls c;
    c.throttle = share(f[2]);
    c.brake = share(f[3]);
    c.side_brake = share(f[4]);
    const int way = f[5] - (f[5] < 129 ? 128 : 127);
    c.steer = within(share(2 * way), Real(-1.0f), kOne);
    c.buttons = static_cast<u16>(f[0] | f[1] << 8 | (f[2] ? kThrottle : 0) | (f[3] ? kBrake : 0)
        | (f[5] < 128 ? kSteerLeft : f[5] > 128 ? kSteerRight : 0) | (f[4] ? kSideBrake : 0));
    return c;
}

void drive(physics::Car& car, const DrivingControls& c)
{
    const Real frame = 0.0166666675f;
    if (c.direct) car.turn_straight_to(c.steer);
    else car.turn_to(c.steer, frame);
    car.in.brake = within(c.brake, kZero, kOne);
    car.in.throttle = within(c.throttle, kZero, kOne);
    car.in.side_brake = within(c.side_brake, kZero, kOne);
    car.press_reverse(c.has(DrivingControls::kBack), frame);
    if (car.automatic) {
        if (c.has(DrivingControls::kClutch)) car.in.clutch_held = true;
    } else if (c.has(DrivingControls::kShiftUp)) {
        car.in.shift_up = true;
    } else if (c.has(DrivingControls::kShiftDown)) {
        car.in.shift_down = true;
    }
}

} // namespace txrd2r
