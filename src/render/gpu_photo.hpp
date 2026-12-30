// Adds many pictures up to one photo, as light, and finishes it (docs/dev/PHOTO.md).
#pragma once

#include "base/bytes.hpp"

#include <array>
#include <memory>
#include <vector>

struct SDL_GPUDevice;
struct SDL_GPUTexture;

namespace txrd2r {

struct PhotoLook {
    std::array<float, 4> colours{1, 1, 1, 1}; // red, green, blue; how much colour there is
    float gain = 1, contrast = 1, vignette = 0;
};

class GpuPhoto {
public:
    static std::unique_ptr<GpuPhoto> create(SDL_GPUDevice* device); // nullptr if the device can't run it
    ~GpuPhoto();
    GpuPhoto(const GpuPhoto&) = delete;
    GpuPhoto& operator=(const GpuPhoto&) = delete;

    bool begin(u32 width, u32 height); // a new one; false: no room
    bool add(SDL_GPUTexture* view);    // a picture of the same shape
    int views() const;                 // added so far
    SDL_GPUTexture* finish(const PhotoLook& look); // what there is now, valid until the next; nullptr on failure
    SDL_GPUTexture* last() const;      // what the last finish() gave, also after begin() with the same size; nullptr if there is none
    std::vector<u8> pixels();          // of the last finish(), RGBA8; waits for the graphics card. Empty on failure

    struct Impl;

private:
    explicit GpuPhoto(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

} // namespace txrd2r
