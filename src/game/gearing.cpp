#include "game/gearing.hpp"

#include "base/ee_float.hpp"
#include "formats/car_db.hpp"
#include "game/tuned_spec.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace txrd2r {
namespace {

constexpr float kThousand = 1000.0f;

int rounded(float thousandths) { return static_cast<int>(ee::add(0.5f, thousandths)); }
int thousandths(float ratio) { return rounded(ee::mul(kThousand, ratio)); }
// The part of the step from `from` to `to` a ratio may move by, in thousandths
int span(float to, float from, float part) { return rounded(ee::div(ee::mul(kThousand, ee::sub(to, from)), part)); }

} // namespace

Gearing gearing(const CarSpec& car, bool adjustable)
{
    Gearing g;
    g.gears = std::clamp(car.gears, 0, static_cast<int>(car.gear_ratios.size()));
    const auto set = [&](int row, float ratio, int up, int down) {
        GearRange& r = g.rows[static_cast<std::size_t>(row)];
        r.stock = thousandths(ratio);
        r.lo = r.stock + (adjustable ? down : 0);
        r.hi = r.stock + (adjustable ? up : 0);
    };
    set(kFinalRow, car.final_ratio, span(8.0f, car.final_ratio, 1.0f), span(2.0f, car.final_ratio, 1.0f));

    const auto& ratio = car.gear_ratios;
    if (car.lowest_ratio > 0.0f) { // a continuously variable gearbox: one row, down towards its other end
        set(0, ratio[0], rounded(ee::div(ee::mul(kThousand, ratio[0]), 8.0f)), span(car.lowest_ratio, ratio[0], 3.0f));
        return g;
    }
    // Every gear goes a third of the way to its neighbours; the first and the last an eighth of itself beyond
    for (int i = 0; i < g.gears; ++i) {
        const auto k = static_cast<std::size_t>(i);
        const int up = i == 0 ? rounded(ee::div(ee::mul(kThousand, ratio[k]), 8.0f)) : span(ratio[k - 1], ratio[k], 3.0f);
        const int down = i == g.gears - 1 ? rounded(ee::div(ee::mul(kThousand, -ratio[k]), 8.0f)) : span(ratio[k + 1], ratio[k], 3.0f);
        set(i, ratio[k], up, down);
    }
    return g;
}

float gear_speed(const CarSpec& car, float rev_limit, int ratio, int final_ratio)
{
    if (ratio == 0 || final_ratio == 0) return 0.0f;
    const auto real = [](int v) { return ee::div(static_cast<float>(v), kThousand); };
    constexpr float kPi = 3.14159274f, kSecondsPerMinute = 60.0f, kSecondsPerHour = 3600.0f, kKmPerMile = 1.6093f;
    const float turns = ee::div(ee::div(ee::div(rev_limit, real(final_ratio)), real(ratio)), kSecondsPerMinute);
    const float metres = ee::mul(ee::mul(2.0f, ee::mul(kPi, turns)), car.front.radius);
    return ee::div(ee::div(ee::mul(kSecondsPerHour, metres), kThousand), kKmPerMile);
}

float reachable_speed(const CarSpec& car, const std::vector<u8>& record)
{
    if (car.gears < 1 || static_cast<std::size_t>(car.gears) > car.gear_ratios.size()) return 0.0f;
    const TunedSpec tuned = tuned_spec(car, record);
    const float torque = ee::mul(ee::div(tuned.torque_tenths, 10.0f), 9.8f); // N·m
    const float top_gear = car.gear_ratios[static_cast<std::size_t>(car.gears - 1)];
    const float pull = ee::div(ee::mul(top_gear, ee::mul(torque, car.final_ratio)), car.front.radius);
    const float left = ee::sub(pull, ee::mul(9.8f, ee::mul(0.015f, tuned.body_weight))); // less the rolling resistance
    // Three dress-up parts cut the drag: a GT WING, record +0x32's part and the FULL AERO body
    float coefficient = car.drag;
    if (record.size() > 0x39 && record[0x39] > 0) coefficient = ee::mul(coefficient, 0.975f);
    if (record.size() > 0x39 && record[0x32] > 0) coefficient = ee::mul(coefficient, 0.975f);
    if (record.size() > 0x39 && record[0x38] > 0) coefficient = ee::mul(coefficient, 0.925f);
    const double drag = 0.6 * static_cast<double>(coefficient) * static_cast<double>(ee::mul(car.height, car.body_width));
    if (left <= 0.0f || drag <= 0.0) return 0.0f;
    const float squared = static_cast<float>(static_cast<double>(left) / drag);
    return ee::div(ee::mul(3600.0f, std::sqrt(squared)), kThousand); // km/h
}

} // namespace txrd2r
