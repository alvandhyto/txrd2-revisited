#include "game/course_ground.hpp"

#include <algorithm>
#include <utility>

namespace txrd2r {

using ee::Real;
using physics::Ground;
using Point = physics::Vec3;

namespace {

constexpr std::array<int, 4> kNear{1, -1, 2, -2}; // 0x3D5CA0
constexpr int kOverlay = 4;                       // a kind that lies on top of another face
constexpr u16 kNone = 0xFFFF;

int corners(const std::array<u16, 4>& points) { return points[3] == kNone ? 3 : 4; }

// How far p is to the outer side of the edge from a to b, times the edge's length. Only x and z.
Real outside(Real ax, Real az, Real bx, Real bz) { return az * bx - ax * bz; }
constexpr float kEdge = 0.00100000005f;

} // namespace

CourseGround::CourseGround(std::vector<RoadArea> road, std::uint32_t zones) : road_(std::move(road)), zones_(zones) {}

void CourseGround::close_gate(int id)
{
    for (RoadArea& a : road_)
        for (RoadWall& w : a.walls)
            if (w.id != 0 && (w.id & 0x7FFF) == id) w.id = 0;
}

int CourseGround::kind_of(int s) const
{
    if (s < 8) return s;
    if (s == 15) return 8;
    if (s >= 37) return 0;
    struct Row { int first, kind; };
    constexpr std::array<Row, 4> rows{{{30, 4}, {23, 6}, {16, 5}, {8, 0}}};
    for (const Row& r : rows)
        if (s >= r.first) return (zones_ & 2u << (s - r.first)) != 0 ? 8 : r.kind;
    return 0;
}

bool CourseGround::has_block(int a, int block) const
{
    return a >= 0 && a < static_cast<int>(road_.size()) && block >= 0 && block < static_cast<int>(area(a).blocks.size());
}

bool CourseGround::over_block(int a, int block, const Point& p) const
{
    if (!has_block(a, block)) return false;
    const RoadArea& r = area(a);
    const RoadBlock& b = r.blocks[static_cast<std::size_t>(block)];
    const Real high = 1000.0f, low = -1000.0f, reach = 250.0f;
    if (!(p.y <= high + Real(b.height)) || p.y < low + Real(b.height)) return false;
    const int n = corners(b.outline);
    std::array<Real, 4> x, z;
    Real mx = 0.0f, mz = 0.0f;
    for (int i = 0; i < n; ++i) {
        const auto k = static_cast<std::size_t>(i);
        x[k] = r.outline[b.outline[k]][0];
        z[k] = r.outline[b.outline[k]][1];
        mx += x[k];
        mz += z[k];
    }
    const Real count = static_cast<float>(n), dx = ee::abs(mx / count - p.x), dz = ee::abs(mz / count - p.z);
    if (!(dx <= reach) || !(dz <= reach) || !(dz * dz + dx * dx <= Real(62500.0f))) return false;
    for (int i = 0; i < n; ++i) {
        const auto k = static_cast<std::size_t>(i), l = static_cast<std::size_t>((i + 1) % n);
        if (!(outside(x[k] - p.x, z[k] - p.z, x[l] - p.x, z[l] - p.z) <= Real(kEdge))) return false;
    }
    return true;
}

bool CourseGround::near_area(int a, const Point& p) const
{
    const RoadArea& r = area(a);
    const Real margin = 10.0f, reach = r.reach, middle = r.middle;
    return !(p.x < Real(r.min_x) - margin) && p.x <= margin + Real(r.max_x) && !(p.y < middle - reach - margin)
        && p.y <= margin + (middle + reach) && !(p.z < Real(r.min_z) - margin) && p.z <= margin + Real(r.max_z);
}

int CourseGround::block_near(int a, int block, const Point& p) const
{
    const int count = static_cast<int>(area(a).blocks.size());
    const int first = block == -1 ? 0 : std::max(block - 4, 0), end = block == -1 ? count : std::min(block + 4, count);
    for (int i = first; i < end; ++i)
        if (over_block(a, i, p)) return i;
    return -1;
}

int CourseGround::nearest_block(int a, const Point& p, Real& best) const
{
    const RoadArea& r = area(a);
    int nearest = -1;
    for (std::size_t i = 0; i < r.blocks.size(); ++i) {
        const RoadBlock& b = r.blocks[i];
        if (!(p.y <= Real(1000.0f) + Real(b.height)) || p.y < Real(-1000.0f) + Real(b.height)) continue;
        const int n = corners(b.outline);
        Real mx = 0.0f, mz = 0.0f;
        for (int k = 0; k < n; ++k) {
            mx += r.outline[b.outline[static_cast<std::size_t>(k)]][0];
            mz += r.outline[b.outline[static_cast<std::size_t>(k)]][1];
        }
        const Real count = static_cast<float>(n), dx = mx / count - p.x, dz = mz / count - p.z;
        const Real apart = dz * dz + dx * dx;
        if (!(apart <= Real(62500.0f))) continue;
        if (!(best <= apart)) {
            best = apart;
            nearest = static_cast<int>(i);
        }
        if (over_block(a, static_cast<int>(i), p)) {
            best = 0.0f;
            return static_cast<int>(i);
        }
    }
    return nearest;
}

// The place is past an end of the area's row of blocks: look around that end, then where the row goes on, then around
// the end of that one.
void CourseGround::leave_row(RoadTracker& t, const Point& p, bool& found) const
{
    const auto count = [this](int a) { return static_cast<int>(area(a).blocks.size()); };
    int a = t.area, block = t.block;
    const auto take = [&](int b) {
        if (b == -1) return;
        block = b;
        found = true;
    };
    int seen = block_near(a, block < 0 ? 0 : block, p);
    take(seen);
    if (block < 0 || block >= count(a))
        for (const RoadLink& l : area(t.area).links) {
            if (l.from == -1) continue;
            seen = block_near(l.area, l.block, p);
            if (seen == -1) continue;
            a = l.area;
            take(seen);
            break;
        }
    if (block < 0)
        take(block_near(a, count(a) - 1, p));
    else if (block >= count(a))
        take(block_near(a, 0, p));
    t.area = a;
    t.block = block < 0 || block >= count(a) ? 0 : block;
}

bool CourseGround::search_everywhere(RoadTracker& t, const Point& p) const
{
    const auto try_area = [&](int a) {
        if (!near_area(a, p)) return false;
        const int b = block_near(a, -1, p);
        if (b == -1) return false;
        t.area = a;
        t.block = b;
        return true;
    };
    if (t.area != -1)
        for (const RoadLink& l : area(t.area).links)
            if (l.from != -1 && try_area(l.area)) return true;
    for (int a = 0; a < static_cast<int>(road_.size()); ++a)
        if (try_area(a)) return true;
    return false;
}

void CourseGround::take_nearest(RoadTracker& t, const Point& p) const
{
    Real best = 1000000.0f;
    for (int a = 0; a < static_cast<int>(road_.size()) && !(best == Real(0.0f)); ++a) {
        if (!near_area(a, p)) continue;
        const int b = nearest_block(a, p, best);
        if (b == -1) continue;
        t.area = a;
        t.block = b;
    }
}

void CourseGround::find_block(RoadTracker& t, const Point& p) const
{
    if (t.area == -1) {
        search_everywhere(t, p);
        return;
    }
    const int a = t.area, count = static_cast<int>(area(a).blocks.size());
    if (count == 0 || over_block(a, t.block, p)) return;

    // Up to three blocks on and back, nearest first; from the second they go round from one end of the row to the other.
    const int next = t.block + 1, back = t.block - 1;
    const int next2 = (next + 1) % count, back2 = (back + count - 1) % count;
    for (const int b : {next, back, next2, back2, (next2 + 1) % count, (back2 + count - 1) % count})
        if (over_block(a, b, p)) {
            t.block = b;
            return;
        }
    bool found = false;
    if (next >= count || back <= 0) {
        t.block = next >= count ? next : back;
        leave_row(t, p, found);
    } else {
        for (const RoadLink& l : area(a).links)
            if (l.from != -1 && over_block(l.area, l.block, p)) {
                t.area = l.area;
                t.block = l.block;
                return;
            }
    }
    if (found) return;
    if (t.area != -1)
        for (const RoadLink& l : area(t.area).links) {
            if (l.from == -1) continue;
            int b = block_near(l.area, l.block, p);
            if (b == -1) b = block_near(l.area, -1, p);
            if (b == -1) continue;
            t.area = l.area;
            t.block = b;
            break;
        }
    if (t.block == -1 && !search_everywhere(t, p)) take_nearest(t, p);
}

int CourseGround::face_in(int a, int block, const Point& p, bool pass_by_overlays) const
{
    if (!has_block(a, block)) return -1;
    const RoadArea& r = area(a);
    const RoadBlock& b = r.blocks[static_cast<std::size_t>(block)];
    for (int i = 0; i < b.face_count; ++i) {
        const int index = b.first_face + i;
        const RoadFace& f = r.faces[static_cast<std::size_t>(index)];
        if (pass_by_overlays && kind_of(f.surface) == kOverlay) continue;
        const int n = corners(f.vertex);
        std::array<Real, 4> x, z;
        for (int k = 0; k < n; ++k) {
            const auto& v = r.vertices[f.vertex[static_cast<std::size_t>(k)]];
            x[static_cast<std::size_t>(k)] = Real(v[0]) - p.x;
            z[static_cast<std::size_t>(k)] = Real(v[2]) - p.z;
        }
        bool inside = true;
        for (int k = 0; k < n && inside; ++k) {
            const auto j = static_cast<std::size_t>(k), l = static_cast<std::size_t>((k + 1) % n);
            inside = outside(x[j], z[j], x[l], z[l]) <= Real(kEdge);
        }
        if (inside) return index;
    }
    return -1;
}

CourseGround::Face CourseGround::find_face(const RoadTracker& t, const Point& p) const
{
    if (t.area == -1 || t.block == -1) return {};
    int a = t.area;
    const auto count = [this](int i) { return static_cast<int>(area(i).blocks.size()); };
    if (const int f = face_in(a, t.block, p, false); f != -1) return {a, t.block, f};
    for (const int step : kNear) {
        const int b = (count(a) + t.block + step) % count(a);
        if (const int f = face_in(a, b, p, false); f != -1) return {a, b, f};
    }
    for (const RoadLink& l : area(a).links)
        if (l.from != -1 && l.from == t.block)
            if (const int f = face_in(l.area, l.block, p, false); f != -1) return {l.area, l.block, f};
    // The last look does not stop at a find: it goes on with the links of the area it found.
    Face found;
    for (std::size_t i = 0; i < area(a).links.size(); ++i) {
        const RoadLink l = area(a).links[i];
        if (l.from == -1 || l.from != t.block) continue;
        for (const int step : kNear) {
            if (!has_block(l.area, l.block + step)) continue;
            found.face = face_in(l.area, l.block + step, p, false);
            if (found.face == -1) continue;
            a = l.area;
            found.area = a;
            found.block = l.block + step;
            break;
        }
    }
    return found.face == -1 ? Face{} : found;
}

Point CourseGround::vertex(int a, int i) const
{
    const auto& v = area(a).vertices[static_cast<std::size_t>(i)];
    return {v[0], v[1], v[2]};
}

Point CourseGround::face_normal(int a, const RoadFace& f, int i, int j, int k) const
{
    const auto corner = [&](int n) { return vertex(a, f.vertex[static_cast<std::size_t>(n)]); };
    const Point u = corner(i), v = corner(j), w = corner(k);
    Point n = physics::cross({w.x - v.x, w.y - v.y, w.z - v.z}, {v.x - u.x, v.y - u.y, v.z - u.z});
    physics::normalize(n);
    return n;
}

namespace {
// How much higher the plane through a corner is under the place `x`, `z` before that corner. z comes first in the sum.
Real rise(const Point& n, Real x, Real z) { return (z * n.z + x * n.x) / n.y; }
} // namespace

// A face of four corners is two pairs of triangles, one for each diagonal; the height is the mean of the two triangles
// the place is in. (0x190F40)
Real CourseGround::smooth_height(int a, const RoadFace& f, const Point& p, Point& normal) const
{
    std::array<Point, 4> v;
    std::array<Real, 4> x, z;
    for (std::size_t i = 0; i < 4; ++i) {
        v[i] = vertex(a, f.vertex[i]);
        x[i] = v[i].x - p.x;
        z[i] = v[i].z - p.z;
    }
    const Real zero = 0.0f;
    const bool past02 = outside(x[0], z[0], x[2], z[2]) <= zero;
    const Point one = past02 ? face_normal(a, f, 0, 2, 3) : face_normal(a, f, 0, 1, 2);
    const Real first = v[0].y + rise(one, x[0], z[0]);
    const bool past13 = outside(x[1], z[1], x[3], z[3]) <= zero;
    const Point two = past13 ? face_normal(a, f, 0, 1, 3) : face_normal(a, f, 1, 2, 3);
    const std::size_t c = past13 ? 0 : 1;
    normal = (one + two) * Real(0.5f);
    physics::normalize(normal);
    return (first + (v[c].y + rise(two, x[c], z[c]))) / Real(2.0f);
}

Point CourseGround::colour_at(int a, const RoadFace& f, const Point& p) const
{
    std::array<int, 3> pick{0, 1, 2};
    if (corners(f.vertex) == 4) {
        const Point v0 = vertex(a, f.vertex[0]), v2 = vertex(a, f.vertex[2]);
        if ((p.z - v2.z) * (v0.x - v2.x) - (p.x - v2.x) * (v0.z - v2.z) < Real(0.0f)) pick = {2, 3, 0};
    }
    std::array<Point, 3> v, c;
    for (std::size_t i = 0; i < 3; ++i) {
        const u16 index = f.vertex[static_cast<std::size_t>(pick[i])];
        v[i] = vertex(a, index);
        v[i].y = 0.0f;
        const int bits = area(a).colours[index];
        const auto five = [bits](int shift) { return Real(static_cast<float>((bits >> shift & 31) << 3)); };
        c[i] = {five(10), five(5), five(0)};
    }
    const Point u = v[0] - v[2], w = v[0] - v[1];
    const Real over = Real(-1.0f) / (w.z * u.x - w.x * u.z), z = p.z - v[2].z, x = p.x - v[2].x;
    const Point second = (c[0] - c[1]) * (over * (x * u.z - z * u.x)), first = (c[0] - c[2]) * (over * (x * w.z - z * w.x));
    return ((second - first) + c[2]) * Real(0.00403225794f);
}

int CourseGround::settle(Point& p, const RoadTracker& t, Point* colour, Point* normal) const
{
    if (colour) *colour = {};
    if (normal) *normal = {0.0f, 1.0f, 0.0f};
    Face at = find_face(t, p);
    if (at.face == -1) return kNoFace;

    const RoadArea& r = area(at.area);
    const int kind = kind_of(r.faces[static_cast<std::size_t>(at.face)].surface);
    // An overlay's height is the road's under it, if there is a road.
    bool on_road = true;
    if (kind == kOverlay) {
        int under = face_in(at.area, at.block, p, true);
        for (std::size_t i = 0; i < kNear.size() && under == -1; ++i)
            under = face_in(at.area, at.block + kNear[i], p, true);
        on_road = under != -1;
        if (on_road) at.face = under;
    }

    const RoadFace& f = r.faces[static_cast<std::size_t>(at.face)];
    Point up;
    Real height;
    if (corners(f.vertex) == 4 && (f.flags & 1) != 0) {
        height = smooth_height(at.area, f, p, up);
    } else {
        up = face_normal(at.area, f, 0, 1, 2);
        const Point v = vertex(at.area, f.vertex[0]);
        height = v.y + ((up.z / up.y) * (v.z - p.z) + (up.x / up.y) * (v.x - p.x));
    }
    height += 0.0500000007f;
    if (!on_road) height += -0.0199999996f;
    if (!(ee::abs(p.y - height) < Real(100.0f))) return kTooFar;
    p.y = height;
    if (colour) *colour = colour_at(at.area, f, p);
    if (normal) {
        *normal = up;
        physics::normalize(*normal);
    }
    return kind;
}

void CourseGround::follow(RoadTracker& t) const
{
    find_block(t, t.place);
    const Real before = t.place.y;
    t.place.y = before + Real(0.5f);
    if (settle(t.place, t, &t.colour, &t.normal) < 0) t.place.y = before;
}

Ground CourseGround::probe(const Point& place, RoadTracker* t) const
{
    const Point level{0.0f, 1.0f, 0.0f};
    if (!t) return {place.y, level, 0, 0};
    Point at = place;
    at.y += 0.5f;
    int kind = 0;
    if (t->place.x == place.x && t->place.z == place.z) {
        at.y = t->place.y;
        kind = t->surface;
    } else {
        t->place = at;
        kind = settle(at, *t, nullptr, &t->normal);
    }
    if (kind < 0) {
        t->place = place;
        return {0.0f, level, 0, 0};
    }
    t->surface = kind;
    if (kind == kOverlay) at.y += 0.00499999989f;
    return {place.y - at.y, t->normal, static_cast<std::uint8_t>(kind), 0};
}

int CourseGround::block_under(int a, const Point& place) const
{
    if (a < 0 || a >= static_cast<int>(road_.size())) return -1;
    const int count = static_cast<int>(area(a).blocks.size());
    for (int b = 0; b < count; ++b)
        if (face_in(a, b, place, false) != -1) return b;
    return -1;
}

void CarFooting::start(physics::Car& car, int area)
{
    RoadTracker first;
    first.block = ground_->block_under(area, car.body.origin);
    first.area = first.block == -1 ? -1 : area; // −1: looked for everywhere
    first.place = car.body.origin;
    follow(first);
    begin(car, first);
}

void CarFooting::start(physics::Car& car, const StartPlace& start)
{
    if (!line_ || line_->segments() == 0) return;
    const CourseLine& line = *line_;
    const bool rolling_in = !(start.from_end == Real(0.0f)); // placed by its distance from the end
    const int number = line.number_of(start.at);
    const CoursePlace here = line.place_of(number);
    const auto across = [&](Across where, float further = 0.0f) {
        return rolling_in ? line.point_from_end(start.from_end + Real(further), where) : line.point(here, where);
    };

    RoadTracker first; // 0x192A80
    first.line = start.at;
    first.place = line.point(line.within(start.at), Across::Centre);
    if (const auto& areas = line.areas(); here.area == start.at.area && here.segment == start.at.segment) {
        const LineSegment& s = areas[static_cast<std::size_t>(here.area)].segments[static_cast<std::size_t>(here.segment)];
        first.area = static_cast<std::int16_t>(s.road_area);
        first.block = static_cast<std::int16_t>(s.road_block);
    }
    follow(first);
    if (rolling_in) first.place = across(Across::Centre);

    const Point behind = rolling_in ? across(Across::Centre, 2.5f) : line.point(line.place_of(number - 1), Across::Centre);
    const Point ahead_of = rolling_in ? across(Across::Centre, -2.5f) : line.point(line.place_of(number + 1), Across::Centre);
    const Point a = across(Across::EdgeA), b = across(Across::EdgeB), centre = across(Across::Centre);
    Point ahead = start.up_line ? ahead_of - behind : behind - ahead_of;
    Point side = start.up_line ? b - a : a - b;
    Point up = physics::cross(side, ahead);
    side = physics::cross(ahead, up);
    for (Point* axis : {&ahead, &side, &up}) physics::normalize(*axis);
    physics::Mat4 frame = physics::identity();
    frame.set_row(0, ahead);
    frame.set_row(1, up);
    frame.set_row(2, side);
    car.body.set_turn(physics::turn_of(frame));
    car.body.set_velocity(ahead * start.speed * Real(1000.0f) * Real(0.000277777785f));
    Point at = first.place;
    at.y = Real(0.300000012f) + at.y;
    car.body.set_origin(at);

    struct Spot { bool to_a; float times; };
    static constexpr std::array<Spot, 9> spots{{{true, 0}, {true, 1}, {false, 1}, {true, 2}, {false, 2}, {true, 3}, {false, 3}, {false, 1}, {true, 1}}};
    if (start.spot == 9 || start.spot == 10) {
        at = car.body.origin + ((start.spot == 9 ? a : b) - centre) * Real(0.5f);
    } else if (start.spot > 0 && start.spot < 9) {
        const Spot& s = spots[static_cast<std::size_t>(start.spot)];
        Point way = (s.to_a ? a : b) - centre;
        physics::normalize(way);
        at = car.body.origin + way * Real(1.5f) * Real(s.times);
    }
    car.body.set_origin(at);
    car.read_body();
    first.place = car.body.origin;
    if (rolling_in) {
        const int block = ground_->block_under(first.area, first.place);
        if (block != -1) first.block = block;
        follow(first);
    }
    car.body.set_spin({});
    begin(car, first);
}

void CarFooting::begin(physics::Car& car, const RoadTracker& from)
{
    for (std::size_t i = 0; i < tracker.size(); ++i) {
        tracker[i] = from;
        (i < 4 ? car.wheel[i].hint : car.body_hint) = static_cast<std::uint32_t>(i + 1);
    }
    car.probe = [this](const Point& place, std::uint32_t hint) {
        Ground g = ground_->probe(place, hint == 0 ? nullptr : &tracker.at(hint - 1));
        g.hint = hint;
        return g;
    };
}

void CarFooting::fit_tyres(physics::Car& car, const std::vector<u8>& record, int weather, bool sure_footed)
{
    for (std::size_t i = 0; i < 2; ++i) {
        const std::size_t at = 0x29 + 4 * i;
        surfaces_[i] = tyre_surfaces(record.at(at), record.at(at + 1), weather, sure_footed);
        for (std::size_t k = 0; k < surfaces_[i].size(); ++k) car.surfaces[i][k] = &surfaces_[i][k];
    }
    car.wear_mode = 1;
}

void CarFooting::follow(const physics::Car& car)
{
    for (std::size_t i = 0; i < tracker.size(); ++i) {
        tracker[i].place = i < 4 ? car.wheel[i].mount : car.body.origin;
        follow(tracker[i]);
    }
}

void CarFooting::follow(RoadTracker& t) const
{
    ground_->follow(t);
    if (line_) line_->follow(t.line, t.place, t.line);
}

CarFooting::Surfaces tyre_surfaces(int tyre, int level, int weather, bool sure_footed)
{
    struct Range { float low, high; };
    // Per weather and per tyre, the grip on asphalt from the lowest level to the highest (0x397D80), and off it.
    static constexpr std::array<std::array<Range, 4>, 6> on{{
        {{{6, 10}, {8, 12}, {1, 5}, {0, 4}}}, {{{6, 3}, {4, 1}, {8, 12}, {0, 4}}}, {{{4, 1}, {2, 0}, {4, 7}, {8, 12}}},
        {{{9, 12}, {7, 9}, {8, 10}, {0, 4}}}, {{{6, 3}, {4, 1}, {8, 12}, {0, 4}}}, {{{4, 1}, {2, 0}, {4, 7}, {8, 12}}}}};
    static constexpr std::array<Range, 4> off{{{8, 12}, {3, 7}, {5, 9}, {5, 9}}}; // 0x397E40
    static constexpr std::array<std::array<float, 9>, 4> by_tyre{{                // 0x397E60
        {1.0f, 0.9f, 0.9f, 1.0f, 0.95f, 0.95f, 0.95f, 0.95f, 0.9f},
        {1.0f, 0.9f, 0.9f, 1.0f, 0.95f, 0.95f, 0.95f, 0.95f, 0.75f},
        {1.0f, 0.9f, 0.9f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 0.9f, 0.9f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f}}};
    static constexpr std::array<float, 6> by_weather{1.0f, 0.9f, 0.8f, 0.92f, 0.88f, 0.75f};                           // 0x397D60
    static constexpr std::array<float, 9> height{0, 0, 0, 0, -0.005f, 0, 0, 0, 0.05f};                                 // 0x3985B0
    static constexpr std::array<float, 9> bump{0.005f, 0.005f, 0.005f, 0.005f, 0.005f, 0.005f, 0.005f, 0.01f, 0.02f};  // 0x398550
    static constexpr std::array<float, 9> drag{0, 0, 0, 0, 0, 0, 0, 0, 0.0002f};                                       // 0x398580

    const auto t = static_cast<std::size_t>(std::clamp(tyre, 0, 3)), w = static_cast<std::size_t>(std::clamp(weather, 0, 5));
    const Real share = Real(static_cast<float>(level)) / Real(5.0f);
    const auto grip = [&](const Range& r) {
        return Real(0.800000012f) + Real(0.0399999991f) * (Real(r.low) + share * (Real(r.high) - Real(r.low)));
    };
    const Real hard = grip(on[w][t]), loose = grip(off[t]);
    CarFooting::Surfaces out;
    for (std::size_t k = 0; k < out.size(); ++k) {
        const bool off_road = k == 1 || k == 8;
        Real g = sure_footed ? hard * Real(by_tyre[t][0]) : (off_road ? loose : hard) * Real(by_tyre[t][k]);
        if (sure_footed && off_road) g = g * Real(0.949999988f);
        g = g * Real(by_weather[w]);
        out[k] = {height[k], bump[k], g, g * g, drag[k]};
    }
    return out;
}

} // namespace txrd2r
