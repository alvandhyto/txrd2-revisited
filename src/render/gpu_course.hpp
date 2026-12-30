// Draws a course (course_scene.hpp) with SDL_GPU, in the game's order (docs/formats/course.md §9.1).
#pragma once

#include "base/bytes.hpp"
#include "formats/course.hpp"
#include "render/graphics.hpp"

#include <array>
#include <functional>
#include <memory>
#include <span>

struct SDL_GPUCommandBuffer;
struct SDL_GPUDevice;
struct SDL_GPURenderPass;
struct SDL_GPUTexture;

namespace txrd2r {

struct CourseEffects;
struct CourseScene;
struct CourseVertex;

// Where a picture of the course is taken from. The axes have length 1 and stand upright on each other.
struct CourseCamera {
    static constexpr float kNear = 0.5f, kFar = 10000.0f;

    Vec3 eye{}, right{1, 0, 0}, up{0, 1, 0}, forward{0, 0, 1};
    // 55.0° across and 43.5° high in a race (course.md §9.2): the distance at which half the picture is 1 wide, and 1 high
    float focal_x = 1.9209f, focal_y = 2.5040f;
    bool mirrored = false; // `right` is the other way round
    float tilt = 0;        // radians its up is turned to the left; `right` and `up` have it in them already
    float across = 640;    // how wide the picture is in the game's pixels, of which it is 448 high

    // The same view with more at both sides, for a picture `times` as wide.
    CourseCamera widened(float times) const;

    // `heading` counts from +z towards +x, `pitch` up; radians.
    static CourseCamera looking(const Vec3& eye, float heading, float pitch);
};

// Where the headlights of a car shine: from `eye` along `way`, `width` and `length` metres, held in its axes of length 1.
// docs/formats/course.md §9.4.
struct HeadlightBeam {
    Vec3 eye{}, way{0, 0, 1}, right{1, 0, 0};
    float width = 12, length = 20;
};

class GpuCourseRenderer {
public:
    // nullptr if the device can't run it.
    static std::unique_ptr<GpuCourseRenderer> create(SDL_GPUDevice* device, const Graphics& graphics = {});
    ~GpuCourseRenderer();
    GpuCourseRenderer(const GpuCourseRenderer&) = delete;
    GpuCourseRenderer& operator=(const GpuCourseRenderer&) = delete;

    bool set_scene(const CourseScene& scene);
    // Draws a width × height picture and returns it (alpha 1), valid until the next draw; nullptr on failure. `cars` adds
    // to the same pass, with the depth of the course.
    using Cars = std::function<void(SDL_GPUCommandBuffer*, SDL_GPURenderPass*)>;
    SDL_GPUTexture* draw(const CourseCamera& camera, u32 width, u32 height, const Cars& cars = {}, const HeadlightBeam* beam = nullptr);

    // What a car reflects there, seen from `camera`: a small square picture, valid until the next one (docs/specs/race_camera.md §6).
    SDL_GPUTexture* draw_reflection(const CourseCamera& camera);
    // What the driver's mirror shows, `width` pixels wide and a quarter of it high; the same (§7).
    SDL_GPUTexture* draw_mirror(const CourseCamera& camera, u32 width, const Cars& cars = {});

    // What the tyres do for the pictures that follow, turned to their camera (game/tyre_effects.hpp), in the main picture and in the
    // mirror: the marks under the cars, the rest over them.
    void set_effects(const CourseEffects& effects);
    void point_at(int gate); // shows the arrow of that gate of the way through the posts; -1: none

    bool people = true; // spectators
    std::array<float, 4> covered{}; // left, top, width, height in the game's pixels: no sun is drawn while it stands there (the mirror)

    struct Impl;

private:
    explicit GpuCourseRenderer(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

} // namespace txrd2r
