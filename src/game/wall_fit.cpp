#include "game/wall_fit.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <unordered_map>

namespace txrd2r {

namespace {

using i64 = std::int64_t;

constexpr float kUnit = 1024; // to a metre
constexpr std::size_t kMostPoints = 12;
constexpr float kBand = 0.6f; // of the body, m from its lowest place: bumpers, sills and wings, not the mirrors

// Of the walls, in units:
constexpr i64 kSpace = 20;                 // left before what is seen
constexpr i64 kFarthest = 614;             // that a wall is moved
constexpr i64 kBefore = 1536, kBehind = 2048; // where the scenery is looked for, from the wall
constexpr i64 kStep = 512;                 // between two looks along a wall
constexpr i64 kRoadStep = 64, kOverRoad = 80; // a wheel's middle is at least that much further in than the body
constexpr i64 kRise = 40;                  // a wall comes back in by no more than one in so many
constexpr i64 kCell = 8192, kLargest = 256 * 1024;
constexpr std::array<i64, 6> kHeights{205, 358, 512, 666, 819, 1024}; // over the wall's foot

struct Spot { i64 x = 0, y = 0, z = 0; };

i64 whole(float metres) { return std::llround(metres * kUnit); }
Spot whole(const Vec3& p) { return {whole(p[0]), whole(p[1]), whole(p[2])}; }

i64 turn(const Spot& a, const Spot& b, const Spot& c) // twice the area of a, b, c seen from above
{
    return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
}

// The scenery's solid triangles, by the squares of ground they are over.
class Solids {
public:
    explicit Solids(const CourseScene& scene)
    {
        const auto add = [&](const std::vector<CourseDraw>& draws) {
            for (const CourseDraw& d : draws) {
                if (d.blend != CourseBlend::Opaque && !d.cut_out) continue;
                for (u32 i = d.first; i + 2 < d.first + d.count; i += 3)
                    put({whole(scene.vertices[i].pos), whole(scene.vertices[i + 1].pos), whole(scene.vertices[i + 2].pos)});
            }
        };
        for (const auto& g : scene.groups) {
            add(g.early);
            add(g.late);
        }
        for (const auto& m : scene.models) add(m.meshes);
    }

    // How far from `at` along the level way `way` (`size` long) the first of them is met, not before −kBefore; kNothing: none.
    static constexpr i64 kNothing = std::numeric_limits<i64>::max();
    i64 first(const Spot& at, const Spot& way, double size) const
    {
        i64 best = kNothing;
        for (i64 cx = square(at.x - kBehind); cx <= square(at.x + kBehind); ++cx)
            for (i64 cz = square(at.z - kBehind); cz <= square(at.z + kBehind); ++cz) {
                const auto found = squares_.find(key(cx, cz));
                if (found == squares_.end()) continue;
                for (const u32 i : found->second) {
                    const i64 s = meet(triangles_[i], at, way, size);
                    if (s >= -kBefore && s <= kBehind) best = std::min(best, s);
                }
            }
        return best;
    }

private:
    using Triangle = std::array<Spot, 3>;

    static i64 square(i64 v) { return v >= 0 ? v / kCell : -((-v + kCell - 1) / kCell); }
    static i64 key(i64 x, i64 z) { return x * 1000003 + z; }

    void put(const Triangle& t)
    {
        const auto [x0, x1] = std::minmax({t[0].x, t[1].x, t[2].x});
        const auto [z0, z1] = std::minmax({t[0].z, t[1].z, t[2].z});
        if (x1 - x0 > kLargest || z1 - z0 > kLargest) return;
        triangles_.push_back(t);
        for (i64 cx = square(x0); cx <= square(x1); ++cx)
            for (i64 cz = square(z0); cz <= square(z1); ++cz)
                squares_[key(cx, cz)].push_back(static_cast<u32>(triangles_.size() - 1));
    }

    static i64 meet(const Triangle& t, const Spot& at, const Spot& way, double size)
    {
        if (std::min({t[0].y, t[1].y, t[2].y}) > at.y || std::max({t[0].y, t[1].y, t[2].y}) < at.y) return kNothing;
        const Spot e{t[1].x - t[0].x, t[1].y - t[0].y, t[1].z - t[0].z}, f{t[2].x - t[0].x, t[2].y - t[0].y, t[2].z - t[0].z};
        const Spot from{at.x - t[0].x, at.y - t[0].y, at.z - t[0].z};
        const Spot p{-way.z * f.y, way.z * f.x - way.x * f.z, way.x * f.y}; // way × f
        i64 all = e.x * p.x + e.y * p.y + e.z * p.z;
        if (all == 0) return kNothing;
        const i64 sign = all < 0 ? -1 : 1;
        all *= sign;
        const i64 u = sign * (from.x * p.x + from.y * p.y + from.z * p.z);
        if (u < 0 || u > all) return kNothing;
        const Spot q{from.y * e.z - from.z * e.y, from.z * e.x - from.x * e.z, from.x * e.y - from.y * e.x}; // from × e
        const i64 v = sign * (way.x * q.x + way.z * q.z);
        if (v < 0 || u + v > all) return kNothing;
        const double share = static_cast<double>(sign * (f.x * q.x + f.y * q.y + f.z * q.z)) / static_cast<double>(all);
        const double far = share * size;
        return std::fabs(far) > 1e9 ? kNothing : static_cast<i64>(std::floor(far));
    }

    std::vector<Triangle> triangles_;
    std::unordered_map<i64, std::vector<u32>> squares_;
};

bool has_road(const RoadArea& area, std::size_t block, const Spot& p)
{
    const std::size_t end = std::min(block + 2, area.blocks.size());
    for (std::size_t b = block > 0 ? block - 1 : 0; b < end; ++b)
        for (std::size_t i = 0; i < area.blocks[b].face_count; ++i) {
            const RoadFace& f = area.faces.at(area.blocks[b].first_face + i);
            const std::size_t n = f.vertex[3] == 0xFFFF ? 3 : 4;
            bool inside = true;
            for (std::size_t k = 0; k < n && inside; ++k)
                inside = turn(whole(area.vertices.at(f.vertex[k])), whole(area.vertices.at(f.vertex[(k + 1) % n])), p) >= -1024;
            if (inside) return true;
        }
    return false;
}

} // namespace

physics::BodyOutline body_outline(const CarScene& car)
{
    std::vector<Vec3> body;
    float lowest = std::numeric_limits<float>::max();
    for (const SceneTri& t : car.tris) {
        if (t.part != kBodyPart || t.lamp != kNoLamp || t.over || t.no_mirror) continue;
        for (const auto& p : t.pos) {
            body.push_back({p[0], p[1], p[2]});
            lowest = std::min(lowest, p[1]);
        }
    }
    const float top = lowest + kBand;
    std::vector<Spot> points;
    for (const Vec3& p : body)
        if (p[1] <= top) points.push_back({whole(p[0]), 0, whole(p[2])});
    const auto before = [](const Spot& a, const Spot& b) { return a.x != b.x ? a.x < b.x : a.z < b.z; };
    std::ranges::sort(points, before);
    std::vector<Spot> ring; // round the outside, one half and then the other
    for (int half = 0; half < 2; ++half) {
        const std::size_t first = ring.size();
        for (const Spot& p : points) {
            while (ring.size() >= first + 2 && turn(ring[ring.size() - 2], ring.back(), p) <= 0) ring.pop_back();
            ring.push_back(p);
        }
        if (!ring.empty()) ring.pop_back();
        std::ranges::reverse(points);
    }
    if (ring.size() < 3) return {};
    while (ring.size() > kMostPoints) { // without the corner that takes the least away
        std::size_t least = 0;
        i64 size = std::numeric_limits<i64>::max();
        for (std::size_t i = 0; i < ring.size(); ++i) {
            const i64 s = turn(ring[(i + ring.size() - 1) % ring.size()], ring[i], ring[(i + 1) % ring.size()]);
            if (s < size) {
                size = s;
                least = i;
            }
        }
        ring.erase(ring.begin() + static_cast<std::ptrdiff_t>(least));
    }
    physics::BodyOutline out;
    out.height = static_cast<float>(whole(top - kBand / 2)) / kUnit;
    for (const Spot& p : ring) out.points.push_back({static_cast<float>(p.x) / kUnit, static_cast<float>(p.z) / kUnit});
    return out;
}

void let_walls_out(CourseGround& ground, const CourseScene& scene)
{
    struct End {
        i64 room = kFarthest;       // how far it may go
        std::vector<Spot> ways;     // out of each of its walls, kUnit long
    };
    struct Side { End *a, *b; i64 size; };
    const Solids solids(scene);
    std::map<Vec3, End> ends; // walls of different areas meet in the same place
    std::vector<Side> sides;
    for (const RoadArea& area : ground.road())
        for (std::size_t b = 0; b < area.blocks.size(); ++b)
            for (std::size_t i = 0; i < area.blocks[b].wall_count; ++i) {
                const RoadWall& w = area.walls.at(area.blocks[b].first_wall + i);
                if (w.id != 0) continue;
                const Vec3 &one = area.vertices.at(w.a), &two = area.vertices.at(w.b);
                const Spot from = whole(one), to = whole(two), out{to.z - from.z, 0, from.x - to.x};
                const i64 squared = out.x * out.x + out.z * out.z;
                if (squared == 0) continue;
                const double size = std::sqrt(static_cast<double>(squared));
                const i64 length = static_cast<i64>(size), looks = length / kStep + 1;
                i64 room = kFarthest;
                for (i64 k = 0; k < looks && room > 0; ++k) {
                    const auto part = [&](i64 p, i64 q) { return p + (q - p) * (2 * k + 1) / (2 * looks); };
                    Spot at{part(from.x, to.x), 0, part(from.z, to.z)};
                    const i64 foot = part(from.y, to.y);
                    i64 seen = Solids::kNothing;
                    for (const i64 h : kHeights) {
                        at.y = foot + h;
                        seen = std::min(seen, solids.first(at, out, size));
                    }
                    if (seen == Solids::kNothing) seen = 0; // nothing there to go to
                    room = std::clamp<i64>(seen - kSpace, 0, room);
                    i64 road = 0;
                    while (road + kOverRoad < room) {
                        const double share = static_cast<double>(road + kRoadStep) / size;
                        const double x = share * static_cast<double>(out.x), z = share * static_cast<double>(out.z);
                        if (!has_road(area, b, {at.x + std::llround(x), 0, at.z + std::llround(z)})) break;
                        road += kRoadStep;
                    }
                    room = std::min(room, road + kOverRoad);
                }
                const Spot way{std::llround(static_cast<double>(out.x * 1024) / size), 0, std::llround(static_cast<double>(out.z * 1024) / size)};
                End &a = ends[one], &c = ends[two];
                for (End* e : {&a, &c}) {
                    e->room = std::min(e->room, room);
                    e->ways.push_back(way);
                }
                sides.push_back({&a, &c, length});
            }

    std::map<const End*, Spot> mean;
    for (auto& [place, e] : ends) {
        Spot sum;
        for (const Spot& w : e.ways) {
            sum.x += w.x;
            sum.z += w.z;
        }
        const i64 size = sum.x * sum.x + sum.z * sum.z;
        for (const Spot& w : e.ways) // a wall with two faces, or a sharp corner, stays
            if (const i64 along = sum.x * w.x + sum.z * w.z; along <= 0 || 2 * (along >> 10) * (along >> 10) < size) e.room = 0;
        mean[&e] = sum;
    }
    for (bool changed = true; changed;) {
        changed = false;
        for (const Side& s : sides)
            for (const auto& [e, other] : {std::pair{s.a, s.b}, std::pair{s.b, s.a}})
                if (const i64 most = other->room + s.size / kRise; e->room > most) {
                    e->room = most;
                    changed = true;
                }
    }

    std::vector<std::vector<Vec3>> moved;
    for (const RoadArea& area : ground.road()) {
        std::vector<Vec3> points = area.vertices;
        for (Vec3& p : points) {
            const auto found = ends.find(p);
            if (found == ends.end() || found->second.room == 0) continue;
            const Spot& way = mean[&found->second];
            const double size = std::sqrt(static_cast<double>(way.x * way.x + way.z * way.z));
            const auto by = [&](i64 part) { return static_cast<float>(std::llround(static_cast<double>(part * found->second.room) / size)) / kUnit; };
            const float x = by(way.x), z = by(way.z);
            p[0] += x;
            p[2] += z;
        }
        moved.push_back(std::move(points));
    }
    ground.set_wall_ends(std::move(moved));
}

} // namespace txrd2r
