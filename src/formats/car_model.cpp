#include "formats/car_model.hpp"

#include <algorithm>

#include "vfs/vfs.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace txrd2r {

int car_model_number(int car_id, bool alternate)
{
    if (car_id < 0 || car_id >= kCarIdCount) return -1;
    if (car_id < 190) return 2 * car_id + (alternate ? 1 : 0);
    return 190 + car_id;
}

std::optional<CarModelEntries> car_model_entries(int model)
{
    // Rows of 0x398BE0: the shared entry, then the five levels of detail, as offsets from the car's first entry.
    static constexpr u32 kRows[3][6] = {{10, 1, 3, 5, 7, 9}, {10, 0, 2, 4, 6, 8}, {5, 0, 1, 2, 3, 4}};
    if (model < 0 || model > 190 + kCarIdCount - 1) return std::nullopt;
    u32 base = 0;
    int row = 0;
    if (model < 380) {
        base = 42 + 11 * static_cast<u32>(model >> 1);
        row = model & 1;
    } else {
        base = 2132 + 6 * static_cast<u32>(model - 380);
        row = 2;
    }
    CarModelEntries e;
    e.shared = base + kRows[row][0];
    for (int k = 0; k < kCarModelLods; ++k) e.lod[static_cast<std::size_t>(k)] = base + kRows[row][k + 1];
    return e;
}

namespace {
PaintColour colour_at(const u8* p) { return {static_cast<u16>(p[0] | p[1] << 8), p[2], p[3]}; }
i32 i32_at(const u8* p) { return static_cast<i32>(p[0] | p[1] << 8 | p[2] << 16 | static_cast<u32>(p[3]) << 24); }
} // namespace

namespace {
u32 le32(ByteSpan d, std::size_t o) { return read_le32(d.data() + o); }
float lef(ByteSpan d, std::size_t o)
{
    const u32 v = le32(d, o);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
// Words a VIF code carries after itself (only the codes car models use, plus the common fixed-size ones).
std::size_t vif_payload_words(u32 code)
{
    const u32 cmd = (code >> 24) & 0x7F, num = (code >> 16) & 0xFF, imm = code & 0xFFFF;
    if (cmd >= 0x60) {
        const u32 vn = (cmd >> 2) & 3, vl = cmd & 3, n = num ? num : 256;
        return ((32u >> vl) * (vn + 1) * n + 31) / 32;
    }
    if (cmd == 0x30 || cmd == 0x31) return 4;
    if (cmd == 0x20) return 1;
    if (cmd == 0x50 || cmd == 0x51) return (imm ? imm : 65536) * 4;
    if (cmd == 0x4A) return (num ? num : 256) * 2;
    return 0;
}
void decode_batches(const std::vector<u32>& w, ModelMesh& mesh)
{
    if (std::getenv("TXRD2R_VIF_DEBUG")) std::fprintf(stderr, "-- mesh flags %X layer %X\n", mesh.flags, mesh.layer);
    std::vector<ModelVertex> cur;
    for (std::size_t i = 0; i < w.size();) {
        const u32 code = w[i++];
        const std::size_t n = vif_payload_words(code);
        if (i + n > w.size()) break;
        const u32 cmd = (code >> 24) & 0x7F, num = (code >> 16) & 0xFF, addr = code & 0x3FF;
        const u32* d = w.data() + i;
        if (cmd >= 0x60) {
            const u32 vn = (cmd >> 2) & 3, vl = cmd & 3;
            if (std::getenv("TXRD2R_VIF_DEBUG")) std::fprintf(stderr, " unpack vn%u vl%u addr%u num%u\n", vn, vl, addr, num);
            if (vn == 2 && vl == 0 && addr == 2) { // V3-32 positions
                cur.assign(num, {});
                for (u32 k = 0; k < num; ++k) {
                    for (int j = 0; j < 3; ++j) std::memcpy(&cur[k].pos[j], &d[3 * k + j], 4);
                    cur[k].strip_start = (d[3 * k + 1] & 1) != 0;
                }
            } else if (vl == 1 && addr == 3 && cur.size() == num) { // V2-16 / V4-16 texture coordinates
                const u8* b = reinterpret_cast<const u8*>(d);
                mesh.uv_pairs = static_cast<u8>(vn == 3 ? 2 : 1);
                for (u32 k = 0; k < num; ++k) {
                    const std::size_t o = 2 * (vn + 1) * k;
                    cur[k].uv[0] = static_cast<i16>(b[o] | b[o + 1] << 8) / 4096.0f;
                    cur[k].uv[1] = static_cast<i16>(b[o + 2] | b[o + 3] << 8) / 4096.0f;
                    if (vn == 3) {
                        cur[k].uv2[0] = static_cast<i16>(b[o + 4] | b[o + 5] << 8) / 4096.0f;
                        cur[k].uv2[1] = static_cast<i16>(b[o + 6] | b[o + 7] << 8) / 4096.0f;
                    }
                }
            } else if (vn == 0 && vl == 2 && addr == 5 && cur.size() == num && (mesh.flags & 1)) {
                // S-8 per-vertex byte: with mesh flag bit 0 it carries the strip flag (bit 0 set = 255 = no
                // triangle); the position's y bit is not used then. Other meshes have 255 here throughout.
                const u8* b = reinterpret_cast<const u8*>(d);
                for (u32 k = 0; k < num; ++k) cur[k].strip_start = (b[k] & 1) != 0;
            } else if (vn == 3 && vl == 2 && addr == 5 && cur.size() == num) { // V4-8 vertex colours (RGBA)
                mesh.has_colours = true;
                const u8* b = reinterpret_cast<const u8*>(d);
                for (u32 k = 0; k < num; ++k) std::memcpy(cur[k].rgba, b + 4 * k, 4);
                // [C: the RX-8 / GTO / MIRAGE shadows] with mesh flag bit 0 the strip flag is the colour's bit 0 (as in
                // the S-8 byte of other such meshes), not the position's y bit: read from y, the shadows' strips joined
                // up wrongly (jagged triangles on the floor) or drew nothing
                if (mesh.flags & 1)
                    for (u32 k = 0; k < num; ++k) cur[k].strip_start = (b[4 * k] & 1) != 0;
            } else if (vn == 2 && vl == 2 && addr == 4 && cur.size() == num) { // V3-8 normals
                mesh.has_normals = true;
                const u8* b = reinterpret_cast<const u8*>(d);
                for (u32 k = 0; k < num; ++k)
                    for (int j = 0; j < 3; ++j) cur[k].normal[j] = static_cast<std::int8_t>(b[3 * k + j]);
            }
        } else if (cmd == 0x17 && !cur.empty()) { // MSCNT: the batch is complete
            mesh.batches.push_back(std::move(cur));
            cur.clear();
        }
        i += n;
    }
}
} // namespace

std::size_t CarModel::mesh_count() const
{
    std::size_t n = 0;
    for (const auto& p : parts) n += p.meshes.size();
    return n;
}
std::size_t CarModel::vertex_count() const
{
    std::size_t n = 0;
    for (const auto& p : parts)
        for (const auto& m : p.meshes)
            for (const auto& b : m.batches) n += b.size();
    return n;
}

std::optional<CarModel> decode_car_model(ByteSpan x, std::string* error)
{
    auto fail = [&](const char* m) -> std::optional<CarModel> {
        if (error) *error = std::string("car model: ") + m;
        return std::nullopt;
    };
    if (x.size() < 0x40 || std::memcmp(x.data(), "0IVX", 4) != 0) return fail("not an XVI0 item");
    // A car's first part node is the whole car's; a prize's root is a record of another kind, then its parts (prize_model.md §2).
    std::size_t o = static_cast<std::size_t>(le32(x, 0x2C)) + 0x60;
    if (o + 0x50 > x.size()) return fail("no root record");
    o += le32(x, o + 12) == 0 ? 0x50 : 0x80;
    CarModel model;
    model.parts.emplace_back(); // id 0: the body
    bool pending_pivot = false;
    float pivot[3]{};
    while (o + 0x50 <= x.size()) {
        const u32 w0 = le32(x, o), w1 = le32(x, o + 4), w3 = le32(x, o + 12);
        if (w3 == 3 || w3 == 0x10003) { // part node, 0x80 bytes
            if (o + 0x80 > x.size()) return fail("part node runs past the end");
            ModelPart p;
            p.id = w1;
            p.has_pivot = pending_pivot;
            std::memcpy(p.pivot, pivot, sizeof pivot);
            for (int j = 0; j < 3; ++j) {
                p.bbox_min[j] = lef(x, o + 0x60 + 4 * j);
                p.bbox_max[j] = lef(x, o + 0x70 + 4 * j);
                p.move[j] = lef(x, o + 0x20 + 4 * j);
                p.scale[j] = lef(x, o + 0x40 + 4 * j);
            }
            model.parts.push_back(std::move(p));
            pending_pivot = false;
            o += 0x80;
            continue;
        }
        if (w0 == 0 && w1 != 0 && w3 == 0) { // pivot, 0x50 bytes (word 1 = the part id it serves)
            pending_pivot = true;
            for (int j = 0; j < 3; ++j) pivot[j] = lef(x, o + 0x20 + 4 * j);
            ModelLocator loc;
            loc.id = w1;
            std::memcpy(loc.pos, pivot, sizeof pivot);
            model.locators.push_back(loc);
            o += 0x50;
            continue;
        }
        // Mesh: a 0xD0-byte header, then a DMA chain of cnt tags ending with ret.
        ModelMesh mesh;
        mesh.flags = w0;
        mesh.layer = w1;
        mesh.reflection = lef(x, o + 12);
        mesh.texture = x[o + 0x46];
        mesh.prim = x[o + 0x48];
        mesh.texture2 = x[o + 0x76];
        mesh.clamp = static_cast<u64>(le32(x, o + 0x58)) | static_cast<u64>(le32(x, o + 0x5C)) << 32;
        mesh.alpha = static_cast<u64>(le32(x, o + 0x50)) | static_cast<u64>(le32(x, o + 0x54)) << 32;
        mesh.test = static_cast<u64>(le32(x, o + 0x60)) | static_cast<u64>(le32(x, o + 0x64)) << 32;
        // The game changes the threshold of a mesh with this flag as it loads it (0x1A38D0).
        constexpr u32 kHalfThreshold = 0x200000;
        constexpr u64 kThresholdBits = 0xFF0, kHalf = 0x400;
        if (le32(x, o + 0x40) & kHalfThreshold) mesh.test = (mesh.test & ~kThresholdBits) | kHalf;
        mesh.texture2_named = (x[o + 0x75] & 1) != 0;
        mesh.clamp2 = static_cast<u64>(le32(x, o + 0x88)) | static_cast<u64>(le32(x, o + 0x8C)) << 32;
        for (int r = 0; r < 2; ++r)
            for (int c = 0; c < 4; ++c) mesh.colour[r][c] = lef(x, o + 0x10 + 0x10 * static_cast<std::size_t>(r) + 4 * static_cast<std::size_t>(c));
        // Flag 0x10000: an extra block at +0xA0 (16-byte head: byte size, type; then the data) before the counts.
        std::size_t p = o + 0xD0;
        if (w0 & 0x10000) p += 0x10 + le32(x, o + 0xA0);
        std::vector<u32> words;
        bool ended = false;
        while (p + 16 <= x.size()) {
            const u32 tag = le32(x, p), qwc = tag & 0xFFFF, id = (tag >> 28) & 7;
            if (p + 16 + qwc * 16 > x.size()) return fail("DMA chain runs past the end");
            words.push_back(le32(x, p + 8));
            words.push_back(le32(x, p + 12));
            for (std::size_t k = 0; k < qwc * 4; ++k) words.push_back(le32(x, p + 16 + 4 * k));
            p += 16 + qwc * 16;
            if (id == 6) { ended = true; break; }
            if (id != 1) return fail("unexpected DMA tag");
        }
        if (!ended) return fail("DMA chain without ret");
        decode_batches(words, mesh);
        model.parts.back().meshes.push_back(std::move(mesh));
        o = p;
    }
    model.bytes_walked = o;
    return model;
}

Paint decode_paint_record(const u8* r)
{
    Paint p;
    for (int k = 0; k < 8 && r[k]; ++k) p.code += static_cast<char>(r[k]);
    while (!p.code.empty() && p.code.back() == ' ') p.code.pop_back();
    p.layer1 = {colour_at(r + 0x08), colour_at(r + 0x0C)};
    p.layer1_extra = r[0x10];
    p.layer2 = {colour_at(r + 0x14), colour_at(r + 0x18)};
    p.layer2_extra = r[0x1C];
    p.kind = i32_at(r + 0x20);
    std::memcpy(&p.param, r + 0x24, 4);
    p.flag = i32_at(r + 0x28);
    return p;
}

std::optional<PaintTable> PaintTable::decode(ByteSpan data, std::string* error)
{
    if (data.size() == 0 || data.size() % kPaintRecordSize != 0) {
        if (error) *error = "paint table: size is not a multiple of 44";
        return std::nullopt;
    }
    PaintTable t;
    for (std::size_t i = 0; i < data.size() / kPaintRecordSize; ++i) {
        const u8* r = data.data() + i * kPaintRecordSize;
        Paint p = decode_paint_record(r);
        t.paints_.push_back(std::move(p));
    }
    return t;
}

std::optional<PaintTable> PaintTable::load(const Vfs& vfs, std::string* error)
{
    const auto data = vfs.load(kPaintTableEntry, error);
    if (!data) return std::nullopt;
    return decode(*data, error);
}

bool CarModel::wheel_centres(float out[4][3]) const
{
    // car_model.md §9a: locator 2 is a front wheel and locator 5 a rear one. Locators 3 and 4 should be their
    // mirror images, but two cars' data has copies there (ids 57, 245), so both axles are mirrored from 2 and 5.
    const ModelLocator *front = nullptr, *rear = nullptr;
    for (const ModelLocator& l : locators) { // the first of each id: ids repeat later in the file
        if (l.id == 2 && !front) front = &l;
        if (l.id == 5 && !rear) rear = &l;
    }
    if (!front || !rear) return false;
    for (int k = 0; k < 2; ++k) {
        const ModelLocator* src = k == 0 ? front : rear;
        const float z = src->pos[2] < 0 ? -src->pos[2] : src->pos[2];
        for (int side = 0; side < 2; ++side) {
            float* o = out[2 * k + side];
            o[0] = src->pos[0];
            o[1] = src->pos[1];
            o[2] = side == 0 ? -z : z;
        }
    }
    return true;
}

BrakeParts brake_parts(int axle, u8 disc, u8 caliper, u8 place, float rim_inch, int level, int maker)
{
    // 12 in = size 1 ... 23 in and up = size 12; below 12 in, size 0. Each caliper size serves three disc sizes
    // (size 0: four).
    const int size = std::clamp(static_cast<int>(rim_inch) - 11, 0, 12);
    const int caliper_size = size <= 3 ? 0 : size <= 6 ? 1 : size <= 9 ? 2 : 3;
    BrakeParts out;
    out.disc = 32 + 4 * size + (disc != 0 ? disc - 1 : 2);
    if (disc == 0) return out; // a drum: no caliper
    int kind = caliper - 1; // 0-4 the big caliper's palette, 5 the plain caliper
    if (level != 0 && maker >= 0 && maker <= 3) {
        constexpr int kMakerPalette[4] = {4, 1, 0, 2};
        kind = kMakerPalette[maker];
    }
    if (caliper == 0) return out;
    out.caliper = 8 * caliper_size + (kind == 5 ? 4 : 0) + 2 * axle + (place != 0 ? place - 1 : 0);
    out.palette = kind == 5 ? 0 : kind;
    return out;
}

WheelSize wheel_size(float rim_inch)
{
    // 0x362950: the inches as an int; 12–22 map to index 1–11 and class 0,0,0,1,1,1,2,2,2,3,3; below 12 → 0/0,
    // 23 and up → 12/3.
    const int inch = static_cast<int>(rim_inch);
    if (inch < 12) return {0, 0};
    if (inch > 22) return {3, 12};
    const int i = inch - 12;
    return {static_cast<u8>(std::min(i / 3, 3)), static_cast<u8>(i + 1)};
}

int stock_rim_index(int car_id)
{
    // [C: 0x362FE0 → 0x363100] with no wheel record the rim is the car's id, rival cars (219+) included: theirs
    // land on the shop's rims
    return car_id >= 0 && car_id < kRimCount ? car_id : -1;
}

std::optional<std::vector<ModelTexture>> decode_model_textures(ByteSpan item, std::string* error)
{
    std::vector<ModelTexture> out;
    // Tyres and rims carry an ordinary TIM2 file instead (car_model.md §9).
    if (item.size() >= 16 && std::memcmp(item.data(), kTim2Magic, 4) == 0) {
        const auto tim = decode_tim2(item, error);
        if (!tim) return std::nullopt;
        for (const Tim2Picture& p : tim->pictures) out.push_back({false, p});
        return out;
    }
    std::size_t pos = 0;
    while (pos + 0x30 <= item.size()) {
        const u8* h = item.data() + pos;
        const u32 total = read_le32(h), image = read_le32(h + 8);
        if (total < 0x30 || pos + total > item.size()) break; // padding after the last picture
        ModelTexture t;
        t.picture.width = read_le16(h + 0x14);
        t.picture.height = read_le16(h + 0x16);
        if (image == 0) {
            t.empty = true;
        } else {
            // One picture with a TIM2 file header in front, decoded by the ordinary reader (tim2.md).
            std::vector<u8> file(16 + total, 0);
            std::memcpy(file.data(), kTim2Magic, 4);
            file[4] = 4;
            file[6] = 1;
            std::memcpy(file.data() + 16, h, total);
            const auto tim = decode_tim2(ByteSpan(file.data(), file.size()), error);
            if (!tim || tim->pictures.empty()) return std::nullopt;
            t.picture = tim->pictures.front();
        }
        out.push_back(std::move(t));
        pos += total;
    }
    if (out.empty()) {
        if (error) *error = "no pictures in the texture item";
        return std::nullopt;
    }
    return out;
}

} // namespace txrd2r
