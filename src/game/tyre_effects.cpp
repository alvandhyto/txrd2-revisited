#include "game/tyre_effects.hpp"

#include "base/c_random.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace txrd2r {

namespace {

constexpr float kDegree = std::numbers::pi_v<float> / 180;
constexpr float kKmh = 1 / 3.6f;
constexpr float kFall = 9.8f / 3600; // m per frame, each frame
constexpr int kLoose = 8, kPetals = 5, kLeaves = 6;
constexpr int kMostDirt = 25;

constexpr int kMarkLife = 600, kMarkFades = 180, kMostPrints = 250; // 0x3CCBA0
constexpr float kMarkWidth = 0.2f, kMarkAlpha = 0.5f, kMarksSeen = 50;
constexpr int kSlidBefore = 15, kSlidLongest = 250; // frames of a slide that are drawn

struct Key {
    float age, value;
};
using Track = std::array<Key, 4>; // the last one is repeated

enum class Start : u8 { Point, SquareRim, CircleRim };

struct Look { // 0x3CDD50, 0x3CD100 on
    int picture;
    CourseBlend blend;
    bool stands; // on its place, upright, as wide as it is high; else a square round it that can turn
    std::array<u8, 3> colour; // 128 = 1
    float mass, mass_spread;
    int turning;    // of 256 a frame, at most, either way
    float falls;    // times gravity
    float rises;    // m/s² of what weighs one
    bool drags;
    Start start;
    float across;   // of the rim, m
    float tilt, tilt_spread;   // from the upright, degrees
    float speed, speed_spread; // m/s
    float life, life_spread;   // frames
    Track alpha; // of 128, by age
    Track half;  // m, times its strength; for one that stands all its side
};
constexpr float kNoTrack = -1;

constexpr Track kDustAlpha{{{0, 0}, {10, 229}, {20, 102}, {20, 102}}}, kLooseAlpha{{{0, 0}, {10, 229}, {30, 102}, {40, 51}}};
constexpr Track kDustHalf{{{0, 0.2f}, {5, 0.65f}, {10, 0.75f}, {20, 0.9f}}}, kRearHalf{{{0, 0.5f}, {10, 0.8f}, {30, 1}, {35, 0.5f}}};

constexpr std::array<Look, TyreEffects::kKinds> kLooks{{
    {13, CourseBlend::Mix, false, {128, 128, 128}, 1, 0, 0, 0, 0, false, Start::Point, 0, 1, 45, 0.5f, 0.2f, 60, 20,
     {{{1, 38}, {5, 76}, {50, 102}, {80, 51}}}, {{{0, 0.3f}, {60, 0.5f}, {80, 0.8f}, {80, 0.8f}}}},
    {15, CourseBlend::Add, true, {20, 20, 20}, 10, 5, 0, 1, 0, false, Start::SquareRim, 0.3f, 15, 5, 0.5f, 0, 20, 5,
     {{{0, 0}, {5, 76}, {10, 51}, {10, 51}}}, {{{0, 0.1f}, {3, 0.4f}, {8, 0.8f}, {18, 1.5f}}}},
    {9, CourseBlend::Opaque, false, {50, 50, 50}, 1, 1, 3, 1, 0, false, Start::CircleRim, 1, 30, 0, 4, 2, 80, 0,
     {{{0, 128}, {0, 128}, {0, 128}, {0, 128}}}, {{{kNoTrack, 0.07f}, {0, 0.01f}, {0, 0}, {0, 0}}}},
    {7, CourseBlend::Add, false, {32, 32, 32}, 20, 5, 3, 0.3f, 0, false, Start::CircleRim, 0.7f, 20, 0, 2, 1, 100, 0,
     {{{0, 255}, {0, 255}, {0, 255}, {0, 255}}}, {{{0, 0}, {3, 0.03f}, {100, 0.03f}, {100, 0.03f}}}},
    {6, CourseBlend::Mix, false, {84, 83, 72}, 5, 2, 1, 0, 0.4f, true, Start::SquareRim, 0.6f, 20, 0, 1, 0.5f, 30, 10, kDustAlpha, kDustHalf},
    {6, CourseBlend::Mix, false, {84, 84, 84}, 6, 1, 1, 0, 0.6f, true, Start::SquareRim, 0.6f, 20, 0, 1, 0.5f, 30, 10, kLooseAlpha, kDustHalf},
    {6, CourseBlend::Mix, false, {84, 83, 72}, 6, 1, 1, 0, 0.6f, true, Start::SquareRim, 0.7f, 30, 5, 1.5f, 0.5f, 40, 10, kLooseAlpha, kRearHalf},
    {6, CourseBlend::Mix, false, {84, 84, 84}, 6, 1, 1, 0, 0.6f, true, Start::SquareRim, 0.7f, 30, 5, 1.5f, 0.5f, 40, 10, kLooseAlpha, kRearHalf},
    {6, CourseBlend::Mix, false, {84, 83, 72}, 5, 2, 1, 0, 0.4f, true, Start::SquareRim, 0.6f, 20, 0, 1, 0.5f, 30, 10, kDustAlpha, kDustHalf},
    {4, CourseBlend::Mix, true, {40, 40, 30}, 20, 5, 0, 1, 0, false, Start::SquareRim, 0.2f, 15, 5, 0.5f, 0, 15, 5,
     {{{1, 51}, {20, 25}, {20, 25}, {20, 25}}}, {{{0, 0.4f}, {6, 0.8f}, {15, 1.5f}, {15, 1.5f}}}},
    {5, CourseBlend::Mix, true, {50, 50, 50}, 20, 5, 0, 1, 0, false, Start::SquareRim, 0.2f, 15, 5, 0.5f, 0, 15, 5,
     {{{1, 76}, {5, 127}, {20, 25}, {20, 25}}}, {{{0, 0.4f}, {6, 0.7f}, {15, 1.2f}, {15, 1.2f}}}},
}};

float at_age(const Track& keys, float t)
{
    if (t <= keys.front().age) return keys.front().value;
    for (std::size_t i = 1; i < keys.size(); ++i)
        if (t <= keys[i].age && keys[i].age > keys[i - 1].age)
            return std::lerp(keys[i - 1].value, keys[i].value, (t - keys[i - 1].age) / (keys[i].age - keys[i - 1].age));
    return keys.back().value;
}

// Courses whose loose ground is brown; elsewhere it is grey.
bool brown(int course) { return course == 7 || course == 11; }

float over(float slide, float least, float full) { return slide > least ? std::min(slide / full, 1.0f) : 0.0f; }

} // namespace

bool TyreEffects::is_road(int surface) { return surface != 1 && surface != 2 && surface != kLoose; } // 0x375F00

float TyreEffects::share() { return static_cast<float>(next_random(seed_)) / 32768; }

// How big it gets: `of`, but by chance down to `part` of that; most of the time exactly `part` when that is less.
float TyreEffects::strength(float part, float of)
{
    const auto draw = [&] { return std::lerp(part * of, of, share()); };
    return draw() > part ? draw() : part;
}

int TyreEffects::emit(Emitter& e, Kind kind, float rate, float strength, const Vec3& at)
{
    if (rate <= 0) return 0;
    e.due += rate;
    const int count = static_cast<int>(e.due);
    e.due -= static_cast<float>(count);
    const Look& look = kLooks[kind];
    for (int i = 0; i < count; ++i) {
        Particle& p = e.left.emplace_back();
        p.at = at;
        p.life = static_cast<int>(about(look.life, look.life_spread));
        if (look.start == Start::SquareRim) { // 0x378490
            const int side = next_random(seed_) & 3;
            const std::size_t fixed = side & 1 ? 2 : 0;
            p.at[fixed] += look.across / 2 * (side & 2 ? -1.0f : 1.0f);
            p.at[2 - fixed] += about(0, look.across / 2);
        } else if (look.start == Start::CircleRim) { // 0x377F40
            const float turn = 360 * kDegree * share();
            p.at[0] += look.across / 2 * std::sin(turn);
            p.at[2] += look.across / 2 * std::cos(turn);
        }
        const float tilt = std::fabs(about(look.tilt, look.tilt_spread)) * kDegree, heading = 360 * kDegree * share();
        const float step = about(look.speed, look.speed_spread) / 60;
        p.step = {step * std::sin(tilt) * std::cos(heading), step * std::cos(tilt), step * std::sin(tilt) * std::sin(heading)};
        p.mass = about(look.mass, look.mass_spread);
        p.strength = strength;
        if (look.half[0].age == kNoTrack) p.half = about(look.half[0].value, look.half[1].value);
        p.turn = static_cast<int>(256 * share());
        p.turning = static_cast<int>(about(0, static_cast<float>(look.turning)));
    }
    return count;
}

void TyreEffects::blow(Particle& p, Kind kind) // 0x378B90
{
    const Look& look = kLooks[kind];
    const Vec3 was = p.step;
    p.step[1] -= look.falls * kFall;
    if (look.rises > 0) p.step[1] += look.rises * std::clamp(kFall / p.mass, 0.0f, 0.05f);
    if (look.drags) {
        const float speed = std::hypot(was[0], was[1], was[2]);
        const float held = std::min(std::max(0.5f + about(0, 0.3f), 0.0f) * speed / p.mass, speed);
        for (std::size_t k = 0; k < 3; ++k) p.step[k] -= held * was[k];
    }
}

void TyreEffects::throw_dry(const std::array<Tyre, 4>& tyres, const Setting& setting) // 0x374640
{
    const float kept = setting.mudflaps ? 0.7f : 1.0f;
    const Kind loose = brown(setting.course) ? LooseDust : OtherLooseDust;
    float sum = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        const Tyre& t = tyres[i];
        const float slide = over(t.slide, 40 * kKmh, 15), m = std::min(slide, std::min(std::fabs(t.spin) / 120, 1.0f));
        sum += m;
        const Vec3 at{t.place[0], t.place[1] + t.gap, t.place[2]};
        const bool road = is_road(t.surface);
        if (t.on_ground && road && slide > 0 && setting.smoke > 0) {
            Emitter& e = from(i, Smoke);
            const int count = emit(e, Smoke, (0.5f + slide / 6) * std::max(setting.smoke, 1.0f), 1.3f, at);
            for (std::size_t n = e.left.size() - static_cast<std::size_t>(count); n < e.left.size(); ++n) e.left[n].alpha = std::min(setting.smoke, 1.0f);
        }
        if (t.on_ground && t.surface == kLoose) {
            emit(from(i, loose), loose, 0.41667f * m * kept, strength(0.8f, m), at);
            dirt_[i] = std::min(dirt_[i] + 1, kMostDirt);
        } else if (t.on_ground && !road) {
            emit(from(i, Dust), Dust, 0.7f * m * kept, strength(0.5f, m), at);
        } else if (dirt_[i] > 0) {
            dirt_[i] = std::max(dirt_[i] - 1 - emit(from(i, loose), loose, 0.16667f * m * kept, strength(0.8f, m), at), 0);
        }
    }
    const Tyre &left = tyres[2], &right = tyres[3];
    if (setting.ghost || !left.on_ground || !right.on_ground || left.surface != kLoose || right.surface != kLoose) return;
    const float m = sum / 4, along = share();
    Vec3 at;
    for (std::size_t k = 0; k < 3; ++k) at[k] = std::lerp(left.place[k], right.place[k], along);
    at[1] += (left.gap + right.gap) / 2;
    const Kind kind = brown(setting.course) ? RearDust : OtherRearDust;
    emit(from(kRear, kind), kind, 0.8f * 0.41667f * m * kept, strength(0.8f, m), at);
}

void TyreEffects::throw_wet(const std::array<Tyre, 4>& tyres, const Setting& setting) // 0x373CA0
{
    const float kept = setting.mudflaps ? 0.7f : 1.0f;
    const Kind loose = brown(setting.course) ? MuddySpray : OtherMuddySpray;
    for (std::size_t i = 0; i < 4; ++i) {
        const Tyre& t = tyres[i];
        const float m = std::min(over(t.slide, 5 * kKmh, 10), std::min(std::fabs(t.spin) / 50, 1.0f));
        const Vec3 at{t.place[0], t.place[1] + t.gap, t.place[2]};
        const bool road = is_road(t.surface);
        if (t.on_ground && road) emit(from(i, Spray), Spray, m * kept, strength(1, m), at);
        if (t.on_ground && t.surface == kLoose) {
            emit(from(i, loose), loose, m * kept, strength(0.7f, m), at);
            dirt_[i] = std::min(dirt_[i] + 1, kMostDirt);
        } else if (t.on_ground && !road) {
            emit(from(i, MuddySpray), MuddySpray, m * kept, strength(0.5f, m), at);
        } else if (dirt_[i] > 0) {
            dirt_[i] = std::max(dirt_[i] - 1 - emit(from(i, loose), loose, 0.08333f * m * kept, strength(0.7f, m), at), 0);
        }
    }
}

void TyreEffects::throw_plants(const std::array<Tyre, 4>& tyres, const Setting& setting) // 0x373A00, 0x373750
{
    const float kept = setting.mudflaps ? 0.7f : 1.0f;
    for (std::size_t i = 0; i < 4; ++i) {
        const Tyre& t = tyres[i];
        if (!t.on_ground) continue;
        const float spin = std::fabs(t.spin);
        if (t.surface == kLeaves) emit(from(i, Leaf), Leaf, 0.25f * std::clamp((spin - 15) / 15, 0.0f, 1.0f) * kept, 1, t.place);
        if (t.surface == kPetals) emit(from(i, Petal), Petal, 0.83333f * std::clamp((spin - 20) / 20, 0.0f, 1.0f) * kept, 0.7f, t.place);
    }
}

void TyreEffects::mark(const std::array<Tyre, 4>& tyres) // 0x373390, 0x37C880
{
    for (std::size_t i = 0; i < 4; ++i) {
        const Tyre& t = tyres[i];
        Trail& trail = trails_[i];
        bool draws = false;
        if (t.on_ground && is_road(t.surface) && t.slide > 30 * kKmh) {
            draws = trail.slid >= kSlidBefore && trail.slid <= kSlidLongest;
            trail.slid = std::min(trail.slid + 1, 2 * kSlidLongest);
        } else {
            trail.slid = 0;
        }
        if (draws && trail.prints.size() < static_cast<std::size_t>(kMostPrints))
            trail.prints.push_back({t.place, kMarkLife, trail.drawing && !trail.prints.empty()});
        trail.drawing = draws;
    }
}

void TyreEffects::frame(const std::array<Tyre, 4>& tyres, const Setting& setting)
{
    for (Emitter& e : emitters_) std::erase_if(e.left, [](const Particle& p) { return p.age >= p.life; });
    for (Trail& t : trails_) {
        for (Print& p : t.prints) --p.life;
        while (!t.prints.empty() && t.prints.front().life <= 0) t.prints.pop_front();
        if (!t.prints.empty()) t.prints.front().goes_on = false;
    }
    if (dry(setting.weather)) {
        throw_dry(tyres, setting);
        if (setting.weather == 0) throw_plants(tyres, setting);
        if (!setting.ghost) mark(tyres);
    } else {
        throw_wet(tyres, setting);
    }
    for (std::size_t i = 0; i < emitters_.size(); ++i)
        for (Particle& p : emitters_[i].left) {
            blow(p, static_cast<Kind>(i % kKinds));
            for (std::size_t k = 0; k < 3; ++k) p.at[k] += p.step[k];
            p.turn += p.turning;
            ++p.age;
        }
}

std::vector<std::vector<TyreEffects::Puff>> TyreEffects::puffs(float ago) const
{
    std::vector<std::vector<Puff>> out;
    for (std::size_t i = 0; i < emitters_.size(); ++i) {
        const Kind kind = static_cast<Kind>(i % kKinds);
        const Look& look = kLooks[kind];
        std::vector<Puff> cloud;
        for (const Particle& p : emitters_[i].left) {
            const float age = static_cast<float>(p.age - 1) - ago;
            if (age < 0) continue; // it wasn't there yet
            const float gone = age / static_cast<float>(p.life);
            const Vec3 at{p.at[0] - ago * p.step[0], p.at[1] - ago * p.step[1], p.at[2] - ago * p.step[2]};
            const float half = look.half[0].age == kNoTrack ? p.half : p.strength * at_age(look.half, age);
            const float turn = (static_cast<float>(p.turn) - ago * static_cast<float>(p.turning)) * 360 / 256 * kDegree;
            cloud.push_back({at, half, turn, p.alpha * at_age(look.alpha, age) / 128 * (1 - gone * gone * gone), kind});
        }
        if (!cloud.empty()) out.push_back(std::move(cloud));
    }
    return out;
}

std::vector<TyreEffects::Mark> TyreEffects::marks() const // 0x37C3B0
{
    std::vector<Mark> out;
    const auto alpha = [](const Print& p) { return kMarkAlpha * static_cast<float>(std::min(p.life, kMarkFades)) / kMarkFades; };
    for (const Trail& t : trails_)
        for (std::size_t i = 1; i < t.prints.size(); ++i)
            if (t.prints[i].goes_on) out.push_back({t.prints[i - 1].at, t.prints[i].at, alpha(t.prints[i - 1]), alpha(t.prints[i])});
    return out;
}

CourseEffects effects_seen(std::span<const TyreEffects* const> cars, const CourseCamera& camera, float ago)
{
    struct Cloud {
        float depth;
        std::vector<TyreEffects::Puff> puffs;
    };
    const auto depth_of = [&](const Vec3& at) {
        float depth = 0;
        for (std::size_t k = 0; k < 3; ++k) depth += (at[k] - camera.eye[k]) * camera.forward[k];
        return depth;
    };
    std::vector<Cloud> clouds;
    CourseEffects out;
    CourseEffects::Batch marks{-1, CourseBlend::Mix, 0, 0};
    for (const TyreEffects* car : cars) {
        for (const auto& m : car->marks()) {
            const float a = depth_of(m.from), b = depth_of(m.to); // 0x37C2B0
            if ((a < 0 && b < 0) || (a > kMarksSeen && b > kMarksSeen)) continue;
            const float x = m.to[0] - m.from[0], z = m.to[2] - m.from[2], length = std::hypot(x, z);
            if (length == 0) continue;
            const float side_x = z / length * kMarkWidth / 2, side_z = -x / length * kMarkWidth / 2;
            for (const int corner : {0, 1, 2, 1, 2, 3}) {
                const Vec3& at = corner & 2 ? m.to : m.from;
                const float s = corner & 1 ? 1.0f : -1.0f;
                const float alpha = corner & 2 ? m.alpha_to : m.alpha_from;
                out.vertices.push_back({{at[0] + s * side_x, at[1], at[2] + s * side_z}, {0, 0}, {0, 0, 0, static_cast<u8>(std::lround(128 * alpha))}});
            }
        }
        for (auto& puffs : car->puffs(ago)) {
            Vec3 low = puffs.front().at, high = low;
            for (const auto& p : puffs)
                for (std::size_t k = 0; k < 3; ++k) {
                    low[k] = std::min(low[k], p.at[k]);
                    high[k] = std::max(high[k], p.at[k]);
                }
            const Vec3 middle{(low[0] + high[0]) / 2, (low[1] + high[1]) / 2, (low[2] + high[2]) / 2};
            // Leaves are solid: they come before what is see-through.
            const bool solid = kLooks[puffs.front().kind].blend == CourseBlend::Opaque;
            clouds.push_back({solid ? 1e9f : depth_of(middle), std::move(puffs)});
        }
    }
    marks.count = static_cast<u32>(out.vertices.size());
    if (marks.count > 0) out.batches.push_back(marks);
    std::ranges::stable_sort(clouds, std::greater{}, &Cloud::depth);

    for (const Cloud& cloud : clouds) {
        const Look& look = kLooks[cloud.puffs.front().kind];
        CourseEffects::Batch batch{look.picture, look.blend, static_cast<u32>(out.vertices.size()), 0};
        for (const auto& p : cloud.puffs) {
            const float s = p.half * std::sin(p.turn), c = p.half * std::cos(p.turn);
            for (const int corner : {0, 1, 2, 1, 2, 3}) { // the picture's across goes along (−c, s), its down along (s, c)
                const float u = corner & 1 ? 1.0f : -1.0f, v = corner & 2 ? 1.0f : -1.0f;
                const float across = look.stands ? -u * p.half / 2 : v * s - u * c, up = look.stands ? (1 - v) / 2 * p.half : v * c + u * s;
                CourseVertex& to = out.vertices.emplace_back();
                for (std::size_t k = 0; k < 3; ++k) to.pos[k] = p.at[k] + across * camera.right[k] + up * camera.up[k];
                to.uv = {(u + 1) / 2, (v + 1) / 2};
                to.rgba = {look.colour[0], look.colour[1], look.colour[2], static_cast<u8>(std::lround(std::min(128 * p.alpha, 255.0f)))};
            }
        }
        batch.count = static_cast<u32>(out.vertices.size()) - batch.first;
        out.batches.push_back(batch);
    }
    return out;
}

} // namespace txrd2r
