#include "render/gpu_tools.hpp"

#include "base/log.hpp"

#include <algorithm>
#include <bit>
#include <cstring>

namespace txrd2r {

SDL_GPUSampleCount GpuTools::most_samples(SDL_GPUDevice* device, SDL_GPUTextureFormat depth, int wanted)
{
    for (const auto& [count, number] : {std::pair{SDL_GPU_SAMPLECOUNT_8, 8}, {SDL_GPU_SAMPLECOUNT_4, 4}, {SDL_GPU_SAMPLECOUNT_2, 2}})
        if (number <= wanted && SDL_GPUTextureSupportsSampleCount(device, kColour, count) && SDL_GPUTextureSupportsSampleCount(device, depth, count))
            return count;
    return SDL_GPU_SAMPLECOUNT_1;
}

bool GpuTools::open(SDL_GPUDevice* device, const Graphics& graphics, bool coarse_depth)
{
    dev = device;
    filter = graphics.filter;
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
    if (formats & SDL_GPU_SHADERFORMAT_SPIRV) format = SDL_GPU_SHADERFORMAT_SPIRV;
    else if (formats & SDL_GPU_SHADERFORMAT_MSL) format = SDL_GPU_SHADERFORMAT_MSL;
    else {
        TXRD2R_LOG_INFO("GPU: the device takes neither SPIR-V nor Metal shaders");
        return false;
    }
    if (coarse_depth) { // D16_UNORM, which every device has
        samples = most_samples(device, depth_format, graphics.samples);
        return true;
    }
    for (SDL_GPUTextureFormat f : {SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM, SDL_GPU_TEXTUREFORMAT_D16_UNORM})
        if (SDL_GPUTextureSupportsFormat(device, f, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
            depth_format = f;
            samples = most_samples(device, f, graphics.samples);
            break;
        }
    return true;
}

SDL_GPUShader* GpuTools::shader(const unsigned char* spirv, std::size_t spirv_size, const char* msl, SDL_GPUShaderStage stage,
                                u32 samplers, u32 uniforms) const
{
    SDL_GPUShaderCreateInfo info{};
    if (format == SDL_GPU_SHADERFORMAT_SPIRV) {
        info.code = spirv;
        info.code_size = spirv_size;
        info.entrypoint = "main";
    } else {
        info.code = reinterpret_cast<const Uint8*>(msl);
        info.code_size = std::strlen(msl);
        info.entrypoint = "main0";
    }
    info.format = format;
    info.stage = stage;
    info.num_samplers = samplers;
    info.num_uniform_buffers = uniforms;
    SDL_GPUShader* s = SDL_CreateGPUShader(dev, &info);
    if (!s) TXRD2R_LOG_ERROR("GPU: shader: %s", SDL_GetError());
    return s;
}

SDL_GPUTexture* GpuTools::texture(u32 w, u32 h, SDL_GPUTextureFormat f, SDL_GPUTextureUsageFlags usage,
                                  SDL_GPUSampleCount s, u32 levels) const
{
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = f;
    info.usage = usage;
    info.width = w;
    info.height = h;
    info.layer_count_or_depth = 1;
    info.num_levels = levels;
    info.sample_count = s;
    SDL_GPUTexture* t = SDL_CreateGPUTexture(dev, &info);
    if (!t) TXRD2R_LOG_ERROR("GPU: texture %ux%u: %s", w, h, SDL_GetError());
    return t;
}

namespace {

struct Picture {
    u32 w = 0, h = 0;
    std::vector<u8> rgba;
};

// Half as large. Colours count by their alpha, so that nothing shows of what lies under the clear parts.
Picture half(const Picture& from)
{
    Picture to{std::max(from.w / 2, 1u), std::max(from.h / 2, 1u), {}};
    to.rgba.resize(std::size_t{4} * to.w * to.h);
    for (u32 y = 0; y < to.h; ++y)
        for (u32 x = 0; x < to.w; ++x) {
            u32 colour[3]{}, plain[3]{}, alpha = 0;
            for (u32 k = 0; k < 4; ++k) {
                const u32 fx = std::min(2 * x + (k & 1), from.w - 1), fy = std::min(2 * y + (k >> 1), from.h - 1);
                const u8* p = &from.rgba[std::size_t{4} * (std::size_t{fy} * from.w + fx)];
                for (int c = 0; c < 3; ++c) colour[c] += u32{p[c]} * p[3], plain[c] += p[c];
                alpha += p[3];
            }
            u8* out = &to.rgba[std::size_t{4} * (std::size_t{y} * to.w + x)];
            for (int c = 0; c < 3; ++c) out[c] = static_cast<u8>(alpha ? (colour[c] + alpha / 2) / alpha : (plain[c] + 2) / 4);
            out[3] = static_cast<u8>((alpha + 2) / 4);
        }
    return to;
}

// How much of a picture passes the test for more than half alpha.
float passing(const Picture& p, float scale)
{
    std::size_t n = 0;
    for (std::size_t i = 3; i < p.rgba.size(); i += 4) n += static_cast<float>(p.rgba[i]) * scale > 127.5f;
    return static_cast<float>(n) / static_cast<float>(p.rgba.size() / 4);
}

} // namespace

SDL_GPUTexture* GpuTools::surface(u32 w, u32 h, const std::vector<u8>& rgba, bool cut_out, std::vector<GpuUpload>& uploads) const
{
    constexpr u32 kCutOutLevels = 3; // smaller still, a wire fence is only a few blots
    u32 levels = filter > 0 ? static_cast<u32>(std::bit_width(std::max(w, h))) : 1;
    if (cut_out) levels = std::min(levels, kCutOutLevels);
    SDL_GPUTexture* t = texture(w, h, kColour, SDL_GPU_TEXTUREUSAGE_SAMPLER, SDL_GPU_SAMPLECOUNT_1, levels);
    if (!t) return nullptr;
    uploads.push_back({t, nullptr, w, h, rgba.data(), static_cast<u32>(rgba.size())});
    if (levels == 1) return t;
    Picture p{w, h, rgba};
    const float share = cut_out ? passing(p, 1) : 0;
    for (u32 level = 1; level < levels; ++level) {
        p = half(p);
        Picture shown = p;
        if (share > 0 && share < 1) { // without this fences and leaves would fade away with the distance
            float low = 0.25f, high = 8;
            for (int i = 0; i < 12; ++i) {
                const float middle = (low + high) / 2;
                (passing(p, middle) < share ? low : high) = middle;
            }
            for (std::size_t i = 3; i < shown.rgba.size(); i += 4)
                shown.rgba[i] = static_cast<u8>(std::min(static_cast<float>(shown.rgba[i]) * high, 255.0f));
        }
        const auto own = std::make_shared<const std::vector<u8>>(std::move(shown.rgba));
        uploads.push_back({t, nullptr, p.w, p.h, own->data(), static_cast<u32>(own->size()), 0, level, own});
    }
    return t;
}

void GpuTools::filter_surfaces(SDL_GPUSamplerCreateInfo& info) const
{
    if (filter == 0) return;
    info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    info.max_lod = 16;
    info.enable_anisotropy = filter > 1;
    info.max_anisotropy = static_cast<float>(filter);
}

bool GpuTools::upload(const std::vector<GpuUpload>& items) const
{
    u32 total = 0;
    for (const auto& u : items) total += (u.size + 15u) & ~15u;
    if (total == 0) return true;
    SDL_GPUTransferBufferCreateInfo tinfo{};
    tinfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tinfo.size = total;
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(dev, &tinfo);
    if (!tb) return false;
    u8* map = static_cast<u8*>(SDL_MapGPUTransferBuffer(dev, tb, false));
    if (!map) {
        SDL_ReleaseGPUTransferBuffer(dev, tb);
        return false;
    }
    u32 at = 0;
    for (const auto& u : items) {
        std::memcpy(map + at, u.data, u.size);
        at += (u.size + 15u) & ~15u;
    }
    SDL_UnmapGPUTransferBuffer(dev, tb);
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(dev);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    at = 0;
    for (const auto& u : items) {
        if (u.tex) {
            SDL_GPUTextureTransferInfo src{};
            src.transfer_buffer = tb;
            src.offset = at;
            src.pixels_per_row = u.w;
            src.rows_per_layer = u.h;
            SDL_GPUTextureRegion dst{};
            dst.texture = u.tex;
            dst.mip_level = u.level;
            dst.w = u.w;
            dst.h = u.h;
            dst.d = 1;
            SDL_UploadToGPUTexture(copy, &src, &dst, false);
        } else {
            SDL_GPUTransferBufferLocation src{};
            src.transfer_buffer = tb;
            src.offset = at;
            SDL_GPUBufferRegion dst{};
            dst.buffer = u.buf;
            dst.offset = u.offset;
            dst.size = u.size;
            SDL_UploadToGPUBuffer(copy, &src, &dst, false);
        }
        at += (u.size + 15u) & ~15u;
    }
    SDL_EndGPUCopyPass(copy);
    const bool ok = SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(dev, tb);
    return ok;
}

} // namespace txrd2r
