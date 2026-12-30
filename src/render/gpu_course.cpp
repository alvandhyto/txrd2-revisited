#include "render/gpu_course.hpp"

#include "base/log.hpp"
#include "render/course_scene.hpp"
#include "render/course_sight.hpp"
#include "render/gpu_tools.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>

namespace txrd2r {

namespace {

#include "render/shaders/shaders.inc"

constexpr u32 kMostEffects = (5 * 800 + 2 * 4 * 250) * 6; // corners: all squares the game has for them (0x32F6C0), five times for GRAPHICS' TIRE SMOKE, and two cars' marks
constexpr float kSpritesBeyond = 70.0f; // sprites are drawn up to this much past the game's own draw distance: farther lamps would hang in the sky

struct ViewBlock { // course.vert
    float eye[4], axis_x[4], axis_y[4], axis_z[4], range[4], sprites[4], beam_s[4], beam_t[4];
};
struct LookBlock { // course.frag
    float fog[4], mode[4];
};

struct SunBlock { // sun.vert
    float place[4], across[4], light[4], window[4], share[4];
};

// The light in the lens (0x3B30A0): its size, its place from the sun (0) through the middle of the picture (1), which of
// the three pictures, its colour as 0xRRGGBB with 128 as full.
struct Flare {
    float size, along;
    std::size_t picture;
    u32 colour;
};
constexpr std::array<Flare, 12> kFlares{{{1.0f, 1.3f, 0, 0x808080}, {3.2f, 0.0f, 1, 0x707070}, {1.8f, 0.3f, 0, 0x708078}, {0.92f, 0.6f, 1, 0x607860},
                                         {0.72f, 0.95f, 0, 0x687878}, {0.72f, 1.0f, 0, 0x606050}, {2.4f, 1.0f, 2, 0x505050}, {0.36f, 1.1f, 0, 0x807070},
                                         {0.92f, 1.2f, 1, 0x608080}, {0.8f, 1.5f, 0, 0x705078}, {2.4f, 2.0f, 2, 0x507050}, {1.6f, 2.3f, 0, 0x507878}}};
constexpr float kScreenHigh = 448; // the game's pixels
constexpr float kPixelShape = 0.9125f;                // how much less high than wide a square is in them
constexpr int kSight = 16;                            // pixels each way around the sun that tell how much of it is seen

float dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// The horizontal distance from the camera to a box.
float distance_to(const CourseDraw& d, const Vec3& eye)
{
    const float x = std::max({d.min[0] - eye[0], eye[0] - d.max[0], 0.0f}), z = std::max({d.min[2] - eye[2], eye[2] - d.max[2], 0.0f});
    return std::hypot(x, z);
}

// False if the whole box is on the far side of one edge of the picture.
bool in_view(const CourseDraw& d, const CourseCamera& cam)
{
    int left = 0, right = 0, below = 0, above = 0, behind = 0;
    for (int i = 0; i < 8; ++i) {
        const Vec3 p{(i & 1 ? d.max : d.min)[0] - cam.eye[0], (i & 2 ? d.max : d.min)[1] - cam.eye[1], (i & 4 ? d.max : d.min)[2] - cam.eye[2]};
        const float x = dot(p, cam.right) * cam.focal_x, y = dot(p, cam.up) * cam.focal_y, z = dot(p, cam.forward);
        left += x < -z;
        right += x > z;
        below += y < -z;
        above += y > z;
        behind += z < CourseCamera::kNear;
    }
    return left < 8 && right < 8 && below < 8 && above < 8 && behind < 8;
}

} // namespace

CourseCamera CourseCamera::looking(const Vec3& eye, float heading, float pitch)
{
    const float sh = std::sin(heading), ch = std::cos(heading), sp = std::sin(pitch), cp = std::cos(pitch);
    CourseCamera c;
    c.eye = eye;
    c.forward = {sh * cp, sp, ch * cp};
    c.right = {-ch, 0, sh};
    c.up = {-sh * sp, cp, -ch * sp};
    return c;
}

CourseCamera CourseCamera::widened(float times) const
{
    CourseCamera c = *this;
    c.focal_x /= times;
    c.across *= times;
    return c;
}

struct GpuCourseRenderer::Impl : GpuTools {
    enum Pipeline { kSolid, kSolidOver, kMix, kMixOver, kSubtract, kSubtractOver, kSky, kSkyMix, kPipelines }; // Over: no depth written
    using Sides = std::array<std::array<SDL_GPUGraphicsPipeline*, kPipelines>, 3>; // both sides; one side; one side in a mirror
    std::array<Sides, 2> pipelines{}; // whole; cut out by the alpha test
    SDL_GPUGraphicsPipeline* forget_depth = nullptr;
    enum SunPipeline { kSunBehind, kSunInLens, kSunPipelines }; // behind everything near; over everything
    std::array<SDL_GPUGraphicsPipeline*, kSunPipelines> sun_pipelines{};
    std::array<std::array<SDL_GPUGraphicsPipeline*, 3>, 2> sight_pipelines{}; // whatever is there turns `sight` black; as above
    std::array<SDL_GPUSampler*, 4> samplers{}; // bit 0: u repeats, bit 1: v
    SDL_GPUTexture* white = nullptr;
    SDL_GPUTexture* beam_picture = nullptr;
    const HeadlightBeam* beam = nullptr; // of the picture being drawn
    int arrow = -1;
    u32 reflection_size = 128;

    // of the course
    SDL_GPUBuffer* vertices = nullptr;
    SDL_GPUBuffer* effect_vertices = nullptr;
    std::vector<CourseDraw> marks, effects; // flat on the road; in the air
    std::vector<SDL_GPUTexture*> tiles;
    std::vector<u8> tile_sampler;
    std::vector<std::array<float, 2>> tile_size;
    CourseScene course; // without its pictures and vertices

    struct Targets {
        SDL_GPUTexture *msaa = nullptr, *depth = nullptr, *resolved = nullptr;
        u32 width = 0, height = 0;
        SDL_GPUTexture* picture() const { return resolved ? resolved : msaa; }
    };
    Targets view, reflection, mirror;
    SDL_GPUTexture* sight = nullptr;              // the pixels around the sun: white where nothing hides it
    std::optional<std::array<float, 4>> sight_of; // of the last picture: which of them lay on it; none: the sun was off it

    ~Impl()
    {
        release_scene();
        release_targets(view);
        release_targets(reflection);
        release_targets(mirror);
        for (auto* t : {white, sight}) if (t) SDL_ReleaseGPUTexture(dev, t);
        for (auto* s : samplers) if (s) SDL_ReleaseGPUSampler(dev, s);
        for (auto& kind : pipelines) for (auto& sides : kind) for (auto* p : sides) if (p) SDL_ReleaseGPUGraphicsPipeline(dev, p);
        if (forget_depth) SDL_ReleaseGPUGraphicsPipeline(dev, forget_depth);
        for (auto* p : sun_pipelines) if (p) SDL_ReleaseGPUGraphicsPipeline(dev, p);
        for (auto& kind : sight_pipelines) for (auto* p : kind) if (p) SDL_ReleaseGPUGraphicsPipeline(dev, p);
    }
    void release_scene()
    {
        for (auto* b : {vertices, effect_vertices}) if (b) SDL_ReleaseGPUBuffer(dev, b);
        for (auto* t : tiles) if (t) SDL_ReleaseGPUTexture(dev, t);
        if (beam_picture) SDL_ReleaseGPUTexture(dev, beam_picture);
        vertices = effect_vertices = nullptr;
        marks.clear();
        effects.clear();
        beam_picture = nullptr;
        tiles.clear();
        tile_sampler.clear();
        tile_size.clear();
        course = {};
        sight_of.reset();
    }
    void release_targets(Targets& to) const
    {
        for (SDL_GPUTexture** t : {&to.msaa, &to.depth, &to.resolved}) {
            if (*t) SDL_ReleaseGPUTexture(dev, *t);
            *t = nullptr;
        }
        to.width = to.height = 0;
    }

    enum class Use { Scenery, Sight, Sun, Forget };
    SDL_GPUGraphicsPipeline* pipeline(SDL_GPUShader* vs, SDL_GPUShader* fs, CourseBlend blend, SDL_GPUCullMode cull, bool depth_test,
                                      bool depth_write, Use use = Use::Scenery) const
    {
        SDL_GPUVertexBufferDescription buf{};
        buf.pitch = sizeof(CourseVertex);
        buf.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        const SDL_GPUVertexAttribute attrs[5] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(CourseVertex, pos)},
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(CourseVertex, uv)},
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(CourseVertex, rgba)},
            {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(CourseVertex, a)},
            {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(CourseVertex, b)}};
        SDL_GPUColorTargetDescription target{};
        target.format = kColour;
        if (blend != CourseBlend::Opaque) {
            auto& b = target.blend_state;
            const bool subtract = blend == CourseBlend::Subtract;
            b.enable_blend = true;
            b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA; // 1 for light: its alpha is 0
            b.color_blend_op = subtract ? SDL_GPU_BLENDOP_REVERSE_SUBTRACT : SDL_GPU_BLENDOP_ADD;
            b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
            b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        }
        if (use == Use::Sight) { // black, whatever the shader makes
            auto& b = target.blend_state;
            b.enable_blend = true;
            b.src_color_blendfactor = b.dst_color_blendfactor = b.src_alpha_blendfactor = b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
            b.color_blend_op = b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        }
        if (use == Use::Forget) { // the depth alone
            target.blend_state.enable_color_write_mask = true;
            target.blend_state.color_write_mask = 0;
        }
        SDL_GPUGraphicsPipelineCreateInfo info{};
        info.vertex_shader = vs;
        info.fragment_shader = fs;
        if (use == Use::Scenery || use == Use::Sight) info.vertex_input_state = {&buf, 1, attrs, 5};
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        info.rasterizer_state.cull_mode = cull;
        info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        info.rasterizer_state.enable_depth_clip = true;
        info.multisample_state.sample_count = use == Use::Sight ? SDL_GPU_SAMPLECOUNT_1 : samples;
        info.depth_stencil_state.enable_depth_test = depth_test;
        info.depth_stencil_state.enable_depth_write = depth_write;
        info.depth_stencil_state.compare_op = use == Use::Forget ? SDL_GPU_COMPAREOP_ALWAYS : SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
        info.target_info.color_target_descriptions = &target;
        info.target_info.num_color_targets = 1;
        info.target_info.depth_stencil_format = depth_format;
        info.target_info.has_depth_stencil_target = use != Use::Sight;
        SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(dev, &info);
        if (!p) TXRD2R_LOG_ERROR("GPU course: pipeline: %s", SDL_GetError());
        return p;
    }

    bool make()
    {
        SDL_GPUShader* vs = shader(kCourseVertSpirv, sizeof kCourseVertSpirv, kCourseVertMsl, SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
        SDL_GPUShader* whole = shader(kCourseFragSpirv, sizeof kCourseFragSpirv, kCourseFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
        SDL_GPUShader* cut = shader(kCourseCutFragSpirv, sizeof kCourseCutFragSpirv, kCourseCutFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
        for (std::size_t kind = 0; vs && whole && cut && kind < 2; ++kind) {
            SDL_GPUShader* const fs = kind ? cut : whole;
            for (std::size_t i = 0; i < pipelines[kind].size(); ++i) {
                auto& p = pipelines[kind][i];
                const SDL_GPUCullMode one = std::array{SDL_GPU_CULLMODE_NONE, SDL_GPU_CULLMODE_BACK, SDL_GPU_CULLMODE_FRONT}[i];
                p[kSolid] = pipeline(vs, fs, CourseBlend::Opaque, one, true, true);
                p[kSolidOver] = pipeline(vs, fs, CourseBlend::Opaque, one, true, false);
                p[kMix] = pipeline(vs, fs, CourseBlend::Mix, one, true, true);
                p[kMixOver] = pipeline(vs, fs, CourseBlend::Mix, one, true, false);
                p[kSubtract] = pipeline(vs, fs, CourseBlend::Subtract, one, true, true);
                p[kSubtractOver] = pipeline(vs, fs, CourseBlend::Subtract, one, true, false);
                p[kSky] = pipeline(vs, fs, CourseBlend::Opaque, one, false, false);
                p[kSkyMix] = pipeline(vs, fs, CourseBlend::Mix, one, false, false);
                sight_pipelines[kind][i] = pipeline(vs, fs, CourseBlend::Opaque, one, false, false, Use::Sight);
            }
        }
        SDL_GPUShader* sun_vs = shader(kSunVertSpirv, sizeof kSunVertSpirv, kSunVertMsl, SDL_GPU_SHADERSTAGE_VERTEX, 1, 1);
        SDL_GPUShader* sun_fs = shader(kSunFragSpirv, sizeof kSunFragSpirv, kSunFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0);
        for (std::size_t i = 0; sun_vs && sun_fs && i < sun_pipelines.size(); ++i)
            sun_pipelines[i] = pipeline(sun_vs, sun_fs, CourseBlend::Add, SDL_GPU_CULLMODE_NONE, i == kSunBehind, false, Use::Sun);
        SDL_GPUShader* forget_vs = shader(kForgetVertSpirv, sizeof kForgetVertSpirv, kForgetVertMsl, SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
        SDL_GPUShader* forget_fs = shader(kForgetFragSpirv, sizeof kForgetFragSpirv, kForgetFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);
        if (forget_vs && forget_fs)
            forget_depth = pipeline(forget_vs, forget_fs, CourseBlend::Opaque, SDL_GPU_CULLMODE_NONE, true, true, Use::Forget);
        for (auto* s : {vs, whole, cut, sun_vs, sun_fs, forget_vs, forget_fs}) if (s) SDL_ReleaseGPUShader(dev, s);
        if (!forget_depth || std::ranges::find(sun_pipelines, nullptr) != sun_pipelines.end()) return false;
        for (const auto& kind : sight_pipelines)
            if (std::ranges::find(kind, nullptr) != kind.end()) return false;
        for (const auto& kind : pipelines)
            for (const auto& sides : kind)
                if (std::ranges::find(sides, nullptr) != sides.end()) return false;
        for (std::size_t i = 0; i < samplers.size(); ++i) { // the game draws courses without smaller versions of the pictures: filter 0
            SDL_GPUSamplerCreateInfo si{};
            si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
            si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
            si.address_mode_u = i & 1 ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
            si.address_mode_v = i & 2 ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
            si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
            filter_surfaces(si);
            samplers[i] = SDL_CreateGPUSampler(dev, &si);
            if (!samplers[i]) return false;
        }
        white = texture(1, 1, kColour, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        sight = texture(kSight, kSight, kColour, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
        const u8 one[4] = {255, 255, 255, 255};
        return white && sight && upload({{white, nullptr, 1, 1, one, 4}});
    }

    bool size_targets(Targets& to, u32 w, u32 h) const
    {
        if (w == to.width && h == to.height) return true;
        release_targets(to);
        const bool several = samples != SDL_GPU_SAMPLECOUNT_1;
        to.msaa = texture(w, h, kColour, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | (several ? 0u : SDL_GPU_TEXTUREUSAGE_SAMPLER), samples);
        to.depth = texture(w, h, depth_format, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, samples);
        if (several) to.resolved = texture(w, h, kColour, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
        if (!to.msaa || !to.depth || (several && !to.resolved)) {
            release_targets(to);
            return false;
        }
        to.width = w;
        to.height = h;
        return true;
    }

    // One kind of thing in one picture: sky, scenery or sprites, with its fog. `sun`, a narrow view towards it: only what can hide
    // it, into `sight`.
    void draw(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const std::vector<CourseDraw>& draws, const CourseCamera& cam,
              CourseAtmosphere::Set set, bool sprites, const std::vector<bool>* seen = nullptr, const CourseCamera* sun = nullptr,
              bool fogged = true, SDL_GPUBuffer* from = nullptr) const
    {
        const CourseFog& fog = course.atmosphere.fog[set];
        const bool sky = set == CourseAtmosphere::Sky, near = !sky && set != CourseAtmosphere::FarScenery;
        ViewBlock vb{};
        for (std::size_t i = 0; i < 3; ++i) {
            vb.eye[i] = cam.eye[i];
            vb.axis_x[i] = cam.right[i];
            vb.axis_y[i] = cam.up[i];
            vb.axis_z[i] = cam.forward[i];
        }
        vb.eye[3] = sky ? 1.0f : 0.0f;
        vb.axis_x[3] = cam.focal_x;
        vb.axis_y[3] = cam.focal_y;
        vb.axis_z[3] = sky ? 0.0f : 1.0f;
        vb.range[0] = CourseCamera::kNear;
        vb.range[1] = CourseCamera::kFar;
        vb.range[2] = fogged ? fog.start : 2 * CourseCamera::kFar;
        vb.range[3] = fogged ? std::max(fog.effective_end(), fog.start + 0.001f) : 4 * CourseCamera::kFar;
        const float level = std::hypot(cam.forward[0], cam.forward[2]);
        vb.sprites[0] = level > 0 ? cam.forward[2] / level : 1.0f;
        vb.sprites[1] = level > 0 ? cam.forward[0] / level : 0.0f;
        vb.sprites[2] = sprites ? 1.0f : 0.0f;
        vb.sprites[3] = cam.tilt;
        if (beam) {
            for (std::size_t i = 0; i < 3; ++i) {
                vb.beam_s[i] = -beam->right[i] / beam->width;
                vb.beam_t[i] = beam->way[i] / beam->length;
            }
            vb.beam_s[3] = 0.5f + dot(beam->right, beam->eye) / beam->width;
            vb.beam_t[3] = -dot(beam->way, beam->eye) / beam->length;
        }
        SDL_PushGPUVertexUniformData(cmd, 0, &vb, sizeof vb);
        const SDL_GPUBufferBinding buffer{from ? from : vertices, 0};
        int bound = -1;
        for (const CourseDraw& d : draws) {
            if (seen && d.slot >= 0 && (static_cast<std::size_t>(d.slot) >= seen->size() || !(*seen)[static_cast<std::size_t>(d.slot)])) continue;
            if (sun && (!d.writes_depth || !in_view(d, *sun))) continue;
            if (near && (sprites ? distance_to(d, cam.eye) > course.atmosphere.own_distance(set) + kSpritesBeyond : !in_view(d, cam))) continue;
            const bool light = d.blend == CourseBlend::Add || d.blend == CourseBlend::Subtract;
            int p = d.blend == CourseBlend::Opaque ? kSolid : d.blend == CourseBlend::Subtract ? kSubtract : kMix;
            if (!d.writes_depth) ++p;
            if (sky) p = d.blend == CourseBlend::Opaque ? kSky : kSkyMix;
            const std::size_t sides = !d.one_sided ? 0 : cam.mirrored ? 2 : 1, kind = d.cut_out ? 1 : 0;
            if (const int wanted = p + static_cast<int>(sides + 3 * kind) * kPipelines; wanted != bound) {
                SDL_BindGPUGraphicsPipeline(pass, sun ? sight_pipelines[kind][sides] : pipelines[kind][sides][static_cast<std::size_t>(p)]);
                SDL_BindGPUVertexBuffers(pass, 0, &buffer, 1);
                bound = wanted;
            }
            const auto t = static_cast<std::size_t>(d.tile);
            const SDL_GPUTextureSamplerBinding tex[2] = {{d.tile < 0 ? white : tiles[t], samplers[d.tile < 0 ? 0u : tile_sampler[t]]},
                                                         {beam_picture, samplers[0]}};
            SDL_BindGPUFragmentSamplers(pass, 0, tex, 2);
            LookBlock lb{};
            for (int c = 0; c < 3 && !light; ++c) lb.fog[c] = static_cast<float>(fog.colour >> (16 - 8 * c) & 255) / 255.0f;
            lb.mode[1] = d.blend == CourseBlend::Opaque ? 0.0f : light ? 2.0f : 1.0f;
            lb.mode[2] = beam && set == CourseAtmosphere::MainView && d.headlights ? 1.0f : 0.0f;
            SDL_PushGPUFragmentUniformData(cmd, 0, &lb, sizeof lb);
            SDL_DrawGPUPrimitives(pass, d.count, 1, d.first, 0);
        }
    }

    // By group, which of its chunks to draw.
    std::vector<std::vector<bool>> in_sight(const Vec3& eye, CourseAtmosphere::Set set) const
    {
        std::vector<SceneryInSight> groups;
        for (const auto& g : course.groups) groups.push_back({g.visibility, g.ground});
        return scenery_in_sight(groups, course.hiding, eye, course.atmosphere.own_distance(set), course.atmosphere.fog[set].draw_distance);
    }

    // Signs, gates and posts, after all scenery.
    void models(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const CourseCamera& cam, CourseAtmosphere::Set set,
                std::vector<CourseDraw> CourseScene::Model::*part, const CourseCamera* sun = nullptr) const
    {
        for (const auto& model : course.models)
            if (txrd2r::in_sight(course.hiding, cam.eye, model.centre, model.marks)) draw(cmd, pass, model.*part, cam, set, false, nullptr, sun);
        if (arrow >= 0 && arrow < static_cast<int>(course.arrows.size()))
            draw(cmd, pass, course.arrows[static_cast<std::size_t>(arrow)].*part, cam, set, false, nullptr, sun);
        if (!sun) draw(cmd, pass, course.numbers, cam, set, true, nullptr, nullptr, false);
    }

    void draw_effects(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const std::vector<CourseDraw>& draws, const CourseCamera& cam,
                      CourseAtmosphere::Set set) const
    {
        draw(cmd, pass, draws, cam, set, false, nullptr, nullptr, true, effect_vertices);
    }

    // Where the sun is on the picture, in the game's pixels; none if it is behind the camera, or this course has none.
    std::optional<std::array<float, 2>> sun_on(const CourseCamera& cam) const
    {
        if (course.sun.sprite < 0) return std::nullopt;
        const Vec3 way = course.atmosphere.to_sun();
        const float ahead = dot(way, cam.forward);
        if (ahead <= 0) return std::nullopt;
        return std::array{(1 + dot(way, cam.right) * cam.focal_x / ahead) * cam.across / 2, (1 - dot(way, cam.up) * cam.focal_y / ahead) * kScreenHigh / 2};
    }

    // The sun, then what its light does in the lens (docs/formats/course.md §9.8).
    void draw_sun(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const std::array<float, 2>& at, float across) const
    {
        const auto sprite = [&](int tile, const SunBlock& block) {
            const auto t = static_cast<std::size_t>(tile);
            const SDL_GPUTextureSamplerBinding seen{sight, samplers[0]}, picture{tiles[t], samplers[0]};
            SDL_BindGPUVertexSamplers(pass, 0, &seen, 1);
            SDL_BindGPUFragmentSamplers(pass, 0, &picture, 1);
            SDL_PushGPUVertexUniformData(cmd, 0, &block, sizeof block);
            SDL_DrawGPUPrimitives(pass, 6, 1, 0, 0);
        };
        const auto extent = [&](int tile) { return tile_size[static_cast<std::size_t>(tile)]; };
        const float squeeze = 640 / across; // the shader counts 640 pixels, however wide the picture is
        const float dx = at[0] - across / 2, dy = at[1] - kScreenHigh / 2;

        SunBlock b{};
        const auto lay = [&b, squeeze](float wide, float high, float turn) {
            b.across[0] = wide * std::cos(turn) * squeeze;
            b.across[1] = wide * std::sin(turn);
            b.across[2] = -high * std::sin(turn) * squeeze;
            b.across[3] = high * std::cos(turn);
        };
        const auto [wide, high] = extent(course.sun.sprite);
        b.place[0] = at[0] * squeeze;
        b.place[1] = at[1];
        b.place[2] = b.place[3] = 0.5f;
        std::ranges::fill(b.light, 1.0f);
        lay(wide * course.atmosphere.sun_size[0], high * course.atmosphere.sun_size[1] * kPixelShape, std::atan2(dx, dy));
        SDL_BindGPUGraphicsPipeline(pass, sun_pipelines[kSunBehind]);
        sprite(course.sun.sprite, b);
        if (!sight_of || course.sun.glow < 0) return; // a parking lot has only the sun itself

        SDL_BindGPUGraphicsPipeline(pass, sun_pipelines[kSunInLens]);
        std::ranges::copy(*sight_of, b.window);
        b.place[2] = b.place[3] = 0;
        b.share[0] = 1;
        for (int quarter = 0; quarter < 4; ++quarter) {
            const auto [w, h] = extent(course.sun.glow);
            lay(w * course.atmosphere.glow_size, h * course.atmosphere.glow_size * kPixelShape, static_cast<float>(quarter) * 1.57079633f);
            sprite(course.sun.glow, b);
        }
        b.place[2] = b.place[3] = 0.5f;
        b.share[0] = 0;
        b.share[1] = 1;
        for (const Flare& f : kFlares) {
            const int tile = course.sun.flares[f.picture];
            const auto [w, h] = extent(tile);
            b.place[0] = (at[0] - dx * f.along) * squeeze;
            b.place[1] = at[1] - dy * f.along;
            for (int c = 0; c < 3; ++c) b.light[c] = static_cast<float>(f.colour >> (16 - 8 * c) & 255) / 128.0f;
            lay(w * f.size, h * f.size * kPixelShape, 0);
            sprite(tile, b);
        }
    }

    // What hides the sun there, for the next picture: the console measures it in the depth of the one it has finished.
    void look_at_sun(const CourseCamera& cam, const std::optional<std::array<float, 2>>& at)
    {
        sight_of.reset();
        if (!at || course.sun.glow < 0) return;
        const float left = std::floor((*at)[0]) - kSight / 2, top = std::floor((*at)[1]) - kSight / 2;
        const std::array<float, 4> window{std::max(0.0f, -left), std::max(0.0f, -top), std::min<float>(kSight, cam.across - left),
                                          std::min<float>(kSight, kScreenHigh - top)};
        if (window[0] >= window[2] || window[1] >= window[3]) return;
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(dev);
        if (!cmd) return;
        SDL_GPUColorTargetInfo ct{};
        ct.texture = sight;
        ct.clear_color = {1, 1, 1, 1};
        ct.load_op = SDL_GPU_LOADOP_CLEAR;
        ct.store_op = SDL_GPU_STOREOP_STORE;
        ct.cycle = true;
        if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr)) {
            const SDL_GPUViewport whole{-left, -top, cam.across, kScreenHigh, 0, 1};
            SDL_SetGPUViewport(pass, &whole);
            const Vec3 way = course.atmosphere.to_sun();
            CourseCamera narrow = CourseCamera::looking(cam.eye, std::atan2(way[0], way[2]), std::asin(way[1]));
            narrow.focal_x = narrow.focal_y = 40; // a little more than the pixels cover anywhere on the picture
            draw(cmd, pass, course.far, cam, CourseAtmosphere::FarScenery, false, nullptr, &narrow);
            const auto seen = in_sight(cam.eye, CourseAtmosphere::MainView);
            for (std::size_t i = 0; i < seen.size(); ++i) {
                if (seen[i].empty()) continue;
                draw(cmd, pass, course.groups[i].early, cam, CourseAtmosphere::MainView, false, &seen[i], &narrow);
                draw(cmd, pass, course.groups[i].late, cam, CourseAtmosphere::MainView, false, &seen[i], &narrow);
            }
            models(cmd, pass, cam, CourseAtmosphere::MainView, &CourseScene::Model::meshes, &narrow);
            SDL_EndGPURenderPass(pass);
        }
        if (SDL_SubmitGPUCommandBuffer(cmd)) sight_of = window;
    }

    // Draws a picture; the depth is forgotten between its two parts. All in one pass: a phone's graphics chip keeps a pass's many
    // samples to itself, and would have to write them all to memory and read them back between two.
    template <class Backdrop, class Scenery>
    SDL_GPUTexture* picture(const Targets& to, u32 clear, const Backdrop& backdrop, const Scenery& scenery) const
    {
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(dev);
        if (!cmd) return nullptr;
        SDL_GPUColorTargetInfo ct{};
        ct.texture = to.msaa;
        ct.clear_color = {static_cast<float>(clear >> 16 & 255) / 255.0f, static_cast<float>(clear >> 8 & 255) / 255.0f,
                          static_cast<float>(clear & 255) / 255.0f, 1.0f};
        ct.load_op = SDL_GPU_LOADOP_CLEAR;
        ct.store_op = SDL_GPU_STOREOP_STORE;
        ct.cycle = true;
        if (to.resolved) {
            ct.store_op = SDL_GPU_STOREOP_RESOLVE;
            ct.resolve_texture = to.resolved;
            ct.cycle_resolve_texture = true;
        }
        SDL_GPUDepthStencilTargetInfo dt{};
        dt.texture = to.depth;
        dt.clear_depth = 1.0f;
        dt.load_op = SDL_GPU_LOADOP_CLEAR;
        dt.store_op = SDL_GPU_STOREOP_DONT_CARE;
        dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
        dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        dt.cycle = true;
        if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, &dt)) {
            backdrop(cmd, pass);
            SDL_BindGPUGraphicsPipeline(pass, forget_depth);
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
            scenery(cmd, pass);
            SDL_EndGPURenderPass(pass);
        }
        if (!SDL_SubmitGPUCommandBuffer(cmd)) {
            TXRD2R_LOG_ERROR("GPU course: submit: %s", SDL_GetError());
            return nullptr;
        }
        return to.picture();
    }

    // A picture beside the main one: its sky, then all its parts of every group in sight.
    SDL_GPUTexture* extra(const Targets& to, const CourseCamera& cam, CourseAtmosphere::Set set, const std::vector<CourseDraw>& sky,
                          CourseScene::Group::Extra CourseScene::Group::*part, std::vector<CourseDraw> CourseScene::Model::*model, bool people,
                          const Cars& cars = {})
    {
        beam = nullptr;
        const CourseFog& fog = course.atmosphere.fog[set];
        return picture(to, fog.clear, [&](SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass) {
            draw(cmd, pass, sky, cam, CourseAtmosphere::Sky, false);
        }, [&](SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass) {
            const auto seen = in_sight(cam.eye, set);
            for (std::size_t i = 0; i < seen.size(); ++i) {
                if (seen[i].empty()) continue;
                const auto& e = course.groups[i].*part;
                draw(cmd, pass, e.meshes, cam, set, false, &seen[i]);
                draw(cmd, pass, e.glows, cam, set, true);
                if (people) draw(cmd, pass, e.people, cam, set, true);
            }
            models(cmd, pass, cam, set, model);
            if (set == CourseAtmosphere::Mirror) draw_effects(cmd, pass, marks, cam, set);
            if (cars) cars(cmd, pass);
            if (set == CourseAtmosphere::Mirror) draw_effects(cmd, pass, effects, cam, set);
        });
    }
};

std::unique_ptr<GpuCourseRenderer> GpuCourseRenderer::create(SDL_GPUDevice* device, const Graphics& graphics)
{
    if (!device) return nullptr;
    auto impl = std::make_unique<Impl>();
    if (!impl->open(device, graphics, true) || !impl->make()) return nullptr;
    impl->reflection_size = static_cast<u32>(graphics.reflection);
    return std::unique_ptr<GpuCourseRenderer>(new GpuCourseRenderer(std::move(impl)));
}

GpuCourseRenderer::GpuCourseRenderer(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
GpuCourseRenderer::~GpuCourseRenderer() = default;

bool GpuCourseRenderer::set_scene(const CourseScene& scene)
{
    Impl& m = *impl_;
    SDL_WaitForGPUIdle(m.dev); // the old course may still be in use
    m.release_scene();
    if (scene.vertices.empty()) return false;
    std::vector<GpuUpload> uploads;
    std::vector<bool> cut_out(scene.tiles.size());
    const auto mark = [&](const std::vector<CourseDraw>& draws) {
        for (const CourseDraw& d : draws)
            if (d.cut_out && d.tile >= 0) cut_out[static_cast<std::size_t>(d.tile)] = true;
    };
    for (const auto& g : scene.groups)
        for (const auto* draws : {&g.early, &g.late, &g.people}) mark(*draws);
    for (const auto* draws : {&scene.far, &scene.numbers}) mark(*draws);
    for (const auto& model : scene.models) mark(model.meshes);
    for (const CourseTile& t : scene.tiles) {
        SDL_GPUTexture* tex = m.surface(t.width, t.height, t.rgba, cut_out[m.tiles.size()], uploads);
        m.tiles.push_back(tex);
        m.tile_sampler.push_back(static_cast<u8>((t.repeat_u ? 1 : 0) | (t.repeat_v ? 2 : 0)));
        m.tile_size.push_back({static_cast<float>(t.width), static_cast<float>(t.height)});
        if (!tex) return false;
    }
    m.beam_picture = m.texture(scene.beam.width, scene.beam.height, Impl::kColour, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if (!m.beam_picture) return false;
    uploads.push_back({m.beam_picture, nullptr, scene.beam.width, scene.beam.height, scene.beam.rgba.data(), static_cast<u32>(scene.beam.rgba.size())});
    SDL_GPUBufferCreateInfo bi{};
    bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    bi.size = static_cast<u32>(scene.vertices.size() * sizeof(CourseVertex));
    m.vertices = SDL_CreateGPUBuffer(m.dev, &bi);
    if (!m.vertices) return false;
    uploads.push_back({nullptr, m.vertices, 0, 0, reinterpret_cast<const u8*>(scene.vertices.data()), bi.size});
    if (!scene.effects.empty()) {
        bi.size = kMostEffects * sizeof(CourseVertex);
        m.effect_vertices = SDL_CreateGPUBuffer(m.dev, &bi);
        if (!m.effect_vertices) return false;
    }
    m.course.effects = scene.effects;
    m.course.sky = scene.sky;
    m.course.far = scene.far;
    m.course.reflected_sky = scene.reflected_sky;
    m.course.groups = scene.groups;
    m.course.models = scene.models;
    m.course.arrows = scene.arrows;
    m.course.numbers = scene.numbers;
    m.course.hiding = scene.hiding;
    m.course.sun = scene.sun;
    m.course.atmosphere = scene.atmosphere;
    return m.upload(uploads);
}

void GpuCourseRenderer::set_effects(const CourseEffects& seen)
{
    Impl& m = *impl_;
    m.marks.clear();
    m.effects.clear();
    if (!m.effect_vertices || seen.vertices.empty()) return;
    const std::span<const CourseVertex> sent = std::span(seen.vertices).first(std::min<std::size_t>(seen.vertices.size(), kMostEffects));
    if (!m.upload({{nullptr, m.effect_vertices, 0, 0, reinterpret_cast<const u8*>(sent.data()), static_cast<u32>(sent.size_bytes())}})) return;
    for (const CourseEffects::Batch& b : seen.batches) {
        if (b.first >= sent.size() || b.count == 0) continue;
        CourseDraw d;
        d.tile = b.picture < 0 ? -1 : m.course.effects[static_cast<std::size_t>(b.picture)];
        d.blend = b.blend;
        d.cut_out = d.writes_depth = b.blend == CourseBlend::Opaque;
        d.first = b.first;
        d.count = std::min(b.count, static_cast<u32>(sent.size()) - b.first);
        d.min = d.max = sent[b.first].pos;
        for (const CourseVertex& v : sent.subspan(d.first, d.count))
            for (std::size_t k = 0; k < 3; ++k) {
                d.min[k] = std::min(d.min[k], v.pos[k]);
                d.max[k] = std::max(d.max[k], v.pos[k]);
            }
        (b.picture < 0 ? m.marks : m.effects).push_back(d);
    }
}

void GpuCourseRenderer::point_at(int gate) { impl_->arrow = gate; }

SDL_GPUTexture* GpuCourseRenderer::draw(const CourseCamera& cam, u32 width, u32 height, const Cars& cars, const HeadlightBeam* beam)
{
    Impl& m = *impl_;
    if (!m.vertices || !width || !height || !m.size_targets(m.view, width, height)) return nullptr;
    m.beam = beam;
    auto sun = m.sun_on(cam);
    if (sun && (*sun)[0] >= covered[0] && (*sun)[0] <= covered[0] + covered[2] && (*sun)[1] >= covered[1] && (*sun)[1] <= covered[1] + covered[3])
        sun.reset();
    const CourseFog& fog = m.course.atmosphere.fog[CourseAtmosphere::MainView];
    SDL_GPUTexture* made = m.picture(m.view, fog.clear, [&](SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass) {
        m.draw(cmd, pass, m.course.sky, cam, CourseAtmosphere::Sky, false);
        m.draw(cmd, pass, m.course.far, cam, CourseAtmosphere::FarScenery, false);
    }, [&](SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass) {
        const auto seen = m.in_sight(cam.eye, CourseAtmosphere::MainView);
        for (std::size_t i = 0; i < seen.size(); ++i)
            if (!seen[i].empty()) m.draw(cmd, pass, m.course.groups[i].early, cam, CourseAtmosphere::MainView, false, &seen[i]);
        for (std::size_t i = 0; i < seen.size(); ++i) {
            if (seen[i].empty()) continue;
            const auto& g = m.course.groups[i];
            m.draw(cmd, pass, g.late, cam, CourseAtmosphere::MainView, false, &seen[i]);
            m.draw(cmd, pass, g.glows, cam, CourseAtmosphere::MainView, true);
            if (people) m.draw(cmd, pass, g.people, cam, CourseAtmosphere::MainView, true);
        }
        m.models(cmd, pass, cam, CourseAtmosphere::MainView, &CourseScene::Model::meshes);
        m.draw_effects(cmd, pass, m.marks, cam, CourseAtmosphere::MainView);
        if (cars) cars(cmd, pass);
        m.draw_effects(cmd, pass, m.effects, cam, CourseAtmosphere::MainView);
        if (sun) m.draw_sun(cmd, pass, *sun, cam.across);
    });
    m.look_at_sun(cam, sun);
    return made;
}

SDL_GPUTexture* GpuCourseRenderer::draw_reflection(const CourseCamera& cam)
{
    Impl& m = *impl_;
    if (!m.vertices || !m.size_targets(m.reflection, m.reflection_size, m.reflection_size)) return nullptr;
    return m.extra(m.reflection, cam, CourseAtmosphere::Reflection, m.course.reflected_sky, &CourseScene::Group::reflected,
                   &CourseScene::Model::reflected, people);
}

SDL_GPUTexture* GpuCourseRenderer::draw_mirror(const CourseCamera& cam, u32 width, const Cars& cars)
{
    Impl& m = *impl_;
    if (!m.vertices || width < 4 || !m.size_targets(m.mirror, width, width / 4)) return nullptr;
    return m.extra(m.mirror, cam, CourseAtmosphere::Mirror, {}, &CourseScene::Group::mirrored, &CourseScene::Model::mirrored,
                   people, cars); // without the sky
}

} // namespace txrd2r
