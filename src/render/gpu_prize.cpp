#include "render/gpu_prize.hpp"

#include "base/log.hpp"
#include "formats/prize.hpp"
#include "render/gpu_tools.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <vector>

namespace txrd2r {

namespace {

#include "render/shaders/shaders.inc"

struct Vertex {
    std::array<float, 3> at{}, normal{};
    std::array<float, 2> uv{};
};
struct ViewBlock { // prize.vert
    float eye[4], axis_x[4], axis_y[4], axis_z[4], turn[4], light[3][4], colour[3][4], ambient[4], row0[4], row1[4], mode[4];
};
struct LookBlock { // prize.frag
    float mode[4];
};
enum Shade { kLit, kWrapped, kReflection };
enum Blend { kOpaque, kMixed, kAdded, kBlends };

// The lights (0x3CC080): the ways they shine and their colours.
constexpr float kAmbient = 0.4f;
constexpr std::array<Vec3, 3> kLightWays{{{-20, -20, -20}, {20, 0, 10}, {0, 0, 10}}};
constexpr std::array<float, 3> kLightLevels{1, 0.5f, 0.5f};

// A mesh's flags (prize_model.md §3).
constexpr u32 kOneSided = 0x10, kHasPicture = 0x40, kIsWrapped = 0x100, kReflects = 0x400, kInFront = 0x100000;

SDL_GPUSamplerAddressMode address_mode(u64 clamp, int shift) // of the GS: 2 holds to the picture's edge, 3 repeats
{
    return (clamp >> shift & 3) == 3 || (clamp >> shift & 3) == 0 ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
}

} // namespace

struct GpuPrizeRenderer::Impl : GpuTools {
    struct Piece {
        u32 first = 0, count = 0;
        const ModelMesh* mesh = nullptr; // of `prize`
        Vec3 origin{};                   // of its part
    };
    std::array<std::array<SDL_GPUGraphicsPipeline*, 2>, kBlends> pipelines{}; // both sides; one side
    std::array<SDL_GPUSampler*, 4> samplers{};                                // bit 0: u repeats, bit 1: v
    SDL_GPUTexture* white = nullptr;

    CarModel model; // without its corners
    std::vector<Piece> pieces;
    SDL_GPUBuffer* vertices = nullptr;
    std::vector<SDL_GPUTexture*> pictures;

    SDL_GPUTexture *msaa = nullptr, *depth = nullptr, *resolved = nullptr;
    u32 width = 0, height = 0;

    ~Impl()
    {
        release_prize();
        release_targets();
        if (white) SDL_ReleaseGPUTexture(dev, white);
        for (auto* s : samplers) if (s) SDL_ReleaseGPUSampler(dev, s);
        for (auto& sides : pipelines) for (auto* p : sides) if (p) SDL_ReleaseGPUGraphicsPipeline(dev, p);
    }
    void release_prize()
    {
        if (vertices) SDL_ReleaseGPUBuffer(dev, vertices);
        for (auto* t : pictures) if (t) SDL_ReleaseGPUTexture(dev, t);
        vertices = nullptr;
        pictures.clear();
        pieces.clear();
        model = {};
    }
    void release_targets()
    {
        for (SDL_GPUTexture** t : {&msaa, &depth, &resolved}) {
            if (*t) SDL_ReleaseGPUTexture(dev, *t);
            *t = nullptr;
        }
        width = height = 0;
    }

    SDL_GPUGraphicsPipeline* pipeline(SDL_GPUShader* vs, SDL_GPUShader* fs, Blend blend, bool one_sided) const
    {
        SDL_GPUVertexBufferDescription buf{};
        buf.pitch = sizeof(Vertex);
        buf.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        const SDL_GPUVertexAttribute attrs[3] = {{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, at)},
                                                 {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, normal)},
                                                 {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, uv)}};
        SDL_GPUColorTargetDescription target{};
        target.format = kColour;
        if (blend != kOpaque) {
            auto& b = target.blend_state;
            b.enable_blend = true;
            b.src_color_blendfactor = b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            b.dst_color_blendfactor = b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            b.color_blend_op = b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        }
        SDL_GPUGraphicsPipelineCreateInfo info{};
        info.vertex_shader = vs;
        info.fragment_shader = fs;
        info.vertex_input_state = {&buf, 1, attrs, 3};
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        info.rasterizer_state.cull_mode = one_sided ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
        info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        info.rasterizer_state.enable_depth_clip = true;
        info.multisample_state.sample_count = samples;
        info.depth_stencil_state.enable_depth_test = true;
        info.depth_stencil_state.enable_depth_write = blend != kAdded;
        info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
        info.target_info.color_target_descriptions = &target;
        info.target_info.num_color_targets = 1;
        info.target_info.depth_stencil_format = depth_format;
        info.target_info.has_depth_stencil_target = true;
        SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(dev, &info);
        if (!p) TXRD2R_LOG_ERROR("GPU prize: pipeline: %s", SDL_GetError());
        return p;
    }

    bool make()
    {
        SDL_GPUShader* vs = shader(kPrizeVertSpirv, sizeof kPrizeVertSpirv, kPrizeVertMsl, SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
        SDL_GPUShader* fs = shader(kPrizeFragSpirv, sizeof kPrizeFragSpirv, kPrizeFragMsl, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
        bool ok = vs && fs;
        for (std::size_t b = 0; ok && b < pipelines.size(); ++b)
            for (std::size_t side = 0; side < 2; ++side) {
                pipelines[b][side] = pipeline(vs, fs, static_cast<Blend>(b), side == 1);
                ok = ok && pipelines[b][side];
            }
        for (auto* s : {vs, fs}) if (s) SDL_ReleaseGPUShader(dev, s);
        for (std::size_t i = 0; ok && i < samplers.size(); ++i) {
            SDL_GPUSamplerCreateInfo si{};
            si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
            si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
            si.address_mode_u = i & 1 ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
            si.address_mode_v = i & 2 ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
            si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
            filter_surfaces(si);
            samplers[i] = SDL_CreateGPUSampler(dev, &si);
            ok = samplers[i] != nullptr;
        }
        white = ok ? texture(1, 1, kColour, SDL_GPU_TEXTUREUSAGE_SAMPLER) : nullptr;
        const u8 one[4] = {255, 255, 255, 255};
        return white && upload({{white, nullptr, 1, 1, one, 4}});
    }

    bool size_targets(u32 w, u32 h)
    {
        if (w == width && h == height) return true;
        release_targets();
        const bool several = samples != SDL_GPU_SAMPLECOUNT_1;
        msaa = texture(w, h, kColour, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | (several ? 0u : SDL_GPU_TEXTUREUSAGE_SAMPLER), samples);
        depth = texture(w, h, depth_format, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, samples);
        if (several) resolved = texture(w, h, kColour, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
        if (!msaa || !depth || (several && !resolved)) {
            release_targets();
            return false;
        }
        width = w;
        height = h;
        return true;
    }

    // One layer of a mesh: its own picture, or its reflection over it.
    void draw(SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, const Piece& piece, ViewBlock view, bool reflection) const
    {
        constexpr u64 kNoClamp = 5; // held at both edges, as the second layer is set (0x19B1F0)
        const ModelMesh& m = *piece.mesh;
        const bool picture = reflection || (m.flags & kHasPicture);
        const Blend blend = reflection ? kAdded : (m.prim & ModelMesh::kPrimBlends) ? kMixed : kOpaque;
        view.mode[0] = static_cast<float>(reflection ? kReflection : (m.flags & kIsWrapped) ? kWrapped : kLit);
        view.mode[1] = m.reflection;
        view.mode[2] = picture ? 1.0f : 0.0f;
        for (std::size_t i = 0; i < 4; ++i) {
            view.row0[i] = m.colour[0][i];
            view.row1[i] = m.colour[1][i];
        }
        LookBlock look{};
        look.mode[0] = static_cast<float>(blend);
        look.mode[1] = !reflection && (m.test & 1) ? static_cast<float>(m.test >> 4 & 255) / 128.0f : -1.0f;
        look.mode[2] = view.mode[2];
        SDL_BindGPUGraphicsPipeline(pass, pipelines[blend][m.flags & kOneSided ? 1 : 0]);
        const SDL_GPUBufferBinding buffer{vertices, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &buffer, 1);
        const u64 clamp = reflection ? kNoClamp : m.clamp;
        const std::size_t repeats = (address_mode(clamp, 0) == SDL_GPU_SAMPLERADDRESSMODE_REPEAT ? 1u : 0u) |
                                    (address_mode(clamp, 2) == SDL_GPU_SAMPLERADDRESSMODE_REPEAT ? 2u : 0u);
        const SDL_GPUTextureSamplerBinding tex{picture ? pictures[reflection ? m.texture2 : m.texture] : white, samplers[repeats]};
        SDL_BindGPUFragmentSamplers(pass, 0, &tex, 1);
        SDL_PushGPUVertexUniformData(cmd, 0, &view, sizeof view);
        SDL_PushGPUFragmentUniformData(cmd, 0, &look, sizeof look);
        SDL_DrawGPUPrimitives(pass, piece.count, 1, piece.first, 0);
    }
};

GpuPrizeRenderer::GpuPrizeRenderer(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
GpuPrizeRenderer::~GpuPrizeRenderer() = default;

std::unique_ptr<GpuPrizeRenderer> GpuPrizeRenderer::create(SDL_GPUDevice* device, const Graphics& graphics)
{
    if (!device) return nullptr;
    auto impl = std::make_unique<Impl>();
    if (!impl->open(device, graphics) || !impl->make()) return nullptr;
    return std::unique_ptr<GpuPrizeRenderer>(new GpuPrizeRenderer(std::move(impl)));
}

bool GpuPrizeRenderer::set_prize(const Prize& prize)
{
    Impl& m = *impl_;
    SDL_WaitForGPUIdle(m.dev); // the old one may still be in use
    m.release_prize();
    m.model = prize.model;
    std::vector<Vertex> corners;
    for (ModelPart& part : m.model.parts)
        for (ModelMesh& mesh : part.meshes) {
            Impl::Piece piece{static_cast<u32>(corners.size()), 0, &mesh, {part.move[0], part.move[1], part.move[2]}};
            // Places in a picture count in its size rounded up to a power of two.
            const Prize::Picture& picture = prize.pictures[mesh.texture];
            const std::array<float, 2> share{static_cast<float>(std::bit_ceil(picture.width)) / static_cast<float>(picture.width),
                                             static_cast<float>(std::bit_ceil(picture.height)) / static_cast<float>(picture.height)};
            const auto corner = [&](const ModelVertex& v) {
                Vertex out;
                for (std::size_t j = 0; j < 3; ++j) {
                    out.at[j] = part.move[j] + part.scale[j] * v.pos[j];
                    out.normal[j] = static_cast<float>(v.normal[j]) / 127.0f;
                }
                out.uv = {v.uv[0] * share[0], v.uv[1] * share[1]};
                return out;
            };
            for (const auto& strip : mesh.batches)
                for (std::size_t k = 2; k < strip.size(); ++k) {
                    if (strip[k].strip_start) continue;
                    const std::size_t odd = k & 1;
                    for (const std::size_t c : {k - 2 + odd, k - 1 - odd, k}) corners.push_back(corner(strip[c]));
                }
            piece.count = static_cast<u32>(corners.size()) - piece.first;
            if (piece.count > 0) m.pieces.push_back(piece);
            mesh.batches.clear();
        }
    if (corners.empty()) return false;

    const u32 bytes = static_cast<u32>(corners.size() * sizeof(Vertex));
    SDL_GPUBufferCreateInfo info{};
    info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    info.size = bytes;
    m.vertices = SDL_CreateGPUBuffer(m.dev, &info);
    std::vector<GpuUpload> uploads{{nullptr, m.vertices, 0, 0, reinterpret_cast<const u8*>(corners.data()), bytes}};
    bool ok = m.vertices != nullptr;
    for (const Prize::Picture& p : prize.pictures) {
        m.pictures.push_back(m.surface(p.width, p.height, p.rgba, false, uploads));
        ok = ok && m.pictures.back();
    }
    if (ok && m.upload(uploads)) return true;
    m.release_prize();
    return false;
}

SDL_GPUTexture* GpuPrizeRenderer::draw(const CourseCamera& cam, float turn, u32 width, u32 height)
{
    Impl& m = *impl_;
    if (m.pieces.empty() || !m.size_targets(width, height)) return nullptr;
    ViewBlock view{};
    for (std::size_t i = 0; i < 3; ++i) {
        view.eye[i] = cam.eye[i];
        view.axis_x[i] = cam.right[i];
        view.axis_y[i] = cam.up[i];
        view.axis_z[i] = cam.forward[i];
        view.ambient[i] = kAmbient;
        const Vec3& way = kLightWays[i];
        const float length = std::hypot(way[0], way[1], way[2]);
        for (std::size_t j = 0; j < 3; ++j) {
            view.light[i][j] = -way[j] / length;
            view.colour[i][j] = kLightLevels[i];
        }
    }
    view.axis_x[3] = cam.focal_x;
    view.axis_y[3] = cam.focal_y;
    view.turn[0] = std::cos(turn);
    view.turn[1] = std::sin(turn);
    view.turn[2] = CourseCamera::kNear;
    view.turn[3] = CourseCamera::kFar;

    // Solid surfaces first, then what may be seen through, from the back by their parts' origins (0x19B700).
    const auto depth = [&](const Impl::Piece& p) {
        const Vec3 at{p.origin[0] * view.turn[0] + p.origin[2] * view.turn[1], p.origin[1], p.origin[2] * view.turn[0] - p.origin[0] * view.turn[1]};
        float z = 0;
        for (std::size_t j = 0; j < 3; ++j) z += (at[j] - cam.eye[j]) * cam.forward[j];
        return z;
    };
    std::vector<const Impl::Piece*> order;
    for (const Impl::Piece& p : m.pieces) order.push_back(&p);
    const auto in_front = std::ranges::stable_partition(order, [](const Impl::Piece* p) { return !(p->mesh->flags & kInFront); });
    std::ranges::stable_sort(in_front, std::ranges::greater{}, [&](const Impl::Piece* p) { return depth(*p); });

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(m.dev);
    if (!cmd) return nullptr;
    SDL_GPUColorTargetInfo ct{};
    ct.texture = m.msaa;
    ct.load_op = SDL_GPU_LOADOP_CLEAR;
    ct.store_op = m.resolved ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE;
    ct.resolve_texture = m.resolved;
    ct.cycle = true;
    ct.cycle_resolve_texture = m.resolved != nullptr;
    SDL_GPUDepthStencilTargetInfo dt{};
    dt.texture = m.depth;
    dt.clear_depth = 1.0f;
    dt.load_op = SDL_GPU_LOADOP_CLEAR;
    dt.store_op = dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    dt.cycle = true;
    if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, &dt)) {
        for (const Impl::Piece* p : order) {
            m.draw(cmd, pass, *p, view, false);
            if (p->mesh->flags & kReflects) m.draw(cmd, pass, *p, view, true);
        }
        SDL_EndGPURenderPass(pass);
    }
    if (!SDL_SubmitGPUCommandBuffer(cmd)) {
        TXRD2R_LOG_ERROR("GPU prize: submit: %s", SDL_GetError());
        return nullptr;
    }
    return m.resolved ? m.resolved : m.msaa;
}

} // namespace txrd2r
