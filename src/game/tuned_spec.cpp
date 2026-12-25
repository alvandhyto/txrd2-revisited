#include "game/tuned_spec.hpp"

#include "formats/car_db.hpp"
#include "game/car_setup.hpp"

#include <algorithm>
#include <cstddef>

namespace txrd2r {

using ee::Real;

TunedSpec stock_spec(const CarSpec& car)
{
    return {static_cast<float>(car.weight), car.power, car.power_rpm, ee::add(ee::mul(10.0f, car.torque), 0.5f), car.torque_rpm,
            car.body_weight, car.engines[0].rev_limit};
}

// `graph`, when given, gets the curve behind the values, with its peak moved by `shift`.
static TunedSpec tune(const CarSpec& car, const std::vector<u8>& r, int shift, TunedCurve* graph)
{
    TunedSpec out = stock_spec(car);
    if (r.size() < 0xD8 || (r[0xC4] == 2 && !graph)) return out;

    const FittedCar fitted = fit_parts(car, r);
    const Real two = 2.0f, g = 9.8f;
    if (out.weight != 0.0f) {
        out.body_weight = fitted.body_weight.v;
        out.weight = ((fitted.body_weight + two * fitted.wheel_weight[0]) + two * fitted.wheel_weight[1]).v;
    }
    out.rev_limit = fitted.engine->rev_limit;
    if (out.power < 1.0f) return out;

    TorqueCurve curve = move_peak(fitted.curve, fitted.torque, out.rev_limit, 0).torque;
    for (Real& t : curve) t = t / fitted.torque;
    const MovedCurve shown = move_peak(curve, fitted.torque, out.rev_limit, shift);
    const Real torque = fitted.torque / g;
    out.power = shown.power.v;
    out.power_rpm = shown.power_rpm.v;
    out.torque_tenths = (Real(10.0f) * torque).v;
    out.torque_rpm = shown.torque_rpm.v;
    if (graph) {
        for (int i = 0; i < shown.count; ++i) {
            const auto k = static_cast<std::size_t>(i);
            graph->points.push_back({400.0f * static_cast<float>(i + 1), (shown.torque[k] / g).v, shown.horsepower[k].v});
        }
        graph->rev_limit = out.rev_limit;
        graph->torque = torque.v;
        graph->torque_rpm = shown.torque_rpm.v;
        graph->power = shown.power.v;
    }
    return out;
}

TunedSpec tuned_spec(const CarSpec& car, const std::vector<u8>& record)
{
    return tune(car, record, record.size() > 0x6B ? static_cast<signed char>(record[0x6B]) : 0, nullptr);
}

TunedCurve tuned_curve(const CarSpec& car, const std::vector<u8>& record, int shift)
{
    TunedCurve graph;
    tune(car, record, shift, &graph);
    return graph;
}

CurvePoint curve_at(const std::vector<CurvePoint>& p, float t)
{
    if (p.size() < 3) return p.empty() ? CurvePoint{} : p.back();
    const std::size_t last = p.size() - 1;
    const float along = std::clamp(t, 0.0f, 1.0f) * static_cast<float>(last);
    const std::size_t i = std::min(static_cast<std::size_t>(along), last - 1);
    const float u = along - static_cast<float>(i);
    const auto blend = [&](float CurvePoint::* m) {
        const float b = p[i].*m, c = p[i + 1].*m;
        if (i == 0) { // the first and the last stretch are parabolas through their nearest three points
            const float d = p[2].*m;
            return b + 0.5f * u * ((-3 * b + 4 * c - d) + u * (b - 2 * c + d));
        }
        const float a = p[i - 1].*m;
        if (i == last - 1) return b + 0.5f * u * ((c - a) + u * (a - 2 * b + c));
        const float d = p[i + 2].*m; // Catmull-Rom between them
        return b + 0.5f * u * ((c - a) + u * ((2 * a - 5 * b + 4 * c - d) + u * (3 * b - a - 3 * c + d)));
    };
    return {blend(&CurvePoint::rpm), blend(&CurvePoint::torque), blend(&CurvePoint::power)};
}

} // namespace txrd2r
