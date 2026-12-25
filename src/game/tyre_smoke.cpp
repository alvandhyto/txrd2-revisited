#include "game/tyre_smoke.hpp"

#include "base/c_random.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace txrd2r {

namespace {

constexpr float kDegree = std::numbers::pi_v<float> / 180;
constexpr float kLeastSlide = 40 / 3.6f, kFullSlide = 15; // m/s
constexpr float kStrength = 1.3f;

struct Key {
    float age, value;
};
constexpr std::array<Key, 3> kHalf{{{0, 0.3f}, {60, 0.5f}, {80, 0.8f}}};
constexpr std::array<Key, 4> kAlpha{{{1, 38 / 128.0f}, {5, 76 / 128.0f}, {50, 102 / 128.0f}, {80, 51 / 128.0f}}};

float at_age(std::span<const Key> keys, float t)
{
    if (t <= keys.front().age) return keys.front().value;
    for (std::size_t i = 1; i < keys.size(); ++i)
        if (t <= keys[i].age)
            return std::lerp(keys[i - 1].value, keys[i].value, (t - keys[i - 1].age) / (keys[i].age - keys[i - 1].age));
    return keys.back().value;
}

} // namespace

bool TyreSmoke::smokes_on(int surface) { return surface != 1 && surface != 2 && surface != 8; } // 0x375F00

float TyreSmoke::share() { return static_cast<float>(next_random(seed_)) / 32768; }

TyreSmoke::Particle TyreSmoke::leave(const Vec3& at)
{
    const auto about = [this](float middle, float spread) { return middle + spread * (2 * share() - 1); };
    Particle p;
    p.at = at;
    p.life = static_cast<int>(about(60, 20));
    const float tilt = std::fabs(about(1, 45)) * kDegree, heading = 360 * kDegree * share();
    const float step = about(0.5f, 0.2f) / 60;
    p.step = {step * std::sin(tilt) * std::cos(heading), step * std::cos(tilt), step * std::sin(tilt) * std::sin(heading)};
    p.turn = 360 * kDegree * share();
    return p;
}

void TyreSmoke::frame(const std::array<Tyre, 4>& tyres)
{
    for (std::size_t i = 0; i < 4; ++i) {
        auto& left = particles_[i];
        std::erase_if(left, [](const Particle& p) { return p.age >= p.life; });
        if (tyres[i].on_ground && tyres[i].slide > kLeastSlide) {
            due_[i] += 0.5f + std::min(tyres[i].slide / kFullSlide, 1.0f) / 6;
            for (; due_[i] >= 1; --due_[i]) left.push_back(leave(tyres[i].at));
        }
        for (Particle& p : left) {
            for (std::size_t k = 0; k < 3; ++k) p.at[k] += p.step[k];
            ++p.age;
        }
    }
}

std::array<std::vector<TyreSmoke::Puff>, 4> TyreSmoke::puffs(float ago) const
{
    std::array<std::vector<Puff>, 4> out;
    for (std::size_t i = 0; i < 4; ++i)
        for (const Particle& p : particles_[i]) {
            const float age = static_cast<float>(p.age - 1) - ago;
            if (age < 0) continue; // it wasn't there yet
            const float gone = age / static_cast<float>(p.life);
            const Vec3 at{p.at[0] - ago * p.step[0], p.at[1] - ago * p.step[1], p.at[2] - ago * p.step[2]};
            out[i].push_back({at, kStrength * at_age(kHalf, age), p.turn, at_age(kAlpha, age) * (1 - gone * gone * gone)});
        }
    return out;
}

std::vector<CourseVertex> smoke_triangles(std::span<const TyreSmoke* const> cars, const CourseCamera& camera, float ago)
{
    struct Cloud {
        float depth;
        std::vector<TyreSmoke::Puff> puffs;
    };
    std::vector<Cloud> clouds;
    std::size_t count = 0;
    for (const TyreSmoke* car : cars)
        for (auto& puffs : car->puffs(ago)) {
            if (puffs.empty()) continue;
            Vec3 low = puffs.front().at, high = low;
            for (const auto& p : puffs)
                for (std::size_t k = 0; k < 3; ++k) {
                    low[k] = std::min(low[k], p.at[k]);
                    high[k] = std::max(high[k], p.at[k]);
                }
            float depth = 0;
            for (std::size_t k = 0; k < 3; ++k) depth += ((low[k] + high[k]) / 2 - camera.eye[k]) * camera.forward[k];
            count += puffs.size();
            clouds.push_back({depth, std::move(puffs)});
        }
    std::ranges::stable_sort(clouds, std::greater{}, &Cloud::depth);

    std::vector<CourseVertex> out;
    out.reserve(6 * count);
    for (const Cloud& cloud : clouds)
        for (const auto& p : cloud.puffs) {
            const float s = p.half * std::sin(p.turn), c = p.half * std::cos(p.turn);
            for (const int corner : {0, 1, 2, 1, 2, 3}) { // the picture's across goes along (−c, s), its down along (s, c)
                const float u = corner & 1 ? 1.0f : -1.0f, v = corner & 2 ? 1.0f : -1.0f;
                CourseVertex& to = out.emplace_back();
                for (std::size_t k = 0; k < 3; ++k) to.pos[k] = p.at[k] + (v * s - u * c) * camera.right[k] + (v * c + u * s) * camera.up[k];
                to.uv = {(u + 1) / 2, (v + 1) / 2};
                to.rgba = {128, 128, 128, static_cast<u8>(std::lround(128 * p.alpha))};
            }
        }
    return out;
}

} // namespace txrd2r
