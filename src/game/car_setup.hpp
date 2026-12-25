// A car from its database entry, the parts fitted to it and its SETTINGS: first the figures with the parts on, then
// what the car's step takes (docs/specs/physics.md §6, parts.md §6).
#pragma once

#include "base/bytes.hpp"
#include "formats/car_db.hpp"
#include "physics/car.hpp"

#include <array>
#include <vector>

namespace txrd2r {

using TorqueCurve = std::array<ee::Real, 32>; // shares of the torque, one every 400 rpm from 400

// The database's figures as the fitted parts change them (0x174040), in the database's own units. Two are front, rear.
struct FittedCar {
    const CarSpec* car = nullptr;
    const CarSpec::Engine* engine = nullptr; // at the fitted parts' level
    ee::Real body_weight;                    // kg, without the wheels
    std::array<ee::Real, 2> wheel_weight;
    ee::Real yaw_inertia;
    std::array<ee::Real, 2> track, lift, spring, anti_roll, brake_torque;
    ee::Real brake_heat_fade, stiffness, drag;
    ee::Real torque;                         // N·m at the curve's peak
    TorqueCurve curve;
    ee::Real idle_rpm, torque_scale, flywheel, final_efficiency;
    std::array<ee::Real, 7> gear_efficiency, shift_time; // reverse, then gears 1 up
    bool boosted = false;
    ee::Real boost_top;
};
FittedCar fit_parts(const CarSpec& car, const std::vector<u8>& record);

// A torque curve with its peak moved by `shift` hundreds of rpm, and the highest power on it (0x187C00, 0x187950).
struct MovedCurve {
    TorqueCurve torque;      // N·m at every step
    TorqueCurve horsepower;  // PS
    int count = 0;           // the steps the engine reaches
    ee::Real power, power_rpm, torque_rpm;
};
MovedCurve move_peak(const TorqueCurve& curve, ee::Real torque, ee::Real rev_limit, int shift);

// What a race may add to the record before the car is set up (its +0x6A0, +0x6A8, +0x6AA); when it does is open [?].
struct SetupExtra {
    int torque_loss = 0, drive_loss = 0; // percent
    bool sure_footed = false;            // brakes that don't fade, a centre of gravity a fifth lower, less friction at walls
};
// The figures for the car's step (0x173750) of a 216-byte garage record.
physics::PhysicsSpec physics_spec(const CarSpec& car, const std::vector<u8>& record, const SetupExtra& extra = {});

// Traction control and anti-lock as the record's SETTINGS have them, and the gauge its muffler brings (0x171570).
void take_aids(physics::Car& on_road, const CarSpec& car, const std::vector<u8>& record);

} // namespace txrd2r
