// What a car's tyres throw up and leave behind: smoke, dust, spray, leaves, petals and marks (docs/specs/race_effects.md §3 to §5).
#pragma once

#include "render/course_scene.hpp"
#include "render/gpu_course.hpp"

#include <array>
#include <deque>
#include <span>
#include <vector>

namespace txrd2r {

class TyreEffects {
public:
    enum Kind : u8 { Smoke, Spray, Leaf, Petal, LooseDust, OtherLooseDust, RearDust, OtherRearDust, Dust, MuddySpray, OtherMuddySpray, kKinds };

    struct Tyre {
        bool on_ground = false;
        int surface = 0;           // the kind of ground (docs/specs/course_ground.md §3)
        float slide = 0, spin = 0; // m/s over the ground; rad/s
        Vec3 place{};              // where it touches the ground, as the course gives it
        float gap = 0;             // what the picture lowers it by
    };
    struct Setting {
        int course = 0; // its row of the table
        int weather = 0;
        bool mudflaps = false; // they keep some of it down
        bool ghost = false;    // it leaves no marks
        float smoke = 1;       // times the original's (docs/dev/APP.md "Graphics settings"): less is thinner, more is more of it
    };
    struct Puff { // a square that faces the camera
        Vec3 at{};
        float half = 0, turn = 0, alpha = 0; // half its side in m; radians; 1 = the picture's own
        Kind kind = Smoke;
    };
    struct Mark { // a piece of one, between two frames; flat on the road
        Vec3 from{}, to{};
        float alpha_from = 0, alpha_to = 0;
    };

    explicit TyreEffects(u32 seed = 1) : seed_(seed) {}

    static bool dry(int weather) { return weather == 0 || weather == 3; } // smoke, dust and marks; the others: spray
    static bool is_road(int surface);

    // Once a frame, after the car has moved. (0x374640, 0x373CA0, 0x373A00, 0x373750, 0x373390, 0x37D750)
    void frame(const std::array<Tyre, 4>& tyres, const Setting& setting);
    // Everything in the air, by where it comes from and oldest first; `ago`: that part of a frame earlier, 0 to 1.
    std::vector<std::vector<Puff>> puffs(float ago = 0) const;
    std::vector<Mark> marks() const;

private:
    struct Particle {
        Vec3 at{}, step{}; // of the course; the way of its last frame
        float mass = 1, half = 0, strength = 1, alpha = 1;
        int turn = 0, turning = 0; // of 256
        int age = 0, life = 0;     // frames; the age counts the frames it has been shown
    };
    struct Emitter {
        float due = 0; // puffs, the part of one that is left over
        std::vector<Particle> left;
    };
    struct Print {
        Vec3 at{};
        int life = 0;
        bool goes_on = false; // from the one before
    };
    struct Trail {
        int slid = 0; // frames
        bool drawing = false;
        std::deque<Print> prints; // oldest first
    };

    float share(); // 0 to 1, by chance
    float about(float middle, float spread) { return middle + spread * (2 * share() - 1); }
    float strength(float part, float of);
    Emitter& from(std::size_t place, Kind kind) { return emitters_[place * kKinds + kind]; }
    int emit(Emitter& e, Kind kind, float rate, float strength, const Vec3& at);
    void blow(Particle& p, Kind kind);
    void throw_dry(const std::array<Tyre, 4>& tyres, const Setting& setting);
    void throw_wet(const std::array<Tyre, 4>& tyres, const Setting& setting);
    void throw_plants(const std::array<Tyre, 4>& tyres, const Setting& setting);
    void mark(const std::array<Tyre, 4>& tyres);

    static constexpr std::size_t kRear = 4; // the place between the rear wheels, after the four wheels
    u32 seed_;
    std::array<Emitter, (kRear + 1) * kKinds> emitters_;
    std::array<int, 4> dirt_{}; // what a wheel has picked up from loose ground
    std::array<Trail, 4> trails_;
};

// All of it as `camera` sees it, for GpuCourseRenderer::set_effects(): marks, leaves, then the rest, farthest first.
CourseEffects effects_seen(std::span<const TyreEffects* const> cars, const CourseCamera& camera, float ago = 0);

} // namespace txrd2r
