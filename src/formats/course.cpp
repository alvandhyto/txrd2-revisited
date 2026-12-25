#include "formats/course.hpp"
#include "formats/pack.hpp"

#include "disc/exe_image.hpp"

#include <algorithm>
#include <cmath>
#include <bit>
#include <cstring>

namespace txrd2r {

namespace {

constexpr u32 kCourseTable = 0x3B2120; // course.md §1, NTSC-U
constexpr u32 kRowSize = 16;
constexpr std::size_t kMaterialSize = 160; // §7
constexpr std::size_t kModelMeshes = 0xF0; // §8.1

float f32(const u8* p) { return std::bit_cast<float>(read_le32(p)); }
i16 s16(const u8* p) { return static_cast<i16>(read_le16(p)); }
Vec3 vec3(const u8* p) { return {f32(p), f32(p + 4), f32(p + 8)}; }
u64 u64le(const u8* p) { return read_le32(p) | (static_cast<u64>(read_le32(p + 4)) << 32); }

std::nullopt_t fail(std::string* error, const char* text)
{
    if (error) *error = text;
    return std::nullopt;
}

// [off, off + count * size) lies inside the data.
bool fits(ByteSpan d, std::size_t off, std::size_t count, std::size_t size)
{
    return off <= d.size() && count <= (d.size() - off) / size;
}

// One material's 160 bytes.
CourseMaterial material_at(const u8* p)
{
    CourseMaterial m;
    m.flags = read_le32(p);
    m.colour = {f32(p + 0x20), f32(p + 0x24), f32(p + 0x28), f32(p + 0x2C)};
    for (u32 l = 0; l < 2; ++l) {
        const u8* q = p + 0x40 + 0x30 * l;
        m.layer[l] = {read_le16(q + 4), read_le16(q + 6), u64le(q + 8), u64le(q + 16), u64le(q + 24), u64le(q + 32)};
    }
    return m;
}

// The mesh at `at`, header and batches; moves `at` behind it.
bool read_mesh(ByteSpan d, std::size_t& at, SceneryMesh& m, std::string* error)
{
    const auto bad = [error](const char* what) {
        fail(error, what);
        return false;
    };
    if (!fits(d, at, 48, 1)) return bad("scenery: mesh header cut short");
    const u32 vertices = read_le32(&d[at]), batches = read_le32(&d[at + 4]), qwords = read_le32(&d[at + 8]);
    m.min = vec3(&d[at + 16]);
    m.max = vec3(&d[at + 32]);
    at += 48;
    if (!fits(d, at, std::size_t{qwords} + 1, 16)) return bad("scenery: mesh cut short");
    const std::size_t end = at + 16 * std::size_t{qwords};
    u32 total = 0;
    while (at < end) {
        const std::size_t stop = at + 16 + 16 * std::size_t{read_le32(&d[at]) & 0xFFFF};
        if (stop > end) return bad("scenery: batch outside its mesh");
        std::vector<SceneryVertex> b;
        u32 expected = 0;
        bool reversed = false;
        for (std::size_t p = at + 8; p + 4 <= stop;) {
            const u32 code = read_le32(&d[p]);
            p += 4;
            const u32 cmd = (code >> 24) & 0x7F;
            if (cmd < 0x60) continue; // the other codes of these batches carry no data
            const u32 num = ((code >> 16) & 0xFF) ? (code >> 16) & 0xFF : 256;
            const u32 width = ((cmd >> 2) & 3) + 1, bytes = 4u >> (cmd & 3);
            const std::size_t size = (std::size_t{num} * width * bytes + 3) & ~std::size_t{3};
            if (p + size > stop) return bad("scenery: data outside its batch");
            const u8* s = &d[p];
            p += size;
            const u32 slot = code & 0x3FF;
            if (slot == 0 && cmd == 0x6C && num == 2) {
                expected = read_le32(s + 28) & 0x7FFF;
                reversed = f32(s + 12) < 0; // 1 or -1
                continue;
            }
            if (b.size() < num) b.resize(num);
            for (u32 k = 0; k < num; ++k) {
                if (slot == 2 && cmd == 0x68) b[k].pos = vec3(s + 12 * k);
                else if (slot == 3 && cmd == 0x65) {
                    b[k].u = s16(s + 4 * k) / 4096.0f;
                    b[k].v = s16(s + 4 * k + 2) / 4096.0f;
                } else if (slot == 5 && (cmd == 0x6E || cmd == 0x62)) {
                    for (u32 c = 0; c < 4; ++c) b[k].rgba[c] = cmd == 0x6E ? s[4 * k + c] : s[k];
                    b[k].no_triangle = b[k].rgba[3] & 1;
                } else return bad("scenery: unknown vertex data");
            }
        }
        if (b.size() != expected) return bad("scenery: vertex count differs from the batch header");
        total += expected;
        m.batches.push_back(std::move(b));
        m.reversed.push_back(reversed);
        at = stop;
    }
    if (total != vertices || m.batches.size() != batches) return bad("scenery: counts differ from the mesh header");
    at = end + 16;
    return true;
}

} // namespace

int course_number(int course)
{
    static constexpr std::array<int, kCourseCount> kNumber{2, 0, 7, 5, 3, 9, 8, 19, 20, 1, 4, 10, 6, 12, 13, 14, 15, 18, 16, 17, 11};
    return course >= 0 && course < kCourseCount ? kNumber[static_cast<std::size_t>(course)] : 0;
}

int course_variant(int course, int weather, int night)
{
    const int number = course_number(course);
    if (number >= 19) return weather;
    if (number >= 11) return 0;
    const int set = weather == 0 ? 0 : weather <= 2 ? 1 : weather == 3 ? 2 : 3;
    return (night ? 4 : 0) + set;
}

std::optional<CourseVariant> load_course_variant(const ExeImage& exe, int course, int variant, std::string* error)
{
    if (course < 0 || course >= kCourseCount || variant < 0 || variant >= kCourseVariants)
        return fail(error, "no such course");
    u8 row[kRowSize];
    if (!exe.read(kCourseTable + static_cast<u32>(course * kCourseVariants + variant) * kRowSize, row, sizeof row))
        return fail(error, "course table: not in the executable");
    const u32 common = read_le32(row), scenery = read_le32(row + 4), points = read_le32(row + 8);

    CourseVariant v;
    v.key = scenery;
    u8 files[8];
    if (!exe.read(common, files, sizeof files)) return fail(error, "course table: bad address of the common files");
    v.hiding = static_cast<int>(read_le32(files + 4));
    u8 head[0x30];
    if (!exe.read(scenery, head, sizeof head)) return fail(error, "course table: bad scenery address");
    v.road = static_cast<int>(read_le32(head));
    v.line = static_cast<int>(read_le32(head + 4));
    v.sun_set = static_cast<int>(read_le32(head + 8));
    v.sun = static_cast<int>(read_le32(head + 12));
    v.fixed = static_cast<int>(read_le32(head + 0x10));
    v.fixed_pictures = static_cast<int>(read_le32(head + 0x14));
    const u32 groups = read_le32(head + 0x2C);
    if (groups > 256) return fail(error, "course table: too many scenery groups");
    for (u32 i = 0; i < groups; ++i) {
        u8 g[36];
        if (!exe.read(scenery + 0x30 + i * 36, g, sizeof g)) return fail(error, "course table: scenery group cut short");
        v.groups.push_back({static_cast<int>(read_le32(g)), static_cast<int>(read_le32(g + 4)), static_cast<int>(read_le32(g + 8))});
    }

    u8 lists[40];
    if (!exe.read(points, lists, sizeof lists)) return fail(error, "course table: bad point address");
    for (u32 l = 0; l < 5; ++l) {
        const u32 count = read_le32(lists + 8 * l), at = read_le32(lists + 8 * l + 4);
        if (count > 256) return fail(error, "course table: too many points");
        const u32 size = l < 4 ? 16 : 20;
        for (u32 i = 0; i < count; ++i) {
            u8 r[20];
            if (!exe.read(at + i * size, r, size)) return fail(error, "course table: point list cut short");
            const auto w = [&](u32 k) { return static_cast<int>(read_le32(r + 4 * k)); };
            if (l < 4) v.gates[l].push_back({{w(0), w(1)}, w(2), w(3)});
            else v.corners.push_back({w(0), {w(1), w(2)}, {w(3), w(4)}});
        }
    }
    return v;
}

std::optional<std::vector<RoadArea>> decode_road(ByteSpan file, std::string* error)
{
    if (file.size() < 8) return fail(error, "road: too short");
    const u32 count = read_le32(file.data()), table = read_le32(&file[4]);
    if (count == 0 || count > 256 || !fits(file, table, count, 4)) return fail(error, "road: bad area table");
    std::vector<RoadArea> out;
    for (u32 i = 0; i < count; ++i) {
        const u32 start = read_le32(&file[table + 4 * i]);
        if (!fits(file, start, 0x58, 1)) return fail(error, "road: area outside the file");
        const ByteSpan d = file.subspan(start);
        RoadArea a;
        const u32 blocks = read_le16(&d[0]), outline = read_le16(&d[2]);
        for (u32 k = 0; k < 6; ++k) {
            const u8* p = &d[4 + 6 * k];
            a.links[k] = {s16(p), s16(p + 2), s16(p + 4)};
        }
        a.reach = f32(&d[0x28]);
        a.middle = f32(&d[0x2C]);
        a.min_x = f32(&d[0x30]);
        a.min_z = f32(&d[0x34]);
        a.max_x = f32(&d[0x38]);
        a.max_z = f32(&d[0x3C]);
        std::array<u32, 6> at{}; // vertices, colours, blocks, faces, walls, end
        for (u32 k = 0; k < 6; ++k) at[k] = read_le32(&d[0x40 + 4 * k]);
        if (outline > at[0] || at[5] > d.size()) return fail(error, "road: bad area header");
        for (u32 k = 0; k < 5; ++k)
            if (at[k] > at[k + 1]) return fail(error, "road: parts out of order");
        const std::array<u32, 5> size{12, 2, 28, 12, 8};
        std::array<u32, 5> n{};
        for (u32 k = 0; k < 5; ++k) n[k] = (at[k + 1] - at[k]) / size[k];
        if (n[2] < blocks) return fail(error, "road: fewer blocks than announced");
        if (n[1] < n[0]) return fail(error, "road: fewer colours than vertices");
        for (u32 k = outline; k + 8 <= at[0]; k += 8) a.outline.push_back({f32(&d[k]), f32(&d[k + 4])});
        for (u32 k = 0; k < n[0]; ++k) a.vertices.push_back(vec3(&d[at[0] + 12 * k]));
        for (u32 k = 0; k < n[0]; ++k) a.colours.push_back(read_le16(&d[at[1] + 2 * k]));
        for (u32 k = 0; k < blocks; ++k) {
            const u8* p = &d[at[2] + 28 * k];
            a.blocks.push_back({read_le16(p), read_le16(p + 2), read_le16(p + 4), read_le16(p + 6),
                                {read_le16(p + 12), read_le16(p + 14), read_le16(p + 16), read_le16(p + 18)}, f32(p + 20)});
        }
        for (u32 k = 0; k < n[3]; ++k) {
            const u8* p = &d[at[3] + 12 * k];
            a.faces.push_back({{read_le16(p), read_le16(p + 2), read_le16(p + 4), read_le16(p + 6)}, read_le16(p + 8), read_le16(p + 10)});
        }
        for (u32 k = 0; k < n[4]; ++k) {
            const u8* p = &d[at[4] + 8 * k];
            a.walls.push_back({read_le16(p), read_le16(p + 2), read_le16(p + 4)});
        }
        out.push_back(std::move(a));
    }
    return out;
}

std::optional<DrivingLine> decode_driving_line(ByteSpan file, std::string* error)
{
    if (file.size() < 12) return fail(error, "driving line: too short");
    const u32 count = read_le32(file.data()), table = read_le32(&file[8]);
    if (count == 0 || count > 256 || !fits(file, table, count, 4)) return fail(error, "driving line: bad area table");
    DrivingLine out;
    out.packed = file[4] != 0;
    for (u32 i = 0; i < count; ++i) {
        const u32 start = read_le32(&file[table + 4 * i]);
        if (!fits(file, start, 0x4C, 1)) return fail(error, "driving line: area outside the file");
        const ByteSpan d = file.subspan(start);
        LineArea a;
        const u32 segments = read_le16(&d[0]);
        a.type = read_le16(&d[2]);
        a.min = vec3(&d[4]);
        a.max = vec3(&d[0x10]);
        for (u32 k = 0; k < 6; ++k) {
            const u8* p = &d[0x1C + 4 * k];
            if (s16(p) != -1) (k < 3 ? a.next : a.previous).push_back({s16(p), s16(p + 2)});
        }
        const std::size_t points = 0x4C + 4 * std::size_t{segments};
        if (!fits(d, 0x4C, segments, out.packed ? 4 : 40)) return fail(error, "driving line: area cut short");
        for (u32 k = 0; k < segments; ++k) {
            LineSegment s;
            s.road_area = read_le16(&d[0x4C + 4 * k]);
            s.road_block = read_le16(&d[0x4E + 4 * k]);
            if (!out.packed) {
                const u8* p = &d[points + 12 * std::size_t{k}]; // all the centres, then all of one edge, then the other
                s.centre = vec3(p);
                s.edge_a = vec3(p + 12 * std::size_t{segments});
                s.edge_b = vec3(p + 24 * std::size_t{segments});
            }
            a.segments.push_back(s);
        }
        if (!out.packed && segments > 0) {
            a.before_first.centre = vec3(&d[points - 12]);
            a.before_first.edge_a = a.segments.back().centre;
            a.before_first.edge_b = a.segments.back().edge_a;
        }
        out.areas.push_back(std::move(a));
    }
    return out;
}

std::optional<VisibilityTable> decode_visibility(ByteSpan d, std::string* error)
{
    if (d.size() < 128) return fail(error, "visibility: too short");
    const u32 count = read_le32(d.data());
    if (!fits(d, 128, count, 128)) return fail(error, "visibility: cut short");
    VisibilityTable t;
    const auto box = [](const u8* p) {
        return VisibilityBox{vec3(p), {vec3(p + 16), vec3(p + 32), vec3(p + 48), vec3(p + 64)}, vec3(p + 80), vec3(p + 96)};
    };
    t.box = box(&d[16]);
    for (u32 i = 0; i < count; ++i) {
        const u8* p = &d[128 + 128 * i];
        if (read_le32(p) > 0xFFFF) return fail(error, "visibility: bad slot number");
        t.slots.push_back({static_cast<int>(read_le32(p)), static_cast<int>(read_le32(p + 8)), box(p + 16)});
    }
    return t;
}

std::optional<std::vector<HidingWalls>> decode_hiding_walls(ByteSpan file, std::string* error)
{
    constexpr u32 kHide = 0x48494445; // "HIDE"
    if (file.size() < 4) return fail(error, "hiding walls: too short");
    std::vector<HidingWalls> out;
    if (read_le32(file.data()) == 0) return out; // an empty pack
    const auto items = parse_pack(file);
    if (!items) return fail(error, "hiding walls: not a pack");
    for (const PackItem& i : *items) {
        const ByteSpan d = file.subspan(i.offset, i.size);
        if (d.size() < 48 || read_le32(d.data()) != kHide) return fail(error, "hiding walls: not a list of them");
        const u32 count = read_le32(&d[8]);
        if (!fits(d, 48, count, 32)) return fail(error, "hiding walls: cut short");
        HidingWalls& h = out.emplace_back();
        h.min = vec3(&d[16]);
        h.max = vec3(&d[32]);
        for (u32 w = 0; w < count; ++w) h.walls.push_back({vec3(&d[48 + 32 * w]), vec3(&d[64 + 32 * w])});
    }
    return out;
}

std::optional<std::vector<CourseMaterial>> decode_course_materials(ByteSpan d, std::string* error)
{
    if (d.size() < 16) return fail(error, "materials: too short");
    const u32 count = read_le32(d.data());
    if (!fits(d, 16, count, kMaterialSize + 16)) return fail(error, "materials: cut short");
    std::vector<CourseMaterial> out(count);
    for (u32 i = 0; i < count; ++i) {
        out[i] = material_at(&d[16 + 16 * std::size_t{count} + kMaterialSize * i]);
        out[i].order = read_le32(&d[16 + 16 * i]);
    }
    return out;
}

std::optional<std::vector<SceneryMesh>> decode_scenery_chunk(ByteSpan d, std::string* error)
{
    if (d.size() < 16) return fail(error, "scenery: too short");
    const u32 count = read_le32(d.data());
    if (!fits(d, 16, count, 16)) return fail(error, "scenery: mesh list cut short");
    std::vector<SceneryMesh> out;
    std::size_t at = 16 + 16 * std::size_t{count};
    for (u32 i = 0; i < count; ++i) {
        SceneryMesh m;
        m.material = read_le32(&d[16 + 16 * i]);
        m.views = read_le32(&d[20 + 16 * i]);
        if (!read_mesh(d, at, m, error)) return std::nullopt;
        out.push_back(std::move(m));
    }
    return out;
}

std::optional<CourseModel> decode_course_model(ByteSpan d, std::string* error)
{
    if (d.size() < kModelMeshes || std::memcmp(d.data(), "0IVX00.1", 8) != 0) return fail(error, "course model: not an XVI0 file");
    CourseModel out;
    out.min = vec3(&d[kModelMeshes - 32]);
    out.max = vec3(&d[kModelMeshes - 16]);
    const u32 count = read_le32(&d[kModelMeshes - 36]);
    std::size_t at = kModelMeshes;
    for (u32 i = 0; i < count; ++i) {
        if (!fits(d, at, kMaterialSize, 1)) return fail(error, "course model: mesh cut short");
        CourseMaterial& material = out.materials.emplace_back(material_at(&d[at]));
        const u32 place = read_le32(&d[at + 8]);
        material.order = place >> 16 & 0xFF;
        SceneryMesh& mesh = out.meshes.emplace_back();
        mesh.material = i;
        mesh.views = place >> 24;
        at += kMaterialSize;
        if (!read_mesh(d, at, mesh, error)) return std::nullopt;
    }
    return out;
}

std::optional<std::vector<ScenerySprites>> decode_scenery_sprites(ByteSpan d, std::string* error)
{
    if (d.size() < 16) return fail(error, "sprites: too short");
    const u32 count = read_le32(d.data());
    std::vector<ScenerySprites> out;
    std::size_t at = 16;
    for (u32 i = 0; i < count; ++i) {
        if (!fits(d, at, 96, 1)) return fail(error, "sprites: header cut short");
        const u8* p = &d[at];
        ScenerySprites k;
        k.flags = read_le32(p);
        k.file = p[5];
        k.picture = read_le16(p + 6);
        k.prim = u64le(p + 8);
        k.alpha = u64le(p + 16);
        k.clamp = u64le(p + 24);
        k.test = u64le(p + 32);
        const u32 sprites = read_le32(p + 48);
        k.min = vec3(p + 64);
        k.max = vec3(p + 80);
        at += 96;
        if (!fits(d, at, sprites, 48)) return fail(error, "sprites: list cut short");
        for (u32 s = 0; s < sprites; ++s, at += 48) {
            const u8* q = &d[at];
            k.sprites.push_back({vec3(q), f32(q + 12), {f32(q + 16), f32(q + 20), f32(q + 24), f32(q + 28)}});
        }
        out.push_back(std::move(k));
    }
    return out;
}

float CourseFog::weight(float depth) const
{
    const float e = effective_end();
    if (e <= start) return depth < e ? 1.0F : 0.0F;
    return std::clamp((e - depth) / (e - start), 0.0F, 1.0F);
}

std::array<float, 3> CourseAtmosphere::to_sun() const
{
    constexpr float kRadian = 3.14159265F / 180;
    const float down = sun[0] * kRadian, round = (sun[1] - 90) * kRadian;
    return {std::cos(down) * std::cos(round), -std::sin(down), -std::cos(down) * std::sin(round)};
}

float CourseAtmosphere::shine_power() const
{
    float power = 1; // the console squares until it is past the exponent
    for (int left = shine_exponent - 2, step = 4; left > 0; left -= step, step *= 2) power *= 2;
    return power;
}

std::optional<CourseAtmosphere> load_course_atmosphere(const ExeImage& exe, int course, int variant, std::string* error)
{
    if (course < 0 || course >= kCourseCount || variant < 0 || variant >= kCourseVariants) return fail(error, "no such course");
    u8 row[kRowSize], r[0x150];
    if (!exe.read(kCourseTable + static_cast<u32>(course * kCourseVariants + variant) * kRowSize, row, sizeof row))
        return fail(error, "course table: not in the executable");
    if (!exe.read(read_le32(row + 12), r, sizeof r)) return fail(error, "course table: bad fog address");
    CourseAtmosphere a;
    a.sun = {f32(r + 0x24), f32(r + 0x28)};
    a.sun_size = {f32(r + 0x2C), f32(r + 0x30)};
    a.glow_size = f32(r + 0x3C);
    a.reflected = static_cast<float>(read_le32(r + 0x40)) / 128;
    a.shine = f32(r + 0x48);
    a.shine_exponent = static_cast<int>(read_le32(r + 0x4C));
    std::array<float, 3>* const colours[3] = {&a.ambient, &a.sunlight, &a.skylight};
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t k = 0; k < 3; ++k) (*colours[i])[k] = static_cast<float>(read_le32(r + 0x50 + 4 * i) >> (16 - 8 * k) & 0xFF) / 128;
    for (std::size_t i = 0; i < a.fog.size(); ++i) {
        const u8* p = r + 0x5C + 20 * i;
        a.fog[i] = {f32(p), read_le32(p + 4), read_le32(p + 8), f32(p + 12), f32(p + 16)};
    }
    return a;
}

} // namespace txrd2r
