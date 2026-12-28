#include "render/course_scene.hpp"

#include "formats/pack.hpp"
#include "formats/parking_lot.hpp"
#include "formats/tim2.hpp"
#include "render/car_scene.hpp"
#include "vfs/vfs.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace txrd2r {

namespace {

constexpr u64 kNoDepthTest = 0x51001, kCutOutTest = 0x5080D; // TEST (course.md §7)
constexpr u32 kFirstLateOrder = 50;                          // §9.1
constexpr u32 kReplacingChunk = 2;                           // the top byte of a chunk's tag; which race wants it is open [?]
constexpr std::size_t kBeamEntry = 2867;                      // §9.4
constexpr std::array<std::size_t, 7> kTyrePictures{4, 5, 6, 7, 9, 13, 15}; // of the effects' (docs/specs/race_effects.md §4)
constexpr u32 kMainView = 1, kMirror = 2, kReflection = 8;    // who sees a mesh or a sprite, §8, §6.2
constexpr std::size_t kPosts = 9;
constexpr u32 kPeople = 0x20, kGlow = 0x200;                 // sprites, §6.2

struct Axis { // what CLAMP does to one texture coordinate
    int from = 0, size = 1; // the texels of the whole texture that make the tile
    int mask = 0, fix = 0;
    bool repeat = false, region = false;
};

Axis clamp_axis(u64 clamp, bool vertical, int size)
{
    const int mode = static_cast<int>(clamp >> (vertical ? 2 : 0) & 3);
    const int low = static_cast<int>(clamp >> (vertical ? 24 : 4) & 1023), high = static_cast<int>(clamp >> (vertical ? 34 : 14) & 1023);
    switch (mode) {
    case 0: return {0, size, 0, 0, true, false};
    case 1: return {0, size, 0, 0, false, false};
    case 2: return {low, std::max(1, high - low + 1), 0, 0, false, false};
    default: return {0, low + 1, low, high, true, true};
    }
}

class Builder {
public:
    Builder(const Vfs& vfs, CourseScene& out) : vfs_(vfs), out_(out) {}

    bool load(const CourseVariant& v, const CourseThings& things, std::string* error)
    {
        const auto fixed = vfs_.load(static_cast<std::size_t>(v.fixed), error);
        if (!fixed) return false;
        const auto items = parse_pack(*fixed);
        if (!items || items->size() < 4) return fail(error, "fixed scenery: not a pack of eight");
        for (std::size_t i = 0; i < 2; ++i) sets_[i] = pictures(*fixed, (*items)[i]);
        if (v.sun >= 0 && !sun(v, error)) return false;
        if (!backdrop(item(*fixed, (*items)[2]), out_.sky, &out_.reflected_sky, error) ||
            !backdrop(item(*fixed, (*items)[3]), out_.far, nullptr, error))
            return false;
        std::optional<std::vector<PackItem>> tables;
        if (items->size() > 4) tables = parse_pack(item(*fixed, (*items)[4]));
        if (!tables || tables->size() < v.groups.size()) return fail(error, "fixed scenery: a group has no visibility table");
        if (!things.signs.empty() && (items->size() < 8 || !signs(item(*fixed, (*items)[7]), things, error))) return false;
        for (const int entry : things.gates) {
            if (entry < 0) continue;
            const auto file = vfs_.load(static_cast<std::size_t>(entry), error);
            if (!file || !model(*file, error)) return false;
        }
        if (things.posts && (items->size() < 6 || !posts(item(*fixed, (*items)[5]), course_posts(*fixed), things.run, error))) return false;
        for (std::size_t i = 0; i < v.groups.size(); ++i) {
            if (v.groups[i].index < 0) continue;
            auto seen = decode_visibility(item(item(*fixed, (*items)[4]), (*tables)[i]), error);
            if (!seen || !group(v.groups[i], error)) return false;
            out_.groups.back().visibility = std::move(*seen);
        }
        const auto walls = vfs_.load(static_cast<std::size_t>(v.hiding), error);
        auto hiding = walls ? decode_hiding_walls(*walls, error) : std::nullopt;
        if (!hiding) return false;
        out_.hiding = std::move(*hiding);
        return true;
    }

    bool load(const ParkingLot& lot, std::string* error)
    {
        sets_[0] = decode_tim2(lot.item(ParkingLot::kPictures), error);
        if (!sets_[0]) return false;
        if (lot.sun && !sets_[0]->pictures.empty()) out_.sun.sprite = whole_tile(sets_[0]->pictures[0]);
        auto model = decode_course_model(lot.item(ParkingLot::kModel), error);
        if (!model) return false;
        std::vector<Chunk> chunks(1);
        chunks[0].meshes = std::move(model->meshes);
        CourseScene::Group group;
        Made made;
        add_chunks(model->materials, chunks, kMainView, 0, kFirstLateOrder - 1, made, group.early);
        add_chunks(model->materials, chunks, kMainView, kFirstLateOrder, ~0u, made, group.late);
        add_chunks(model->materials, chunks, kReflection, 0, ~0u, made, group.reflected.meshes);
        if (!sprites(lot.item(ParkingLot::kSprites), group, error)) return false;
        out_.groups.push_back(std::move(group));
        return true;
    }

private:
    using TileKey = std::tuple<int, u16, u64>; // set, picture, CLAMP
    struct Tile {
        int index = -1;
        float scale_u = 1, scale_v = 1, shift_u = 0, shift_v = 0;
    };
    struct Chunk {
        std::vector<SceneryMesh> meshes;
        int slot = -1;
    };

    static bool fail(std::string* error, const char* what)
    {
        if (error) *error = what;
        return false;
    }
    static ByteSpan item(ByteSpan data, const PackItem& i) { return data.subspan(i.offset, i.size); }
    static std::optional<Tim2File> pictures(ByteSpan data, const PackItem& i)
    {
        std::string none; // a set can be missing (§6)
        return decode_tim2(item(data, i), &none);
    }

    // The sky or the far scenery (§5.1). Missing ones are fine.
    bool backdrop(ByteSpan data, std::vector<CourseDraw>& draws, std::vector<CourseDraw>* reflected, std::string* error)
    {
        const auto items = parse_pack(data);
        if (!items || items->size() < 3) return true;
        const auto materials = decode_course_materials(item(data, (*items)[1]), error);
        std::vector<Chunk> chunks(1);
        auto meshes = decode_scenery_chunk(item(data, (*items)[2]), error);
        if (!materials || !meshes) return false;
        chunks[0].meshes = std::move(*meshes);
        Made made;
        add_chunks(*materials, chunks, kMainView, 0, ~0u, made, draws);
        if (reflected) add_chunks(*materials, chunks, kReflection, 0, ~0u, made, *reflected);
        return true;
    }

    int whole_tile(const Tim2Picture& p) // the whole picture, wherever it lies in its texture
    {
        out_.tiles.push_back({p.width, p.height, false, false, p.rgba});
        return static_cast<int>(out_.tiles.size()) - 1;
    }

    bool sun(const CourseVariant& v, std::string* error)
    {
        const auto first = static_cast<std::size_t>(v.sun);
        if (v.sun_set < 0 || v.sun_set > 1 || !sets_[static_cast<std::size_t>(v.sun_set)] ||
            first + 6 > sets_[static_cast<std::size_t>(v.sun_set)]->pictures.size())
            return fail(error, "fixed scenery: no pictures of the sun");
        const auto tile = [&](std::size_t i) { return whole_tile(sets_[static_cast<std::size_t>(v.sun_set)]->pictures[first + i]); };
        out_.sun = {tile(0), tile(1), {tile(3), tile(4), tile(5)}}; // 2 is for another view
        return true;
    }

    // The signs of these corners (§9.7).
    bool signs(ByteSpan data, const CourseThings& things, std::string* error)
    {
        const auto items = parse_pack(data);
        if (!items || items->empty()) return true; // this course has none
        const ByteSpan list = item(data, items->front());
        const auto number = [&](std::size_t i) { return static_cast<int>(read_le32(&list[4 * i])); };
        for (std::size_t i = 1; i < items->size() && 4 * i + 4 <= list.size(); ++i) {
            if (std::ranges::find(things.signs, number(i)) == things.signs.end()) continue;
            if (!model(item(data, (*items)[i]), error)) return false;
            if (things.each_mark) out_.models.back().marks = marks(out_.models.back().meshes);
        }
        return true;
    }

    // The middle and the four corners of each of a sign's marks: its triangles, taken together where they are near each other.
    std::vector<Vec3> marks(const std::vector<CourseDraw>& meshes) const
    {
        constexpr float kApart = 5.0F; // metres between two marks; a mark is about 7 long
        struct Box {
            Vec3 min, max;
        };
        std::vector<Box> boxes;
        for (const CourseDraw& d : meshes)
            for (u32 i = d.first; i + 2 < d.first + d.count; i += 3) {
                Box box{out_.vertices[i].pos, out_.vertices[i].pos};
                const auto take = [&box](const Vec3& min, const Vec3& max) {
                    for (std::size_t c = 0; c < 3; ++c) {
                        box.min[c] = std::min(box.min[c], min[c]);
                        box.max[c] = std::max(box.max[c], max[c]);
                    }
                };
                for (u32 k = 1; k < 3; ++k) take(out_.vertices[i + k].pos, out_.vertices[i + k].pos);
                for (std::size_t j = 0; j < boxes.size();) {
                    const Box b = boxes[j];
                    if (b.min[0] > box.max[0] + kApart || box.min[0] > b.max[0] + kApart || b.min[2] > box.max[2] + kApart || box.min[2] > b.max[2] + kApart) {
                        ++j;
                        continue;
                    }
                    take(b.min, b.max);
                    boxes.erase(boxes.begin() + static_cast<std::ptrdiff_t>(j));
                    j = 0; // it is larger now
                }
                boxes.push_back(box);
            }
        std::vector<Vec3> places;
        for (const Box& b : boxes) {
            const float y = (b.min[1] + b.max[1]) / 2;
            places.push_back({(b.min[0] + b.max[0]) / 2, y, (b.min[2] + b.max[2]) / 2});
            for (const float x : {b.min[0], b.max[0]})
                for (const float z : {b.min[2], b.max[2]}) places.push_back({x, y, z});
        }
        return places;
    }

    // The nine posts in the middle of the 25 places, their numbers, and the arrows between them (post_course.md).
    bool posts(ByteSpan data, const std::vector<std::array<float, 3>>& places, const PostRun& run, std::string* error)
    {
        const auto items = parse_pack(data);
        if (!items || items->size() < 4 || places.size() < 25) return fail(error, "fixed scenery: this course has no posts");
        const ByteSpan post = item(data, (*items)[2]), arrow = item(data, (*items)[3]);
        const auto pictures = decode_tim2(item(data, (*items)[1]), error);
        if (!pictures || pictures->pictures.size() < kPosts) return fail(error, "fixed scenery: no numbers for the posts");
        for (std::size_t i = 0; i < kPosts; ++i) {
            const auto& at = places[6 + i + i / 3 * 2];
            if (!model(post, error, at)) return false;
            number(pictures->pictures[i], at);
        }
        for (const PostGate& g : run) {
            const auto at = [&](int post_number) { return places[std::min(static_cast<std::size_t>(post_number), places.size() - 1)]; };
            const auto a = at(g.from), b = at(g.to);
            // Across the line between the two, which are neighbours in a row or in a column.
            const int to = g.to - g.from;
            const int quarters = to == 1 ? 1 : to == -1 ? 3 : to > 0 ? 0 : 2;
            if (!model(arrow, error, {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2}, quarters)) return false;
            out_.arrows.push_back(std::move(out_.models.back()));
            out_.models.pop_back();
            if (g.from == 20 && g.to == 21) out_.arrows.back() = {}; // the game leaves this one out
        }
        return true;
    }

    void number(const Tim2Picture& p, const std::array<float, 3>& post)
    {
        constexpr float kSize = 1.28F, kAbove = 2.0F; // metres
        out_.tiles.push_back({p.width, p.height, false, false, p.rgba});
        CourseDraw d;
        d.tile = static_cast<int>(out_.tiles.size()) - 1;
        d.blend = CourseBlend::Mix;
        d.writes_depth = false;
        d.first = static_cast<u32>(out_.vertices.size());
        const Vec3 middle{post[0], post[1] + kAbove + kSize / 2, post[2]};
        for (std::size_t c = 0; c < 3; ++c) {
            d.min[c] = middle[c] - kSize / 2;
            d.max[c] = middle[c] + kSize / 2;
        }
        for (const int i : {0, 1, 2, 1, 2, 3}) {
            const float right = i & 1 ? 1.0F : 0.0F, down = i & 2 ? 1.0F : 0.0F;
            CourseVertex v;
            v.pos = middle;
            v.uv = {right, down};
            v.rgba = {128, 128, 128, 128};
            v.a = {(right - 0.5F) * kSize, (0.5F - down) * kSize, 0};
            v.b = {};
            out_.vertices.push_back(v);
        }
        close(d);
        out_.numbers.push_back(d);
    }

    // `quarters`: turned about its upright axis, from +x towards -z.
    bool model(ByteSpan file, std::string* error, const std::array<float, 3>& at = {}, int quarters = 0)
    {
        auto from = decode_course_model(file, error);
        if (!from) return false;
        const auto put = [&](Vec3& p) {
            for (int q = 0; q < quarters; ++q) p = {p[2], p[1], -p[0]};
            for (std::size_t c = 0; c < 3; ++c) p[c] += at[c];
        };
        const auto put_box = [&](Vec3& min, Vec3& max) {
            put(min);
            put(max);
            for (std::size_t c = 0; c < 3; ++c)
                if (min[c] > max[c]) std::swap(min[c], max[c]);
        };
        put_box(from->min, from->max);
        for (SceneryMesh& m : from->meshes) {
            put_box(m.min, m.max);
            for (auto& batch : m.batches)
                for (SceneryVertex& v : batch) put(v.pos);
        }
        for (CourseMaterial& m : from->materials) m.flags &= ~CourseMaterial::kHeadlights; // they never shine on it
        std::vector<Chunk> chunks(1);
        chunks[0].meshes = std::move(from->meshes);
        CourseScene::Model out;
        for (std::size_t c = 0; c < 3; ++c) out.centre[c] = (from->min[c] + from->max[c]) / 2;
        Made made;
        add_chunks(from->materials, chunks, kMainView, 0, ~0u, made, out.meshes);
        add_chunks(from->materials, chunks, kReflection, 0, ~0u, made, out.reflected);
        add_chunks(from->materials, chunks, kMirror, 0, ~0u, made, out.mirrored);
        out_.models.push_back(std::move(out));
        return true;
    }

    bool group(const SceneryGroup& g, std::string* error)
    {
        const auto index = vfs_.load(static_cast<std::size_t>(g.index), error);
        if (!index) return false;
        const auto items = parse_pack(*index);
        if (!items || items->size() < 4) return fail(error, "scenery group: not a pack of four");
        for (std::size_t i = 0; i < 2; ++i) sets_[2 + i] = pictures(*index, (*items)[i]);
        std::erase_if(tiles_, [](const auto& t) { return std::get<0>(t.first) >= 2; });
        const auto materials = decode_course_materials(item(*index, (*items)[3]), error);
        if (!materials) return false;
        std::vector<Chunk> chunks;
        for (int i = g.first; i <= g.last; ++i) {
            const auto entry = static_cast<std::size_t>(i);
            if (vfs_.tag(entry) >> 24 == kReplacingChunk) continue;
            const auto data = vfs_.load(entry, error);
            if (!data) return false;
            auto meshes = decode_scenery_chunk(*data, error);
            if (!meshes) return false;
            chunks.push_back({std::move(*meshes), static_cast<int>(vfs_.tag(entry) & 0xFFFF)});
        }
        CourseScene::Group out;
        Made made;
        add_chunks(*materials, chunks, kMainView, 0, kFirstLateOrder - 1, made, out.early);
        add_chunks(*materials, chunks, kMainView, kFirstLateOrder, ~0u, made, out.late);
        add_chunks(*materials, chunks, kReflection, 0, ~0u, made, out.reflected.meshes);
        add_chunks(*materials, chunks, kMirror, 0, ~0u, made, out.mirrored.meshes);
        if (!sprites(item(*index, (*items)[2]), out, error)) return false;
        out_.groups.push_back(std::move(out));
        return true;
    }

    using Made = std::map<const SceneryMesh*, CourseDraw>; // meshes that another view has already

    // The meshes a view draws whose draw order lies between the two, lowest first.
    void add_chunks(const std::vector<CourseMaterial>& materials, const std::vector<Chunk>& chunks, u32 view, u32 low, u32 high,
                    Made& made, std::vector<CourseDraw>& draws)
    {
        struct Use {
            u32 order;
            const SceneryMesh* mesh;
            int slot;
        };
        std::vector<Use> uses;
        for (const Chunk& c : chunks)
            for (const SceneryMesh& m : c.meshes) {
                if (!(m.views & view) || m.material >= materials.size()) continue;
                const u32 order = materials[m.material].order;
                if (order >= low && order <= high) uses.push_back({order, &m, c.slot});
            }
        std::stable_sort(uses.begin(), uses.end(), [](const Use& a, const Use& b) { return a.order < b.order; });
        for (const Use& u : uses) {
            auto it = made.find(u.mesh);
            if (it == made.end()) it = made.emplace(u.mesh, mesh(materials[u.mesh->material], *u.mesh, u.slot)).first;
            if (it->second.count) draws.push_back(it->second);
        }
    }

    CourseDraw mesh(const CourseMaterial& m, const SceneryMesh& mesh, int slot)
    {
        const CourseMaterialLayer& layer = m.layer[0];
        Tile tile;
        if (m.flags & CourseMaterial::kTextured) {
            tile = tile_for(layer.file >> 8, layer.picture, layer.clamp);
            if (tile.index < 0) return {};
        }
        CourseDraw d = look(tile, layer.blended(), layer.alpha, layer.test);
        d.headlights = (m.flags & CourseMaterial::kHeadlights) != 0;
        d.one_sided = (m.flags & CourseMaterial::kOneSided) != 0;
        d.slot = slot;
        d.min = mesh.min;
        d.max = mesh.max;
        std::array<u8, 4> flat{};
        for (std::size_t c = 0; c < 4; ++c) flat[c] = static_cast<u8>(std::clamp(m.colour[c] * 128.0F, 0.0F, 255.0F));
        const auto corner = [&](const SceneryVertex& s) {
            CourseVertex v;
            v.pos = s.pos;
            v.uv = {s.u * tile.scale_u + tile.shift_u, s.v * tile.scale_v + tile.shift_v};
            v.rgba = flat;
            if (m.flags & CourseMaterial::kVertexColours)
                for (std::size_t c = 0; c < 4; ++c) v.rgba[c] = static_cast<u8>(s.rgba[c] * 128 / 255);
            return v;
        };
        for (std::size_t b = 0; b < mesh.batches.size(); ++b) {
            const auto& batch = mesh.batches[b];
            for (std::size_t i = 2; i < batch.size(); ++i) {
                if (batch[i].no_triangle) continue;
                std::array<CourseVertex, 3> t{corner(batch[i - 2]), corner(batch[i - 1]), corner(batch[i])};
                if ((i % 2 != 0) != mesh.reversed[b]) std::swap(t[0], t[1]); // every other triangle runs the other way round
                for (std::size_t k = 0; k < 3; ++k)
                    for (std::size_t c = 0; c < 3; ++c) {
                        t[k].a[c] = t[(k + 1) % 3].pos[c] - t[k].pos[c];
                        t[k].b[c] = t[(k + 2) % 3].pos[c] - t[k].pos[c];
                    }
                out_.vertices.insert(out_.vertices.end(), t.begin(), t.end());
            }
        }
        close(d);
        return d;
    }

    bool sprites(ByteSpan data, CourseScene::Group& out, std::string* error)
    {
        const auto lists = parse_pack(data);
        if (!lists) return true;
        for (const PackItem& l : *lists) {
            if (l.size < 16) continue;
            const auto kinds = decode_scenery_sprites(item(data, l), error);
            if (!kinds) return false;
            for (const ScenerySprites& k : *kinds) {
                const Tile tile = tile_for(k.file, k.picture, k.clamp);
                if (tile.index < 0 || !(k.flags & (kMainView | kMirror | kReflection))) continue;
                const Tim2Picture& p = sets_[k.file]->pictures[k.picture];
                const float w = static_cast<float>(1u << (p.gs_tex0 >> 26 & 15)), h = static_cast<float>(1u << (p.gs_tex0 >> 30 & 15));
                const bool glow = (k.flags & kGlow) != 0;
                CourseDraw d = look(tile, (k.prim & 0x40) != 0, k.alpha, k.test);
                d.min = k.min;
                d.max = k.max;
                for (const ScenerySprite& s : k.sprites) {
                    std::array<CourseVertex, 4> q;
                    for (std::size_t i = 0; i < 4; ++i) {
                        const float right = i & 1 ? 1.0F : 0.0F, down = i & 2 ? 1.0F : 0.0F;
                        CourseVertex& v = q[i];
                        v.pos = s.pos;
                        v.uv = {(p.gs_x + right * p.width) / w * tile.scale_u + tile.shift_u,
                                (p.gs_y + down * p.height) / h * tile.scale_v + tile.shift_v};
                        for (std::size_t c = 0; c < 4; ++c) v.rgba[c] = static_cast<u8>(std::clamp(s.rgba[c], 0.0F, 255.0F));
                        if (glow) v.rgba[3] = 255; // whatever the file says
                        v.a = {(right - 0.5F) * s.size, ((k.upright() ? 1.0F : 0.5F) - down) * s.size, 0};
                        v.b = {glow ? 1.0F : 0.0F, 0, 0};
                    }
                    for (const std::size_t i : {0, 1, 2, 1, 2, 3}) out_.vertices.push_back(q[i]);
                }
                close(d);
                if (!d.count) continue;
                const bool person = (k.flags & kPeople) != 0;
                if (k.flags & kMainView) (person ? out.people : out.glows).push_back(d);
                if (k.flags & kMirror) (person ? out.mirrored.people : out.mirrored.glows).push_back(d);
                if (k.flags & kReflection) (person ? out.reflected.people : out.reflected.glows).push_back(d);
            }
        }
        return true;
    }

    CourseDraw look(const Tile& tile, bool blended, u64 alpha, u64 test) const
    {
        CourseDraw d;
        d.tile = tile.index;
        d.first = static_cast<u32>(out_.vertices.size());
        if (blended)
            switch (alpha & 0xFF) {
            case 0x44: d.blend = CourseBlend::Mix; break;
            case 0x48: d.blend = CourseBlend::Add; break;
            case 0x42: d.blend = CourseBlend::Subtract; break;
            default: break;
            }
        d.cut_out = test == kCutOutTest;
        d.writes_depth = test != kNoDepthTest;
        return d;
    }
    void close(CourseDraw& d) const { d.count = static_cast<u32>(out_.vertices.size()) - d.first; }

    Tile tile_for(int set, u16 picture, u64 clamp)
    {
        if (set > 3 || !sets_[static_cast<std::size_t>(set)] || picture >= sets_[static_cast<std::size_t>(set)]->pictures.size()) return {};
        const auto [it, fresh] = tiles_.try_emplace(TileKey{set, picture, clamp});
        if (fresh) it->second = cut_tile(sets_[static_cast<std::size_t>(set)]->pictures[picture], clamp);
        return it->second;
    }

    Tile cut_tile(const Tim2Picture& p, u64 clamp)
    {
        const int whole_w = 1 << (p.gs_tex0 >> 26 & 15), whole_h = 1 << (p.gs_tex0 >> 30 & 15);
        const Axis u = clamp_axis(clamp, false, whole_w), v = clamp_axis(clamp, true, whole_h);
        CourseTile t;
        t.width = static_cast<u32>(u.size);
        t.height = static_cast<u32>(v.size);
        t.repeat_u = u.repeat;
        t.repeat_v = v.repeat;
        t.rgba.resize(std::size_t{t.width} * t.height * 4);
        const auto texel = [](const Axis& a, int i) { return a.region ? (i & a.mask) | a.fix : a.from + i; };
        for (int y = 0; y < v.size; ++y)
            for (int x = 0; x < u.size; ++x) {
                const int sx = texel(u, x) - p.gs_x, sy = texel(v, y) - p.gs_y;
                if (sx < 0 || sy < 0 || sx >= static_cast<int>(p.width) || sy >= static_cast<int>(p.height)) continue;
                const auto from = p.rgba.begin() + (std::ptrdiff_t{sy} * p.width + sx) * 4;
                std::copy(from, from + 4, t.rgba.begin() + (std::ptrdiff_t{y} * u.size + x) * 4);
            }
        out_.tiles.push_back(std::move(t));
        return {static_cast<int>(out_.tiles.size()) - 1, static_cast<float>(whole_w) / static_cast<float>(u.size),
                static_cast<float>(whole_h) / static_cast<float>(v.size), -static_cast<float>(u.from) / static_cast<float>(u.size),
                -static_cast<float>(v.from) / static_cast<float>(v.size)};
    }

    const Vfs& vfs_;
    CourseScene& out_;
    std::array<std::optional<Tim2File>, 4> sets_; // the course's two, the group's two
    std::map<TileKey, Tile> tiles_;
};

bool load_beam(const Vfs& vfs, CourseScene& scene, std::string* error)
{
    const auto file = vfs.load(kBeamEntry, error);
    auto pictures = file ? decode_tim2(*file, error) : std::nullopt;
    if (!pictures || pictures->pictures.empty()) return false;
    Tim2Picture& p = pictures->pictures[0];
    scene.beam = {p.width, p.height, false, false, std::move(p.rgba)};
    return true;
}

bool load_effects(const Vfs& vfs, CourseScene& scene, std::string* error)
{
    const auto file = vfs.load(kEffectsEntry, error);
    auto pictures = file ? decode_tim2(*file, error) : std::nullopt;
    if (!pictures || pictures->pictures.size() <= kTyrePictures.back()) return false;
    scene.effects.assign(pictures->pictures.size(), -1);
    for (const std::size_t i : kTyrePictures) {
        Tim2Picture& p = pictures->pictures[i];
        scene.effects[i] = static_cast<int>(scene.tiles.size());
        scene.tiles.push_back({p.width, p.height, false, false, std::move(p.rgba)});
    }
    return true;
}

std::vector<ChunkGround> ground_of(const CourseScene& scene, const CourseScene::Group& group)
{
    std::vector<ChunkGround> out;
    for (const VisibilitySlot& s : group.visibility.slots) {
        std::array<double, 4> sum{}; // many small areas
        for (const auto* draws : {&group.early, &group.late})
            for (const CourseDraw& d : *draws) {
                if (d.slot != s.slot || !d.one_sided || d.cut_out || d.blend != CourseBlend::Opaque) continue;
                for (u32 i = 0; i + 2 < d.count; i += 3) {
                    const CourseVertex& v = scene.vertices[d.first + i];
                    for (std::size_t c = 0; c < 3; ++c) {
                        const std::size_t e = (c + 1) % 3, f = (c + 2) % 3;
                        const float area = (v.a[e] * v.b[f] - v.a[f] * v.b[e]) / 2;
                        sum[c] += double{area};
                        sum[3] += double{area * (v.pos[c] - s.box.centre[c])};
                    }
                }
            }
        out.push_back({{static_cast<float>(sum[0]), static_cast<float>(sum[1]), static_cast<float>(sum[2])}, static_cast<float>(sum[3])});
    }
    return out;
}

} // namespace

std::optional<CourseScene> build_course_scene(const Vfs& vfs, const ExeImage& exe, int course, int variant, const CourseThings& things,
                                              std::string* error)
{
    const auto v = load_course_variant(exe, course, variant, error);
    const auto air = load_course_atmosphere(exe, course, variant, error);
    if (!v || !air) return std::nullopt;
    CourseScene scene;
    scene.atmosphere = *air;
    if (!Builder(vfs, scene).load(*v, things, error) || !load_beam(vfs, scene, error) || !load_effects(vfs, scene, error)) return std::nullopt;
    for (auto& group : scene.groups) group.ground = ground_of(scene, group);
    return scene;
}

std::optional<CourseScene> build_lot_scene(const Vfs& vfs, const ParkingLot& lot, std::string* error)
{
    CourseScene scene;
    scene.atmosphere = lot.air;
    if (!Builder(vfs, scene).load(lot, error) || !load_beam(vfs, scene, error)) return std::nullopt;
    return scene;
}

} // namespace txrd2r
