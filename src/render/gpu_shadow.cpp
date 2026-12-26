#include "render/gpu_shadow.hpp"

#include "base/log.hpp"
#include "render/gpu_course.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace txrd2r {

namespace {

#include "render/shaders/shaders.inc"

using Vec3 = GpuShadow::Vec3;

constexpr float kMostHeight = 2.5f; // m over the road; what is higher counts as this
constexpr float kBeside = 0.15f;    // m that wheels may stand out of the body's box

struct Softness {
    float at_road, by_height, most; // m, m for each m of height, m
};
constexpr Softness kSun{0.012f, 0.06f, 0.12f}, kFinestSun{0.008f, 0.03f, 0.08f}, kDullSun{0.05f, 0.22f, 0.35f}, kAbove{0.03f, 0.7f, 0.3f};

struct CastBlock { // shadow_cast.vert
    float across[4], down[4], height[4];
};
struct SoftenBlock { // shadow_soften.frag
    float size[4], sun[4], above[4], most[4];
};
struct LayBlock { // shadow_lay.vert
    float eye[4], axis_x[4], axis_y[4], axis_z[4], range[4], corner[4], across[4], down[4];
};

float dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 cross(const Vec3& a, const Vec3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
Vec3 minus(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 unit(const Vec3& v)
{
    const float l = std::sqrt(dot(v, v));
    return l > 0 ? Vec3{v[0] / l, v[1] / l, v[2] / l} : v;
}
// A point in a piece's axes, in the world.
Vec3 out_of(const PartPlace& p, const Vec3& v, bool direction = false)
{
    Vec3 out = direction ? Vec3{} : p.at;
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t k = 0; k < 3; ++k) out[k] += v[i] * p.axes[i][k];
    return out;
}
// The other way, for axes of length one.
Vec3 into(const PartPlace& p, const Vec3& v, bool direction = false)
{
    const Vec3 d = direction ? v : minus(v, p.at);
    return {dot(d, p.axes[0]), dot(d, p.axes[1]), dot(d, p.axes[2])};
}
void put(float to[4], const Vec3& v, float w = 0)
{
    std::copy(v.begin(), v.end(), to);
    to[3] = w;
}

} // namespace

struct GpuShadow::Impl : GpuTools {
    explicit Impl(const GpuTools& tools) : GpuTools(tools) {}
    ~Impl()
    {
        for (auto* p : {casting, softening, laying}) if (p) SDL_ReleaseGPUGraphicsPipeline(dev, p);
        for (auto* t : {many, shape, soft}) if (t) SDL_ReleaseGPUTexture(dev, t);
        if (sampler) SDL_ReleaseGPUSampler(dev, sampler);
        if (square) SDL_ReleaseGPUBuffer(dev, square);
    }

    SDL_GPUGraphicsPipeline *casting = nullptr, *softening = nullptr, *laying = nullptr;
    SDL_GPUTexture *many = nullptr, *shape = nullptr, *soft = nullptr; // with several samples a pixel; without; softened
    SDL_GPUSampler* sampler = nullptr;
    SDL_GPUBuffer* square = nullptr;
    SDL_GPUSampleCount shape_samples = SDL_GPU_SAMPLECOUNT_1;
    u32 width = 0, height = 0;
    bool finest = false;
    int places = 0;          // that the softening looks at
    Vec3 corner{}, across{}, down{}; // of the picture, in the world

    enum class Step : u8 { Cast, Soften, Lay };
    SDL_GPUGraphicsPipeline* pipeline(Step step, SDL_GPUShader* vs, SDL_GPUShader* fs) const
    {
        SDL_GPUVertexBufferDescription buffer{};
        buffer.pitch = step == Step::Cast ? kCarVertexSize : 2 * sizeof(float);
        buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        const SDL_GPUVertexAttribute place{0, 0, step == Step::Cast ? SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3 : SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0};
        SDL_GPUColorTargetDescription target{};
        target.format = kColour;
        SDL_GPUColorTargetBlendState& blend = target.blend_state;
        blend.enable_blend = step != Step::Soften;
        blend.color_blend_op = blend.alpha_blend_op = step == Step::Cast ? SDL_GPU_BLENDOP_MAX : SDL_GPU_BLENDOP_ADD;
        blend.src_color_blendfactor = blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        blend.dst_color_blendfactor = blend.dst_alpha_blendfactor = step == Step::Cast ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        SDL_GPUGraphicsPipelineCreateInfo info{};
        info.vertex_shader = vs;
        info.fragment_shader = fs;
        info.vertex_input_state = {&buffer, 1, &place, 1};
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.enable_depth_clip = true;
        info.target_info.color_target_descriptions = &target;
        info.target_info.num_color_targets = 1;
        info.multisample_state.sample_count = step == Step::Cast ? shape_samples : step == Step::Lay ? samples : SDL_GPU_SAMPLECOUNT_1;
        if (step == Step::Lay) { // over the road that it lies on, as the original's shadows
            info.rasterizer_state.enable_depth_bias = true;
            info.rasterizer_state.depth_bias_constant_factor = -4.0f;
            info.rasterizer_state.depth_bias_slope_factor = -1.0f;
            info.depth_stencil_state.enable_depth_test = true;
            info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
            info.target_info.depth_stencil_format = depth_format;
            info.target_info.has_depth_stencil_target = true;
        }
        SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(dev, &info);
        if (!p) TXRD2R_LOG_ERROR("GPU shadow: pipeline: %s", SDL_GetError());
        return p;
    }

    bool make(bool as_fine_as_can_be)
    {
        finest = as_fine_as_can_be;
        width = finest ? 1024 : 512;
        height = width * 5 / 8;
        places = finest ? 48 : 20;
        shape_samples = most_samples(dev, depth_format, 4);
        SDL_GPUShader* const cast_vs = shader(kShadowCastVertSpirv, sizeof kShadowCastVertSpirv, kShadowCastVertMsl, SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
        SDL_GPUShader* const cast_fs = shader(kShadowCastFragSpirv, sizeof kShadowCastFragSpirv, kShadowCastFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
        SDL_GPUShader* const soften_vs = shader(kShadowSoftenVertSpirv, sizeof kShadowSoftenVertSpirv, kShadowSoftenVertMsl, SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
        SDL_GPUShader* const soften_fs = shader(kShadowSoftenFragSpirv, sizeof kShadowSoftenFragSpirv, kShadowSoftenFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
        SDL_GPUShader* const lay_vs = shader(kShadowLayVertSpirv, sizeof kShadowLayVertSpirv, kShadowLayVertMsl, SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
        SDL_GPUShader* const lay_fs = shader(kShadowLayFragSpirv, sizeof kShadowLayFragSpirv, kShadowLayFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0);
        if (cast_vs && cast_fs) casting = pipeline(Step::Cast, cast_vs, cast_fs);
        if (soften_vs && soften_fs) softening = pipeline(Step::Soften, soften_vs, soften_fs);
        if (lay_vs && lay_fs) laying = pipeline(Step::Lay, lay_vs, lay_fs);
        for (SDL_GPUShader* s : {cast_vs, cast_fs, soften_vs, soften_fs, lay_vs, lay_fs}) if (s) SDL_ReleaseGPUShader(dev, s);
        if (!casting || !softening || !laying) return false;

        constexpr SDL_GPUTextureUsageFlags kDrawn = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, kDrawnAndRead = kDrawn | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        if (shape_samples != SDL_GPU_SAMPLECOUNT_1) many = texture(width, height, kColour, kDrawn, shape_samples);
        shape = texture(width, height, kColour, kDrawnAndRead, SDL_GPU_SAMPLECOUNT_1, static_cast<u32>(std::bit_width(height)));
        soft = texture(width, height, kColour, kDrawnAndRead);
        SDL_GPUSamplerCreateInfo si{};
        si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
        si.max_lod = 16;
        si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        sampler = SDL_CreateGPUSampler(dev, &si);
        static constexpr float kSquare[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
        const SDL_GPUBufferCreateInfo bi{SDL_GPU_BUFFERUSAGE_VERTEX, sizeof kSquare, 0};
        square = SDL_CreateGPUBuffer(dev, &bi);
        return (many || shape_samples == SDL_GPU_SAMPLECOUNT_1) && shape && soft && sampler && square &&
               upload({{nullptr, square, 0, 0, reinterpret_cast<const u8*>(kSquare), sizeof kSquare}});
    }

    void draw_square(SDL_GPURenderPass* pass, SDL_GPUGraphicsPipeline* with, SDL_GPUTexture* picture) const
    {
        SDL_BindGPUGraphicsPipeline(pass, with);
        const SDL_GPUBufferBinding corners{square, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &corners, 1);
        const SDL_GPUTextureSamplerBinding read{picture, sampler};
        SDL_BindGPUFragmentSamplers(pass, 0, &read, 1);
        SDL_DrawGPUPrimitives(pass, 6, 1, 0, 0);
    }
};

std::unique_ptr<GpuShadow> GpuShadow::create(const GpuTools& tools, bool finest)
{
    auto impl = std::make_unique<Impl>(tools);
    if (!impl->make(finest)) return nullptr;
    return std::unique_ptr<GpuShadow>(new GpuShadow(std::move(impl)));
}

GpuShadow::GpuShadow(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
GpuShadow::~GpuShadow() = default;

bool GpuShadow::cast(const Car& car, const std::array<PartPlace, kCarParts>& parts, bool dull)
{
    Impl& m = *impl_;
    const PartPlace &body = parts[kBodyPart], &under = parts[kShadowPart];
    // The original's shadows say how the body's points come to the road: that is its plane, and the way of the light.
    const Vec3 up = [&] {
        const Vec3 n = unit(cross(under.axes[2], under.axes[0]));
        return n[1] < 0 ? Vec3{-n[0], -n[1], -n[2]} : n;
    }();
    const Vec3 along = unit(minus(under.axes[0], [&] {
        const float off = dot(up, under.axes[0]);
        return Vec3{off * up[0], off * up[1], off * up[2]};
    }()));
    const Vec3 beside = cross(along, up);
    const bool sun = car.sun > 0 && parts[kSunShadowPart].shown;
    const Softness soft_sun = dull ? kDullSun : m.finest ? kFinestSun : kSun;

    float least[2]{1e9f, 1e9f}, most[2]{-1e9f, -1e9f};
    for (const bool of_sun : {false, true}) {
        if (of_sun && !sun) continue;
        for (unsigned corner = 0; corner < 8; ++corner) {
            const Vec3 at{corner & 1 ? car.high[0] : car.low[0], corner & 2 ? car.high[1] : car.low[1], corner & 4 ? car.high[2] : car.low[2]};
            const Vec3 on_road = minus(out_of(parts[of_sun ? kSunShadowPart : kShadowPart], at), under.at);
            const float round = kBeside + (of_sun ? std::max(soft_sun.most, kAbove.most) : kAbove.most);
            const float place[2]{dot(on_road, along), dot(on_road, beside)};
            for (std::size_t k = 0; k < 2; ++k) {
                least[k] = std::min(least[k], place[k] - round);
                most[k] = std::max(most[k], place[k] + round);
            }
        }
    }
    const float size[2]{most[0] - least[0], most[1] - least[1]};
    if (!(size[0] > 0 && size[0] < 100 && size[1] > 0 && size[1] < 100)) return false;
    for (std::size_t k = 0; k < 3; ++k) {
        m.corner[k] = under.at[k] + least[0] * along[k] + least[1] * beside[k];
        m.across[k] = size[0] * along[k];
        m.down[k] = size[1] * beside[k];
    }

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(m.dev);
    if (!cmd) return false;
    SDL_GPUColorTargetInfo target{};
    target.texture = m.many ? m.many : m.shape;
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.store_op = m.many ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE;
    target.resolve_texture = m.many ? m.shape : nullptr;
    target.cycle = true;
    target.cycle_resolve_texture = m.many != nullptr;
    if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr)) {
        SDL_BindGPUGraphicsPipeline(pass, m.casting);
        const SDL_GPUBufferBinding vertices{car.vertices, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
        for (const bool of_sun : {false, true}) {
            if (of_sun && !sun) continue;
            const PartPlace& thrown = parts[of_sun ? kSunShadowPart : kShadowPart];
            const float which[4]{of_sun ? 1.0f : 0.0f, 0, 0, 0};
            SDL_PushGPUFragmentUniformData(cmd, 0, which, sizeof which);
            int pushed = -1;
            for (const Run& r : car.runs) {
                const PartPlace& p = parts[r.part];
                if (!p.shown) continue;
                if (pushed != r.part) {
                    pushed = r.part;
                    // Each axis of the piece, then its place: into the body's axes, from there onto the road.
                    CastBlock b{};
                    for (std::size_t i = 0; i < 4; ++i) {
                        const bool direction = i < 3;
                        const Vec3& at = direction ? p.axes[i] : p.at;
                        Vec3 on_road = out_of(thrown, into(body, at, direction), direction);
                        if (!direction) on_road = minus(on_road, under.at);
                        b.across[i] = (dot(on_road, along) - (direction ? 0 : least[0])) / size[0];
                        b.down[i] = (dot(on_road, beside) - (direction ? 0 : least[1])) / size[1];
                        b.height[i] = dot(direction ? at : minus(at, under.at), up) / kMostHeight;
                    }
                    SDL_PushGPUVertexUniformData(cmd, 0, &b, sizeof b);
                }
                SDL_DrawGPUPrimitives(pass, r.count, 1, r.first, 0);
            }
        }
        SDL_EndGPURenderPass(pass);
    }
    SDL_GenerateMipmapsForGPUTexture(cmd, m.shape);
    target = {};
    target.texture = m.soft;
    target.load_op = SDL_GPU_LOADOP_DONT_CARE;
    target.store_op = SDL_GPU_STOREOP_STORE;
    target.cycle = true;
    if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr)) {
        const float fine = std::min(static_cast<float>(m.width) / size[0], static_cast<float>(m.height) / size[1]);
        const SoftenBlock b{{size[0], size[1], fine, static_cast<float>(m.places)},
                            {sun ? car.sun * parts[kSunShadowPart].strength : 0, soft_sun.at_road, soft_sun.by_height, soft_sun.most},
                            {under.shown ? car.above * under.strength : 0, kAbove.at_road, kAbove.by_height, kAbove.most},
                            {kMostHeight, 0, 0, 0}};
        SDL_PushGPUFragmentUniformData(cmd, 0, &b, sizeof b);
        m.draw_square(pass, m.softening, m.shape);
        SDL_EndGPURenderPass(pass);
    }
    if (SDL_SubmitGPUCommandBuffer(cmd)) return true;
    TXRD2R_LOG_ERROR("GPU shadow: submit: %s", SDL_GetError());
    return false;
}

void GpuShadow::lay(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const CourseCamera& camera) const
{
    const Impl& m = *impl_;
    LayBlock b{};
    put(b.eye, camera.eye);
    put(b.axis_x, camera.right, camera.focal_x);
    put(b.axis_y, camera.up, camera.focal_y);
    put(b.axis_z, camera.forward);
    b.range[0] = CourseCamera::kNear;
    b.range[1] = CourseCamera::kFar;
    put(b.corner, m.corner);
    put(b.across, m.across);
    put(b.down, m.down);
    SDL_PushGPUVertexUniformData(cmd, 0, &b, sizeof b);
    m.draw_square(pass, m.laying, m.soft);
}

} // namespace txrd2r
