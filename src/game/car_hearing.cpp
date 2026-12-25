#include "game/car_hearing.hpp"

#include "game/engine_sound.hpp"

#include <algorithm>
#include <cmath>

namespace txrd2r {

namespace {

using Vec3 = Listener::Vec3;

constexpr float kNear = 4, kFade = 128;   // m: as loud as can be up to the first, silent the second further on
constexpr float kSoundSpeed = 170;        // m/s, half of the real one
constexpr float kFrames = 60;
constexpr int kBendRange = 8192, kMostVolume = 127, kMiddle = 64;

float dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 minus(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 cross(const Vec3& a, const Vec3& b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

} // namespace

Hearing hear_car(const Listener& from, const Vec3& place, const Vec3& velocity)
{
    Vec3 way = minus(place, from.eye); // to the car
    const float distance = std::sqrt(dot(way, way));
    if (!(distance > 0)) return {};    // the original divides by it
    for (float& v : way) v /= distance;

    Hearing h;
    const float near = std::clamp(1 - (distance - kNear) / kFade, 0.0f, 1.0f);
    float share = near * near;
    if (dot(way, from.forward) < 0) share *= share; // behind the camera (0x1CC370)
    h.volume = static_cast<int>(kMostVolume * share);

    const float side = dot(cross(way, from.forward), from.up); // 0x1CC250
    h.pan = std::min(static_cast<int>(kMiddle + kMiddle * side), 127) - kMiddle;

    // 0x1CC050: how fast the car comes to the listener, and the listener to it.
    Vec3 step = minus(from.eye, from.eye_before);
    for (float& v : step) v *= kFrames;
    const float car = -dot(velocity, way), listener = dot(step, way);
    const float higher = (kSoundSpeed + listener) / (kSoundSpeed - car);
    h.bend = static_cast<int>(std::clamp(kBendRange * higher - kBendRange, -1.0f * kBendRange, kBendRange - 1.0f));
    return h;
}

int Hearing::loud(int v) const { return std::clamp(v * volume / kMostVolume, 0, kMostVolume); }

SoundNote Hearing::of(SoundNote n) const
{
    n.volume = loud(n.volume);
    if (n.of_set) n.channel = loud(n.channel);
    n.bend = std::clamp(n.bend + bend, 0, 2 * kBendRange - 1);
    n.pan = std::clamp(n.pan + pan, 0, 127);
    return n;
}

} // namespace txrd2r
