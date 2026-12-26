#include "render/gpu_car.hpp"

#include "base/log.hpp"
#include "render/car_scene.hpp"
#include "render/gpu_course.hpp"
#include "render/gpu_shadow.hpp"
#include "render/gpu_tools.hpp"

#include <SDL3/SDL_gpu.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <vector>

namespace txrd2r {

namespace {

#include "render/shaders/shaders.inc"

// One vertex of the triangle list: the triangle's material travels with each corner (SceneTri, car_scene.hpp).
struct Vertex {
    float pos[3];
    float normal[3];
    float uv[2];
    float diffuse[3];
    float params[4]; // gloss, environment share, tint, flags
    float face[3];   // the triangle's normal by its winding (back-face test, SceneTri::face)
};
static_assert(sizeof(Vertex) == kCarVertexSize && offsetof(Vertex, pos) == 0);

constexpr float kUnlit = 1, kAdditive = 2, kClear = 4, kGlass = 8, kCull = 16, kOver = 32, kMaziora = 64; // car.frag

struct CameraBlock { // car.vert / shadow.vert
    float eye[4], axis_x[4], axis_y[4], axis_z[4], turn[4], half_extent[4];
};
struct ShadeBlock { // car.frag
    float eye[4], light[3][4], right[4], down[4], fwd[4], mode[4], ambient[4], colour[3][4], reflection[4];
};

// One run of triangles drawn with one picture, in one pass (0 solid, 1 added light / clear glass, 2 tinted glass),
// as soft_raster.cpp orders them.
struct Range {
    int pass = 0;
    int image = -1;
    bool no_mirror = false; // the floor shadow: not in the floor image
    bool alpha_test = true; // the triangles' own alpha-test flag (SceneTri::alpha_test)
    u8 part = 0;            // SceneTri::part
    u8 lamp = 0;            // SceneTri::lamp
    u32 first = 0, count = 0;
};

constexpr SDL_GPUTextureFormat kColour = GpuTools::kColour;
constexpr float kNear = 0.05f, kFar = 100.0f;

void normalise(float v[3])
{
    const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 0) for (int i = 0; i < 3; ++i) v[i] /= l;
}

// a triangle as the shaders read it
void add_vertices(const SceneTri& t, std::vector<Vertex>& verts)
{
    float flags = 0;
    if (t.unlit) flags += kUnlit;
    if (t.clear) flags += kClear;
    else if (t.additive) flags += kAdditive;
    else if (t.over) flags += kOver;
    if (t.glass) flags += kGlass;
    if (t.cull) flags += kCull;
    if (t.maziora) flags += kMaziora;
    for (int k = 0; k < 3; ++k) {
        Vertex v{};
        std::copy(t.pos[k], t.pos[k] + 3, v.pos);
        std::copy(t.normal[k], t.normal[k] + 3, v.normal);
        v.uv[0] = t.uv[k][0];
        v.uv[1] = t.uv[k][1];
        for (int c = 0; c < 3; ++c) v.diffuse[c] = t.vcolour[k][c] >= 0 ? t.vcolour[k][c] : t.diffuse[c];
        v.params[0] = t.gloss;
        v.params[1] = t.env;
        v.params[2] = t.valpha[k] >= 0 ? t.valpha[k] : t.tint; // per-vertex share (shadows)
        v.params[3] = flags;
        std::copy(t.face, t.face + 3, v.face);
        verts.push_back(v);
    }
}

} // namespace

struct GpuCarRenderer::Impl : GpuTools {
    SDL_GPUGraphicsPipeline* solid = nullptr;
    SDL_GPUGraphicsPipeline* blended = nullptr;
    SDL_GPUGraphicsPipeline* shadow = nullptr;
    SDL_GPUGraphicsPipeline* veil = nullptr;
    SDL_GPUSampler* repeat = nullptr;
    SDL_GPUSampler* clamp = nullptr;
    SDL_GPUTexture* white = nullptr;

    // per scene
    SDL_GPUBuffer* vertices = nullptr;
    SDL_GPUBuffer* shadow_quad = nullptr;
    u32 glow_offset = 0; // where the scene's glow triangles start in `vertices`, in bytes
    bool has_floor_shadow = false;
    std::vector<SDL_GPUTexture*> images; // nullptr = none (the white texture is bound)
    std::vector<bool> alpha_test;
    SDL_GPUTexture* environment = nullptr;
    SDL_GPUTexture* veil_image = nullptr; // the floor's veil (car_scene.hpp kFloorVeilEntry)
    std::vector<Range> ranges;
    float floor_y = 0, bbox_min[3]{}, bbox_max[3]{};
    float light_ambient = 0, light_colour = 0; // CarScene

    // on the road
    std::unique_ptr<GpuShadow> shape_shadow; // none: the original's
    bool shadow_cast = false;                // its picture is there
    std::vector<GpuShadow::Run> casters;
    std::array<float, 3> casters_low{}, casters_high{}; // the body's
    std::array<float, 2> shadow_alpha{};     // of the original's two inside, the one from above and the sun's

    // per size
    SDL_GPUTexture* msaa = nullptr;
    SDL_GPUTexture* depth = nullptr;
    SDL_GPUTexture* resolved = nullptr;
    u32 width = 0, height = 0;

    ~Impl()
    {
        release_scene();
        release_targets();
        if (white) SDL_ReleaseGPUTexture(dev, white);
        if (repeat) SDL_ReleaseGPUSampler(dev, repeat);
        if (clamp) SDL_ReleaseGPUSampler(dev, clamp);
        if (solid) SDL_ReleaseGPUGraphicsPipeline(dev, solid);
        if (blended) SDL_ReleaseGPUGraphicsPipeline(dev, blended);
        if (shadow) SDL_ReleaseGPUGraphicsPipeline(dev, shadow);
        if (veil) SDL_ReleaseGPUGraphicsPipeline(dev, veil);
    }
    void release_scene()
    {
        if (vertices) SDL_ReleaseGPUBuffer(dev, vertices);
        if (shadow_quad) SDL_ReleaseGPUBuffer(dev, shadow_quad);
        for (auto* t : images) if (t) SDL_ReleaseGPUTexture(dev, t);
        if (environment) SDL_ReleaseGPUTexture(dev, environment);
        if (veil_image) SDL_ReleaseGPUTexture(dev, veil_image);
        vertices = shadow_quad = nullptr;
        environment = veil_image = nullptr;
        images.clear();
        alpha_test.clear();
        ranges.clear();
        casters.clear();
        shadow_cast = false;
    }
    void release_targets()
    {
        if (msaa) SDL_ReleaseGPUTexture(dev, msaa);
        if (depth) SDL_ReleaseGPUTexture(dev, depth);
        if (resolved) SDL_ReleaseGPUTexture(dev, resolved);
        msaa = depth = resolved = nullptr;
        width = height = 0;
    }

    // What throws the shadow: all that is solid or glass, not what only shines or lies on the paint.
    void find_casters(const CarScene& scene, const std::vector<u32>& order)
    {
        casters_low.fill(1e9f);
        casters_high.fill(-1e9f);
        shadow_alpha = {};
        for (u32 n = 0; n < order.size(); ++n) {
            const SceneTri& t = scene.tris[order[n]];
            if (t.part >= kShadowPart) {
                float& most = shadow_alpha[t.part - kShadowPart];
                for (const float a : t.valpha) most = std::max(most, a);
                continue;
            }
            if ((t.additive && !t.clear) || t.over || t.lamp != kNoLamp) continue;
            if (casters.empty() || casters.back().part != t.part || casters.back().first + casters.back().count != 3 * n) casters.push_back({t.part, 3 * n, 0});
            casters.back().count += 3;
            if (t.part != kBodyPart) continue;
            for (const auto& p : t.pos)
                for (std::size_t k = 0; k < 3; ++k) {
                    casters_low[k] = std::min(casters_low[k], p[k]);
                    casters_high[k] = std::max(casters_high[k], p[k]);
                }
        }
    }

    // The scene's triangles, with the camera already pushed (`wanted` may push another before a run). `sb.mode` is filled in.
    template <class Wanted>
    void draw_ranges(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, ShadeBlock& sb, const Wanted& wanted,
                     const LampLevels* lamps = nullptr, SDL_GPUTexture* surroundings = nullptr) const
    {
        const SDL_GPUBufferBinding vb{vertices, 0};
        SDL_GPUTexture* const reflected = surroundings ? surroundings : environment ? environment : white;
        int bound = -1;
        for (const Range& r : ranges) {
            sb.mode[3] = 1;
            if ((lamps && r.lamp != kNoLamp && (*lamps)[r.lamp] <= 0) || !wanted(r)) continue;
            const int kind = r.pass == 0 ? 0 : 1;
            if (bound != kind) {
                SDL_BindGPUGraphicsPipeline(pass, kind == 0 ? solid : blended);
                SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
                bound = kind;
            }
            const std::size_t im = static_cast<std::size_t>(r.image);
            const SDL_GPUTextureSamplerBinding tex[2] = {{r.image >= 0 ? images[im] : white, repeat},
                                                         {reflected, clamp}};
            SDL_BindGPUFragmentSamplers(pass, 0, tex, 2);
            sb.mode[1] = r.image >= 0 ? 1.0f : 0.0f;
            if (lamps && r.lamp != kNoLamp) sb.mode[3] = (*lamps)[r.lamp];
            sb.mode[2] = r.image >= 0 && alpha_test[im] && r.alpha_test ? 1.0f : 0.0f;
            SDL_PushGPUFragmentUniformData(cmd, 0, &sb, sizeof sb);
            SDL_DrawGPUPrimitives(pass, r.count, 1, r.first, 0);
        }
    }

    // Blend: colour = src × ONE + dst × (1 − src alpha), alpha the same (premultiplied "over"; additive light writes
    // alpha 0, clear glass its tint: car.frag).
    SDL_GPUGraphicsPipeline* pipeline(SDL_GPUShader* vs, SDL_GPUShader* fs, bool car_vertices, bool depth_test,
                                      bool depth_write, bool blend, bool bias)
    {
        SDL_GPUVertexBufferDescription buf{};
        buf.slot = 0;
        buf.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        SDL_GPUVertexAttribute attrs[6]{};
        u32 n_attrs = 0;
        if (car_vertices) {
            buf.pitch = sizeof(Vertex);
            const struct { SDL_GPUVertexElementFormat f; u32 off; } a[6] = {
                {SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, pos)},
                {SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, normal)},
                {SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, uv)},
                {SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, diffuse)},
                {SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Vertex, params)},
                {SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, face)}};
            for (u32 i = 0; i < 6; ++i) attrs[i] = SDL_GPUVertexAttribute{i, 0, a[i].f, a[i].off};
            n_attrs = 6;
        } else {
            buf.pitch = 2 * sizeof(float);
            attrs[0] = SDL_GPUVertexAttribute{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0};
            n_attrs = 1;
        }
        SDL_GPUColorTargetDescription target{};
        target.format = kColour;
        if (blend) {
            target.blend_state.enable_blend = true;
            target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
            target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        }
        SDL_GPUGraphicsPipelineCreateInfo info{};
        info.vertex_shader = vs;
        info.fragment_shader = fs;
        info.vertex_input_state.vertex_buffer_descriptions = &buf;
        info.vertex_input_state.num_vertex_buffers = 1;
        info.vertex_input_state.vertex_attributes = attrs;
        info.vertex_input_state.num_vertex_attributes = n_attrs;
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE; // as the software path: no culling
        info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        info.rasterizer_state.enable_depth_clip = true;
        if (bias) {
            // lamps and glass sit on (or just inside) the body: let them through a hair behind it (soft_raster: 0.999)
            info.rasterizer_state.enable_depth_bias = true;
            info.rasterizer_state.depth_bias_constant_factor = -4.0f;
            info.rasterizer_state.depth_bias_slope_factor = -1.0f;
        }
        info.multisample_state.sample_count = samples;
        info.depth_stencil_state.enable_depth_test = depth_test;
        info.depth_stencil_state.enable_depth_write = depth_write;
        info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
        info.target_info.color_target_descriptions = &target;
        info.target_info.num_color_targets = 1;
        info.target_info.depth_stencil_format = depth_format;
        info.target_info.has_depth_stencil_target = true;
        SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(dev, &info);
        if (!p) TXRD2R_LOG_ERROR("GPU car: pipeline: %s", SDL_GetError());
        return p;
    }
};

std::unique_ptr<GpuCarRenderer> GpuCarRenderer::create(SDL_GPUDevice* device, bool on_road, const Graphics& graphics)
{
    if (!device) return nullptr;
    auto impl = std::make_unique<Impl>();
    if (!impl->open(device, graphics, on_road)) return nullptr;
    SDL_GPUShader* car_vs = impl->shader(kCarVertSpirv, sizeof kCarVertSpirv, kCarVertMsl, SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
    SDL_GPUShader* car_fs = impl->shader(kCarFragSpirv, sizeof kCarFragSpirv, kCarFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
    SDL_GPUShader* sh_vs = impl->shader(kShadowVertSpirv, sizeof kShadowVertSpirv, kShadowVertMsl, SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
    SDL_GPUShader* sh_fs = impl->shader(kShadowFragSpirv, sizeof kShadowFragSpirv, kShadowFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);
    SDL_GPUShader* veil_vs = impl->shader(kVeilVertSpirv, sizeof kVeilVertSpirv, kVeilVertMsl, SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
    SDL_GPUShader* veil_fs = impl->shader(kVeilFragSpirv, sizeof kVeilFragSpirv, kVeilFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0);
    if (car_vs && car_fs && sh_vs && sh_fs && veil_vs && veil_fs) {
        impl->solid = impl->pipeline(car_vs, car_fs, true, true, true, false, false);
        impl->blended = impl->pipeline(car_vs, car_fs, true, true, false, true, true);
        impl->shadow = impl->pipeline(sh_vs, sh_fs, false, false, false, true, false);
        impl->veil = impl->pipeline(veil_vs, veil_fs, false, false, false, true, false);
    }
    for (SDL_GPUShader* s : {car_vs, car_fs, sh_vs, sh_fs, veil_vs, veil_fs}) if (s) SDL_ReleaseGPUShader(device, s);
    if (!impl->solid || !impl->blended || !impl->shadow || !impl->veil) return nullptr;

    if (on_road && graphics.shadow > 0) {
        impl->shape_shadow = GpuShadow::create(*impl, graphics.shadow > 1);
        if (!impl->shape_shadow) TXRD2R_LOG_ERROR("GPU car: no shadow of its own shape");
    }

    SDL_GPUSamplerCreateInfo si{};
    si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
    si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    const SDL_GPUSamplerCreateInfo plain = si;
    impl->filter_surfaces(si);
    impl->repeat = SDL_CreateGPUSampler(device, &si);
    si = plain;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    impl->clamp = SDL_CreateGPUSampler(device, &si);
    impl->white = impl->texture(1, 1, kColour, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    const u8 white_px[4] = {255, 255, 255, 255};
    if (!impl->repeat || !impl->clamp || !impl->white || !impl->upload({{impl->white, nullptr, 1, 1, white_px, 4}}))
        return nullptr;
    TXRD2R_LOG_INFO("GPU car: %s shaders, %dx multisampling", impl->format == SDL_GPU_SHADERFORMAT_SPIRV ? "SPIR-V" : "Metal",
                    1 << static_cast<int>(impl->samples));
    return std::unique_ptr<GpuCarRenderer>(new GpuCarRenderer(std::move(impl)));
}

GpuCarRenderer::GpuCarRenderer(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
GpuCarRenderer::~GpuCarRenderer() = default;

bool GpuCarRenderer::set_scene(const CarScene& scene)
{
    Impl& m = *impl_;
    SDL_WaitForGPUIdle(m.dev); // the old scene's buffers may still be in use
    m.release_scene();
    std::vector<GpuUpload> uploads;

    // pictures
    for (const auto& img : scene.images) {
        SDL_GPUTexture* t = nullptr;
        if (!img.rgba.empty() && img.width && img.height) {
            t = m.surface(img.width, img.height, img.rgba, img.alpha_test, uploads);
        }
        m.images.push_back(t);
        m.alpha_test.push_back(img.alpha_test);
    }
    if (!scene.environment.rgba.empty()) {
        m.environment = m.texture(scene.environment.width, scene.environment.height, kColour, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        if (m.environment)
            uploads.push_back({m.environment, nullptr, scene.environment.width, scene.environment.height,
                               scene.environment.rgba.data(), static_cast<u32>(scene.environment.rgba.size())});
    }
    if (!scene.floor_veil.rgba.empty()) {
        m.veil_image = m.texture(scene.floor_veil.width, scene.floor_veil.height, kColour, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        if (m.veil_image)
            uploads.push_back({m.veil_image, nullptr, scene.floor_veil.width, scene.floor_veil.height,
                               scene.floor_veil.rgba.data(), static_cast<u32>(scene.floor_veil.rgba.size())});
    }

    // triangles, grouped by pass, then picture (drawing order inside a pass: soft_raster.cpp)
    std::vector<u32> order(scene.tris.size());
    for (u32 i = 0; i < order.size(); ++i) order[i] = i;
    auto pass_of = [&](const SceneTri& t) { return t.glass ? 2 : t.additive || t.over ? 1 : 0; };
    std::stable_sort(order.begin(), order.end(), [&](u32 a, u32 b) {
        const SceneTri& ta = scene.tris[a];
        const SceneTri& tb = scene.tris[b];
        if (pass_of(ta) != pass_of(tb)) return pass_of(ta) < pass_of(tb);
        if (pass_of(ta) != 0) return false;
        if (ta.part != tb.part) return ta.part < tb.part;
        return ta.image < tb.image; // the blended passes keep the scene's order
    });
    std::vector<Vertex> verts;
    verts.reserve(order.size() * 3);
    for (const u32 i : order) {
        const SceneTri& t = scene.tris[i];
        const int pass = pass_of(t);
        const int image = t.image >= 0 && static_cast<std::size_t>(t.image) < m.images.size() && m.images[static_cast<std::size_t>(t.image)]
                              ? t.image : -1;
        if (m.ranges.empty() || m.ranges.back().pass != pass || m.ranges.back().image != image ||
            m.ranges.back().no_mirror != t.no_mirror || m.ranges.back().alpha_test != t.alpha_test || m.ranges.back().part != t.part || m.ranges.back().lamp != t.lamp)
            m.ranges.push_back(Range{pass, image, t.no_mirror, t.alpha_test, t.part, t.lamp, static_cast<u32>(verts.size()), 0});
        if (i == scene.glow_first) m.glow_offset = static_cast<u32>(verts.size() * sizeof(Vertex));
        add_vertices(t, verts);
        m.ranges.back().count += 3;
    }
    if (m.shape_shadow) m.find_casters(scene, order);
    if (!verts.empty()) {
        SDL_GPUBufferCreateInfo bi{};
        bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        bi.size = static_cast<u32>(verts.size() * sizeof(Vertex));
        m.vertices = SDL_CreateGPUBuffer(m.dev, &bi);
        if (!m.vertices) return false;
        uploads.push_back({nullptr, m.vertices, 0, 0, reinterpret_cast<const u8*>(verts.data()), bi.size});
    }
    static const float quad[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
    SDL_GPUBufferCreateInfo qi{};
    qi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    qi.size = sizeof quad;
    m.shadow_quad = SDL_CreateGPUBuffer(m.dev, &qi);
    if (!m.shadow_quad) return false;
    uploads.push_back({nullptr, m.shadow_quad, 0, 0, reinterpret_cast<const u8*>(quad), qi.size});
    m.floor_y = scene.floor_y();
    m.has_floor_shadow = scene.has_floor_shadow;
    m.light_ambient = scene.light_ambient;
    m.light_colour = scene.light_colour;
    std::copy(scene.bbox_min, scene.bbox_min + 3, m.bbox_min);
    std::copy(scene.bbox_max, scene.bbox_max + 3, m.bbox_max);
    return m.upload(uploads);
}

bool GpuCarRenderer::set_environment(const CarScene& scene)
{
    Impl& m = *impl_;
    const SceneImage& e = scene.environment;
    if (!m.environment || e.rgba.size() != static_cast<std::size_t>(e.width) * e.height * 4u) return false;
    return m.upload({{m.environment, nullptr, e.width, e.height, e.rgba.data(), static_cast<u32>(e.rgba.size())}});
}

bool GpuCarRenderer::set_glows(const CarScene& scene)
{
    Impl& m = *impl_;
    if (!m.vertices || (scene.glows.empty() && scene.road_glows.empty() && scene.flame_first == 0)) return false;
    std::vector<Vertex> verts;
    for (std::size_t i = scene.glow_first; i < scene.tris.size(); ++i) add_vertices(scene.tris[i], verts);
    return m.upload({{nullptr, m.vertices, 0, 0, reinterpret_cast<const u8*>(verts.data()),
                      static_cast<u32>(verts.size() * sizeof(Vertex)), m.glow_offset}});
}

// The eye in a part's own axes, which a shadow has pressed almost flat: the point that they take to where it is.
static void eye_in(const PartPlace& p, const std::array<float, 3>& eye, float out[4])
{
    using Row = std::array<double, 3>;
    const auto across = [&p](std::size_t a, std::size_t b) {
        const Row u{p.axes[a][0], p.axes[a][1], p.axes[a][2]}, v{p.axes[b][0], p.axes[b][1], p.axes[b][2]};
        return Row{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
    };
    const Row to{double{eye[0]} - p.at[0], double{eye[1]} - p.at[1], double{eye[2]} - p.at[2]};
    for (std::size_t i = 0; i < 3; ++i) {
        const Row n = across((i + 1) % 3, (i + 2) % 3);
        const double size = p.axes[i][0] * n[0] + p.axes[i][1] * n[1] + p.axes[i][2] * n[2];
        out[i] = static_cast<float>((to[0] * n[0] + to[1] * n[1] + to[2] * n[2]) / size);
    }
}

void GpuCarRenderer::cast_shadow(const std::array<PartPlace, kCarParts>& parts, bool dull)
{
    Impl& m = *impl_;
    m.shadow_cast = m.shape_shadow && m.vertices && !m.casters.empty() && m.shadow_alpha[0] > 0 &&
                    m.shape_shadow->cast({m.vertices, m.casters, m.casters_low, m.casters_high, m.shadow_alpha[1], m.shadow_alpha[0]}, parts, dull);
}

void GpuCarRenderer::draw_on_road(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const CourseCamera& camera,
                                  const std::array<PartPlace, kCarParts>& parts, const CarLight& light,
                                  const LampLevels& lamps, const CarReflection& reflection)
{
    const Impl& m = *impl_;
    if (!m.vertices) return;
    if (m.shadow_cast) m.shape_shadow->lay(cmd, pass, camera);
    ShadeBlock sb{};
    if (reflection.picture) {
        sb.reflection[0] = reflection.level;
        sb.reflection[1] = reflection.shine;
        sb.reflection[2] = reflection.power;
    }
    int pushed = -1;
    // Every part is drawn in its own axes, with the camera and the lights brought there.
    m.draw_ranges(cmd, pass, sb, [&](const Range& r) {
        const PartPlace& p = parts[r.part];
        if (!p.shown || (m.shadow_cast && r.part >= kShadowPart)) return false;
        sb.mode[3] = p.strength;
        if (pushed == r.part) return true;
        pushed = r.part;
        const auto inwards = [&p](const std::array<float, 3>& v, float out[4]) {
            for (std::size_t i = 0; i < 3; ++i) out[i] = p.axes[i][0] * v[0] + p.axes[i][1] * v[1] + p.axes[i][2] * v[2];
        };
        CameraBlock cb{};
        eye_in(p, camera.eye, cb.eye);
        inwards(camera.right, cb.axis_x);
        inwards(camera.up, cb.axis_y);
        inwards(camera.forward, cb.axis_z);
        std::copy(cb.eye, cb.eye + 3, sb.eye);
        for (std::size_t i = 0; i < 3; ++i) {
            sb.right[i] = cb.axis_x[i];
            sb.down[i] = -cb.axis_y[i];
            sb.fwd[i] = cb.axis_z[i];
            sb.ambient[i] = light.ambient[i];
            inwards(light.to[i], sb.light[i]);
            std::copy(light.colour[i].begin(), light.colour[i].end(), sb.colour[i]);
        }
        cb.axis_x[3] = camera.focal_x;
        cb.axis_y[3] = camera.focal_y;
        cb.turn[0] = 1;
        cb.turn[2] = CourseCamera::kNear;
        cb.turn[3] = CourseCamera::kFar;
        sb.fwd[3] = 1;
        SDL_PushGPUVertexUniformData(cmd, 0, &cb, sizeof cb);
        return true;
    }, &lamps, reflection.picture);
}

SDL_GPUTexture* GpuCarRenderer::draw(const Camera3D& cam, float yaw, u32 width, u32 height, bool floor)
{
    Impl& m = *impl_;
    if (!m.vertices || width == 0 || height == 0) return nullptr;
    if (width != m.width || height != m.height) {
        m.release_targets();
        const SDL_GPUTextureUsageFlags colour_usage =
            SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | (m.samples == SDL_GPU_SAMPLECOUNT_1 ? SDL_GPU_TEXTUREUSAGE_SAMPLER : 0u);
        m.msaa = m.texture(width, height, kColour, colour_usage, m.samples);
        m.depth = m.texture(width, height, m.depth_format, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, m.samples);
        if (m.samples != SDL_GPU_SAMPLECOUNT_1)
            m.resolved = m.texture(width, height, kColour, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
        if (!m.msaa || !m.depth || (m.samples != SDL_GPU_SAMPLECOUNT_1 && !m.resolved)) {
            m.release_targets();
            return nullptr;
        }
        m.width = width;
        m.height = height;
    }
    const bool multisampled = m.samples != SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUTexture* out = multisampled ? m.resolved : m.msaa;

    // camera: the axes prepare_pass() projects with (screen x along forward × up)
    float fz[3] = {cam.target[0] - cam.eye[0], cam.target[1] - cam.eye[1], cam.target[2] - cam.eye[2]};
    normalise(fz);
    float fx[3] = {-fz[2], 0.0f, fz[0]}; // fwd × up: the screen's right (soft_raster.cpp prepare_pass)
    normalise(fx);
    const float fy[3] = {fx[1] * fz[2] - fx[2] * fz[1], fx[2] * fz[0] - fx[0] * fz[2], fx[0] * fz[1] - fx[1] * fz[0]};
    const float t = 1.0f / std::tan(cam.fov_y_deg * 3.14159265f / 360.0f);
    CameraBlock cb{};
    const float eye[4] = {cam.eye[0], cam.eye[1], cam.eye[2], m.floor_y};
    std::copy(eye, eye + 4, cb.eye);
    const float focal_x = t * static_cast<float>(height) / static_cast<float>(width); // over half the width
    for (int i = 0; i < 3; ++i) {
        // with the centre's shift (Camera3D::centre_x) as a share of the depth: the projection divides by it again
        cb.axis_x[i] = fx[i] + fz[i] * 2.0f * cam.centre_x / focal_x;
        cb.axis_y[i] = fy[i];
        cb.axis_z[i] = fz[i];
    }
    cb.axis_x[3] = focal_x;
    cb.axis_y[3] = t * cam.y_scale;
    cb.turn[0] = std::cos(yaw);
    cb.turn[1] = std::sin(yaw);
    cb.turn[2] = kNear;
    cb.turn[3] = kFar;
    // the soft shadow's half-extents (soft_raster.cpp showroom_band)
    cb.half_extent[0] = 0.5f * (m.bbox_max[0] - m.bbox_min[0]) * 1.08f;
    cb.half_extent[1] = 0.5f * (m.bbox_max[2] - m.bbox_min[2]) * 1.15f;

    ShadeBlock sb{};
    std::copy(eye, eye + 4, sb.eye);
    float l1[3] = {20.0f, 100.0f, 60.0f}, l2[3] = {-30.0f, 90.0f, -20.0f}; // car_model.md §8 (soft_raster.cpp)
    normalise(l1);
    normalise(l2);
    for (int i = 0; i < 3; ++i) {
        sb.right[i] = fx[i];
        sb.fwd[i] = fz[i];
    }
    for (int i = 0; i < 3; ++i) {
        sb.ambient[i] = m.light_ambient;
        sb.colour[0][i] = sb.colour[1][i] = m.light_colour;
    }
    sb.fwd[3] = m.environment ? 1.0f : 0.0f;
    sb.reflection[0] = 1;

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(m.dev);
    if (!cmd) return nullptr;
    auto draw_car = [&](SDL_GPURenderPass* pass, bool mirror) {
        cb.axis_z[3] = mirror ? 1.0f : 0.0f;
        // The floor image: the lights mirrored with the car and the environment picture upside down (soft_raster.cpp
        // raster_pass). Turning the lookup's down axis over does the latter, so the shader's own mirror switch (which
        // also dims the image by height, as we did before the veil was known) stays off.
        const float up = mirror ? -1.0f : 1.0f;
        for (int i = 0; i < 3; ++i) {
            sb.light[0][i] = i == 1 ? up * l1[i] : l1[i];
            sb.light[1][i] = i == 1 ? up * l2[i] : l2[i];
            sb.down[i] = up * -fy[i];
        }
        SDL_PushGPUVertexUniformData(cmd, 0, &cb, sizeof cb);
        m.draw_ranges(cmd, pass, sb, [&](const Range& r) { return !(mirror && r.no_mirror); });
    };

    // 1: the floor image (the car mirrored under the floor), then its depth is forgotten
    SDL_GPUColorTargetInfo ct{};
    ct.texture = m.msaa;
    ct.clear_color = SDL_FColor{0, 0, 0, 0};
    ct.load_op = SDL_GPU_LOADOP_CLEAR;
    ct.store_op = SDL_GPU_STOREOP_STORE;
    ct.cycle = true;
    SDL_GPUDepthStencilTargetInfo dt{};
    dt.texture = m.depth;
    dt.clear_depth = 1.0f;
    dt.load_op = SDL_GPU_LOADOP_CLEAR;
    dt.store_op = SDL_GPU_STOREOP_DONT_CARE;
    dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    dt.cycle = true;
    if (floor) {
        if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, &dt)) {
            draw_car(pass, true);
            SDL_EndGPURenderPass(pass);
        }
        ct.load_op = SDL_GPU_LOADOP_LOAD;
        ct.cycle = false;
        dt.cycle = false;
    }
    // 2: the floor's veil, the shadow on the floor, then the car
    if (multisampled) {
        ct.store_op = SDL_GPU_STOREOP_RESOLVE;
        ct.resolve_texture = m.resolved;
        ct.cycle_resolve_texture = true;
    }
    if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, &dt)) {
        cb.axis_z[3] = 0.0f;
        if (floor && m.veil_image) {
            SDL_BindGPUGraphicsPipeline(pass, m.veil);
            const SDL_GPUBufferBinding qb{m.shadow_quad, 0};
            SDL_BindGPUVertexBuffers(pass, 0, &qb, 1);
            const SDL_GPUTextureSamplerBinding tex{m.veil_image, m.clamp};
            SDL_BindGPUFragmentSamplers(pass, 0, &tex, 1);
            const float rows[4] = {kFloorVeilTop, kFloorVeilBottom, 0, 0};
            SDL_PushGPUVertexUniformData(cmd, 0, rows, sizeof rows);
            SDL_DrawGPUPrimitives(pass, 6, 1, 0, 0);
        }
        if (floor && !m.has_floor_shadow) { // stand-in, for scenes without the game's shadow mesh
            SDL_BindGPUGraphicsPipeline(pass, m.shadow);
            const SDL_GPUBufferBinding qb{m.shadow_quad, 0};
            SDL_BindGPUVertexBuffers(pass, 0, &qb, 1);
            SDL_PushGPUVertexUniformData(cmd, 0, &cb, sizeof cb);
            SDL_DrawGPUPrimitives(pass, 6, 1, 0, 0);
        }
        draw_car(pass, false);
        SDL_EndGPURenderPass(pass);
    }
    if (!SDL_SubmitGPUCommandBuffer(cmd)) {
        TXRD2R_LOG_ERROR("GPU car: submit: %s", SDL_GetError());
        return nullptr;
    }
    return out;
}

} // namespace txrd2r
