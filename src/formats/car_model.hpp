// Car models (docs/formats/car_model.md): which archive entries hold a car's model, and the paint table
// (entry 2,869, docs/formats/car_db.md §3).
#pragma once

#include "base/bytes.hpp"
#include "formats/tim2.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class Vfs;

inline constexpr int kCarIdCount = 264;
inline constexpr int kCarModelLods = 5;
inline constexpr u32 kPaintTableEntry = 2869;
inline constexpr u32 kPaintRecordSize = 44;

// car_model.md §1 (table 0x3C8290): ids 0-189 have two body variants (2·id, 2·id + 1; the second when setup byte
// +0x38 is set), ids 190-263 one (190 + id). -1 for an id out of range.
int car_model_number(int car_id, bool alternate);

// car_model.md §1 (0x178810): the shared entry and the five levels of detail (0 = most detailed) of a model.
struct CarModelEntries {
    u32 shared = 0;
    std::array<u32, kCarModelLods> lod{};
};
std::optional<CarModelEntries> car_model_entries(int model_number);

// One colour of a paint layer: HSV as the game keeps it (value 128 = full brightness [I]).
struct PaintColour {
    u16 hue = 0;
    u8 saturation = 0;
    u8 value = 0;
    bool operator==(const PaintColour&) const = default;
};

// A 44-byte paint record (car_model.md §8): an 8-character code, two layers of two colours plus one byte each.
struct Paint {
    std::string code;                      // +0, trailing spaces removed
    std::array<PaintColour, 2> layer1{};   // +0x08, +0x0C
    u8 layer1_extra = 0;                   // +0x10 [?: gloss]
    std::array<PaintColour, 2> layer2{};   // +0x14, +0x18
    u8 layer2_extra = 0;                   // +0x1C
    i32 kind = 0;                          // +0x20 [?]
    float param = 0;                       // +0x24 [?] (3.0 seen)
    i32 flag = 0;                          // +0x28 [?]
};

// XVI0 geometry (car_model.md §2-4).
struct ModelVertex {
    float pos[3]{};
    float uv[2]{};       // texture coordinates over the picture (raw / 4,096)
    float uv2[2]{};      // second pair of a V4-16 unpack (second texture layer) [?]
    std::int8_t normal[3]{};
    bool strip_start = false; // ADC: this vertex draws no triangle (bit 0 of the raw y)
    u8 rgba[4]{128, 128, 128, 128}; // V4-8 vertex colour (car_model.md §4b), when the mesh has one
};
struct ModelMesh {
    u32 flags = 0;          // word 0
    u32 layer = 0;          // word 1
    float reflection = 0;   // word 3: how strongly it reflects its second picture (prize_model.md §3)
    u8 texture = 0;         // +0x46: picture index in the texture item
    u8 texture2 = 0;        // +0x76: second layer's picture
    static constexpr u8 kPrimBlends = 0x40;
    u8 prim = 0;            // +0x48: the first layer's GS PRIM value; without kPrimBlends the mesh is solid
    u64 clamp = 0;          // +0x58: the first layer's GS CLAMP value (+0x50 ALPHA, +0x60 TEST; car_model.md §6a)
    u64 alpha = 0;          // +0x50: the first layer's GS ALPHA value
    u64 test = 0;           // +0x60: the first layer's GS TEST value (bit 0 ATE, bits 4-11 AREF) as the game loads it
    bool texture2_named = false; // +0x75 bit 0: the second layer samples picture texture2; else the shared buffer
    u64 clamp2 = 0;         // +0x88: the second layer's CLAMP (+0x80 ALPHA, +0x90 TEST)
    float colour[2][4]{};   // +0x10, +0x20: two RGBA rows (1 = full) [I: ambient, diffuse]
    bool has_colours = false; // [C 2026-12-14] a V4-8 RGBA per vertex at VU address 5 (the flags 0x100013 shadows)
    u8 uv_pairs = 0;
    bool has_normals = false; // a V3-8 normal unpack (addr 4) is present; meshes with flag bit 0 have none        // texture coordinate pairs per vertex in the geometry: 0 (untextured), 1 or 2
    std::vector<std::vector<ModelVertex>> batches; // each a run of triangle strips
};
// A part: the meshes after a part node (id 0 = the meshes before the first node: the body).
struct ModelPart {
    u32 id = 0;
    bool has_pivot = false;  // a 0x50-byte record (word 0 = 0) placed before the node
    float pivot[3]{};        // its position (+0x20)
    float bbox_min[3]{}, bbox_max[3]{}; // node +0x60 / +0x70
    float move[3]{}, scale[3]{1, 1, 1}; // node +0x20, +0x40
    std::vector<ModelMesh> meshes;
};
// A locator: a 0x50-byte record with its own id and a position (car_model.md §4a). In a car's shared entry ids 2–5
// are the four wheel centres.
struct ModelLocator {
    u32 id = 0;
    float pos[3]{};
};
struct CarModel {
    std::vector<ModelPart> parts;
    std::vector<ModelLocator> locators; // every 0x50-byte record, in file order
    // car_model.md §9a: the wheel centres in a shared entry: front (z < 0, z > 0), rear (z < 0, z > 0), from
    // locators 2 and 5 mirrored. False when the model has no such locators.
    bool wheel_centres(float out[4][3]) const;
    std::size_t bytes_walked = 0; // where the record walk stopped (the item ends within 0x50 bytes after it)
    std::size_t mesh_count() const;
    std::size_t vertex_count() const;
};
// Wheels (car_model.md §9b, §9c).
inline constexpr u32 kFirstTyreEntry = 2578; // four tyres, one per size class
// Brake parts library (car_model.md §9e): item 0 = model, item 1 = the same mirrored, item 2 = pictures.
inline constexpr u32 kBrakeEntry = 2576;
// [C: 0x362950, 0x181C90] which of the library's parts and palettes a wheel gets, from the car record's three brake
// bytes (CarSpec::brake_*), the car's own rim size, and the garage record's brake part (level +0x25, maker +0x26).
struct BrakeParts {
    int disc = -1;    // 32 + 4 * size (+ 1 drilled, + 2 the drum's plate)
    int caliper = -1; // -1 = none (a drum)
    int palette = 0;  // of the library's first picture: gold, red, blue, green, black
};
BrakeParts brake_parts(int axle, u8 disc, u8 caliper, u8 place, float rim_inch, int level, int maker);
inline constexpr u32 kFirstRimEntry = 2582;  // 274 rims
inline constexpr int kRimCount = 274;
// [C: 0x363100] a wheel record's rim is 219 + its design (record +0x28); rims 219–273 are the shop's 55 designs
// (strings 2,348–2,402)
inline constexpr int kAftermarketRimFirst = 219;
// 0x362950: a rim size in inches → size class 0–3 (≤14, 15–17, 18–20, ≥21) and size index 0–12.
struct WheelSize {
    u8 size_class = 0;
    u8 index = 0;
};
WheelSize wheel_size(float rim_inch);
// [I] car_model.md §9c: the stock rim of car `id` is rim `id` for ids below 219; −1 when unknown (rival cars).
int stock_rim_index(int car_id);

// car_model.md §5: the texture item (the pack's second item): TIM2 pictures without the file header. A slot with
// no pixel data (header only) is one the game fills at run time; `empty` is set and `picture` holds only its size.
struct ModelTexture {
    bool empty = false;
    Tim2Picture picture;
};
std::optional<std::vector<ModelTexture>> decode_model_textures(ByteSpan item, std::string* error);

// Decodes the XVI0 item (the pack's first item).
std::optional<CarModel> decode_car_model(ByteSpan xvi0, std::string* error);

// One 44-byte paint record (car_model.md §8), from the paint table or a car record's own colour (+0x1BC8).
Paint decode_paint_record(const u8* record);

class PaintTable {
public:
    static std::optional<PaintTable> decode(ByteSpan data, std::string* error);
    static std::optional<PaintTable> load(const Vfs& vfs, std::string* error);
    std::size_t size() const { return paints_.size(); }
    // 1-based, as the game indexes it (0x1865E0); nullptr for 0 or out of range.
    const Paint* paint(int index) const
    {
        return index >= 1 && static_cast<std::size_t>(index) <= paints_.size()
                   ? &paints_[static_cast<std::size_t>(index - 1)]
                   : nullptr;
    }

private:
    std::vector<Paint> paints_;
};

} // namespace txrd2r
