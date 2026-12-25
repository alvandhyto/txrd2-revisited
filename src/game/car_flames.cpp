#include "game/car_flames.hpp"

#include "base/c_random.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

namespace txrd2r {

namespace {

constexpr float kTilt = 5 * std::numbers::pi_v<float> / 180;
constexpr float kWeakestFlash = 0.7f;

struct Key {
    float age, value;
};
struct Layer {
    int life;    // frames
    float speed; // m/s
    std::span<const Key> half, alpha; // half the side in m; 1 = the picture's own
};

constexpr Key kFlameHalf[] = {{0, 0.06f}, {1, 0.05f}, {3, 0.04f}, {5, 0.03f}, {10, 0.005f}};
constexpr Key kFlameAlpha[] = {{0, 0}, {1, 0}, {2, 127 / 128.0f}, {10, 0}};
constexpr Key kFlashHalf[] = {{0, 0.08f}, {1, 0.04f}, {2, 0.08f}};
constexpr Key kFlashAlpha[] = {{0, 178 / 128.0f}, {1, 178 / 128.0f}, {2, 153 / 128.0f}};
constexpr std::array<Layer, kFlameLayers> kLayers{{{10, 1.5f, kFlameHalf, kFlameAlpha}, {2, 1.0f, kFlashHalf, kFlashAlpha}}};

float at_age(std::span<const Key> keys, int age)
{
    const auto t = static_cast<float>(age);
    for (std::size_t i = 1; i < keys.size(); ++i)
        if (t <= keys[i].age)
            return std::lerp(keys[i - 1].value, keys[i].value, (t - keys[i - 1].age) / (keys[i].age - keys[i - 1].age));
    return keys.back().value;
}

} // namespace

float CarFlames::share() { return static_cast<float>(next_random(seed_)) / 32768; }

void CarFlames::frame(bool backfires, float gain)
{
    if (backfires) {
        age_ = 0;
        strength_ = 1 + gain / 3;
        for (std::size_t l = 0; l < kLayers.size(); ++l)
            for (Particle& p : particles_[l]) {
                const float tilt = kTilt * share(), heading = std::numbers::pi_v<float> * (2 * share() - 1);
                const float step = kLayers[l].speed / 60;
                p.moved = {};
                p.step = {-step * std::cos(tilt), 0, step * std::sin(tilt) * std::sin(heading)};
                p.turn = 2 * std::numbers::pi_v<float> * share();
            }
    } else if (age_ >= 0 && age_ < kLayers[0].life) {
        ++age_;
    }
    for (auto& layer : particles_)
        for (Particle& p : layer)
            for (std::size_t j = 0; j < 3; ++j) p.moved[j] += p.step[j];
}

FlameSquares CarFlames::squares() const
{
    FlameSquares out{};
    for (std::size_t l = 0; l < kLayers.size(); ++l) {
        if (age_ < 0 || age_ >= kLayers[l].life) continue;
        const float strength = l == 0 ? strength_ : std::max(1.5f * strength_, kWeakestFlash);
        for (std::size_t tip = 0; tip < kMufflerTips; ++tip)
            out[l][tip] = {particles_[l][tip].moved, strength * at_age(kLayers[l].half, age_), particles_[l][tip].turn};
    }
    return out;
}

void CarFlames::light(LampLevels& levels) const
{
    for (std::size_t l = 0; l < kLayers.size(); ++l) {
        float& level = levels[kFlame + l];
        level = 0;
        if (age_ < 0 || age_ >= kLayers[l].life) continue;
        const float gone = static_cast<float>(age_) / static_cast<float>(kLayers[l].life);
        level = at_age(kLayers[l].alpha, age_) * (1 - gone * gone * gone);
    }
}

} // namespace txrd2r
