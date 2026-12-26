// The dealer car on the GPU (SDL_GPU: Vulkan, Metal), dev/RENDER3D.md "GPU renderer".
//
// Draws a CarScene the way soft_raster.cpp's raster_car_showroom() does — floor image, soft shadow, the car — with
// the same shading rules, into an offscreen premultiplied-RGBA texture with 4× multisampling. The software
// renderer stays as the reference and the fallback where no GPU device exists (headless runs, CI).
#pragma once

#include "base/bytes.hpp"
#include "render/soft_raster.hpp"

#include "render/car_scene.hpp"
#include "render/graphics.hpp"

#include <array>
#include <memory>

struct SDL_GPUCommandBuffer;
struct SDL_GPUDevice;
struct SDL_GPURenderPass;
struct SDL_GPUTexture;

namespace txrd2r {

struct CourseCamera;

// Where a piece of a car stands: its axes (x forward, y up, z across) in the world, and its place.
struct PartPlace {
    std::array<std::array<float, 3>, 3> axes{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    std::array<float, 3> at{};
    bool shown = true;
    float strength = 1; // of a shadow
};
// What shines on a car: directions towards the lights, of length one, and colours, 1 = full.
struct CarLight {
    std::array<float, 3> ambient{1, 1, 1};
    std::array<std::array<float, 3>, 3> to{}, colour{};
};

// What a driven car reflects (docs/specs/race_camera.md §6).
struct CarReflection {
    SDL_GPUTexture* picture = nullptr; // of its surroundings; none: it reflects nothing
    float level = 0;                   // how much of the picture's brightness
    float shine = 0, power = 1;        // the highlights of CarLight's lights
};

constexpr u32 kCarVertexSize = 72; // bytes

class GpuCarRenderer {
public:
    // nullptr if the device can't run it (no shader format we ship, a pipeline fails to build).
    // `on_road`: for draw_on_road() only, else for the rest.
    static std::unique_ptr<GpuCarRenderer> create(SDL_GPUDevice* device, bool on_road = false, const Graphics& graphics = {});
    ~GpuCarRenderer();
    GpuCarRenderer(const GpuCarRenderer&) = delete;
    GpuCarRenderer& operator=(const GpuCarRenderer&) = delete;

    // Uploads a car (geometry, pictures, environment picture). Call again when the car or its colour changes.
    bool set_scene(const CarScene& scene);
    // Uploads the scene's environment picture again (light_environment()); the rest stays.
    bool set_environment(const CarScene& scene);
    // Uploads the scene's headlamp glow again (place_glows()); the rest stays.
    bool set_glows(const CarScene& scene);
    // Records and submits the drawing of the car turned by `yaw` into a width × height picture. Returns the
    // resolved texture (premultiplied alpha), valid until the next draw; nullptr on failure. `floor`: with its floor
    // image and shadow (raster_car_showroom), or the model alone (raster_car_scene).
    SDL_GPUTexture* draw(const Camera3D& cam, float yaw, u32 width, u32 height, bool floor = true);

    // The shadow of a driven or parked car, by GRAPHICS' SHADOWS from its own shape: before the pictures that draw_on_road()
    // draws it in, each time the car has moved. Else those have the original's shadows. `dull`: no clear sun.
    void cast_shadow(const std::array<PartPlace, kCarParts>& parts, bool dull);
    // A driven car (CarUse::Driven or Parked) into a picture that is being drawn, by the same device and with
    // the depth of a course. `parts` by CarPart.
    void draw_on_road(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const CourseCamera& camera,
                      const std::array<PartPlace, kCarParts>& parts, const CarLight& light, const LampLevels& lamps,
                      const CarReflection& reflection = {});

    struct Impl;

private:
    explicit GpuCarRenderer(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

} // namespace txrd2r
