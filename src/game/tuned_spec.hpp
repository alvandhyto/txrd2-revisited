// A car's weight, power and torque with the parts fitted to it, as the spec rows and the SPEC sheet show them
// (docs/specs/parts.md §6).
#pragma once

#include "base/bytes.hpp"

#include <vector>

namespace txrd2r {

struct CarSpec;

// Shown cut to whole numbers; the marks beside the values compare them uncut.
struct TunedSpec {
    float weight = 0;        // kg
    float power = 0;         // PS
    float power_rpm = 0;
    float torque_tenths = 0; // tenths of kg·m
    float torque_rpm = 0;
    float body_weight = 0;   // kg without the wheels
    float rev_limit = 0;     // the fitted engine's
};

// The values the game shows for a car it has no record of: the database's own.
TunedSpec stock_spec(const CarSpec& car);
// The values for a 216-byte garage record of that car. A record of kind 2 (+0xC4) keeps the database's.
TunedSpec tuned_spec(const CarSpec& car, const std::vector<u8>& record);

// The torque and power curves behind those values, for ROM SETTINGS' graph (frontend.md §20.4): a point every 400 rpm up to
// the end of the engine's curve.
struct CurvePoint {
    float rpm = 0, torque = 0, power = 0; // kg·m, PS
};
struct TunedCurve {
    std::vector<CurvePoint> points;
    float rev_limit = 0;
    float torque = 0, torque_rpm = 0, power = 0; // the peaks
};
// `shift`: the torque's peak moved by so many hundreds of rpm, in place of the record's own ROM setting (+0x6B).
TunedCurve tuned_curve(const CarSpec& car, const std::vector<u8>& record, int shift);
// The smooth curve through the points at `t`, 0-1 from the first to the last (0x142210).
CurvePoint curve_at(const std::vector<CurvePoint>& points, float t);

} // namespace txrd2r
