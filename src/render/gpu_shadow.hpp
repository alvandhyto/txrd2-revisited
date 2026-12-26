// The shadow of a car's own shape, in place of the original's two models for it (docs/dev/RENDER3D.md "The shadow of the car's own shape").
#pragma once

#include "render/gpu_car.hpp"
#include "render/gpu_tools.hpp"

#include <array>
#include <memory>
#include <span>

namespace txrd2r {

class GpuShadow {
public:
    using Vec3 = std::array<float, 3>;
    struct Run { // triangles that throw it, and the piece of the car they belong to
        u8 part = 0;
        u32 first = 0, count = 0;
    };
    struct Car {
        SDL_GPUBuffer* vertices = nullptr; // of kCarVertexSize bytes, their place first
        std::span<const Run> runs;
        Vec3 low{}, high{};                // the body's box, in its own axes
        float sun = 0, above = 0;          // the strengths of the original's two shadows, 0 = there is none
    };

    // `tools`: of the renderer it draws for, whose samples and depth its last step has. nullptr if the device can't.
    static std::unique_ptr<GpuShadow> create(const GpuTools& tools, bool finest);
    ~GpuShadow();
    GpuShadow(const GpuShadow&) = delete;
    GpuShadow& operator=(const GpuShadow&) = delete;

    // Makes the picture of it, in commands of its own.
    bool cast(const Car& car, const std::array<PartPlace, kCarParts>& parts, bool dull);
    // The picture on the road.
    void lay(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const CourseCamera& camera) const;

    struct Impl;

private:
    explicit GpuShadow(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

} // namespace txrd2r
