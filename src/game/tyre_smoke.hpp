// The smoke of a car's sliding tyres (docs/specs/race_effects.md §3).
#pragma once

#include "render/course_scene.hpp"
#include "render/gpu_course.hpp"

#include <array>
#include <span>
#include <vector>

namespace txrd2r {

class TyreSmoke {
public:
    struct Tyre {
        bool on_ground = false; // on a kind of ground that smokes
        float slide = 0;        // over it, m/s
        Vec3 at{};              // where it touches it
    };
    struct Puff { // a square that faces the camera
        Vec3 at{};
        float half = 0, turn = 0, alpha = 0; // half its side in m; radians; 1 = the picture's own
    };

    explicit TyreSmoke(u32 seed = 1) : seed_(seed) {}

    static bool smokes_in(int weather) { return weather == 0 || weather == 3; }
    static bool smokes_on(int surface);

    // Once a frame, after the car has moved. (0x374640, 0x37D750)
    void frame(const std::array<Tyre, 4>& tyres);
    // What each tyre has left behind, oldest first; `ago`: that part of a frame earlier, 0 to 1.
    std::array<std::vector<Puff>, 4> puffs(float ago = 0) const;

private:
    struct Particle {
        Vec3 at{}, step{}; // of the course; a frame's part of its way
        float turn = 0;
        int age = 0, life = 0; // frames; the age counts the frames it has been shown
    };
    float share(); // 0 to 1, by chance
    Particle leave(const Vec3& at);

    u32 seed_;
    std::array<float, 4> due_{}; // puffs, the part of one that is left over
    std::array<std::vector<Particle>, 4> particles_;
};

// The squares as `camera` sees them, for GpuCourseRenderer::set_smoke(): the tyre whose smoke is farthest comes first.
std::vector<CourseVertex> smoke_triangles(std::span<const TyreSmoke* const> cars, const CourseCamera& camera, float ago = 0);

} // namespace txrd2r
