// From the pad and the keyboard to steering and pedals (docs/specs/driving_controls.md). No disc needed.
#include "test.hpp"

#include "game/driving_controls.hpp"
#include "input/key_bindings.hpp"
#include "physics/car.hpp"

#include <cmath>
#include <initializer_list>
#include <utility>

using namespace txrd2r;

namespace {

PadState buttons(u16 held, u16 before = 0)
{
    PadState p;
    p.gamepad = held;
    p.gamepad_pressed = static_cast<u16>(held & ~before);
    return p;
}

PadState keys(std::initializer_list<KeyFunction> functions)
{
    PadState p;
    for (const KeyFunction f : functions) p.key_functions |= key_function_bit(f);
    return p;
}

physics::Car moving_car()
{
    physics::Car car;
    car.speed = 20.0f;
    return car;
}

} // namespace

TXRD2R_TEST(driving_throttle_follows_over_a_quarter_second)
{
    const physics::Car car = moving_car();
    DrivingInput in;
    PlayerControls settings;
    float last = 0;
    for (int i = 1; i <= 15; ++i) {
        const DrivingControls c = in.frame(buttons(kPadCross), settings, car);
        CHECK(std::fabs(c.throttle.v - static_cast<float>(i) / 15) < 0.005f);
        CHECK(last < c.throttle.v && c.has(DrivingControls::kThrottle));
        last = c.throttle.v;
    }
    CHECK(last == 1.0f);
    settings.analog_buttons = 0; // then a button is on or off
    CHECK(in.frame(buttons(0), settings, car).throttle.v == 0.0f);
    CHECK(in.frame(buttons(kPadCross), settings, car).throttle.v == 1.0f);
}

TXRD2R_TEST(driving_keys_are_buttons_pressed_all_the_way)
{
    // Every function by its key and by its button on an untouched pad: the same record, frame for frame.
    const std::pair<KeyFunction, u16> same[] = {
        {KeyFunction::Accel, kPadCross}, {KeyFunction::Brake, kPadSquare}, {KeyFunction::SideBrake, kPadR2},
        {KeyFunction::ShiftUp, kPadR1}, {KeyFunction::ShiftDown, kPadL1}, {KeyFunction::Back, kPadCircle},
        {KeyFunction::ViewChange, kPadTriangle}, {KeyFunction::BackView, kPadR3}, {KeyFunction::Passing, kPadL2},
        {KeyFunction::Light, kPadL3}, {KeyFunction::Pause, kPadStart}, {KeyFunction::Hazards, kPadSelect}, {KeyFunction::Left, kPadLeft},
        {KeyFunction::Right, kPadRight},
    };
    const physics::Car car = moving_car();
    for (const auto& [key, button] : same) {
        DrivingInput by_key, by_pad;
        PlayerControls settings, moved;
        // The pad's own map doesn't move the keys.
        std::swap(moved.maps[0][8], moved.maps[0][11]);
        u16 ever = 0;
        for (int i = 0; i < 12; ++i) {
            const bool down = i >= 2 && i < 9;
            const DrivingControls a = by_key.frame(down ? keys({key}) : PadState{}, moved, car);
            const DrivingControls b = by_pad.frame(buttons(down ? button : 0, i > 2 ? button : 0), settings, car);
            CHECK(a.buttons == b.buttons && a.pack() == b.pack());
            ever |= a.buttons;
        }
        CHECK(ever != 0);
    }
}

TXRD2R_TEST(driving_sticks_and_button_map)
{
    const physics::Car car = moving_car();
    DrivingInput in;
    PlayerControls settings;
    PadState p;
    CHECK(in.frame(p, settings, car).steer.v == 0.0f);
    p.lx = 128 + 30; // inside the dead zone
    CHECK(in.frame(p, settings, car).steer.v == 0.0f);
    p.lx = 128 + 82;
    const float half = in.frame(p, settings, car).steer.v;
    CHECK(half > 0.45f && half < 0.55f);
    p.lx = 0;
    const DrivingControls left = in.frame(p, settings, car);
    CHECK(left.steer.v == -1.0f && left.has(DrivingControls::kSteerLeft));
    // Left and right together: neither.
    CHECK(in.frame(keys({KeyFunction::Left, KeyFunction::Right}), settings, car).steer.v == 0.0f);

    p = {};
    p.ry = 0; // the right stick only accelerates when the setting says so
    CHECK(!in.frame(p, settings, car).has(DrivingControls::kThrottle));
    settings.stick_accel = 1;
    CHECK(in.frame(p, settings, car).has(DrivingControls::kThrottle));

    settings.maps[0][6] = 13; // Triangle pulls the hand brake
    settings.maps[0][13] = kNoButton;
    CHECK(in.frame(buttons(kPadTriangle), settings, car).side_brake.v == 1.0f);
    CHECK(in.frame(buttons(kPadR2), settings, car).side_brake.v == 0.0f);
}

TXRD2R_TEST(driving_presses)
{
    const physics::Car car = moving_car();
    DrivingInput in;
    const PlayerControls settings;
    int up = 0, clutch = 0, view = 0;
    for (int i = 0; i < 10; ++i) {
        const DrivingControls c = in.frame(keys({KeyFunction::ShiftUp, KeyFunction::ViewChange}), settings, car);
        up += c.has(DrivingControls::kShiftUp);
        clutch += c.has(DrivingControls::kClutch);
        if (c.has(DrivingControls::kViewChange)) {
            ++view;
            CHECK(i == 3); // a press has to last four frames
        }
    }
    CHECK(up == 1 && clutch == 10 && view == 1);
}

TXRD2R_TEST(driving_stands_by_itself)
{
    physics::Car car;
    DrivingInput in;
    const PlayerControls settings;
    CHECK(in.frame({}, settings, car).brake.v == 1.0f); // from the first frame on
    CHECK(in.frame(keys({KeyFunction::Accel}), settings, car).brake.v < 1.0f);
    int frames = 0;
    while (in.frame({}, settings, car).brake.v < 1.0f && frames < 100) ++frames;
    CHECK(frames == 59);
    car.speed = 1.0f; // 3.6 km/h
    CHECK(in.frame({}, settings, car).brake.v == 0.0f);
}

TXRD2R_TEST(driving_reaches_the_car)
{
    physics::Car car = moving_car();
    car.spec.steer_rate = 1.5f;
    car.spec.steer_return = 3.5f;
    car.spec.pedal_rate = 100.0f;
    DrivingControls c;
    c.steer = 1.0f;
    c.throttle = 0.5f;
    c.buttons = DrivingControls::kShiftUp | DrivingControls::kClutch | DrivingControls::kBack;
    int frames = 0;
    for (; car.in.steer.v < 1.0f && frames < 100; ++frames) drive(car, c);
    CHECK(frames >= 40 && frames <= 41); // two thirds of a second
    CHECK(car.easy_steering && car.in.throttle.v == 0.5f && car.in.reverse.v == 1.0f);
    CHECK(car.in.shift_up && !car.in.clutch_held);
    car.in = {};
    car.automatic = true;
    drive(car, c);
    CHECK(!car.in.shift_up && car.in.clutch_held);
    c.buttons = 0;
    drive(car, c);
    CHECK(car.in.reverse.v == 0.0f);
}

TXRD2R_TEST(driving_brake_key_reverses_on_the_second_tap)
{
    const PlayerControls settings;
    const PadState brake = keys({KeyFunction::Brake}), none;
    const auto run = [&](DrivingInput& in, const PadState& pad, const physics::Car& car, int frames) {
        DrivingControls c;
        for (int i = 0; i < frames; ++i) c = in.frame(pad, settings, car);
        return c;
    };
    const auto brakes = [](const DrivingControls& c) { return c.has(DrivingControls::kBrake) && !c.has(DrivingControls::kBack); };
    const auto reverses = [](const DrivingControls& c) { return c.has(DrivingControls::kBack) && !c.has(DrivingControls::kBrake); };
    physics::Car car = moving_car();
    DrivingInput in;
    // Held down to a stop it only brakes; pressed again it reverses, for as long as it is held.
    CHECK(brakes(run(in, brake, car, 60)));
    car.speed = 0.0f;
    CHECK(brakes(run(in, brake, car, 60)));
    run(in, none, car, 60);
    CHECK(reverses(run(in, brake, car, 1)));
    car.gear = -1;
    car.speed = 5.0f;
    CHECK(reverses(run(in, brake, car, 60)));
    CHECK(!run(in, none, car, 60).has(DrivingControls::kBack));
    CHECK(brakes(run(in, brake, car, 1))); // rolling back, one tap brakes
    // Two quick taps at speed: brakes first, reverses once it stands.
    car.gear = 3;
    car.speed = 20.0f;
    run(in, none, car, 60);
    run(in, brake, car, 5);
    run(in, none, car, 5);
    CHECK(brakes(run(in, brake, car, 30)));
    car.speed = 0.5f;
    CHECK(reverses(run(in, brake, car, 5))); // the brake lets go over four frames
    // The pad's button is the original's: it only brakes.
    DrivingInput pad;
    run(pad, buttons(kPadSquare), car, 5);
    run(pad, buttons(0), car, 5);
    CHECK(brakes(run(pad, buttons(kPadSquare), car, 5)));
}
