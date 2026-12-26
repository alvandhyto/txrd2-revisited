// A car assembled for drawing: body parts, paint and the four wheels as plain triangles in model space
// (docs/dev/RENDER3D.md). Built once per car; the renderers only read it.
#pragma once

#include "base/bytes.hpp"
#include "formats/car_model.hpp"
#include "formats/car_stickers.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class Vfs;
class CarDatabase;

struct SceneImage {
    u32 width = 0, height = 0;
    std::vector<u8> rgba;   // RGBA8, alpha 0..255
    bool alpha_test = true; // texels with alpha 0 are not drawn; off for the painted body atlas (alpha = paint mask)
};

// The pieces of a car on the road, each drawn in a place of its own (CarUse::Driven). Wheels count front
// +z, front −z, rear +z, rear −z, as the physics' do. A caliper follows its wheel but doesn't roll.
enum CarPart : u8 { kBodyPart = 0, kWheelPart = 1, kCaliperPart = 5, kShadowPart = 9, kSunShadowPart = 10, kCarParts = 11 };

// What switches a piece of a car's lamps on the road (car_model.md §10 "Lamps"): the lit parts, then the glows before them.
enum CarLamp : u8 {
    kNoLamp, kHeadlamp, kHighBeam, kSideLamp, kTailLamp, kBrakeLamp, kBodyBrakeLamp, kReverseLamp, kLeftWinker, kRightWinker,
    kHeadlampGlow, kHighBeamGlow, kTailLampGlow, kBrakeLampGlow,
    kFlame, kFlash, // at the muffler when it backfires
    kCarLamps
};
using LampLevels = std::array<float, kCarLamps>; // 0 off to 1 full, the flash a little over it

// A backfire's two pictures at each tip of the muffler (docs/specs/race_effects.md): the flame, the flash before it.
constexpr std::size_t kFlameLayers = 2, kMufflerTips = 4;
struct FlameSquare {
    std::array<float, 3> moved{}; // from the tip, in the car's axes
    float half = 0, turn = 0;     // half its side, m; radians
};
using FlameSquares = std::array<std::array<FlameSquare, kMufflerTips>, kFlameLayers>;

struct SceneTri {
    float pos[3][3]{};
    float uv[3][2]{};
    float normal[3][3]{};  // unit vertex normals (smooth shading)
    int image = -1;        // index into CarScene::images; −1 = untextured
    u8 part = 0;           // a CarPart: what moves by itself on the road
    u8 lamp = kNoLamp;     // a CarLamp: drawn as bright as that is, on the road only
    bool alpha_test = true; // false: the mesh's GS TEST has no alpha test (texels drawn whatever their alpha)
    float rect[4]{0, 0, 1, 1}; // the image area the uv's 0..1 cover (u0, v0, width, height); wraps inside it
    // The mesh's two colour rows (car_model.md §4) [I]: ambient and diffuse, 1 = full. Lit colour =
    // (texel or white) × (ambient + diffuse × light).
    float ambient[3]{0.2f, 0.2f, 0.2f};
    float diffuse[3]{1, 1, 1};
    float gloss = 0;
    bool glass = false;
    bool unlit = false;
    bool additive = false;
    bool over = false; // a picture blended over what is behind by its own alpha, its colours already times that
    // [C: GS dump of the NEW dealer, dev/RENDER3D.md §7] strength of the environment pass: −1 = the texel's alpha
    // (the body textures), else a fixed share (trim 50/128, clear glass 85/128, rims 64/128); 0 = none
    float env = 0;
    // [C: same dump] clear glass first darkens what's behind by this share (layer 0x40: 85/128, 0x80: 110/128)
    float tint = 0;
    // [C: GS dump of the RX-8 2026-12-14] per-vertex share for the black see-through layers that carry a vertex alpha
    // (the mirror shadows, the floor shadow); −1 = use `tint`
    float valpha[3]{-1, -1, -1};
    // [C: GS dumps of the IMPREZA's and the EVO IV's mufflers, 2026-12-21] each vertex's own colour (128 = 1) in place of
    // the colour rows, for untextured lit meshes that store one; negative = use the rows
    float vcolour[3][3]{{-1, -1, -1}, {-1, -1, -1}, {-1, -1, -1}};
    bool no_mirror = false; // not drawn in the floor image (the floor shadow)
    // [C: GS dumps — about half of each body mesh's triangles reach the GS] the game culls faces turned away from the
    // camera; we do the same by each triangle's winding (`face`; the strips' winding agrees with the vertex normals on
    // every body mesh checked). Culling by the vertex normals instead cut holes along the silhouettes.
    bool cull = false;
    // [C: 0x19AA80; GS dump of the SKYLINE GT-R 2026-12-20] a mesh's second layer: the triangle before it again, with
    // the sticker sheet, drawn over it at the same depth
    bool overlay = false;
    // MAZIORA (car_model.md §8): the vertices' colour, times `diffuse`, comes from their normals as the camera sees them
    bool maziora = false;
    float face[3]{}; // (p1 − p0) × (p2 − p0): the face's normal by its winding (not normalised)
    bool clear = false;    // [I] flag 0x100000 glass with normals and black colours: adds only its reflection // [I] flag 0x100000 meshes (the lamps: glows on a black picture) add their light    // [I] meshes without normals (lights, badges): the texel × the diffuse row, no lighting    // [I] drawn after the solid surfaces, see-through, reflection only       // [placeholder] strength of the stand-in environment reflection (body paint, glass)
};

// The MAZIORA paint of a vertex, 1 = full, for its unit normal in the camera's axes (x right, y down, z into the screen).
inline void maziora_paint(float nx, float ny, float nz, float out[3])
{
    constexpr float kMost = 40.0f / 128; // of the game's scale
    const float facing = nz < 0 ? nz * nz * nz * nz * -nz : 0;
    const float x4 = nx * nx * nx * nx, y4 = ny * ny * ny * ny;
    out[0] = kMost * (1 - facing);
    out[1] = kMost * (facing + x4 + y4);
    out[2] = kMost * (1 - x4 - y4);
}

struct CarScene {
    std::vector<SceneImage> images;
    // The environment picture the game builds each frame for the dealer car (dev/RENDER3D.md §7): RGB, 256×256,
    // addressed by the camera-space normal. Empty if its source wasn't found.
    SceneImage environment;
    // The studio picture `environment` starts from, as its sprite adds it (light_environment()).
    std::vector<u8> studio;
    // The veil over the floor image (car_scene.cpp build_floor_veil): white, its alpha growing downward. Empty = none.
    SceneImage floor_veil;
    bool has_floor_shadow = false; // the game's own floor shadow mesh is in `tris` (no stand-in shadow then)
    // The viewer's lights: the ambient and the strength of its two directional lights (soft_raster.cpp has where they
    // come from) [C: car_model.md §8 for the cars, §11 for the mufflers]
    float light_ambient = 0.53f, light_colour = 0.5f;
    std::vector<SceneTri> tris;
    float bbox_min[3]{}, bbox_max[3]{};
    // The headlamps' glow (car_model.md §10 "Lamp glow"), with CarTuning::lamps: its picture, half its side, and the lamps.
    // place_glows() keeps its squares, the last of `tris` from `glow_first`, facing the eye.
    int glow_image = -1;
    float glow_half = 0;
    std::vector<std::array<float, 3>> glows;
    std::size_t glow_first = 0;
    // The same for a car on the road, whose lamps go on and off: place_road_glows() moves these.
    struct RoadGlow {
        std::array<float, 3> at{}; // in the body's axes
        float half = 0;
        u8 lamp = kNoLamp;
    };
    std::vector<RoadGlow> road_glows;
    // The muffler's tips in the body's axes, by their number, and a driven car's flames there: place_flames() moves these.
    std::array<std::optional<std::array<float, 3>>, kMufflerTips> muffler_tips{};
    std::size_t flame_first = 0; // two of `tris` for each tip and layer, the last ones; 0 = none
    // Where a GT WING mounts (body locator 34 of the second level of detail), if the car has one
    std::optional<std::array<float, 3>> wing_mount;
    // Where the front and the rear wheels stand along the car (the wheels' centres), once it has wheels
    std::optional<std::array<float, 2>> wheel_x;
    // The floor in model space: the wheels' centres less the tyre radius (0x362450 stands the car on y 0 that way).
    std::optional<float> ground_y;
    float floor_y() const { return ground_y.value_or(bbox_min[1]); }
};

// `lod` 0..4 (0 = most detailed, car_model.md §1). Axes as in the model: x forward, y up, z across.
// `colour`: an index into the car's dealer colours (car_db.md §2b); −1 = the record's own colour (+0x1BC8).
// The tuning parts a car's garage record carries that change the model (docs/formats/car_model.md §10).
struct CarTuning {
    int wheel[2]{};   // record +0x2B / +0x2F: a wheel record (entry 2,869, 1-based); 0 = the car's stock wheel
    int inch_up[2]{}; // record +0x2C / +0x30: "+n INCH" (0x363330)
    bool rally_kit = false; // +0x31 (0x362BE0 → 0x179D60: body part 51)
    int mudflap = 0;        // +0x34: 1 YELLOW, 2 BLUE, 3 RED (body part 10)
    int canard = 0;         // +0x35 ? +0x36 + 1 : 0 (body part 3 + canard)
    bool eye_line = false;  // +0x37 (body part 52)
    bool full_aero = false; // +0x38: the second body (0x186A70)
    int wing_type = 0, wing_stand = 0, wing_height = 0, wing_end = 0; // GT WING +0x39 (0 none, 1-4), +0x3A, +0x3B, +0x3C
    bool carbon_bonnet = false; // +0x32 == 1 (0x362BE0 desc +0x14): the bonnet in carbon weave (archive entry 16)
    int camber[2]{};            // +0x5A / +0x5B CAMBER front / rear, signed, quarter degrees (0x362450)
    int toe[2]{};               // +0x58 / +0x59 TOE front / rear, signed, mm (0x362450)
    // The port's own WHEEL OFFSET, front and rear, signed, in kOffsetStep: how far the wheels stand further out. Kept in +0xC6 / +0xC7,
    // which the game leaves 0 and never reads (frontend.md §19.7).
    static constexpr u32 kOffsetByte = 0xC6;
    static constexpr int kOffsetStep = 2, kMostOffset = 25; // mm; steps either way
    int offset[2]{};
    int muffler = 0;            // +0x1B … +0x1D (0x362BE0 desc +7): 0 = stock, else 1 + 2 · TYPE (0–8) + (level ≥ 4)
    int brake_level = 0;        // +0x25: 0 = the car's own brakes (0x362950)
    int brake_maker = 0;        // +0x26: picks the shop caliper's colour
    int ride[2]{};              // +0x62 / +0x63 RIDE HEIGHT front / rear, signed, 6 mm steps (0x362450)
    bool carbon_trunk = false;  // +0x33 == 1 (0x362BE0 desc +0x18): the trunk lid in carbon (car_model.md §6a, §10)
    int plate_type = 0;         // +0xBC (0x362BE0 desc +0xC): 0 = the car's own plate, else a NUMBER PLATE design
    u8 plate_chars[6]{};        // +0xBD … +0xC2 (desc +0x74): font sheet cells
    // +0x6C … +0x7B (desc +0x7A): the maker logos on the doors, rear windows and windscreen; −1 = none
    std::array<std::int8_t, kCarLogos> logos = no_logos();
    std::array<CarSticker, kStickersPerSheet> bonnet_stickers{}; // +0x7C (desc +0x1C bits 0-4, +0x24 …)
    std::array<CarSticker, kStickersPerSheet> body_stickers{};   // +0x9C (desc +0x1C bits 5-9)
    static constexpr std::array<std::int8_t, kCarLogos> no_logos()
    {
        std::array<std::int8_t, kCarLogos> a{};
        a.fill(-1);
        return a;
    }
    // LIGHT: +0x3D the level (0x362BE0 desc +4: the glow's shape) and +0x3E the colour (desc +5: +0x3D ? +0x3E + 1 : 0, the
    // glow's palette). They show only while `lamps` has the headlamps on, as the LIGHT list does (0x367940 kind 9).
    int light_level = 0, light_palette = 0;
    bool lamps = false;
    bool plate_lit = false;     // 0x362FE0's third argument; 0 in the garage, 1 in a race by night [C: GS dumps, car_model.md §10]
    // BODY COLOR CHANGE (car_model.md §8 "The record's colour"): +0 = −2 mixes colours 1 and 3 over the dealer colour kept in +2,
    // −1 is the MAZIORA paint
    enum class PaintKind : u8 { Dealer, Mixed, Maziora };
    PaintKind paint = PaintKind::Dealer;
    int paint_base = 0;         // +2
    PaintColour paint_colour{}; // +4, +6, +7
    // LUSTER (+0x9A bonnet, +0xBA body: a bit per layer; one filled layer's bit counts for its whole sheet, 0x362BE0): the
    // reflection over a sticker is as strong as the sticker's own alpha, not the paint's under it
    bool luster[2]{};
    bool operator==(const CarTuning&) const = default;
};
CarTuning car_tuning(const std::vector<u8>& record);

// The studios (archive entries 2,856-2,866, car_model.md §9f): the picture the car reflects. [C: the GS dumps' own copy, no
// byte different] the NEW dealer has 2,859, the garage, PLAYER'S CAR and TUNE UP 2,857.
constexpr u32 kDealerStudioEntry = 2859, kGarageStudioEntry = 2857, kDressUpStudioEntry = 2861;

// What the car is for. Shown: by a car viewer, in the model's own axes. Driven: every wheel stands upright about the origin, and
// the shadow lies at height 0. Parked: among scenery, the same but with its wheels on, and the ground at height 0.
enum class CarUse : u8 { Shown, Driven, Parked };
std::optional<CarScene> build_car_scene(const Vfs& vfs, const CarDatabase& db, int car_id, int lod,
                                        std::string* error, int colour = -1, const CarTuning* tuning = nullptr,
                                        u32 studio = kDealerStudioEntry, CarUse use = CarUse::Shown);

// Turns the headlamps' glow to a camera at `eye` looking along `forward` (any length), with the car turned by `yaw`; false
// when the car has none. build_car_scene() leaves the squares without area.
bool place_glows(CarScene& scene, const float eye[3], const float forward[3], float yaw);

// The same for `road_glows`. The camera is given in the body's axes; `far` is where the game's picture ends, metres.
struct GlowView {
    std::array<float, 3> eye{}, right{}, up{}, forward{};
    float far = 150;
};
bool place_road_glows(CarScene& scene, const GlowView& view);
// Turns the squares of a backfire to the camera; false when the car has none.
bool place_flames(CarScene& scene, const FlameSquares& squares, const GlowView& view);

// The floor's veil (dev/RENDER3D.md "Floor image"): the picture of screen entry 19,594, drawn over the backdrop and the
// floor image, under the shadow and the car, across the whole 640×448 screen between these rows. [C: three GS dumps]
constexpr u32 kEffectsEntry = 19727; // the pictures of the effects (docs/specs/race_effects.md)
constexpr u32 kFloorVeilEntry = 19594;
constexpr float kFloorVeilTop = 224.0f / 448.0f, kFloorVeilBottom = 416.0f / 448.0f; // shares of the screen's height

// The S-MUFFLER picker's picture (car_model.md §11): the muffler models beside the parts list. `design` 0–8 (TYPE 1–9),
// `titanium`: the coloured tips of levels 4 and 5, `transverse`: the second set, for the cars whose muffler lies across.
constexpr u32 kMufflerEntry = 2871, kMufflerStudioEntry = 2862;
bool muffler_is_transverse(int car_id);
std::optional<CarScene> build_muffler_scene(const Vfs& vfs, int design, bool titanium, bool transverse,
                                            std::string* error);

// Rebuilds a car scene's environment for a camera looking along `forward` (any length): the lights' highlights in it
// belong to the view. build_car_scene() does it for the showroom's camera.
void light_environment(CarScene& scene, const float forward[3]);

// HSV as paint records hold it → RGB [I]: hue in degrees, saturation and value over 255 (brightness checked
// against the real game's dealer screenshots under the viewer's own lights).
void paint_to_rgb(u16 hue, u8 saturation, u8 value, float out[3]);

} // namespace txrd2r
