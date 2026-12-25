#include "game/car_lamps.hpp"

#include <algorithm>
#include <cmath>

namespace txrd2r {

namespace {

constexpr float kQuick = 0.4f, kSlow = 0.2f; // of full a frame: the headlamps' and side lamps', the others'

// The headlights. (the picture of course.md §9.4)
constexpr float kAhead = 2.0f, kAbove = 0.2f; // m, from the car's origin
constexpr float kStraight = 0.998749f;
struct Throw {
    float down, width, length;
};
constexpr Throw kLow{0.05f, 12, 20}, kHigh{0.07f, 13, 24};
constexpr float kReach[4] = {0.7f, 0.8f, 0.9f, 1.0f}; // by the LIGHT part's level

} // namespace

void CarLamps::frame(u8 lit)
{
    lit_ = lit;
    for (std::size_t i = 0; i < level_.size(); ++i) {
        const float step = i < 3 ? kQuick : kSlow;
        level_[i] = std::clamp(level_[i] + (lit >> i & 1 ? step : -step), 0.0f, 1.0f);
    }
}

LampLevels CarLamps::levels() const
{
    LampLevels out{};
    out[kHeadlamp] = level_[0];
    out[kHighBeam] = level_[1];
    out[kSideLamp] = level_[2];
    out[kTailLamp] = level_[3];
    out[kBrakeLamp] = level_[4];
    out[kBodyBrakeLamp] = lit_ & RaceCar::kBrakeLit ? 1.0f : 0.0f;
    out[kReverseLamp] = level_[5];
    out[kLeftWinker] = level_[6];
    out[kRightWinker] = level_[7];
    // [C: 0x180E20]
    const float head = night_ ? 1.0f : 0.5f, tail = night_ ? 0.6f : 0.5f;
    out[kHeadlampGlow] = head * level_[0];
    out[kHighBeamGlow] = head * level_[1];
    out[kTailLampGlow] = tail * level_[3];
    out[kBrakeLampGlow] = tail * level_[4];
    return out;
}

std::optional<HeadlightBeam> CarLamps::beam(const physics::Mat4& frame) const
{
    if (!(lit_ & (RaceCar::kHeadLit | RaceCar::kHighLit))) return std::nullopt;
    const auto row = [&](int i) {
        const physics::Vec3 v = frame.row(i);
        return Vec3{v.x.v, v.y.v, v.z.v};
    };
    const Vec3 forward = row(0), up = row(1), at = row(3);
    const Throw& t = lit_ & RaceCar::kHighLit ? kHigh : kLow;
    const float reach = kReach[std::clamp(light_level_, 0, 3)];
    HeadlightBeam beam;
    float length = 0;
    for (std::size_t i = 0; i < 3; ++i) {
        beam.eye[i] = at[i] + kAhead * forward[i] + kAbove * up[i];
        beam.way[i] = kStraight * forward[i] - t.down * up[i];
        length += beam.way[i] * beam.way[i];
    }
    for (float& x : beam.way) x /= std::sqrt(length);
    const Vec3 across = row(2); // to the left
    beam.right = {-across[0], -across[1], -across[2]};
    beam.width = t.width * reach;
    beam.length = t.length * reach;
    return beam;
}

CarLight light_over(const CourseAtmosphere& air, bool night, const std::array<float, 3>& ground)
{
    CarLight light;
    light.ambient = air.ambient;
    light.to = {air.to_sun(), {0, 1, 0}, {0, 1, 0}};
    for (std::size_t k = 0; k < 3; ++k) {
        light.colour[0][k] = std::max(0.0f, ground[k] - air.ambient[k]) * air.sunlight[k];
        light.colour[1][k] = air.skylight[k] * (night ? 1 : ground[k]);
    }
    return light;
}

std::array<PartPlace, 2> shadow_places(const PartPlace& body, const std::array<Vec3, 4>& ground, const Vec3& to_sun)
{
    constexpr float kLift = 0.01f, kThickness = 0.01f; // m; and what is left of its height, so that nothing of it lies in one plane [I]
    const auto minus = [](const Vec3& a, const Vec3& b) { return Vec3{a[0] - b[0], a[1] - b[1], a[2] - b[2]}; };
    const auto dot = [](const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const auto length_one = [&dot](Vec3 v) {
        const float l = std::sqrt(dot(v, v));
        if (l > 0) for (float& x : v) x /= l;
        return v;
    };
    const auto across = [&](const Vec3& a, const Vec3& b) {
        const Vec3 n = length_one({a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]});
        return n[1] < 0 ? Vec3{-n[0], -n[1], -n[2]} : n;
    };
    // The plane of the road: the mean of the two triangles that the four places make
    const Vec3 between = minus(ground[0], ground[3]);
    const Vec3 a = across(minus(ground[3], ground[1]), between), b = across(minus(ground[2], ground[0]), between);
    const Vec3 up = length_one({a[0] + b[0], a[1] + b[1], a[2] + b[2]});
    const float height = dot(up, minus(body.at, ground[1]));

    std::array<PartPlace, 2> out;
    // The light goes halfway between its own way and straight down, so the shadow from above is right under the car.
    const std::array<Vec3, 2> ways{Vec3{0, -1, 0}, length_one({-to_sun[0], -to_sun[1] - 1, -to_sun[2]})};
    for (std::size_t s = 0; s < out.size(); ++s) {
        const Vec3& way = ways[s];
        const auto thrown = [&](const Vec3& v, float left) {
            const float off = dot(up, v), far = off / dot(up, way);
            return Vec3{v[0] - far * way[0] + left * off * up[0], v[1] - far * way[1] + left * off * up[1], v[2] - far * way[2] + left * off * up[2]};
        };
        for (std::size_t i = 0; i < 3; ++i) out[s].axes[i] = thrown(body.axes[i], kThickness);
        out[s].at = thrown({0, height, 0}, 0);
        for (std::size_t k = 0; k < 3; ++k) {
            out[s].at[k] += kLift * up[k];
            for (const Vec3& g : ground) out[s].at[k] += 0.25f * g[k];
        }
    }
    return out;
}

float shadow_strength(const Vec3& ground, bool night, int weather)
{
    const bool dull = night || weather != 0;
    return std::clamp(0.587f * ground[0] + 0.114f * ground[1] + 0.29f * ground[2], dull ? 0.7f : 0.5f, dull ? 1.0f : 0.9f);
}

GlowView glow_view(const CourseCamera& camera, const PartPlace& body, float draw_distance)
{
    GlowView from;
    from.far = draw_distance;
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t k = 0; k < 3; ++k) {
            from.eye[i] += (camera.eye[k] - body.at[k]) * body.axes[i][k];
            from.right[i] += camera.right[k] * body.axes[i][k];
            from.up[i] += camera.up[k] * body.axes[i][k];
            from.forward[i] += camera.forward[k] * body.axes[i][k];
        }
    return from;
}

} // namespace txrd2r
