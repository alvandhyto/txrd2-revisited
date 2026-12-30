#include "render/gpu_photo.hpp"

#include "base/log.hpp"
#include "render/gpu_tools.hpp"

#include <algorithm>
#include <cstring>

namespace txrd2r {

namespace {

#include "render/shaders/shaders.inc"

constexpr SDL_GPUTextureFormat kLight = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;

struct LookBlock { // photo_finish.frag
    float colours[4], mode[4];
};

} // namespace

struct GpuPhoto::Impl : GpuTools {
    SDL_GPUGraphicsPipeline *adding = nullptr, *finishing = nullptr;
    SDL_GPUSampler* sampler = nullptr;
    SDL_GPUTexture *light = nullptr, *finished = nullptr;
    u32 width = 0, height = 0;
    int views = 0;
    bool shown = false; // `finished` has a picture

    ~Impl()
    {
        release();
        for (auto* p : {adding, finishing}) if (p) SDL_ReleaseGPUGraphicsPipeline(dev, p);
        if (sampler) SDL_ReleaseGPUSampler(dev, sampler);
    }
    void release()
    {
        for (auto** t : {&light, &finished}) {
            if (*t) SDL_ReleaseGPUTexture(dev, *t);
            *t = nullptr;
        }
        width = height = 0;
        shown = false;
    }
    SDL_GPUGraphicsPipeline* pipeline(SDL_GPUShader* vs, SDL_GPUShader* fs, SDL_GPUTextureFormat to, bool add) const
    {
        SDL_GPUColorTargetDescription target{};
        target.format = to;
        if (add) {
            auto& b = target.blend_state;
            b.enable_blend = true;
            b.src_color_blendfactor = b.dst_color_blendfactor = b.src_alpha_blendfactor = b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            b.color_blend_op = b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        }
        SDL_GPUGraphicsPipelineCreateInfo info{};
        info.vertex_shader = vs;
        info.fragment_shader = fs;
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.target_info.color_target_descriptions = &target;
        info.target_info.num_color_targets = 1;
        SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(dev, &info);
        if (!p) TXRD2R_LOG_ERROR("GPU photo: pipeline: %s", SDL_GetError());
        return p;
    }
    bool make()
    {
        SDL_GPUShader* vs = shader(kPhotoVertSpirv, sizeof kPhotoVertSpirv, kPhotoVertMsl, SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
        SDL_GPUShader* add = shader(kPhotoAddFragSpirv, sizeof kPhotoAddFragSpirv, kPhotoAddFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0);
        SDL_GPUShader* finish = shader(kPhotoFinishFragSpirv, sizeof kPhotoFinishFragSpirv, kPhotoFinishFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
        if (vs && add && finish) {
            adding = pipeline(vs, add, kLight, true);
            finishing = pipeline(vs, finish, kColour, false);
        }
        for (auto* s : {vs, add, finish}) if (s) SDL_ReleaseGPUShader(dev, s);
        SDL_GPUSamplerCreateInfo si{};
        si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
        si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        sampler = SDL_CreateGPUSampler(dev, &si);
        return adding && finishing && sampler;
    }
    // One picture made of another, over all of it.
    bool step(SDL_GPUGraphicsPipeline* with, SDL_GPUTexture* from, SDL_GPUTexture* to, bool keep, const LookBlock* look) const
    {
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(dev);
        if (!cmd) return false;
        SDL_GPUColorTargetInfo ct{};
        ct.texture = to;
        ct.load_op = keep ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
        ct.store_op = SDL_GPU_STOREOP_STORE;
        ct.cycle = !keep;
        if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr)) {
            SDL_BindGPUGraphicsPipeline(pass, with);
            const SDL_GPUTextureSamplerBinding read{from, sampler};
            SDL_BindGPUFragmentSamplers(pass, 0, &read, 1);
            if (look) SDL_PushGPUFragmentUniformData(cmd, 0, look, sizeof *look);
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
            SDL_EndGPURenderPass(pass);
        }
        if (SDL_SubmitGPUCommandBuffer(cmd)) return true;
        TXRD2R_LOG_ERROR("GPU photo: submit: %s", SDL_GetError());
        return false;
    }
};

GpuPhoto::GpuPhoto(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
GpuPhoto::~GpuPhoto() = default;

std::unique_ptr<GpuPhoto> GpuPhoto::create(SDL_GPUDevice* device)
{
    if (!device) return nullptr;
    auto impl = std::make_unique<Impl>();
    if (!impl->open(device, Graphics{}) || !impl->make()) return nullptr;
    return std::unique_ptr<GpuPhoto>(new GpuPhoto(std::move(impl)));
}

bool GpuPhoto::begin(u32 width, u32 height)
{
    Impl& m = *impl_;
    m.views = 0;
    if (width == m.width && height == m.height) return true;
    m.release();
    if (!width || !height) return false;
    constexpr SDL_GPUTextureUsageFlags kUse = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    m.light = m.texture(width, height, kLight, kUse);
    m.finished = m.texture(width, height, GpuTools::kColour, kUse);
    if (!m.light || !m.finished) {
        m.release();
        return false;
    }
    m.width = width;
    m.height = height;
    return true;
}

bool GpuPhoto::add(SDL_GPUTexture* view)
{
    Impl& m = *impl_;
    if (!view || !m.light || !m.step(m.adding, view, m.light, m.views > 0, nullptr)) return false;
    ++m.views;
    return true;
}

int GpuPhoto::views() const { return impl_->views; }

SDL_GPUTexture* GpuPhoto::finish(const PhotoLook& look)
{
    Impl& m = *impl_;
    if (!m.light || m.views == 0) return nullptr;
    LookBlock b{};
    std::ranges::copy(look.colours, b.colours);
    b.mode[0] = look.gain;
    b.mode[1] = look.contrast;
    b.mode[2] = look.vignette;
    b.mode[3] = static_cast<float>(m.width) / static_cast<float>(m.height);
    if (!m.step(m.finishing, m.light, m.finished, false, &b)) return nullptr;
    m.shown = true;
    return m.finished;
}

SDL_GPUTexture* GpuPhoto::last() const { return impl_->shown ? impl_->finished : nullptr; }

std::vector<u8> GpuPhoto::pixels()
{
    Impl& m = *impl_;
    std::vector<u8> out;
    if (!m.finished || m.views == 0) return out;
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = m.width * m.height * 4;
    SDL_GPUTransferBuffer* const buffer = SDL_CreateGPUTransferBuffer(m.dev, &info);
    SDL_GPUCommandBuffer* const cmd = buffer ? SDL_AcquireGPUCommandBuffer(m.dev) : nullptr;
    if (cmd) {
        SDL_GPUCopyPass* const copy = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureRegion from{};
        from.texture = m.finished;
        from.w = m.width;
        from.h = m.height;
        from.d = 1;
        SDL_GPUTextureTransferInfo to{};
        to.transfer_buffer = buffer;
        to.pixels_per_row = m.width;
        to.rows_per_layer = m.height;
        SDL_DownloadFromGPUTexture(copy, &from, &to);
        SDL_EndGPUCopyPass(copy);
        if (SDL_GPUFence* const fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd)) {
            SDL_WaitForGPUFences(m.dev, true, &fence, 1);
            SDL_ReleaseGPUFence(m.dev, fence);
            if (const void* const map = SDL_MapGPUTransferBuffer(m.dev, buffer, false)) {
                out.resize(info.size);
                std::memcpy(out.data(), map, out.size());
                SDL_UnmapGPUTransferBuffer(m.dev, buffer);
            }
        }
    }
    if (buffer) SDL_ReleaseGPUTransferBuffer(m.dev, buffer);
    if (out.empty()) TXRD2R_LOG_ERROR("GPU photo: reading it back: %s", SDL_GetError());
    return out;
}

} // namespace txrd2r
