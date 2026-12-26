#include "render/car_scene.hpp"
#include "render/soft_raster.hpp"

#include "formats/number_plate.hpp"

#include "formats/car_db.hpp"
#include "formats/car_model.hpp"
#include "formats/pack.hpp"
#include "formats/tim2.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <functional>

namespace txrd2r {

namespace {

struct LoadedModel {
    CarModel model;
    std::vector<ModelTexture> textures;
};

std::optional<LoadedModel> load_model(const Vfs& vfs, u32 entry, std::string* error)
{
    const auto data = vfs.load(entry, error);
    if (!data) return std::nullopt;
    const auto items = parse_pack(*data);
    if (!items || items->size() < 2) {
        if (error) *error = "model entry " + std::to_string(entry) + ": not a pack of model and textures";
        return std::nullopt;
    }
    const ByteSpan all(*data);
    auto model = decode_car_model(all.subspan((*items)[0].offset, (*items)[0].size), error);
    if (!model) return std::nullopt;
    auto tex = decode_model_textures(all.subspan((*items)[1].offset, (*items)[1].size), error);
    LoadedModel m{std::move(*model), tex ? std::move(*tex) : std::vector<ModelTexture>{}};
    return m;
}

// The brake library (car_model.md §9e): model item 0 and pictures item 2 (item 1 is the mirrored copy).
std::optional<LoadedModel> load_brakes(const Vfs& vfs)
{
    const auto data = vfs.load(kBrakeEntry, nullptr);
    if (!data) return std::nullopt;
    const auto items = parse_pack(*data);
    if (!items || items->size() < 3) return std::nullopt;
    const ByteSpan all(*data);
    auto model = decode_car_model(all.subspan((*items)[0].offset, (*items)[0].size), nullptr);
    auto tex = decode_model_textures(all.subspan((*items)[2].offset, (*items)[2].size), nullptr);
    if (!model || !tex) return std::nullopt;
    return LoadedModel{std::move(*model), std::move(*tex)};
}

// The lamps' glow (car_model.md §10 "Lamp glow"): its squares (item 0, a part per LIGHT level) and pictures (item 1, four palettes
// each), at the shared locators 77-80 for the headlamps, half a metre toward the eye, added at half strength.
constexpr u32 kGlowEntry = 18, kFirstHeadlamp = 77, kLastHeadlamp = 80;
constexpr float kGlowForward = 0.5f, kGlowStrength = 0.5f;
void add_glows(const Vfs& vfs, CarScene& scene, const CarModel& shared, int level, int palette)
{
    const auto data = vfs.load(kGlowEntry, nullptr);
    const auto items = data ? parse_pack(*data) : std::nullopt;
    if (!items || items->size() < 2) return;
    const ByteSpan all(*data);
    const auto model = decode_car_model(all.subspan((*items)[0].offset, (*items)[0].size), nullptr);
    const auto pictures = decode_model_textures(all.subspan((*items)[1].offset, (*items)[1].size), nullptr);
    if (!model || !pictures) return;
    for (const auto& p : model->parts) {
        if (p.id != static_cast<u32>(level) || p.meshes.empty()) continue;
        const std::size_t slot = p.meshes[0].texture;
        if (slot >= pictures->size() || (*pictures)[slot].empty) return;
        const Tim2Picture& t = (*pictures)[slot].picture;
        const std::size_t first = 256 * static_cast<std::size_t>(palette), pixels = std::size_t{t.width} * t.height;
        if (t.indices.size() != pixels || t.clut.size() < 4 * (first + 256)) return;
        SceneImage img;
        img.width = t.width;
        img.height = t.height;
        img.alpha_test = false;
        img.rgba.resize(4 * pixels);
        for (std::size_t k = 0; k < pixels; ++k) {
            u8* out = &img.rgba[4 * k];
            tim2_clut_color(t.clut.data(), 3, static_cast<u32>(first + t.indices[k]), out);
            for (int c = 0; c < 3; ++c) out[c] = static_cast<u8>(std::lround(kGlowStrength * out[c]));
            out[3] = 255;
        }
        for (const auto& b : p.meshes[0].batches)
            for (const auto& v : b) scene.glow_half = std::max(scene.glow_half, v.pos[1]);
        scene.glow_image = static_cast<int>(scene.images.size());
        scene.images.push_back(std::move(img));
        break;
    }
    if (scene.glow_image < 0) return;
    std::array<bool, kLastHeadlamp - kFirstHeadlamp + 1> seen{}; // the first of each id
    for (const auto& l : shared.locators) {
        if (l.id < kFirstHeadlamp || l.id > kLastHeadlamp || seen[l.id - kFirstHeadlamp]) continue;
        seen[l.id - kFirstHeadlamp] = true;
        scene.glows.push_back({l.pos[0], l.pos[1], l.pos[2]});
    }
    scene.glow_first = scene.tris.size();
    for (std::size_t g = 0; g < scene.glows.size(); ++g)
        for (int n = 0; n < 2; ++n) {
            SceneTri t;
            t.image = scene.glow_image;
            t.alpha_test = false;
            t.additive = t.unlit = true;
            // in the floor image too [C: the same dumps draw the two glows and the lit parts there first]
            for (int i = 0; i < 3; ++i) {
                std::copy(scene.glows[g].begin(), scene.glows[g].end(), t.pos[i]);
                t.uv[i][0] = static_cast<float>((n + i) & 1);
                t.uv[i][1] = static_cast<float>((n + i) >> 1);
            }
            scene.tris.push_back(t);
        }
}

// The glows of a car on the road. In front the shapes are the garage's; the ones behind are part 6 with the first picture,
// red. [C: 0x183520; the night GS dump]
void add_road_glows(const Vfs& vfs, CarScene& scene, const CarModel& shared, int level, int palette, float origin_x, float origin_y)
{
    struct Kind {
        u32 first, last; // locators
        u8 lamp;
        bool behind;
    };
    constexpr Kind kinds[] = {{77, 80, kHeadlampGlow, false}, {82, 83, kHighBeamGlow, false}, {85, 88, kTailLampGlow, true}, {91, 94, kBrakeLampGlow, true}};
    CarScene front, rear; // for their pictures
    add_glows(vfs, front, CarModel{}, level, palette);
    add_glows(vfs, rear, CarModel{}, 6, 0);
    if (front.images.empty() || rear.images.empty()) return;
    for (std::size_t i = 0; i < rear.images[0].rgba.size(); i += 4) rear.images[0].rgba[i + 1] = rear.images[0].rgba[i + 2] = 0;
    const int image = static_cast<int>(scene.images.size());
    scene.images.push_back(std::move(front.images[0]));
    scene.images.push_back(std::move(rear.images[0]));
    scene.glow_first = scene.tris.size();
    for (const Kind& k : kinds)
        for (u32 id = k.first; id <= k.last; ++id) {
            const auto l = std::ranges::find(shared.locators, id, &ModelLocator::id); // the first of each id
            if (l == shared.locators.end()) continue;
            scene.road_glows.push_back({{l->pos[0] - origin_x, l->pos[1] - origin_y, l->pos[2]}, k.behind ? rear.glow_half : front.glow_half, k.lamp});
            for (int n = 0; n < 2; ++n) {
                SceneTri t;
                t.image = image + (k.behind ? 1 : 0);
                t.alpha_test = false;
                t.additive = t.unlit = true;
                t.lamp = k.lamp;
                for (int i = 0; i < 3; ++i) {
                    t.uv[i][0] = static_cast<float>((n + i) & 1);
                    t.uv[i][1] = static_cast<float>((n + i) >> 1);
                }
                scene.tris.push_back(t);
            }
        }
}

// The squares of a backfire (docs/specs/race_effects.md): the first two pictures of the effects' file, at the tips of the
// muffler, which are the four parts after its pipe. (0x17AD20, 0x373520)
constexpr float kPastTheTip = 0.05f;
constexpr float kFlameColour[3] = {1, 1, 0.5f};
void add_flames(const Vfs& vfs, CarScene& scene, const CarModel& shared, int muffler, float origin_x, float origin_y)
{
    const auto data = vfs.load(kEffectsEntry, nullptr);
    const auto file = data ? decode_tim2(*data, nullptr) : std::nullopt;
    if (!file || file->pictures.size() < kFlameLayers) return;
    const u32 pipe = muffler > 0 ? 13 + 7 * static_cast<u32>((muffler - 1) / 2) : 6;
    for (u32 i = 0; i < kMufflerTips; ++i) {
        const auto l = std::ranges::find(shared.locators, pipe + 1 + i, &ModelLocator::id);
        if (l == shared.locators.end()) continue;
        std::array<float, 3> at{l->pos[0] - origin_x, l->pos[1] - origin_y, l->pos[2]};
        const float far = std::hypot(at[0], at[1], at[2]);
        for (float& x : at) x += kPastTheTip * x / far;
        scene.muffler_tips[i] = at;
    }
    const int first_image = static_cast<int>(scene.images.size());
    for (std::size_t n = 0; n < kFlameLayers; ++n) {
        const Tim2Picture& t = file->pictures[n];
        SceneImage img;
        img.width = t.width;
        img.height = t.height;
        img.alpha_test = false;
        img.rgba = t.rgba;
        for (std::size_t k = 0; k + 3 < img.rgba.size(); k += 4) // the flame is added by its alpha too
            for (std::size_t c = 0; c < 3; ++c)
                img.rgba[k + c] = static_cast<u8>(std::lround(kFlameColour[c] * static_cast<float>(t.rgba[k + c]) * static_cast<float>(t.rgba[k + 3]) / 255));
        scene.images.push_back(std::move(img));
    }
    if (scene.road_glows.empty()) scene.glow_first = scene.tris.size();
    scene.flame_first = scene.tris.size();
    for (std::size_t n = 0; n < kFlameLayers; ++n)
        for (std::size_t k = 0; k < 2 * kMufflerTips; ++k) {
            SceneTri t;
            t.image = first_image + static_cast<int>(n);
            t.alpha_test = false;
            t.unlit = true;
            t.additive = n == 0;
            t.over = n == 1;
            t.lamp = static_cast<u8>(kFlame + n);
            for (std::size_t i = 0; i < 3; ++i) {
                t.uv[i][0] = static_cast<float>((k % 2 + i) & 1);
                t.uv[i][1] = static_cast<float>((k % 2 + i) >> 1);
            }
            scene.tris.push_back(t);
        }
}

// [C: 0x178F10 with 0x179D60's order of parts, car_model.md §10 "Paint"] body parts that keep their own colours whatever
// their meshes' layer says: the lamps (14; 1-3 lit, 17), plate, badges, mud flaps, cabin and glass.
bool never_painted(u32 part)
{
    return (part >= 1 && part <= 3) || (part >= 7 && part <= 14) || part == 17 || part == 57;
}

// Which parts of a model to draw, and how its vertices are moved into place.
struct ModelUse {
    bool body = false;     // a car body: skip the aero variants and extra passes (below)
    bool quarters = false; // [I] tyres name slots 0-3 of a single picture split in four (car_model.md §6)
    std::vector<u32> parts; // parts to draw (empty = all)
    float gloss = 0;
    int metal_mesh = -1;        // [I] this mesh index of each part is bare metal (the tyre's barrel ring)
    bool zero_is_metal = false; // [I] untextured meshes with black colour rows are reflection-only metal (rim barrel)
    int skip_mesh = -1;
    int skip_mesh2 = -1; // a second mesh index left out (the tyre's inner band)
    // body paint by layer bit: [0] bit 0 (colour 1), [1] bit 1 (colour 2), [2] bit 2 (colour 3); −1 = none
    float paint[3][3]{{-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}};
    bool maziora = false;     // the painted meshes that reflect are MAZIORA
    bool luster[2]{};         // CarTuning::luster
    float flat_metal = -1;       // meshes without normals drawn as this grey (exhaust tips) [placeholder]; -1 = off
    bool keep_black = false;     // keep the black no-normal meshes (drawn black: the tyre's inner wall)
    float env = 0;               // environment share for textured meshes with normals (rims), see SceneTri::env
    int env_mesh = -1;           // if set, only this mesh index of each part gets `env` (the tyre's lip ring)
    float env_override = -1;     // ≥ 0: replaces the environment strength of every mesh that has one (rims)
    float valpha_scale = 0.5f;   // vertex alpha → see-through share (×byte/128)
    bool no_mirror = false;      // leave these triangles out of the floor image
    bool shadow = false;         // every coloured mesh is a see-through black shadow layer, normals or not (floor shadow)
    bool carbon_bonnet = false;  // layer 0x10 meshes use their second layer (texture2, uv2): the CARBON BONNET
    int sticker_image[2]{-1, -1}; // scene images of the bonnet's and the body's sticker sheets (no carbon under them)
    bool carbon_trunk = false;   // layer 0x20 meshes likewise: the CARBON TRUNKLID
    int recolour_part = -1;      // this part's first mesh takes `recolour` as its diffuse row (the mud flaps, 0x179D60)
    float recolour[3]{};
    // [C: GS dump of the IMPREZA's GT WING 2026-12-21] meshes whose first layer's CLAMP repeats a region
    // (wms = wmt = 3) sample the shared entry's picture at (ufix, vfix), tiled: these images, from
    // `region_first`, are that entry's (nullptr: none)
    const std::vector<ModelTexture>* region_source = nullptr;
    int region_first = -1;
    int empty_image = -1; // scene image for the meshes whose own picture is an empty slot (the lamps, part 76)
    bool vertex_colours = false; // untextured meshes with normals and a V4-8 colour take that colour (the mufflers)
    float textured_tone = 1;     // the same for textured meshes only (the mufflers' titanium tips)
    float tone = 1;              // scales the colour rows (rims: measured 1.55× too bright against the screenshots)         // [I] this mesh index of each part is left out (the tyre's black inner wall)
};
// Moves a vertex into place; `mesh` is the mesh's index within its part.
using VertexMap = std::function<void(const float in[3], float out[3], std::size_t mesh)>;

void add_model(CarScene& scene, const LoadedModel& m, int first_image, const ModelUse& use, const VertexMap& map,
               bool mirrored)
{
    for (const auto& part : m.model.parts) {
        if (!use.parts.empty() && std::find(use.parts.begin(), use.parts.end(), part.id) == use.parts.end())
            continue;
        // [placeholder] Parts 18, 19, 24 and 25 (wing stands) and 30 and up (aero variants) are optional parts
        // every car carries (car_model.md §7), positioned at run time; a stock car is drawn without them until
        // the stock part selection is traced.
        // [C for the RX-7 FD3S at the NEW dealer: GS dump 2026-12-13, dev/RENDER3D.md §9] the game draws parts 0, 7–9,
        // 11–15 and 55–56 (the closed pop-up lamp lids; without them the bonnet shows two holes), and not 1–6
        // (lamp glows and trim variants), 10, 18–51; 16 is the stock wing's shadow (car_model.md §10). [I] the same rule for every car until the part selection
        // (model description +4 …, car_model.md §8) is traced.
        if (use.body && use.parts.empty() && !std::getenv("TXRD2R_ALL_PARTS") &&
            ((part.id >= 1 && part.id <= 6) || (part.id >= 17 && part.id <= 51)) &&
            !(std::getenv("TXRD2R_PIVOTS") && part.has_pivot))
            continue;
        // [I] part 10 (grey 0.5 rows behind the wheels) is the mud flaps: an option — the real RX-7 has none, the
        // Celica GT-FOUR red ones; what decides them and their colour is not traced, so they're off [placeholder]
        if (use.body && use.parts.empty() && part.id == 10 && !std::getenv("TXRD2R_ALL_PARTS")) continue;
        for (std::size_t mi = 0; mi < part.meshes.size(); ++mi) {
            const auto& mesh = part.meshes[mi];
            if (use.skip_mesh >= 0 && mi == static_cast<std::size_t>(use.skip_mesh)) continue;
            if (const char* dump = std::getenv("TXRD2R_DUMP_VERTS")) { // research: every placed vertex, in strip order
                if (std::FILE* f = std::fopen(dump, "a")) {
                    for (const auto& b : mesh.batches)
                        for (const auto& v : b) {
                            float o[3];
                            map(v.pos, o, mi);
                            std::fprintf(f, "%d %u %zu %d %.5f %.5f %.5f\n", first_image, static_cast<unsigned>(part.id), mi,
                                         v.strip_start ? 1 : 0, o[0], o[1], o[2]);
                        }
                    std::fclose(f);
                }
            }
            if (use.skip_mesh2 >= 0 && mi == static_cast<std::size_t>(use.skip_mesh2)) continue;
            // [I] meshes with no normals, no texture coordinates and black colour rows (flags 0x001 / 0x011: part 12
            // and part 0 mesh 6 on car 0, mesh 0 of each tyre half) are never seen in the game's showroom: drawn,
            // they black out the cabin. Probably shadow casters or masks; left out (car_model.md §4).
            // (not on the rims: there the same kind of mesh is the outer lip, drawn as metal — it was missing and the
            // wheels looked small next to the screenshots)
            if (!use.body && !use.zero_is_metal && !use.keep_black && !mesh.has_normals && !mesh.uv_pairs &&
                mesh.colour[0][0] + mesh.colour[0][1] + mesh.colour[0][2] + mesh.colour[1][0] + mesh.colour[1][1] +
                        mesh.colour[1][2] ==
                    0.0f)
                continue;
            // Research switch: TXRD2R_SCENE_SKIP="p:m,p:m" leaves those body meshes out.
            if (use.body) {
                if (const char* skip = std::getenv("TXRD2R_SCENE_SKIP")) {
                    const std::string key = std::to_string(part.id) + ":" + std::to_string(mi);
                    const std::string list = std::string(",") + skip + ",";
                    if (list.find("," + key + ",") != std::string::npos) continue;
                }
            }
            // [I] Untextured meshes whose colour rows are both black (flags 0x001 / 0x011; parts 11-13 on car 0,
            // layers 0, 0x40, 0x100) sit over the cabin openings and the hood: drawn as tinted glass that only
            // reflects (car_model.md §4). The game's own glass pass is not traced.
            // [C: GS dump] the ones without normals (flags 0x011: part 12, part 0 mesh 9 on the RX-7) are not glass:
            // the game draws them solid and near black (the cabin's dark shell), among the opaque meshes
            const bool glass = use.body && !mesh.uv_pairs && mesh.has_normals &&
                               mesh.colour[0][0] + mesh.colour[0][1] + mesh.colour[0][2] + mesh.colour[1][0] +
                                       mesh.colour[1][1] + mesh.colour[1][2] ==
                                   0.0f;
            int image = -1;
            float rect[4]{0, 0, 1, 1};
            // [C: GS dumps of the GT WING blades, 32x128 for the tile at (0, 64)] texture coordinates span the whole
            // buffer, not the region: its size is the power of two that holds the region
            float tile[2]{1, 1};
            // car_model.md §6a: a REGION_REPEAT CLAMP samples the shared texture buffer: the shared picture placed
            // at (ufix, vfix), repeated; −1 when the shared entry has no such picture
            auto region_image = [&](u64 cl) {
                const u32 umsk = (cl >> 4) & 0x3FF, ufix = (cl >> 14) & 0x3FF, vmsk = (cl >> 24) & 0x3FF,
                          vfix = (cl >> 34) & 0x3FF;
                int found = -1;
                if (use.region_source)
                    for (std::size_t k = 0; k < use.region_source->size(); ++k) {
                        const auto& t = (*use.region_source)[k];
                        if (!t.empty && t.picture.gs_x == ufix && t.picture.gs_y == vfix &&
                            t.picture.width == umsk + 1 && t.picture.height == vmsk + 1)
                        {
                            found = use.region_first + static_cast<int>(k);
                            tile[0] = static_cast<float>(std::bit_ceil(ufix + umsk + 1)) / static_cast<float>(umsk + 1);
                            tile[1] = static_cast<float>(std::bit_ceil(vfix + vmsk + 1)) / static_cast<float>(vmsk + 1);
                        }
                    }
                if (std::getenv("TXRD2R_REGION_INFO"))
                    std::fprintf(stderr, "region part %u mesh %zu ufix %u vfix %u umsk %u vmsk %u -> image %d\n",
                                 static_cast<unsigned>(part.id), mi, ufix, vfix, umsk, vmsk, found);
                return found;
            };
            auto is_region = [](u64 cl) { return (cl & 3) == 3 && ((cl >> 2) & 3) == 3; };
            // [C: 0x362BE0 desc +0x14 = (record +0x32 == 1), +0x18 = (+0x33 == 1); 0x178F10 colours layer 0x10 / 0x20
            // from desc +0xA2 for them; GS dump of the EVO IV in TUNE UP 2026-12-20: the bonnet mesh (layer 0x11) is
            // drawn with its second layer — archive entry 16 in picture slot 1 — and its second texture coordinates,
            // opaque, modulated] The CARBON TRUNKLID (layer 0x21) the same way; its second layer names no picture
            // but the shared buffer's carbon tile (§6a) [C: model data; not yet seen in a dump].
            int carbon_image = -1;
            if (mesh.uv_pairs == 2 && ((use.carbon_bonnet && (mesh.layer & 0x10)) ||
                                       (use.carbon_trunk && (mesh.layer & 0x20)))) {
                if (mesh.texture2_named) {
                    if (mesh.texture2 < m.textures.size() && !m.textures[mesh.texture2].empty)
                        carbon_image = first_image + static_cast<int>(mesh.texture2);
                } else if (is_region(mesh.clamp2)) {
                    carbon_image = region_image(mesh.clamp2);
                }
            }
            const bool carbon = carbon_image >= 0;
            if (carbon) {
                image = carbon_image;
            } else if (mesh.uv_pairs && is_region(mesh.clamp)) {
                image = region_image(mesh.clamp);
                if (image < 0) continue;
            } else if (mesh.uv_pairs) {
                const std::size_t slot = mesh.texture;
                if (slot < m.textures.size() && !m.textures[slot].empty) image = first_image + static_cast<int>(slot);
                // A slot the game fills at run time (licence plate, stickers, reflection [I], car_model.md §5) has
                // nothing to show yet: leave its meshes out rather than draw them white.
                // A slot the game fills at run time (licence plate, stickers on slot 5 of car 0, car_model.md §5)
                // has nothing to show yet: leave its meshes out rather than draw them white.
                else if (slot < m.textures.size() && m.textures[slot].empty) {
                    if (use.empty_image < 0) continue;
                    image = use.empty_image;
                }
                else if (use.quarters && m.textures.size() == 1 && slot < 4) {
                    // [C: GS dump 2026-12-14] the tyre's meshes name slot 2 but sample the whole 128×128 picture: their
                    // texture coordinates already span it (light top-left quarter = the rim lip ring, ring lines and
                    // tread in the rest). Squeezing them into one quarter turned the tyre black and lost the lip.
                    image = first_image;
                }
            }
            // [C: 0x178F10] stickers: the second layer of the bonnet mesh (layer 0x10) when the bonnet has any, of the
            // others (but the trunk lid's, 0x20) when the body has
            int sticker = -1;
            if (!carbon && mesh.uv_pairs == 2 && (mesh.flags & 0x80) && mesh.texture2_named && !(mesh.layer & 0x20))
                sticker = use.sticker_image[(mesh.layer & 0x10) ? 0 : 1];
            // [C: 0x19A680; GS dump of the GT-R] the second layer leaves the frame's alpha alone, so the reflection
            // over carbon and stickers keeps the strength of the paint texture under them
            const auto paint_alpha = [&](const ModelVertex* const v[3]) {
                const auto& tex = m.textures[mesh.texture < m.textures.size() ? mesh.texture : 0].picture;
                if (tex.rgba.empty()) return -1.0f;
                float sum = 0;
                for (int i = 0; i < 3; ++i) {
                    const auto at = [](float f, u32 n) {
                        const float w = (f - std::floor(f)) * static_cast<float>(n);
                        return std::min<std::size_t>(n - 1, static_cast<std::size_t>(w));
                    };
                    sum += tex.rgba[(at(v[i]->uv[1], tex.height) * tex.width + at(v[i]->uv[0], tex.width)) * 4 + 3];
                }
                return sum / (3 * 255.0f);
            };
            // [placeholder] gloss: the painted body (two-layer meshes), the other meshes on the body atlas (glass,
            // panels) and dark trim (layer 0x200) get the stand-in reflection.
            float gloss = use.gloss;
            if (use.body) {
                if (mesh.flags & 0x80) gloss = 0.7f;
                else if (mesh.uv_pairs && mesh.texture == 0) gloss = 0.6f;
                else if (mesh.layer == 0x200) gloss = 0.5f;
            }
            if (std::getenv("TXRD2R_TRI_OWNER")) // research: which mesh a scene triangle comes from
                std::fprintf(stderr, "tri %zu: part %u mesh %zu flags 0x%x layer 0x%x normals %d tex %d\n", scene.tris.size(),
                             static_cast<unsigned>(part.id), mi, static_cast<unsigned>(mesh.flags),
                             static_cast<unsigned>(mesh.layer), mesh.has_normals ? 1 : 0, image);
            for (const auto& b : mesh.batches) {
                for (std::size_t k = 2; k < b.size(); ++k) {
                    if (b[k].strip_start) continue;
                    const ModelVertex* v[3] = {&b[k - 2], &b[k - 1], &b[k]};
                    if ((k % 2 != 0) != mirrored) std::swap(v[0], v[1]);
                    SceneTri t;
                    for (int i = 0; i < 3; ++i) {
                        map(v[i]->pos, t.pos[i], mi);
                        // Normals: move a point along the normal and take the difference (handles any map).
                        float tip_in[3], tip[3], n[3];
                        float len = 0;
                        for (int j = 0; j < 3; ++j) {
                            n[j] = static_cast<float>(v[i]->normal[j]);
                            len += n[j] * n[j];
                        }
                        len = std::sqrt(len);
                        for (int j = 0; j < 3; ++j) tip_in[j] = v[i]->pos[j] + (len > 0 ? 0.01f * n[j] / len : 0.0f);
                        map(tip_in, tip, mi);
                        float l2 = 0;
                        for (int j = 0; j < 3; ++j) {
                            t.normal[i][j] = tip[j] - t.pos[i][j];
                            l2 += t.normal[i][j] * t.normal[i][j];
                        }
                        l2 = std::sqrt(l2);
                        for (int j = 0; j < 3; ++j) t.normal[i][j] = l2 > 0 ? t.normal[i][j] / l2 : (j == 1 ? 1.0f : 0.0f);
                        t.uv[i][0] = carbon ? v[i]->uv2[0] : v[i]->uv[0];
                        t.uv[i][1] = carbon ? v[i]->uv2[1] : v[i]->uv[1];
                        t.uv[i][0] *= tile[0];
                        t.uv[i][1] *= tile[1];
                    }
                    t.image = image;
                    for (int j = 0; j < 3; ++j) {
                        t.ambient[j] = mesh.colour[0][j];
                        t.diffuse[j] = mesh.colour[1][j];
                        if (static_cast<int>(part.id) == use.recolour_part && mi == 0) t.diffuse[j] = use.recolour[j];
                    }
                    t.gloss = glass ? 1.0f : gloss;
                    // [C: the model's TEST register (+0x60, car_model.md §6a) and the GS dump of the IMPREZA's GT WING
                    // stands (TEST 0x50000, drawn whole)] only meshes whose TEST enables the alpha test drop texels
                    // (test method 0 fails always, but its failures still write colour: the lamps' light, drawn whole)
                    t.alpha_test = carbon || ((mesh.test & 1) != 0 && ((mesh.test >> 1) & 7) != 0);
                    t.glass = glass;
                    // [C: GS dump of the AE86 at the NEW dealer, 2026-12-14; I for bit 2] the paint layers: layer bit 0
                    // takes the dealer colour's first HSV, bit 1 the second (the AE86's black lower body), bit 2 the
                    // third (its stripe). The bit 1 / 2 meshes carry placeholder rows (magenta 1,0,1 / green 0,1,0) that
                    // the paint replaces; only their brightness is kept.
                    for (int k = 0; k < 3 && !carbon && !(use.body && never_painted(part.id)); ++k) {
                        if (use.paint[k][0] < 0 || !(mesh.layer & (1u << k))) continue;
                        const float a = std::max({t.ambient[0], t.ambient[1], t.ambient[2]});
                        const float d = std::max({t.diffuse[0], t.diffuse[1], t.diffuse[2]});
                        for (int j = 0; j < 3; ++j) {
                            t.ambient[j] = a * use.paint[k][j];
                            t.diffuse[j] = d * use.paint[k][j];
                        }
                        break;
                    }
                    t.unlit = !mesh.has_normals && !glass;
                    // glass too: the far side's windows, turned away, reflect up to twice as much (the environment
                    // pass's (1 + nz)² term) and showed through the near glass as hard-edged white patches
                    t.cull = use.body && mesh.has_normals && !std::getenv("TXRD2R_NO_CULL");
                    // [placeholder] the plate (body part 7) comes out at vertex colour 67–101 / 128 in the dumps (AE86, GALANT,
                    // RX-7, RX-8): not its rows (1.0) and not the viewer's lights; the middle of that
                    if (use.body && part.id == 7)
                        for (int j = 0; j < 3; ++j) t.diffuse[j] *= 0.69f;
                    // [I] flag 0x100000 = an added (light-like) layer: the lamp glows on their black picture, and the
                    // clear glass (black colours + normals) whose only contribution is the reflection.
                    // Untextured ones without normals (flags 0x100013, e.g. a door-glass piece on car 1) are glass too.
                    t.additive = (mesh.flags & 0x100000) != 0;
                    t.clear = t.additive && image < 0;
                    if (t.clear && !mesh.has_normals) t.unlit = false;
                    // [C: GS dump of the NEW dealer 2026-12-13, dev/RENDER3D.md §7] meshes with flag 0x400 and normals
                    // get the game's environment pass: on the body's own textures it is scaled by the texel alpha (the
                    // base pass leaves it in the frame's alpha); untextured trim (layer 0x200) at 50/128, clear glass at
                    // 85/128. Tyre lip ring at 48/128 (use.env).
                    if (mesh.has_normals && (mesh.flags & 0x400))
                        t.env = image >= 0 ? (use.body ? -1.0f : use.env) : (t.clear ? 85.0f / 128 : 50.0f / 128);
                    else if (mesh.has_normals && image >= 0 && use.env > 0 &&
                             (use.env_mesh < 0 || mi == static_cast<std::size_t>(use.env_mesh)))
                        t.env = use.env;
                    // [C: same dump] the glass is a black layer blended over what's behind, then its reflection
                    // only the windows (layers 0x40, 0x80) get it; the lamp covers (layer 0x100) only reflect [C: the
                    // RX-7's part 13 has an environment pass and no black layer]
                    if (use.env_override >= 0 && t.env > 0) t.env = use.env_override;
                    if (t.clear) t.tint = mesh.layer == 0x80 ? 110.0f / 128 : mesh.layer == 0x40 ? 85.0f / 128 : 0.0f;
                    // [C: GS dump of the RX-8 2026-12-14] the no-normal pieces (flags 0x100013: the soft shadows under the
                    // wing mirrors, the floor shadow) are black, drawn see-through with the alpha of their own V4-8 vertex
                    // colours (bytes 20–44 under the mirrors → 10–22 / 128 in the dump: half). Drawn at an even 0.15 they
                    // made hard-edged dark shapes on the doors.
                    // The floor shadow of the AE86 family (cars 143-150) is the same kind of piece stored with
                    // normals (flags 0x100012): taken for clear glass, it drew nothing [C: user's screenshots
                    // 2026-12-20, the shadow missing under those cars only; I: drawn like the others].
                    // [C: 0x178F10 and the vector program it picks] MAZIORA, on whatever paint layer; the painted meshes
                    // without the environment pass keep the plain grey
                    if (use.maziora && !carbon && t.env < 0 && (mesh.layer & 0xF) && !never_painted(part.id)) {
                        t.maziora = true;
                        const float d = std::max({mesh.colour[1][0], mesh.colour[1][1], mesh.colour[1][2]});
                        for (int j = 0; j < 3; ++j) t.diffuse[j] = d;
                    }
                    const bool shadow_piece = t.clear && (!mesh.has_normals || (use.shadow && mesh.has_colours));
                    if (shadow_piece && mesh.has_normals) {
                        t.unlit = false;
                        t.env = 0;
                        t.cull = false;
                    }
                    if (shadow_piece) {
                        t.tint = 0.15f;
                        if (mesh.has_colours)
                            for (int i = 0; i < 3; ++i) // the diffuse row's alpha scales it [C: the VU programs, car_model.md §4]
                                t.valpha[i] = v[i]->rgba[3] / 128.0f * mesh.colour[1][3] * use.valpha_scale;
                        t.no_mirror = use.no_mirror;
                    }
                    if (t.clear) t.glass = false;
                    if (use.flat_metal >= 0 && !mesh.has_normals) {
                        for (int j = 0; j < 3; ++j) {
                            t.ambient[j] = 0.0f;
                            t.diffuse[j] = use.flat_metal;
                        }
                        t.unlit = true;
                    }
                    if (use.metal_mesh >= 0 && mi == static_cast<std::size_t>(use.metal_mesh)) {
                        t.image = -1; // the band's texture is the tyre's rubber; the barrel is metal [I]
                        // [placeholder] bare light metal with the stand-in reflection, texture kept for its shading
                        for (int j = 0; j < 3; ++j) {
                            t.ambient[j] = mesh.colour[0][j];
                            t.diffuse[j] = mesh.colour[1][j];
                        }
                        t.gloss = 1.0f;
                    }
                    if (use.zero_is_metal && !mesh.uv_pairs &&
                        mesh.colour[0][0] + mesh.colour[0][1] + mesh.colour[0][2] + mesh.colour[1][0] +
                                mesh.colour[1][1] + mesh.colour[1][2] ==
                            0.0f) {
                        // drawn with the environment only: a light metal tone stands in for the reflection map
                        for (int j = 0; j < 3; ++j) {
                            t.ambient[j] = 0.0f;
                            t.diffuse[j] = 0.72f;
                        }
                        t.unlit = true;
                        t.gloss = 0.5f;
                    }
                    for (int j = 0; j < 3; ++j) {
                        const float tone = use.tone * (image >= 0 ? use.textured_tone : 1.0f);
                        t.ambient[j] *= tone;
                        t.diffuse[j] *= tone;
                    }
                    // [C: GS dumps 2026-12-21] drawn = the stored colour × (0.53 + the two lights), no environment pass
                    if (use.vertex_colours && mesh.has_colours && mesh.has_normals && image < 0 && !t.additive)
                        for (int i = 0; i < 3; ++i)
                            for (int j = 0; j < 3; ++j) t.vcolour[i][j] = v[i]->rgba[j] / 128.0f;
                    std::copy(rect, rect + 4, t.rect);
                    {
                        // the face's own normal by its winding (car_scene.hpp SceneTri::face)
                        float e1[3], e2[3];
                        for (int j = 0; j < 3; ++j) {
                            e1[j] = t.pos[1][j] - t.pos[0][j];
                            e2[j] = t.pos[2][j] - t.pos[0][j];
                        }
                        t.face[0] = e1[1] * e2[2] - e1[2] * e2[1];
                        t.face[1] = e1[2] * e2[0] - e1[0] * e2[2];
                        t.face[2] = e1[0] * e2[1] - e1[1] * e2[0];
                        if (std::getenv("TXRD2R_WINDING_STATS") && mesh.has_normals) {
                            float d = 0;
                            for (int j = 0; j < 3; ++j) d += t.face[j] * (t.normal[0][j] + t.normal[1][j] + t.normal[2][j]);
                            std::fprintf(stderr, "wind part %u mesh %zu %s\n", static_cast<unsigned>(part.id), mi, d > 0 ? "+" : "-");
                        }
                    }
                    if (carbon && t.env < 0) t.env = paint_alpha(v);
                    scene.tris.push_back(t);
                    if (sticker >= 0) {
                        // [C: GS dump of the GT-R: the second layer's vertex colours are plain lit greys whatever the
                        // paint] the design's own colours under the lights, texels under half alpha left out
                        SceneTri s = t;
                        s.overlay = true;
                        s.maziora = false;
                        s.image = sticker;
                        s.alpha_test = true;
                        for (int i = 0; i < 3; ++i) {
                            s.uv[i][0] = v[i]->uv2[0];
                            s.uv[i][1] = v[i]->uv2[1];
                        }
                        for (int j = 0; j < 3; ++j) {
                            s.ambient[j] = mesh.colour[0][j];
                            s.diffuse[j] = mesh.colour[1][j];
                        }
                        if (s.env < 0 && !use.luster[(mesh.layer & 0x10) ? 0 : 1]) s.env = paint_alpha(v);
                        scene.tris.push_back(s);
                    }
                }
            }
        }
    }
}

// The vertices of part `a` blended toward the same-numbered vertices of part `b` by `t` (rim size morph, §9d).
// Returns a copy of the model whose part `a` holds the blend; false if the parts don't match vertex for vertex.
bool morph_part(LoadedModel& m, u32 a, u32 b, float t)
{
    ModelPart* pa = nullptr;
    const ModelPart* pb = nullptr;
    for (auto& p : m.model.parts) {
        if (p.id == a && !pa) pa = &p;
        if (p.id == b && !pb) pb = &p;
    }
    if (!pa || !pb || pa->meshes.size() != pb->meshes.size()) return false;
    for (std::size_t i = 0; i < pa->meshes.size(); ++i) {
        auto& ma = pa->meshes[i];
        const auto& mb = pb->meshes[i];
        if (ma.batches.size() != mb.batches.size()) return false;
        for (std::size_t k = 0; k < ma.batches.size(); ++k) {
            if (ma.batches[k].size() != mb.batches[k].size()) return false;
            for (std::size_t v = 0; v < ma.batches[k].size(); ++v)
                for (int j = 0; j < 3; ++j)
                    ma.batches[k][v].pos[j] += t * (mb.batches[k][v].pos[j] - ma.batches[k][v].pos[j]);
        }
    }
    return true;
}

int add_images(CarScene& scene, const LoadedModel& m, const float* paint, bool atlas_opaque = false)
{
    const int first = static_cast<int>(scene.images.size());
    for (std::size_t slot = 0; slot < m.textures.size(); ++slot) {
        const auto& t = m.textures[slot];
        SceneImage img;
        if (!t.empty) {
            img.width = t.picture.width;
            img.height = t.picture.height;
            img.rgba = t.picture.rgba;
            // [C: GS dump, TEST register] the body atlas (slot 0) is drawn without an alpha test: its alpha is the
            // environment mask (0 on lamps, trim, badges), not a cut-out. Testing it cut the tail lamps out.
            if (slot == 0 && atlas_opaque) img.alpha_test = false;
            if (paint && slot == 0) {
                // [I] car_model.md §6: the body atlas is white; its alpha marks the painted panels.
                img.alpha_test = false;
                for (std::size_t i = 0; i + 3 < img.rgba.size(); i += 4) {
                    const float a = img.rgba[i + 3] / 255.0f;
                    for (int c = 0; c < 3; ++c)
                        img.rgba[i + static_cast<std::size_t>(c)] = static_cast<u8>(std::min(255L, std::lround(
                            img.rgba[i + static_cast<std::size_t>(c)] * (1.0f - a + a * paint[c]))));
                    img.rgba[i + 3] = 255;
                }
            }
        }
        scene.images.push_back(std::move(img));
    }
    return first;
}


// The highlight picture (dev/RENDER3D.md §4) [C: GS dumps of the NEW dealer and of the S-MUFFLER picker, 1 and 2 of
// their 16,384 texels one step off]: a ball seen by the camera, 128×128 grey, holding the lights' mirror highlights:
// 127.5 × the sum over both lights of (reflected view · light)^32, at most 127. `fwd`: the camera's direction;
// `mirrored`: the lights as the floor image sees them, from below.
std::vector<u8> highlight_picture(const float fwd[3], bool mirrored)
{
    constexpr int kSize = 128;
    constexpr float kCentre = 63.5f, kRadius = 64.5f, kPeak = 127.5f;
    constexpr float kLights[2][3] = {{20.0f, 100.0f, 60.0f}, {-30.0f, 90.0f, -20.0f}}; // soft_raster.cpp
    const float fl = std::sqrt(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]);
    const float f[3] = {fwd[0] / fl, fwd[1] / fl, fwd[2] / fl};
    const float rl = std::sqrt(f[0] * f[0] + f[2] * f[2]);
    const float right[3] = {-f[2] / rl, 0.0f, f[0] / rl};
    const float down[3] = {f[1] * right[2] - f[2] * right[1], f[2] * right[0] - f[0] * right[2],
                           f[0] * right[1] - f[1] * right[0]};
    float light[2][3]; // in camera space: x right, y down, z into the picture
    for (int k = 0; k < 2; ++k) {
        const float l[3] = {kLights[k][0], mirrored ? -kLights[k][1] : kLights[k][1], kLights[k][2]};
        const float len = std::sqrt(l[0] * l[0] + l[1] * l[1] + l[2] * l[2]);
        const float* axes[3] = {right, down, f};
        for (int a = 0; a < 3; ++a) light[k][a] = (l[0] * axes[a][0] + l[1] * axes[a][1] + l[2] * axes[a][2]) / len;
    }
    std::vector<u8> out(static_cast<std::size_t>(kSize) * kSize, 0);
    for (int y = 0; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x) {
            const float nx = (static_cast<float>(x) - kCentre) / kRadius, ny = (static_cast<float>(y) - kCentre) / kRadius;
            const float q = 1.0f - nx * nx - ny * ny;
            if (q < 0) continue;
            const float nz = -std::sqrt(q);
            float sum = 0;
            for (const auto& l : light) {
                float c = l[2] - 2.0f * (nx * l[0] + ny * l[1] + nz * l[2]) * nz; // toward the eye
                if (c <= 0) continue;
                for (int k = 0; k < 5; ++k) c *= c; // ^32
                sum += c;
            }
            out[static_cast<std::size_t>(y * kSize + x)] = static_cast<u8>(std::min(127.0f, std::floor(kPeak * sum)));
        }
    return out;
}

// The veil's picture (car_scene.hpp kFloorVeilEntry): the first picture of its screen file.
void build_floor_veil(const Vfs& vfs, SceneImage& out)
{
    const auto data = vfs.load(kFloorVeilEntry, nullptr);
    if (!data) return;
    const ByteSpan all(*data);
    const auto at = find_tim2(all);
    if (at.empty()) return;
    auto tim = decode_tim2(all.subspan(at[0]), nullptr);
    if (!tim || tim->pictures.empty()) return;
    auto& pic = tim->pictures[0];
    out.width = pic.width;
    out.height = pic.height;
    out.rgba = std::move(pic.rgba);
}

// The environment picture (dev/RENDER3D.md §4) [C: rebuilt from GS dumps]: each frame the game clears a 256×256 target
// and adds two sprites, each scaled by its own alpha (GS: Cs × As + Cd):
//   1. the studio picture, item 1 of archive entry `studio` (256×256, 8-bit; palette alpha above 0x80 brightens);
//   2. the highlight picture stretched to 256×256 and turned upside down, its colour times `highlight`.
// 1: the studio picture as its sprite adds it, RGB, 256×256; empty if the entry isn't one
std::vector<u8> load_studio(const Vfs& vfs, u32 studio)
{
    const auto data = vfs.load(studio, nullptr);
    if (!data) return {};
    const auto items = parse_pack(*data);
    if (!items || items->size() < 2) return {};
    const ByteSpan all(*data);
    const auto tim = decode_tim2(all.subspan((*items)[1].offset, (*items)[1].size), nullptr);
    if (!tim || tim->pictures.empty()) return {};
    const auto& pic = tim->pictures[0];
    if (pic.width != 256 || pic.height != 256 || pic.indices.size() != 256u * 256u || (pic.clut_type & 0x3F) != 3) return {};
    std::vector<u8> out(256u * 256u * 3u, 0);
    for (std::size_t i = 0; i < 256u * 256u; ++i) {
        // 32-bit palette, read raw: the PS2 alpha (0x80 = 1, more brightens) is what the sprite scales by
        const std::size_t at = static_cast<std::size_t>(pic.indices[i]) * 4u;
        if (at + 3 >= pic.clut.size()) continue;
        const u8* c = &pic.clut[at];
        for (std::size_t k = 0; k < 3; ++k)
            out[i * 3 + k] = static_cast<u8>(std::min(255.0f, std::floor(c[k] * 127.0f / 128.0f * c[3] / 128.0f)));
    }
    return out;
}

// 1 + 2: `studio` from load_studio()
void build_environment(const std::vector<u8>& studio, const std::vector<u8>& spots, float highlight, SceneImage& out)
{
    if (studio.empty()) return;
    out.width = out.height = 256;
    out.rgba.assign(256u * 256u * 4u, 255);
    const auto spot = [&](int x, int y) {
        return static_cast<float>(spots[static_cast<std::size_t>((127 - std::clamp(y, 0, 127)) * 128 + std::clamp(x, 0, 127))]);
    };
    for (u32 y = 0; y < 256; ++y)
        for (u32 x = 0; x < 256; ++x) {
            const std::size_t i = y * 256u + x;
            // twice the size, filtered
            const float sx = (static_cast<float>(x) + 0.5f) * 0.5f - 0.5f, sy = (static_cast<float>(y) + 0.5f) * 0.5f - 0.5f;
            const int x0 = static_cast<int>(std::floor(sx)), y0 = static_cast<int>(std::floor(sy));
            const float ax = sx - static_cast<float>(x0), ay = sy - static_cast<float>(y0);
            const float hl = (1 - ay) * ((1 - ax) * spot(x0, y0) + ax * spot(x0 + 1, y0)) +
                             ay * ((1 - ax) * spot(x0, y0 + 1) + ax * spot(x0 + 1, y0 + 1));
            const float h = std::floor(hl * highlight);
            for (std::size_t k = 0; k < 3; ++k)
                out.rgba[i * 4 + k] = static_cast<u8>(std::min(255.0f, static_cast<float>(studio[i * 3 + k]) + h));
        }
}

// A turn of the body about the axis across the car midway between its hubs, nose up. As made, none.
struct BodyPitch {
    float x = 0, y = 0, cosine = 1, sine = 0;

    BodyPitch() = default;
    BodyPitch(const float hubs[4][3], float angle)
        : x(0.25f * (hubs[0][0] + hubs[1][0] + hubs[2][0] + hubs[3][0])), y(0.25f * (hubs[0][1] + hubs[1][1] + hubs[2][1] + hubs[3][1])),
          cosine(std::cos(angle)), sine(std::sin(angle))
    {
    }
    void turn(float v[3]) const
    {
        const float ahead = v[0], up = v[1];
        v[0] = ahead * cosine - up * sine;
        v[1] = ahead * sine + up * cosine;
    }
    void place(float at[3]) const
    {
        if (sine == 0) return;
        at[0] -= x, at[1] -= y;
        turn(at);
        at[0] += x, at[1] += y;
    }
    void turn(std::vector<SceneTri>& tris, std::size_t from) const
    {
        if (sine == 0) return;
        for (std::size_t i = from; i < tris.size(); ++i) {
            for (int v = 0; v < 3; ++v) {
                place(tris[i].pos[v]);
                turn(tris[i].normal[v]);
            }
            turn(tris[i].face);
        }
    }
};

} // namespace

void light_environment(CarScene& scene, const float forward[3])
{
    // [C: the highlight pictures of nine dumps, five of them with moved cameras] the car viewer makes it for the floor
    // image and keeps it for the car
    build_environment(scene.studio, highlight_picture(forward, true), 127.0f / 128.0f, scene.environment);
}

void paint_to_rgb(u16 hue, u8 saturation, u8 value, float out[3])
{
    const float h = static_cast<float>(hue % 360) / 60.0f;
    // value / 255: measured against the user's RX-7 screenshot (door (11, 34, 74), bonnet (14, 69, 156)) [C by eye]
    const float s = saturation / 255.0f, v = value / 255.0f;
    const int i = static_cast<int>(h) % 6;
    const float f = h - std::floor(h), p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    const float rgb[6][3] = {{v, t, p}, {q, v, p}, {p, v, t}, {p, q, v}, {t, p, v}, {v, p, q}};
    for (int c = 0; c < 3; ++c) out[c] = rgb[i][c];
}

CarTuning car_tuning(const std::vector<u8>& record)
{
    CarTuning t;
    if (record.size() > 7) {
        const int colour = static_cast<std::int16_t>(record[0] | record[1] << 8);
        if (colour == -1) t.paint = CarTuning::PaintKind::Maziora;
        if (colour == -2) {
            t.paint = CarTuning::PaintKind::Mixed;
            t.paint_base = static_cast<std::int16_t>(record[2] | record[3] << 8);
            t.paint_colour = {static_cast<u16>(record[4] | record[5] << 8), record[6], record[7]};
        }
    }
    if (record.size() > 0x30)
        for (int i = 0; i < 2; ++i) {
            t.wheel[i] = record[static_cast<std::size_t>(0x2B + 4 * i)];
            t.inch_up[i] = static_cast<std::int8_t>(record[static_cast<std::size_t>(0x2C + 4 * i)]);
        }
    if (record.size() > 0x3F) {
        // 0x362BE0: desc +0xA = +0x31, +0xB = +0x34, +9 = +0x35 ? +0x36 + 1 : 0, +6 = +0x37; 0x186A70: +0x38
        t.brake_level = record[0x25];
        t.brake_maker = record[0x26];
        t.rally_kit = record[0x31] != 0;
        t.mudflap = record[0x34];
        t.canard = record[0x35] != 0 ? record[0x36] + 1 : 0;
        t.eye_line = record[0x37] != 0;
        t.full_aero = record[0x38] != 0;
        t.carbon_bonnet = record[0x32] == 1;
        t.carbon_trunk = record[0x33] == 1; // 0x362BE0 desc +0x18
        // 0x362BE0 desc +8: +0x39 ? (+0x39 − 1)·24 + +0x3A·12 + +0x3B·3 + +0x3C + 1 : 0
        // 0x362BE0 desc +7: +0x1B (the muffler's level) ? 1 + 6 · +0x1D + 2 · +0x1C + (+0x1B ≥ 4) : 0
        t.muffler = record[0x1B] != 0 ? 1 + 6 * record[0x1D] + 2 * record[0x1C] + (record[0x1B] >= 4 ? 1 : 0) : 0;
        t.wing_type = record[0x39];
        t.wing_stand = record[0x3A];
        t.wing_height = record[0x3B];
        t.wing_end = record[0x3C];
        t.light_level = record[0x3D];
        t.light_palette = record[0x3D] != 0 ? record[0x3E] + 1 : 0;
    }
    if (record.size() > 0x63)
        for (int i = 0; i < 2; ++i) {
            t.ride[i] = static_cast<std::int8_t>(record[static_cast<std::size_t>(0x62 + i)]);
            t.camber[i] = static_cast<std::int8_t>(record[static_cast<std::size_t>(0x5A + i)]);
            t.toe[i] = static_cast<std::int8_t>(record[static_cast<std::size_t>(0x58 + i)]);
        }
    if (record.size() > CarTuning::kOffsetByte + 1)
        for (std::size_t i = 0; i < 2; ++i) // a friend's record may hold anything
            t.offset[i] = std::clamp<int>(static_cast<std::int8_t>(record[CarTuning::kOffsetByte + i]), -CarTuning::kMostOffset, CarTuning::kMostOffset);
    if (record.size() > 0xBB) {
        // 0x362BE0: desc +0x7A … = +0x6C …; desc +0x1C / +0x24 … from the two groups of five at +0x7C and +0x9C
        for (std::size_t i = 0; i < t.logos.size(); ++i) t.logos[i] = static_cast<std::int8_t>(record[0x6C + i]);
        for (std::size_t i = 0; i < 2 * kStickersPerSheet; ++i) {
            const u8* r = &record[0x7C + (i / kStickersPerSheet) * 0x20 + (i % kStickersPerSheet) * 6];
            CarSticker& s = i < kStickersPerSheet ? t.bonnet_stickers[i] : t.body_stickers[i - kStickersPerSheet];
            s.design = static_cast<std::int16_t>(r[4] | r[5] << 8);
            if (s.design < 0) {
                s = CarSticker{};
                continue;
            }
            s.hue = static_cast<u16>(r[0] | r[1] << 8);
            s.saturation = r[2];
            s.value = r[3];
            const u8 finish = record[0x7C + (i / kStickersPerSheet) * 0x20 + 0x1E];
            if (finish >> (i % kStickersPerSheet) & 1) t.luster[i / kStickersPerSheet] = true;
        }
    }
    if (record.size() > 0xC2) {
        t.plate_type = record[0xBC];
        for (int i = 0; i < 6; ++i) t.plate_chars[i] = record[static_cast<std::size_t>(0xBD + i)];
    }
    return t;
}

std::optional<CarScene> build_car_scene(const Vfs& vfs, const CarDatabase& db, int car_id, int lod,
                                        std::string* error, int colour, const CarTuning* tuning, u32 studio,
                                        CarUse use)
{
    const bool loose_wheels = use == CarUse::Driven, on_ground = use != CarUse::Shown;
    const CarSpec* spec = db.car(car_id);
    // [C: 0x186A70] record +0x38 (FULL AERO) picks the model number's second body (car_model.md §1, §10)
    const auto entries = car_model_entries(car_model_number(car_id, tuning && tuning->full_aero));
    if (!spec || !entries || lod < 0 || lod >= kCarModelLods) {
        if (error) *error = "car " + std::to_string(car_id) + ": no such car or level of detail";
        return std::nullopt;
    }
    auto body = load_model(vfs, entries->lod[static_cast<std::size_t>(lod)], error);
    auto shared = load_model(vfs, entries->shared, error);
    // the run-time slots' sizes, before the plate takes slot 2 over
    u32 sheet_size[2][2]{};
    if (body && body->textures.size() > 2)
        for (std::size_t g = 0; g < 2; ++g) {
            sheet_size[g][0] = body->textures[1 + g].picture.width;
            sheet_size[g][1] = body->textures[1 + g].picture.height;
        }
    // [C: GS dump of the RX-8 at the NEW dealer 2026-12-14, the picture's 4-bit pixels identical to the disc's] the
    // licence plate: body part 7 (a quad at the front and one at the rear) names texture slot 2, a slot filled at run
    // time; the game puts the shared entry's picture 2 there (128×64, 4-bit: black with the car's name).
    if (body && shared && body->textures.size() > 2 && body->textures[2].empty && shared->textures.size() > 2 &&
        !shared->textures[2].empty)
        body->textures[2] = shared->textures[2];
    // [C: 0x1788E0 / 0x17B130 / 0x17CBA0; the EVO IV's plate in the garage GS dump, 0 of 4,096 bytes differing] a
    // NUMBER PLATE design replaces it with the composed plate (car_model.md §10)
    if (body && tuning && tuning->plate_type != 0 && body->textures.size() > 2)
        if (auto plate = compose_number_plate(vfs, tuning->plate_type, tuning->plate_chars,
                                              tuning->plate_lit || tuning->lamps, // [C: 0x3670C0] lit with the headlamps
                                             
                                              nullptr)) {
            body->textures[2].picture = std::move(*plate);
            body->textures[2].empty = false;
        }
    if (!body || !shared) return std::nullopt;

    CarScene scene;
    {
        constexpr float kForward[3] = {0.0f, -1.12f, -10.0f}; // showroom_camera
        scene.studio = load_studio(vfs, studio);
        light_environment(scene, kForward);
        build_floor_veil(vfs, scene.floor_veil);
    }
    float paint[3];
    if (std::getenv("TXRD2R_WHEEL_DEBUG")) {
        std::fprintf(stderr, "body entry %u, %zu dealer colours\n", entries->lod[static_cast<std::size_t>(lod)],
                     spec->dealer_colours.size());
        for (const auto& dc : spec->dealer_colours)
            std::fprintf(stderr, "  colour (%u %u %u) (%u %u %u) / (%u %u %u) (%u %u %u)\n", dc[0].hue, dc[0].saturation,
                         dc[0].value, dc[1].hue, dc[1].saturation, dc[1].value, dc[2].hue, dc[2].saturation, dc[2].value,
                         dc[3].hue, dc[3].saturation, dc[3].value);
    }
    ModelUse body_use;
    body_use.body = true;
    if (tuning && !std::getenv("TXRD2R_ALL_PARTS")) {
        // [C: 0x179D60, car_model.md §10] the body parts the model build attaches, from the model description
        // (0x362BE0): always 0, 7, 8, 9, 11–14, 55–57; the EYE-LINE KIT 52 (+0x37), RALLY KIT 51 (+0x31), CANARD
        // 4 + type (+0x35 / +0x36), the MUDFLAP 10 (+0x34) coloured from the table at 0x398BB0.
        // [C: GS dump of the RX-7 at the NEW dealer] the lamp parts 1–3 are not drawn there (light state, not traced
        // [?]); the stock wing 15 is drawn (0x17A1D0 lists 15 and 16 for no GT WING; 16 is not in the dump [?]).
        // Open [?]: slot 17 (a part from another table), part 17 (slot 18 without a GT WING; light texture), the
        // trunk lid (0x178F10), LIGHT and WINKER.
        body_use.parts = {0, 7, 8, 9, 11, 12, 13, 14, 55, 56, 57};
        if (tuning->wing_type <= 0) {
            body_use.parts.insert(body_use.parts.end(), {15, 16}); // the stock wing and its soft shadow on the body
        } else {
            // [C: 0x17A1D0, 0x17E6B0, car_model.md §10] the GT WING: blade 30 + 5 (type − 1) and its variant blade + 1 +
            // end (+0x3C), the stand pair 18 / 19 (stand +0x3A = 0) or 24 / 25 (= 1) blended from the first toward the
            // second by height / 3 (height +0x3B; blended per vertex, the box recomputed), the blade raised by
            // the change of the stand's top; types 3 and 4 on the centre stand add the blade's lowest y − record
            // (34 + 5 (type − 1)).y when the model has that record; the base 50, the wing's soft shadow
            // on the body, whose opacity (the diffuse row's alpha) is 0.65 + 0.35 · blend.
            const int k = tuning->wing_type - 1;
            const u32 blade = 30 + 5u * static_cast<u32>(k), variant = blade + 1 + static_cast<u32>(tuning->wing_end);
            const u32 stand = tuning->wing_stand ? 24 : 18;
            const float blend = static_cast<float>(tuning->wing_height) / 3.0f; // [C: 0x17A684 … 0x17A6E4]
            ModelPart* sp = nullptr;
            const ModelPart* bp = nullptr;
            for (auto& p : body->model.parts) {
                if (p.id == stand && !sp) sp = &p;
                if (p.id == blade && !bp) bp = &p;
            }
            if (sp && morph_part(*body, stand, stand + 1, blend)) {
                float top = -1e30f;
                for (const auto& me : sp->meshes)
                    for (const auto& bt : me.batches)
                        for (const auto& v : bt) top = std::max(top, v.pos[1]);
                float dy = top - sp->bbox_max[1];
                if (k >= 2 && tuning->wing_stand && bp)
                    for (const auto& loc : body->model.locators)
                        if (loc.id == 34 + 5u * static_cast<u32>(k)) {
                            dy += bp->bbox_min[1] - loc.pos[1]; // [C: 0x17AB9C … 0x17ABB0] blade min y − record y
                            break;
                        }
                for (auto& p : body->model.parts)
                    if (p.id == blade || p.id == variant)
                        for (auto& me : p.meshes)
                            for (auto& bt : me.batches)
                                for (auto& v : bt) v.pos[1] += dy;
                for (auto& p : body->model.parts)
                    if (p.id == 50)
                        for (auto& me : p.meshes) me.colour[1][3] = 0.65f + 0.35f * blend;
                body_use.parts.insert(body_use.parts.end(), {stand, blade, variant, 50});
            }
        }
        if (tuning->eye_line) body_use.parts.push_back(52);
        if (tuning->rally_kit) body_use.parts.push_back(51);
        if (tuning->canard > 0) body_use.parts.push_back(static_cast<u32>(3 + tuning->canard));
        if (tuning->mudflap >= 1 && tuning->mudflap <= 3) {
            static constexpr float kMudflap[3][3] = {{1, 1, 0}, {0, 0, 1}, {1, 0, 0}}; // 0x398BB0: YELLOW, BLUE, RED
            body_use.parts.push_back(10);
            body_use.recolour_part = 10;
            std::copy(kMudflap[tuning->mudflap - 1], kMudflap[tuning->mudflap - 1] + 3, body_use.recolour);
        }
    }
    // [I, fitted to the real-game screenshots 2026-12-13] the paint is a vertex colour: it scales the colour rows of
    // the body-shell meshes (layer bit 0: layers 1, 0x11, 0x21); the atlas keeps its own (baked) shading and colours.
    // Dealer colour entries hold colours 1, 2, 3 (and a fourth, equal to the third in all seen) [C for 1 and 2: AE86].
    if (tuning && tuning->paint == CarTuning::PaintKind::Mixed) colour = tuning->paint_base;
    if (tuning && tuning->paint == CarTuning::PaintKind::Maziora) {
        colour = -1;
        body_use.maziora = true;
    }
    if (tuning) std::copy(tuning->luster, tuning->luster + 2, body_use.luster);
    for (int k = 0; k < 3; ++k) {
        const PaintColour& c = tuning && tuning->paint == CarTuning::PaintKind::Mixed && k != 1 ? tuning->paint_colour
                               : colour >= 0 && static_cast<std::size_t>(colour) < spec->dealer_colours.size()
                                   ? spec->dealer_colours[static_cast<std::size_t>(colour)][static_cast<std::size_t>(k)]
                                   : PaintColour{0, 0, 128}; // [placeholder] no dealer colour: mid grey
        paint_to_rgb(c.hue, c.saturation, c.value, paint);
        std::copy(paint, paint + 3, body_use.paint[k]);
    }
    // [C: GS dump of the EVO IV in TUNE UP, VRAM 0x35C0 = archive entry 16's first picture, texel for texel] the
    // CARBON BONNET's weave and the bonnet's stickers fill the body's run-time slot 1, the body's stickers slot 2, the
    // maker logos slot 5 (car_model.md §10 "Stickers")
    std::optional<Tim2Picture> sheets[2];
    if (tuning && body->textures.size() > 2) {
        for (int g = 0; g < 2; ++g)
            if (const auto& slot = body->textures[static_cast<std::size_t>(1 + g)]; g == 1 || slot.empty)
                sheets[g] = compose_sticker_sheet(vfs, g == 0 ? StickerSheet::Bonnet : StickerSheet::Body,
                                                  g == 0 ? tuning->bonnet_stickers.data() : tuning->body_stickers.data(),
                                                  g == 0 && tuning->carbon_bonnet, lod, sheet_size[g][0], sheet_size[g][1],
                                                  nullptr);
        if (tuning->carbon_bonnet && sheets[0]) { // the weave covers the whole bonnet
            body->textures[1].picture = std::move(*sheets[0]);
            body->textures[1].empty = false;
            body_use.carbon_bonnet = true;
            sheets[0].reset();
        }
        if (body->textures.size() > 5 && body->textures[5].empty)
            if (auto logos = compose_logo_sheet(vfs, tuning->logos.data(), lod, nullptr)) {
                body->textures[5].picture = std::move(*logos);
                body->textures[5].empty = false;
            }
    }
    const int body_images = add_images(scene, *body, nullptr, true);
    for (int g = 0; g < 2; ++g)
        if (sheets[g]) {
            body_use.sticker_image[g] = static_cast<int>(scene.images.size());
            SceneImage img;
            img.width = sheets[g]->width;
            img.height = sheets[g]->height;
            img.rgba = std::move(sheets[g]->rgba);
            scene.images.push_back(std::move(img));
        }
    const int shared_images = add_images(scene, *shared, nullptr);
    body_use.region_source = &shared->textures;
    body_use.region_first = shared_images;
    body_use.carbon_trunk = tuning && tuning->carbon_trunk;
    // [C: dumps] the plate is drawn without an alpha test (TEST 0x50000)
    if (body->textures.size() > 2 && !body->textures[2].empty)
        scene.images[static_cast<std::size_t>(body_images) + 2].alpha_test = false;
    add_model(scene, *body, body_images, body_use,
              [](const float in[3], float out[3], std::size_t) { std::copy(in, in + 3, out); }, false);

    // [C: 0x17AD20; checked 2026-12-21 against the GS dumps of the IMPREZA (parts 13 + 19) and the EVO IV with FULL AERO
    // (27 + 33), within 0.1 mm] the exhaust comes from the shared entry: part 6 is the stock one; a muffler of TYPE t
    // (0-8) is its pipe, part 13 + 7t, plus its tips, the 5th part after it below level 4 and the 6th from level 4
    // (the same tips, more finely modelled). Only a muffler replaces part 6, and part 13 is not a stock part.
    {
        ModelUse ex;
        const int muffler = tuning ? tuning->muffler : 0;
        if (muffler <= 0) {
            ex.parts = {6};
        } else {
            const u32 pipe = 13u + 7u * static_cast<u32>((muffler - 1) / 2);
            ex.parts = {pipe, pipe + ((muffler - 1) % 2 != 0 ? 6u : 5u)};
        }
        // the inside of the tips has no normals and is black; the rest carries its colours per vertex (burnt metal)
        ex.keep_black = true;
        ex.vertex_colours = true;
        add_model(scene, *shared, shared_images, ex,
                  [](const float in[3], float out[3], std::size_t) { std::copy(in, in + 3, out); }, false);
    }

    float centres[4][3];
    BodyPitch pitch;
    if (shared->model.wheel_centres(centres)) {
        if (!loose_wheels) {
            // [C: 0x362450] the car stands on its wheels: each axle's height is its tyre radius + 0.006 · RIDE HEIGHT (+0x62 /
            // +0x63), the body lies at the mean of the two and turns nose up by atan2(front − rear, wheelbase), and each wheel
            // stands at its own radius above the one floor. The model's axes are kept: the wheels move down by what the body
            // rises. On the road the physics does all this.
            const float front = spec->front.radius + (tuning ? 0.006f * static_cast<float>(tuning->ride[0]) : 0.0f);
            const float rear = spec->rear.radius + (tuning ? 0.006f * static_cast<float>(tuning->ride[1]) : 0.0f);
            pitch = BodyPitch(centres, std::atan2(front - rear, spec->wheelbase));
            const float floor = pitch.y - 0.5f * (front + rear);
            for (int w = 0; w < 4; ++w) centres[w][1] = floor + (w < 2 ? spec->front : spec->rear).radius;
            pitch.turn(scene.tris, 0);
        }
        if (std::getenv("TXRD2R_WHEEL_DEBUG"))
            for (int w = 0; w < 4; ++w)
                std::fprintf(stderr, "wheel centre %d: %.3f %.3f %.3f\n", w, centres[w][0], centres[w][1], centres[w][2]);
        // [C: 0x363100] the rim of the car's id when the axle has no wheel record (car_model.md §10).
        // research switches: TXRD2R_RIM = a rim index (shop rims 219–273), TXRD2R_RIM_PLUS = inches added (the shop's
        // +1″ / +2″)
        // [C: GS dumps of the tuning shop's wheel screen 2026-12-14, five shop rims] the wheel's colour record: entry
        // 2,869 ("…_W" records, car_model.md §8b) for a shop rim, the car record's own (+0x1BC8) for the stock one.
        // Research switch: TXRD2R_WHEEL_COLOUR = a record number (1-based); its rim is 219 + the record's design.
        // [C: 0x362110 and 0x362FE0, car_model.md §10] the wheels per axle: record +0x2B / +0x2F = a wheel record
        // (entry 2,869, 1-based) giving the rim's colour and, by its design (+0x28), the rim 219 + design; 0 = the
        // car's own colour (+0x1BC8) and the rim of the car's id. +0x2C / +0x30 = "+n INCH" (0x363330)
        const auto paint_table = PaintTable::load(vfs, nullptr);
        struct AxleWheel {
            Paint colour;
            int rim = 0;
            float inch_up = 0;
            float rim_colour[2][3], lip_colour[3], rim_env = 0, lip_env = 0;
        } axles[2];
        for (int axle = 0; axle < 2; ++axle) {
            AxleWheel& aw = axles[axle];
            aw.colour = spec->paint;
            int shop_rim = -1;
            int record = tuning ? tuning->wheel[axle] : 0;
            if (const char* wc = std::getenv("TXRD2R_WHEEL_COLOUR")) record = std::atoi(wc);
            if (paint_table && record > 0)
                if (const Paint* pw = paint_table->paint(record)) {
                    aw.colour = *pw;
                    shop_rim = kAftermarketRimFirst + pw->flag;
                }
            aw.rim = std::getenv("TXRD2R_RIM") ? std::atoi(std::getenv("TXRD2R_RIM"))
                     : shop_rim >= 0          ? shop_rim
                                              : std::max(stock_rim_index(car_id), 0);
            // the record's colours are HSV with value 128 = 1.0 (TE37 "1" (40, 10, 210) gives spoke vertex colours to
            // 238 under rows 0.7: above 1.0); its two extra bytes are the environment strengths × 2 (rim, lip ring)
            auto wheel_rgb = [](const PaintColour& c, float out[3]) {
                paint_to_rgb(c.hue, c.saturation, c.value, out);
                for (int k = 0; k < 3; ++k) out[k] *= 255.0f / 128.0f;
            };
            wheel_rgb(aw.colour.layer1[0], aw.rim_colour[0]);
            wheel_rgb(aw.colour.layer1[1], aw.rim_colour[1]);
            wheel_rgb(aw.colour.layer2[0], aw.lip_colour);
            aw.rim_env = static_cast<float>(aw.colour.layer1_extra) / 256.0f;
            aw.lip_env = static_cast<float>(aw.colour.layer2_extra) / 256.0f;
            aw.inch_up = (std::getenv("TXRD2R_RIM_PLUS") ? std::strtof(std::getenv("TXRD2R_RIM_PLUS"), nullptr) : 0.0f) +
                         (tuning ? static_cast<float>(tuning->inch_up[axle]) : 0.0f);
        }
        const auto brakes = load_brakes(vfs);
        const int brake_images = brakes ? add_images(scene, *brakes, nullptr) : -1;
        for (int axle = 0; axle < 2; ++axle) {
            WheelSpec ws = axle == 0 ? spec->front : spec->rear;
            const AxleWheel& aw = axles[axle];
            const int rim = aw.rim;
            const auto& rim_colour = aw.rim_colour;
            const auto& lip_colour = aw.lip_colour;
            const float rim_env = aw.rim_env, lip_env = aw.lip_env;
            // [C: 0x363330] "+n INCH": the rim n inches larger, the tyre 0.01 m wider per inch, its outer diameter kept
            // (the sidewall shrinks)
            ws.rim_inch += aw.inch_up;
            ws.width += 0.01f * aw.inch_up;
            auto tyre = load_model(vfs, kFirstTyreEntry + wheel_size(ws.rim_inch).size_class, error);
            auto rim_model = load_model(vfs, kFirstRimEntry + static_cast<u32>(rim), error);
            if (!tyre || !rim_model) return std::nullopt;
            // car_model.md §9d [I]: a rim entry holds the same rim twice, part 0 at about 0.162 m and part 1 at
            // about 0.249 m outer radius (vertex for vertex): the size is a blend of the two by the rim's inches.
            float rim_r0 = 0, rim_r1 = 0;
            for (const auto& p : rim_model->model.parts)
                for (const auto& me : p.meshes)
                    for (const auto& bt : me.batches)
                        for (const auto& v : bt) {
                            const float r = std::hypot(v.pos[0], v.pos[1]);
                            if (p.id == 0) rim_r0 = std::max(rim_r0, r);
                            if (p.id == 1) rim_r1 = std::max(rim_r1, r);
                        }
            // [C: GS dumps 2026-12-14, the TE37 (rim 246) at 17/18/19″ on an EVO8: blends 0.601 / 0.752 / 0.901; the
            // RX-7's rim at 17″ within 4 mm] part 0 is the rim at 13″, and each inch adds 0.15 of the way to part 1
            // (part 1 ≈ 19.7″). The tips' radius therefore depends on the rim's own two parts.
            const float blend = 0.15f * (ws.rim_inch - 13.0f);
            const float rim_radius = rim_r0 + blend * (rim_r1 - rim_r0); // the spoke tips
            morph_part(*rim_model, 0, 1, blend);
            if (std::getenv("TXRD2R_WHEEL_DEBUG")) {
                std::fprintf(stderr, "rim %d inch %.1f radius %.3f r0 %.3f r1 %.3f blend %.3f tyre %.3f width %.3f\n",
                             rim, ws.rim_inch, rim_radius, rim_r0, rim_r1, blend, ws.radius, ws.width);
                float rz0 = 1e9f, rz1 = -1e9f, tz0 = 1e9f, tz1 = -1e9f;
                for (const auto& p : rim_model->model.parts)
                    if (p.id == 0)
                        for (const auto& me : p.meshes)
                            for (const auto& bt : me.batches)
                                for (const auto& v : bt) { rz0 = std::min(rz0, v.pos[2]); rz1 = std::max(rz1, v.pos[2]); }
                for (const auto& p : tyre->model.parts)
                    if (p.id <= 1)
                        for (const auto& me : p.meshes)
                            for (const auto& bt : me.batches)
                                for (const auto& v : bt) { tz0 = std::min(tz0, v.pos[2]); tz1 = std::max(tz1, v.pos[2]); }
                std::fprintf(stderr, "  rim z %.3f..%.3f  tyre z %.3f..%.3f (model units)\n", rz0, rz1, tz0, tz1);
                for (const auto& p : rim_model->model.parts)
                    if (p.id == 0)
                        for (std::size_t mi = 0; mi < p.meshes.size(); ++mi) {
                            float m = 0;
                            for (const auto& bt : p.meshes[mi].batches)
                                for (const auto& v : bt) m = std::max(m, std::hypot(v.pos[0], v.pos[1]));
                            const auto& me = p.meshes[mi];
                            std::fprintf(stderr,
                                         "  morphed mesh %zu max r %.3f flags 0x%x layer 0x%x normals %d tex %d uv %d "
                                         "rows %.2f %.2f %.2f / %.2f %.2f %.2f\n",
                                         mi, m, static_cast<unsigned>(me.flags), static_cast<unsigned>(me.layer),
                                         me.has_normals ? 1 : 0, static_cast<int>(me.texture), static_cast<int>(me.uv_pairs),
                                         me.colour[0][0], me.colour[0][1], me.colour[0][2], me.colour[1][0],
                                         me.colour[1][1], me.colour[1][2]);
                        }
            }
            const int rim_images = add_images(scene, *rim_model, nullptr);
            // [C: GS dump, TEST register] the tyre is drawn without an alpha test (TEST 0x50000, like the body); its
            // picture's lip-ring quarter has alpha 46/128, so the rims' and lamps' test (alpha > 0x40) threw the whole
            // lip ring away — the light ring round the rim was missing, which shows on small rims (the GALANT's 15″)
            const int tyre_images = add_images(scene, *tyre, nullptr, true);
            // [C: 0x362950, 0x181C90; car_model.md §9e] brakes from the library: a flat textured disc, and a flat caliper
            // unless the wheel has a drum. The disc's size follows the car's own rim, not a bigger shop rim.
            const auto ai = static_cast<std::size_t>(axle);
            const BrakeParts brake =
                brake_parts(axle, spec->brake_disc[ai], spec->brake_caliper[ai], spec->brake_place[ai],
                            (axle == 0 ? spec->front : spec->rear).rim_inch, tuning ? tuning->brake_level : 0,
                            tuning ? tuning->brake_maker : 0);
            // the big caliper's colour is one of the first picture's five palettes
            int caliper_images = brake_images;
            if (brakes && brake.caliper >= 0 && brake.palette > 0 && !brakes->textures.empty()) {
                const Tim2Picture& p = brakes->textures[0].picture;
                const std::size_t first = 256u * static_cast<std::size_t>(brake.palette);
                if (p.indices.size() * 4 == p.rgba.size() && p.clut_colors >= first + 256) {
                    SceneImage img = scene.images[static_cast<std::size_t>(brake_images)];
                    for (std::size_t k = 0; k < p.indices.size(); ++k)
                        tim2_clut_color(p.clut.data(), 3, static_cast<u32>(first + p.indices[k]), &img.rgba[4 * k]);
                    caliper_images = static_cast<int>(scene.images.size());
                    scene.images.push_back(std::move(img));
                }
            }
            // The tyre (parts 0 and 1: its two halves; parts 2-7 are the same with other textures, 8-10 lower
            // detail [I]) spans radius 0.086-0.215 m and ±0.068 m across: stretch it radially so its bead sits on
            // the rim and its tread at the database's tyre radius, and across to the tyre width.
            float tyre_out = 0;
            for (const auto& p : tyre->model.parts)
                if (p.id <= 1)
                    for (const auto& me : p.meshes)
                        for (const auto& bt : me.batches)
                            for (const auto& v : bt) {
                                const float r = std::hypot(v.pos[0], v.pos[1]);
                                tyre_out = std::max(tyre_out, r);
                            }
            // [C: GS dumps of the RX-7, RX-8, GALANT and AE86 at the NEW dealer, 2026-12-14, tyres rebuilt in 3D] across,
            // the tyre is centred on half the car record's track (0.728 / 0.750 / 0.726 / 0.678 against 0.730 / 0.750 /
            // 0.728 / 0.681), not on the shared model's locator (0.748 / 0.725 / 0.740 / 0.676): the RX-8's wheels sat
            // 2.5 cm inside their arches. Lengthwise and in height the locators are right (within 2 mm).
            const float track = axle == 0 ? spec->track_front : spec->track_rear;
            // [C: same dumps] the lip ring's outer face sits 0.0135 inside the tyre's outer face (RX-7 0.105, RX-8 0.102,
            // GALANT 0.080, AE86 0.082 from the centre, ±5 mm); the rim face and the brakes follow it (their offsets were
            // measured on the RX-7, 0.235 m tyres)
            const float ring_out = 0.5f * ws.width - 0.0645f;
            const float rim_off = 0.047f + 0.5f * (ws.width - 0.235f);
            const float brake_off = 0.018f - (rim_off - 0.029f);
            for (int side = 0; side < 2; ++side) {
                float centre[3] = {centres[axle * 2 + side][0], centres[axle * 2 + side][1], centres[axle * 2 + side][2]};
                if (!scene.wheel_x) scene.wheel_x.emplace();
                (*scene.wheel_x)[static_cast<std::size_t>(axle)] = centre[0];
                // [C: 0x362450] the game sets each wheel at half the track out, plus the car record's +0x224 / +0x228
                // when the car wears its FULL AERO body (garage record +0x38)
                const float aero = tuning && tuning->full_aero ? (axle == 0 ? spec->aero_track_front : spec->aero_track_rear) : 0.0f;
                if (track > 0.5f) centre[2] = (centre[2] < 0 ? -1.0f : 1.0f) * (0.5f * track + aero);
                // Ours: WHEEL OFFSET moves the wheel, its brake with it, straight out or in. The physics doesn't know of it. On the
                // road the wheel's place is the hub's, so there it is part of the wheel's shape and steers about the hub.
                const float offset = tuning ? 0.001f * static_cast<float>(CarTuning::kOffsetStep * tuning->offset[axle]) : 0.0f;
                // [C: 0x362450 for the angle; the IMPREZA's GS dump for the sense: its near rear wheel fits best turned
                // 1.75° top inward against the stock −1.667°] camber = the car record's stock angle + 0.25° · CAMBER
                // (+0x5A / +0x5B), negative = the wheel's top leans in; the wheel turns about the car's length axis
                // through its centre, then by the toe about the vertical one, positive = the front edges point in.
                // [C: the wheels' axles in six GS dumps of the IMPREZA, 2026-12-21: camber -1.00 / -1.67, toe 0.03 / 0.07
                // against the record's -1.0 / -1.667 and 0.023 / 0.068 degrees]. Toe = the car record's stock angle +
                // atan((TOE / 2) / (2000 * tyre radius)) (+0x58 / +0x59 in mm). Both angles are negated on the -z side.
                const float camber_deg = (axle == 0 ? spec->camber_front : spec->camber_rear) +
                                         (tuning ? 0.25f * static_cast<float>(tuning->camber[axle]) : 0.0f);
                const float side_sign = centre[2] < 0 ? -1.0f : 1.0f;
                if (loose_wheels) centre[0] = centre[1] = 0, centre[2] = side_sign * 1e-6f;
                centre[2] += side_sign * offset;
                const float tilt = loose_wheels ? 0.0f : camber_deg * 3.14159265f / 180.0f * side_sign;
                const float tc = std::cos(tilt), ts = std::sin(tilt);
                const float toe_mm = tuning ? static_cast<float>(tuning->toe[axle]) : 0.0f;
                const float toe = loose_wheels ? 0.0f : side_sign * ((axle == 0 ? spec->toe_front : spec->toe_rear) * 3.14159265f / 180.0f +
                                               std::atan(0.5f * toe_mm / (2000.0f * ws.radius)));
                const float oc = std::cos(toe), os = std::sin(toe);
                const std::size_t first_tri = scene.tris.size();
                std::size_t caliper_from = first_tri, caliper_to = first_tri;
                scene.ground_y = std::min(scene.ground_y.value_or(centre[1] - ws.radius), centre[1] - ws.radius);
                const float pivot[3] = {centre[0], centre[1], centre[2]};
                auto wheel_turn = [tc, ts, oc, os, pivot](float out[3]) {
                    const float x = out[0] - pivot[0], y = out[1] - pivot[1], z = out[2] - pivot[2];
                    const float tilted_z = y * ts + z * tc;
                    out[0] = pivot[0] + x * oc + tilted_z * os;
                    out[1] = pivot[1] + y * tc - z * ts;
                    out[2] = pivot[2] - x * os + tilted_z * oc;
                };
                if (brakes && brake.disc >= 0) {
                    const float* cb = centre;
                    const float zb = (cb[2] < 0 ? 1.0f : -1.0f);
                    // [C: dump] across, the library's depths moved by brake_off (on the RX-7: at the tyre's centre): the disc
                    // at +0.03, the caliper at +0.013 (in front of the disc as seen from outside)
                    const auto place = [&](const float in[3], float out[3], std::size_t) {
                        out[0] = cb[0] + in[0] * zb; // turned, not mirrored (see the rim)
                        out[1] = cb[1] + in[1];
                        out[2] = cb[2] + (in[2] + brake_off) * zb;
                        wheel_turn(out);
                    };
                    ModelUse part_use;
                    part_use.parts = {static_cast<u32>(brake.disc)};
                    add_model(scene, *brakes, brake_images, part_use, place, false);
                    if (brake.caliper >= 0) {
                        part_use.parts = {static_cast<u32>(brake.caliper)};
                        caliper_from = scene.tris.size();
                        add_model(scene, *brakes, caliper_images, part_use, place, false);
                        caliper_to = scene.tris.size();
                    }
                }
                const float* c = centre;
                // the rim's face (model z −0.03…−0.08) goes on the car's outer side; TXRD2R_WHEEL_FLIP for research.
                // [C: shop dumps 2026-12-14, the TE37's "RAYS" decal] on the other side the wheel is turned 180° (x and z
                // negated), not mirrored in z: mirrored, the decal read backwards and the caliper sat on the wrong side
                const float zs = (c[2] < 0 ? 1.0f : -1.0f) * (std::getenv("TXRD2R_WHEEL_FLIP") ? -1.0f : 1.0f);
                ModelUse rim_use;
                rim_use.parts = {0};
                rim_use.gloss = 0.6f;
                // [C: GS dump] the spokes (untextured, flag 0x400) take the environment at 50/128 by the general
                // rule; the textured centre cap has none (the lip-ring pass belongs to the tyre)
                // [C: GS dumps of the NEW dealer, RX-7 / GALANT / AE86, 2026-12-14] rim mesh 0 (black rows, no normals) is
                // not drawn: the black run before each tyre is the tyre's inner wall (it lies behind the brake disc and
                // the rim's dish), and what shows between the spokes is mesh 3 (rows 0.8, no environment) and the brake
                // disc. Drawing mesh 0 black hid both (the GALANT's grey disc came out black). The spokes and lip are lit
                // by their own rows (vertex colours 66–177), with no extra dimming.
                rim_use.tone = 1.0f;
                // [C: shop dumps] layer-1 meshes (spokes, dish) take the wheel colour's first HSV, layer-2 meshes the
                // second [I: no two-tone rim dumped yet]; the spokes' environment strength is the record's (96 → 48/128)
                std::copy(rim_colour[0], rim_colour[0] + 3, rim_use.paint[0]);
                std::copy(rim_colour[1], rim_colour[1] + 3, rim_use.paint[1]);
                rim_use.env_override = rim_env;
                add_model(scene, *rim_model, rim_images, rim_use,
                          [&](const float in[3], float out[3], std::size_t) {
                              out[0] = c[0] + in[0] * zs; // turned 180° on the other side, not mirrored
                              out[1] = c[1] + in[1];
                              // [C: GS dump, RX-7 front wheel] across, the rim keeps its own depth (scale 1.02) and sits
                              // 0.029 outboard of the wheel centre; stretching it with the tyre pushed its face out
                              out[2] = c[2] + (in[2] - rim_off) * zs;
                              wheel_turn(out);
                          },
                          false);
                ModelUse tyre_use;
                // [C: GS dump 2026-12-14] parts 0 and 1 are each a whole tyre, part 1 the mirror image of part 0 (its lip
                // ring and inner wall on the other face); the game draws one per wheel. Drawing both put the mirrored
                // copy's inner wall in front of the spokes. Part 0, with our mapping turning it to face out.
                tyre_use.parts = {0};
                tyre_use.quarters = true;
                // [C: GS dump 2026-12-14] all three tyre meshes are drawn as stored: mesh 0 black, mesh 1 (the lip ring,
                // rows 0.5) textured with its environment pass (48/128, below), mesh 2 the sidewall and tread (rows 0.1/0.15)
                // [C: GS dumps 2026-12-14] the lip ring's environment strength is the wheel colour record's second extra
                // byte / 256: 96 → 48/128 on the GALANT, AE86 and EVO8, 128 → 64/128 on the RX-7, 100 → 50 on the TE37 "2"
                tyre_use.env = lip_env;
                // [C: shop dumps] the lip ring takes the wheel's colour too (TE37 "2": lip (35, 25, 18) and spokes
                // (70, 51, 36), the same hue); from the record's second pair [I: equal to the first in the dumps]
                std::copy(lip_colour, lip_colour + 3, tyre_use.paint[0]);
                // [C: same dump, 1,641 tyre triangles] the environment pass follows the lip ring's runs only; the
                // sidewall and tread (mesh 2) have none and are lit dark (vertex colour median 14/128, 5–95 % 10–26)
                tyre_use.env_mesh = 1;
                tyre_use.keep_black = true; // mesh 0, the black inner wall (mapped on its own below)
                // car_model.md §9d [I]: in each tyre half, mesh 1 (grey, r 0.087-0.147 m) is the rim barrel seen
                // behind the spokes, mesh 2 the tyre from the seam at 0.147 m out to the tread, and mesh 0 (black,
                // flags 0x011) the hidden inner wall. The rim model's own lip (part 0, 0.162 m) overlaps the seam, so
                // everything inside the seam keeps the rim's proportions (scaled with the rim) and only the tyre
                // outside it is stretched out to the database tyre radius.
                // [C: GS dumps 2026-12-14 — RX-7 at 17″ (dealer) and EVO8 at 17/18/19″ (tuning shop), tyres rebuilt in 3D
                // from the dumps' depths and matched by texture coordinate; I: as a rule for other sizes] the tyre's
                // lip ring (model r 0.087–0.147) is laid from A to B and the sidewall and tread (0.147–0.215) from the
                // bead Rb out to the database tyre radius; A, B and Rb grow with the rim's inches while the tread stays
                // (a bigger rim gets a lower tyre): A = 0.1733 + 0.0109 (in − 17), B = 0.2380 + 0.0134 (in − 17),
                // Rb = 0.2367 + 0.0114 (in − 17), errors 2–4 mm. Across: the sidewall is stretched to the tyre width
                // (×1.69 for 0.235 m) and the ring keeps its depth, moved out to meet the sidewall's bead.
                constexpr float kBead = 0.147f, kRingIn = 0.087f;
                const float dinch = ws.rim_inch - 17.0f;
                const float ring_a = 0.1733f + 0.0109f * dinch, ring_b = 0.2380f + 0.0134f * dinch;
                const float bead = 0.2367f + 0.0114f * dinch;
                const float width_scale = ws.width / 0.139f;
                auto radial = [&](float r) {
                    if (r <= kBead + 1e-4f) return ring_a + (r - kRingIn) / (kBead - kRingIn) * (ring_b - ring_a);
                    const float f = tyre_out > kBead ? (r - kBead) / (tyre_out - kBead) : 1.0f;
                    return bead + f * (ws.radius - bead);
                };
                // which of the tyre's meshes lie inside the bead (the lip rings)
                std::vector<bool> ring_mesh;
                for (const auto& p : tyre->model.parts)
                    if (p.id == 0)
                        for (std::size_t mi = 0; mi < p.meshes.size(); ++mi) {
                            float mr = 0;
                            for (const auto& bt : p.meshes[mi].batches)
                                for (const auto& v : bt) mr = std::max(mr, std::hypot(v.pos[0], v.pos[1]));
                            ring_mesh.push_back(mi > 0 && mr <= kBead + 1e-3f);
                        }
                add_model(scene, *tyre, tyre_images, tyre_use,
                          [&](const float in[3], float out[3], std::size_t mesh) {
                              const float r = std::hypot(in[0], in[1]);
                              float nr, z;
                              if (mesh == 0) {
                                  // [C: dump, rebuilt from its depth buffer] the black inner wall: a cone from the bead
                                  // (model r 0.087, |z| 0.028) to the inner face (r 0.127, |z| 0.068) plus a ring out to
                                  // r 0.215. Radially it follows the ring and sidewall map; across, the bead end meets the
                                  // ring (|z| 0.059) and the inner end lies deep inside the tyre (|z| 0.155 at 0.235 m
                                  // width). With the sidewall's stretch it came out in front of the spokes.
                                  nr = radial(r);
                                  const float az = std::fabs(in[2]);
                                  const float t = std::clamp((az - 0.028f) / 0.040f, 0.0f, 1.0f);
                                  // kept inside the tyre's inner face: further in (0.148 on the RX-8 against a 0.113 face) its
                                  // outer ring stuck out of the tyre and showed under the car as thin black spikes from the
                                  // front and rear (the game culls those faces) [I]
                                  const float zz = std::min((0.028f + ring_out) + t * (0.155f * width_scale / 1.69f - 0.028f - ring_out),
                                                            0.5f * ws.width - 0.004f);
                                  z = in[2] < 0 ? -zz : zz;
                              } else if (mesh < ring_mesh.size() && ring_mesh[mesh]) {
                                  // the lip ring (and the 18–20″ tyre's second ring, mesh 2): moved out as a whole. By
                                  // mesh, not by radius: the sidewall's bead vertices (r 0.147) on its inner face took
                                  // this branch and were left unstretched, pulling thin black spikes down to the floor
                                  nr = radial(r);
                                  z = in[2] + (in[2] < 0 ? -ring_out : ring_out);
                              } else {
                                  nr = radial(r);
                                  z = in[2] * width_scale;
                              }
                              const float k = r > 1e-6f ? nr / r : 0.0f;
                              out[0] = c[0] + in[0] * k * zs;
                              out[1] = c[1] + in[1] * k;
                              out[2] = c[2] + z * zs;
                              wheel_turn(out);
                          },
                          false);
                if (loose_wheels)
                    for (std::size_t i = first_tri; i < scene.tris.size(); ++i)
                        scene.tris[i].part = static_cast<u8>((i >= caliper_from && i < caliper_to ? kCaliperPart : kWheelPart) +
                                                             axle * 2 + (side_sign < 0 ? 1 : 0));
            }
        }
    }
    const std::size_t first_lamp = scene.tris.size();
    if (on_ground) {
        // [C: 0x182600] every lamp's lit part, switched on the road; the shared ones take the body's lamp picture too
        struct Lit {
            u32 part;
            u8 lamp;
            bool of_body;
        };
        constexpr Lit parts[] = {{76, kHeadlamp, false}, {81, kHighBeam, false}, {84, kTailLamp, false}, {90, kBrakeLamp, false},
                                 {89, kReverseLamp, false}, {1, kSideLamp, true}, {2, kLeftWinker, true}, {3, kRightWinker, true}, {17, kBodyBrakeLamp, true}};
        for (const Lit& p : parts) {
            if (p.lamp == kBodyBrakeLamp && tuning && tuning->wing_type > 0) continue; // it is on the stock wing [C: 0x179D60]
            ModelUse lit;
            lit.parts = {p.part};
            if (body->textures.size() > 3 && !body->textures[3].empty) lit.empty_image = body_images + 3;
            const std::size_t before = scene.tris.size();
            add_model(scene, p.of_body ? *body : *shared, p.of_body ? body_images : shared_images, lit,
                      [](const float in[3], float out[3], std::size_t) { std::copy(in, in + 3, out); }, false);
            for (std::size_t i = before; i < scene.tris.size(); ++i) scene.tris[i].lamp = p.lamp;
        }
    } else if (tuning && tuning->lamps) {
        // [C: 0x182600] the headlamps' lit part, an added layer; its picture slot is empty in the file and holds the
        // body's lamp picture (slot 3) when drawn [C: GS dumps of the LIGHT list, equal pixel for pixel]
        ModelUse lit;
        lit.parts = {76};
        if (body->textures.size() > 3 && !body->textures[3].empty) lit.empty_image = body_images + 3;
        add_model(scene, *shared, shared_images, lit,
                  [](const float in[3], float out[3], std::size_t) { std::copy(in, in + 3, out); }, false);
    }
    // [C: 0x179890, 0x367700] the viewer reads the mount from the locator the second level of detail stored last
    if (const auto second = lod == 1 ? std::nullopt : load_model(vfs, entries->lod[1], nullptr))
        for (const auto& l : second->model.locators)
            if (l.id == 34 && !scene.wing_mount) scene.wing_mount = std::array<float, 3>{l.pos[0], l.pos[1], l.pos[2]};
    pitch.turn(scene.tris, first_lamp);
    if (scene.wing_mount) pitch.place(scene.wing_mount->data());
    for (ModelLocator& l : shared->model.locators) pitch.place(l.pos); // the lamps' glow
    // [C: GS dump of the RX-8 at the NEW dealer 2026-12-14] the floor shadow: the shared entry's part 0, a plane of 79
    // vertices (y 0.02 in model space) whose V4-8 alpha is 200 inside and 0 at the edge; the game draws it
    // black, see-through at 80/128 inside (0.4 × the byte), z-tested but without writing depth, before the car — on the
    // floor: its projection matches the dump at the tyres' bottom (y −0.14 on the RX-8), not at its own 0.02.
    {
        // Driven, it keeps its own height and full strength: the road's light decides that (race_camera.md §4), and with it
        // comes the shadow the sun throws, part 1.
        const bool driven = loose_wheels;
        ModelUse fs;
        fs.parts = {0};
        fs.keep_black = true;
        fs.valpha_scale = driven ? 0.5f : 0.4f;
        fs.no_mirror = true;
        fs.shadow = true;
        const std::size_t before = scene.tris.size();
        float floor_y = 1e9f;
        for (const auto& t : scene.tris)
            for (const auto& p : t.pos) floor_y = std::min(floor_y, p[1]);
        if (on_ground) floor_y = 0;
        const auto place = [floor_y, driven](const float in[3], float out[3], std::size_t) {
            out[0] = in[0];
            out[1] = driven ? in[1] : floor_y;
            out[2] = in[2];
        };
        add_model(scene, *shared, -1, fs, place, false);
        scene.has_floor_shadow = scene.tris.size() > before;
        if (on_ground)
            for (std::size_t i = before; i < scene.tris.size(); ++i) scene.tris[i].part = kShadowPart;
        if (driven) {
            const std::size_t sun = scene.tris.size();
            fs.parts = {1};
            add_model(scene, *shared, -1, fs, place, false);
            for (std::size_t i = sun; i < scene.tris.size(); ++i) scene.tris[i].part = kSunShadowPart;
        }
    }

    float origin_x = 0, origin_y = 0;
    if (on_ground) {
        // [C: 0x362450, 0x13BDE0] the car's frame lies between its hubs, and the hubs are where the model's locators
        // are [C: the dealers' GS dumps, within 2 mm; their mean is ours]
        const float x = (centres[0][0] + centres[1][0] + centres[2][0] + centres[3][0]) / 4;
        const float hubs = (centres[0][1] + centres[1][1] + centres[2][1] + centres[3][1]) / 4;
        const float y = loose_wheels ? hubs : scene.ground_y.value_or(hubs);
        for (auto& t : scene.tris)
            if (t.part == kBodyPart || (loose_wheels && t.part >= kShadowPart))
                for (auto& pos : t.pos) pos[0] -= x, pos[1] -= y;
        origin_x = x;
        origin_y = y;
        if (scene.ground_y) *scene.ground_y -= y;
    }

    for (int j = 0; j < 3; ++j) {
        scene.bbox_min[j] = 1e9f;
        scene.bbox_max[j] = -1e9f;
    }
    for (const auto& t : scene.tris)
        for (const auto& p : t.pos)
            for (int j = 0; j < 3; ++j) {
                scene.bbox_min[j] = std::min(scene.bbox_min[j], p[j]);
                scene.bbox_max[j] = std::max(scene.bbox_max[j], p[j]);
            }
    if (on_ground) {
        add_road_glows(vfs, scene, shared->model, tuning ? tuning->light_level : 0, tuning ? tuning->light_palette : 0, origin_x, origin_y);
        if (use == CarUse::Driven) add_flames(vfs, scene, shared->model, tuning ? tuning->muffler : 0, origin_x, origin_y);
    } else if (tuning && tuning->lamps) {
        add_glows(vfs, scene, shared->model, tuning->light_level, tuning->light_palette);
    }
    return scene;
}

bool place_glows(CarScene& scene, const float eye[3], const float forward[3], float yaw)
{
    if (scene.glows.empty() || scene.tris.size() < scene.glow_first + 2 * scene.glows.size()) return false;
    // the scene is drawn turned by `yaw`: bring the camera into the model's frame instead
    const float c = std::cos(yaw), s = std::sin(yaw);
    const float at[3] = {eye[0] * c + eye[2] * s, eye[1], eye[2] * c - eye[0] * s};
    const float ahead = (forward[0] * c + forward[2] * s) / std::hypot(forward[0], forward[1], forward[2]);
    const float facing = std::max(0.0f, -ahead); // 1 looking at the car's nose (+x)
    const float half = scene.glow_half * facing * facing * facing;
    for (std::size_t g = 0; g < scene.glows.size(); ++g) {
        const auto& lamp = scene.glows[g];
        float d[3], len = 0;
        for (std::size_t j = 0; j < 3; ++j) d[j] = at[j] - lamp[j], len += d[j] * d[j];
        len = std::sqrt(len);
        for (float& x : d) x /= len;
        const float flat = std::hypot(d[0], d[2]);
        const float right[3] = {d[2] / flat, 0, -d[0] / flat}; // the screen's, for an eye along d
        const float up[3] = {-d[1] * d[0] / flat, flat, -d[1] * d[2] / flat};
        float corner[4][3];
        for (int k = 0; k < 4; ++k)
            for (std::size_t j = 0; j < 3; ++j)
                corner[k][j] = lamp[j] + kGlowForward * d[j] + ((k & 1) ? half : -half) * right[j] + ((k & 2) ? -half : half) * up[j];
        for (std::size_t n = 0; n < 2; ++n)
            for (std::size_t i = 0; i < 3; ++i) std::copy(corner[n + i], corner[n + i] + 3, scene.tris[scene.glow_first + 2 * g + n].pos[i]);
    }
    return true;
}

bool place_road_glows(CarScene& scene, const GlowView& view)
{
    // [C: 0x180E20; four glows of the night GS dump] flat to the picture, half a metre nearer to the eye, and turned by how far
    // the lamp lies below the middle; larger the farther away, smaller when the car looks aside
    if (scene.road_glows.empty() || scene.tris.size() < scene.glow_first + 2 * scene.road_glows.size()) return false;
    const auto along = [](const std::array<float, 3>& a, const std::array<float, 3>& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    for (std::size_t g = 0; g < scene.road_glows.size(); ++g) {
        const CarScene::RoadGlow& glow = scene.road_glows[g];
        std::array<float, 3> d{};
        for (std::size_t j = 0; j < 3; ++j) d[j] = glow.at[j] - view.eye[j];
        const float up = along(d, view.up), ahead = along(d, view.forward), far = std::sqrt(along(d, d));
        const bool behind = glow.lamp == kTailLampGlow || glow.lamp == kBrakeLampGlow;
        const float facing = std::max(0.0f, behind ? view.forward[0] : -view.forward[0]); // the car points along +x
        float half = glow.half * (behind ? facing : facing * facing * facing);
        if (ahead <= 0) half = 0;
        half *= std::max(1.0f, 1 + 10 * ahead / view.far);
        const float n = std::hypot(up, ahead), c = n > 0 ? ahead / n : 1, s = n > 0 ? up / n : 0;
        float corner[4][3];
        for (int k = 0; k < 4; ++k) {
            const float x = k & 1 ? half : -half, y = k & 2 ? -half : half;
            for (std::size_t j = 0; j < 3; ++j)
                corner[k][j] = glow.at[j] - kGlowForward * d[j] / far + (x * c - y * s) * view.right[j] + (x * s + y * c) * view.up[j];
        }
        for (std::size_t n2 = 0; n2 < 2; ++n2)
            for (std::size_t i = 0; i < 3; ++i) std::copy(corner[n2 + i], corner[n2 + i] + 3, scene.tris[scene.glow_first + 2 * g + n2].pos[i]);
    }
    return true;
}

bool place_flames(CarScene& scene, const FlameSquares& squares, const GlowView& view)
{
    if (scene.flame_first == 0 || scene.tris.size() < scene.flame_first + 2 * kFlameLayers * kMufflerTips) return false;
    std::size_t next = scene.flame_first;
    for (const auto& layer : squares)
        for (std::size_t tip = 0; tip < kMufflerTips; ++tip, next += 2) {
            const auto& from = scene.muffler_tips[tip];
            const float half = from ? layer[tip].half : 0, s = half * std::sin(layer[tip].turn), c = half * std::cos(layer[tip].turn);
            float corner[4][3]{};
            for (int k = 0; from && k < 4; ++k) { // the picture's across goes along (−c, s), its down along (s, c)
                const float u = k & 1 ? 1.0f : -1.0f, v = k & 2 ? 1.0f : -1.0f;
                for (std::size_t j = 0; j < 3; ++j)
                    corner[k][j] = (*from)[j] + layer[tip].moved[j] + (v * s - u * c) * view.right[j] + (v * c + u * s) * view.up[j];
            }
            for (std::size_t n = 0; n < 2; ++n)
                for (std::size_t i = 0; i < 3; ++i) std::copy(corner[n + i], corner[n + i] + 3, scene.tris[next + n].pos[i]);
        }
    return true;
}

bool muffler_is_transverse(int car_id)
{
    // [C: 0x31C3E0] the cars whose muffler lies across the car
    static constexpr int kCars[] = {6, 12, 21, 22, 23, 27, 28, 36, 38, 39, 41, 93, 100, 101, 102, 127, 128, 134,
                                    160, 161, 162, 163, 179, 181, 185};
    return std::binary_search(std::begin(kCars), std::end(kCars), car_id);
}

std::optional<CarScene> build_muffler_scene(const Vfs& vfs, int design, bool titanium, bool transverse,
                                            std::string* error)
{
    const auto data = vfs.load(kMufflerEntry, error);
    if (!data) return std::nullopt;
    const auto items = parse_pack(*data);
    if (!items || items->size() < 3 || design < 0 || design >= 9) {
        if (error) *error = "muffler " + std::to_string(design) + ": no such model";
        return std::nullopt;
    }
    const ByteSpan all(*data);
    const auto& it = (*items)[transverse ? 1 : 0];
    auto model = decode_car_model(all.subspan(it.offset, it.size), error);
    auto tim = decode_tim2(all.subspan((*items)[2].offset, (*items)[2].size), error);
    if (!model || !tim || tim->pictures.empty()) return std::nullopt;
    LoadedModel m{std::move(*model), {ModelTexture{false, std::move(tim->pictures[0])}}};
    CarScene scene;
    // [C: GS dump of the picker, 1,196 vertices] ambient 0.2 and two lights of 1.0, from the car viewer's directions
    scene.light_ambient = 0.2f;
    scene.light_colour = 1.0f;
    ModelUse use;
    use.parts = {static_cast<u32>(2 * design + (titanium ? 1 : 0))};
    use.keep_black = true;  // the pipes' insides
    use.env = 1;            // [C: same dump] the reflection at full strength, over the titanium picture too
    use.env_override = 1;
    use.textured_tone = 0.5f; // [C: same dump, 310 vertices] the textured mesh's vertex colours are half the others'
    add_model(scene, m, add_images(scene, m, nullptr, true), use,
              [](const float in[3], float out[3], std::size_t) { std::copy(in, in + 3, out); }, false);
    if (scene.tris.empty()) {
        if (error) *error = "muffler " + std::to_string(design) + ": empty model";
        return std::nullopt;
    }
    for (int j = 0; j < 3; ++j) {
        scene.bbox_min[j] = scene.bbox_max[j] = scene.tris[0].pos[0][j];
        for (const auto& t : scene.tris)
            for (const auto& p : t.pos) {
                scene.bbox_min[j] = std::min(scene.bbox_min[j], p[j]);
                scene.bbox_max[j] = std::max(scene.bbox_max[j], p[j]);
            }
    }
    const Camera3D cam = muffler_camera(transverse, 4.0f / 3.0f);
    const float fwd[3] = {cam.target[0] - cam.eye[0], cam.target[1] - cam.eye[1], cam.target[2] - cam.eye[2]};
    // [C: same dump] this viewer's highlight sprite is drawn at 255 / 128
    build_environment(load_studio(vfs, kMufflerStudioEntry), highlight_picture(fwd, false), 255.0f / 128.0f, scene.environment);
    return scene;
}

} // namespace txrd2r
