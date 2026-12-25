// What the 3D renderers on SDL_GPU share: the device's formats, and making shaders, textures and buffers.
#pragma once

#include "base/bytes.hpp"

#include "render/graphics.hpp"

#include <SDL3/SDL_gpu.h>

#include <memory>
#include <vector>

namespace txrd2r {

struct GpuUpload { // into a texture or a buffer
    SDL_GPUTexture* tex = nullptr;
    SDL_GPUBuffer* buf = nullptr;
    u32 w = 0, h = 0;
    const u8* data = nullptr;
    u32 size = 0;
    u32 offset = 0; // into `buf`
    u32 level = 0;  // of `tex`: 0 the picture itself, then its smaller copies
    std::shared_ptr<const std::vector<u8>> own{}; // keeps `data`, where nothing else does
};

struct GpuTools {
    static constexpr SDL_GPUTextureFormat kColour = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

    SDL_GPUDevice* dev = nullptr;
    SDL_GPUShaderFormat format = SDL_GPU_SHADERFORMAT_INVALID;
    SDL_GPUTextureFormat depth_format = SDL_GPU_TEXTUREFORMAT_D16_UNORM;
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
    int filter = 0; // Graphics::filter

    // False if the device takes none of the shader formats we ship.
    // `coarse_depth`: 16 bits, as the console's own depth is (docs/formats/course.md §9.3).
    bool open(SDL_GPUDevice* device, const Graphics& graphics, bool coarse_depth = false);
    // As many samples a pixel as the device has, up to `wanted`.
    static SDL_GPUSampleCount most_samples(SDL_GPUDevice* device, SDL_GPUTextureFormat depth, int wanted);
    SDL_GPUShader* shader(const unsigned char* spirv, std::size_t spirv_size, const char* msl, SDL_GPUShaderStage stage,
                          u32 samplers, u32 uniforms) const;
    SDL_GPUTexture* texture(u32 w, u32 h, SDL_GPUTextureFormat f, SDL_GPUTextureUsageFlags usage,
                            SDL_GPUSampleCount s = SDL_GPU_SAMPLECOUNT_1, u32 levels = 1) const;
    // A picture for a surface, by the filter with its smaller copies; `cut_out`: they keep as much of its shape. Its uploads are added.
    SDL_GPUTexture* surface(u32 w, u32 h, const std::vector<u8>& rgba, bool cut_out, std::vector<GpuUpload>& uploads) const;
    void filter_surfaces(SDL_GPUSamplerCreateInfo& info) const; // for a sampler of such pictures
    // Uploads buffers and pictures in one copy pass.
    bool upload(const std::vector<GpuUpload>& items) const;
};

} // namespace txrd2r
