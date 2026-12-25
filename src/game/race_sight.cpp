#include "game/race_sight.hpp"

#include <algorithm>
#include <cmath>

namespace txrd2r {

namespace {

using V = std::array<float, 3>;

constexpr float kJump = 8; // m in a tick: no car drives that fast

V between(const V& a, const V& b, float share)
{
    V out;
    for (std::size_t i = 0; i < 3; ++i) out[i] = std::lerp(a[i], b[i], share);
    return out;
}
float dot(const V& a, const V& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V unit(const V& v, const V& otherwise)
{
    const float n = std::sqrt(dot(v, v));
    if (!(n > 0)) return otherwise;
    return {v[0] / n, v[1] / n, v[2] / n};
}
bool jumped(const V& a, const V& b) { return std::hypot(b[0] - a[0], b[1] - a[1], b[2] - a[2]) > kJump; }

PartPlace between(const PartPlace& a, const PartPlace& b, float share, bool shadow)
{
    PartPlace out = b;
    out.at = between(a.at, b.at, share);
    out.strength = std::lerp(a.strength, b.strength, share);
    for (std::size_t i = 0; i < 3; ++i) {
        out.axes[i] = between(a.axes[i], b.axes[i], share);
        if (!shadow) out.axes[i] = unit(out.axes[i], b.axes[i]); // a shadow's aren't of length one: it is pressed flat
    }
    return out;
}

} // namespace

RaceSight part_way(const RaceSight& from, const RaceSight& to, float share)
{
    RaceSight out = to;
    if (!(share < 1)) return out;
    share = std::max(share, 0.0f);

    if (from.view == to.view && !jumped(from.camera.eye, to.camera.eye)) {
        CourseCamera& c = out.camera;
        c.eye = between(from.camera.eye, to.camera.eye, share);
        c.forward = unit(between(from.camera.forward, to.camera.forward, share), to.camera.forward);
        V right = between(from.camera.right, to.camera.right, share);
        const float off = dot(right, c.forward);
        for (std::size_t i = 0; i < 3; ++i) right[i] -= off * c.forward[i];
        c.right = unit(right, to.camera.right);
        const V &r = c.right, &f = c.forward;
        c.up = {r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0]};
        out.centre = between(from.centre, to.centre, share);
    }
    for (std::size_t n = 0; n < out.cars.size() && n < from.cars.size(); ++n) {
        const RaceSight::Car &a = from.cars[n], &b = to.cars[n];
        if (jumped(a.parts[kBodyPart].at, b.parts[kBodyPart].at)) continue;
        for (std::size_t p = 0; p < kCarParts; ++p)
            out.cars[n].parts[p] = between(a.parts[p], b.parts[p], share, p == kShadowPart || p == kSunShadowPart);
        CarLight& light = out.cars[n].light;
        light.ambient = between(a.light.ambient, b.light.ambient, share);
        for (std::size_t i = 0; i < 3; ++i) {
            light.to[i] = unit(between(a.light.to[i], b.light.to[i], share), b.light.to[i]);
            light.colour[i] = between(a.light.colour[i], b.light.colour[i], share);
        }
    }
    return out;
}

} // namespace txrd2r
