// What the car's step needs to know about a car once it is set up (docs/specs/physics.md §5, §6). The offsets are those of
// the game's own 0x740-byte block, so that both can be compared.
#pragma once

#include <array>

#include "physics/vector.hpp"

namespace txrd2r::physics {

struct AxleSpec {               // +0x150 front, +0x260 rear
    Real camber_gain;           // +0x30: camber a wheel gains per radian its arm swings
    Real radius;                // +0x34, m
    Real corner_mass;           // +0x60, kg on one wheel at rest
    Real one_over_mass;         // +0x64: one over the mass a spring moves
    Real spring;                // +0x6C, N/m
    Real damper_in, damper_out; // +0x70, +0x74: while closing and while opening
    Real travel_max, travel_min; // +0x78, +0x7C, m
    Real load;                  // +0x80, N on one wheel at rest
    Real anti_roll;             // +0x84
    Real rating_factor, rated_load;   // +0x8C, +0x90: their product is the load the tyre is made for
    Real tyre_grip;             // +0x94
    Real wear_rate;             // +0xB4
    Real worn_loss;             // +0xB8: grip lost once worn through
    Real grip_dry, grip_wet;    // +0xBC, +0xC0
    Real inertia;               // +0xC8, both wheels
    Real camber, toe;           // +0xCC, +0xD0, rad
    Real lock_drive, lock_coast, lock_always; // +0x104, +0x108, +0x10C: the differential's share and its own hold
};

struct WheelPlace {             // +0x380, one each 0x60
    Vec3 at;                    // the foot of the wheel, with its camber
    Real side;                  // +0x10: used in place of at.z
    Vec3 hub{};                 // -0x10 (+0x370): its middle, where it is drawn (0x13BDE0)
};

struct EngineSpec {             // +0x4F4
    int gears = 5;              // +0x4F4; 1 is a car without steps
    Real unit;                  // +0x4F8: turns a minute that one stands for
    Real limit_rpm;             // +0x500: the rev limit
    Real limit;                 // +0x504: the same in units
    std::array<Real, 33> curve; // +0x50C: torque at every thirty-second of a unit
    Real torque;                // +0x590
    std::array<Real, 7> gear_efficiency; // +0x5DC: the share of the torque that gets through, by gear, 0 for reverse
    Real final_inertia;         // +0x604
    Real final_efficiency;      // +0x608
    Real inertia;               // +0x60C
    Real torque_scale;          // +0x610
    Real braking;               // +0x614: share of the torque an idle throttle brakes with
    Real flywheel;              // +0x618
    std::array<Real, 7> ratio;  // +0x61C: by gear, 0 for reverse
    Real stepless_top;          // +0x63C
    Real final_ratio;           // +0x640
    bool boosted = false, full_boost = false; // +0x644, +0x645
    Real boost_share;           // +0x64C
    Real boost_gain;            // +0x650
    Real boost_top;             // +0x654
    Real blow_off;              // +0x658
    Real idle;                  // +0x65C, in units
    std::array<Real, 7> shift_time; // +0x660, s, by the gear that is left
};

struct PhysicsSpec {
    Real mass;                  // +0x00, kg, without the wheels
    Real whole_mass;            // with them
    Real wheelbase;             // +0x04
    Vec3 inertia;               // +0x40
    Vec3 centre, centre_airborne; // +0x60, +0x70
    std::array<Real, 2> brake_slip; // +0x8C: how far a wheel may slip before the anti-lock lets go
    Real brake_heat_top, brake_heat_fade; // +0xA4, +0xA8, degrees
    int drive = 1;              // +0xAC, `Drive`
    Real front_share;           // +0xB4: of a four-wheel drive's torque, and of a two-wheel drive's
    Real shift_share, shift_scale; // +0xB8, +0xBC: how a clutch in the middle moves it
    std::array<Real, 16> shift_curve; // +0xC0
    std::array<Real, 2> brake_torque; // +0x108
    Real side_brake_torque;     // +0x110
    Real steer_rate, steer_return; // +0x13C, +0x140: of the whole way a second, turning in and coming back
    Real steer_top, steer_speed; // +0x144, +0x148
    std::array<AxleSpec, 2> axle;
    std::array<WheelPlace, 4> wheel; // front left, front right, rear left, rear right
    Real pedal_rate;            // +0x4F0: of the reverse pedal, of the whole way a second
    EngineSpec engine;
    Vec3 hull_low, hull_high;   // +0x6E0, +0x6F0: the box walls stop, in the model's axes
    Real hull_friction;         // +0x704
    bool own_friction = false;  // a wall adds none of its own (kept on the collision object, +0x10C)
    Real front_area, side_area, drag, lift_front, lift_rear; // +0x708 … +0x718
    Real side_pull_scale, along_pull_scale; // +0x72C, +0x730
    Real anti_dive, anti_squat, anti_lift; // +0x71C, +0x720, +0x724
};

} // namespace txrd2r::physics
