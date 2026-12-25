// Draws a prize (docs/formats/prize_model.md §3) with SDL_GPU.
#pragma once

#include "base/bytes.hpp"
#include "render/gpu_course.hpp"

#include <memory>

namespace txrd2r {

struct Prize;

class GpuPrizeRenderer {
public:
    // nullptr if the device can't run it.
    static std::unique_ptr<GpuPrizeRenderer> create(SDL_GPUDevice* device, const Graphics& graphics = {});
    ~GpuPrizeRenderer();
    GpuPrizeRenderer(const GpuPrizeRenderer&) = delete;
    GpuPrizeRenderer& operator=(const GpuPrizeRenderer&) = delete;

    bool set_prize(const Prize& prize);
    // The prize turned by `turn` radians about its upright axis, from +z towards +x: a width x height picture, premultiplied
    // and clear around it, valid until the next draw; nullptr on failure.
    SDL_GPUTexture* draw(const CourseCamera& camera, float turn, u32 width, u32 height);

    struct Impl;

private:
    explicit GpuPrizeRenderer(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

} // namespace txrd2r
