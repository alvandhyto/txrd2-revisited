#include "game/course_walls.hpp"

#include <algorithm>

namespace txrd2r {

using ee::Real;
using physics::Box;
using physics::Contact;
using Point = physics::Vec3;

namespace {

constexpr std::size_t kMostContacts = 32, kMostWalls = 64;
constexpr float kZero = 0.0f, kOne = 1.0f, kHalf = 0.5f;

using Quad = std::array<Point, 4>; // low end a, high end a, high end b, low end b

// The vector unit's; the car's own step uses the main unit's.
Point vector_cross(const Point& a, const Point& b)
{
    const auto part = [](Real p, Real q, Real r, Real s) { return Real(ee::vector_add((p * q).v, -(r * s).v)); };
    return {part(a.y, b.z, b.y, a.z), part(a.z, b.x, b.z, a.x), part(a.x, b.y, b.x, a.y)};
}

struct Slab { Point axis; Real half; }; // one of a box's three directions
struct Room {                           // a box as the search uses it
    Point centre;
    std::array<Slab, 3> slab;
};
struct Span { Real low, high; };

Room room_of(const Box& b)
{
    Room r{b.centre, {}};
    for (std::size_t i = 0; i < 3; ++i)
        r.slab[i] = {b.side[i].normal, Real(kHalf) * (b.side[i].at + b.side[i + 3].at)};
    return r;
}

Span along(const Point& axis, const Room& r) // 0x196B70
{
    const auto reach = [&](std::size_t i) { return r.slab[i].half * ee::abs(dot(axis, r.slab[i].axis)); };
    const Real middle = dot(axis, r.centre), half = reach(1) + reach(0) + reach(2);
    return {middle - half, middle + half};
}

Span along(const Point& axis, const Quad& q) // 0x196C60
{
    Span s{dot(axis, q[0]), dot(axis, q[0])};
    for (std::size_t i = 1; i < q.size(); ++i) {
        const Real at = dot(axis, q[i]);
        if (at < s.low) s.low = at;
        else if (!(at <= s.high)) s.high = at;
    }
    return s;
}

// The part of the move during which box and wall overlap, 0 the start of it and 1 its end.
struct Meeting { Real from = kZero, to = ee::kMax; };

// Narrows the meeting to what one axis allows; false: they stay apart. (0x1969B0)
bool narrow(Meeting& m, Real speed, const Span& wall, const Span& box)
{
    const auto until = [&](Real t) {
        if (t < m.to) m.to = t;
        return m.from <= m.to;
    };
    const auto from = [&](Real t) {
        if (t <= m.from) return true;
        m.from = t;
        return t <= Real(kOne);
    };
    const Real part = Real(kOne) / speed;
    if (box.high < wall.low)
        return !(speed <= Real(kZero)) && from(part * (wall.low - box.high)) && until(part * (wall.high - box.low));
    if (wall.high < box.low)
        return speed < Real(kZero) && from(part * (wall.high - box.low)) && until(part * (wall.low - box.high));
    return until((speed < Real(kZero) ? wall.low - box.high : wall.high - box.low) / speed);
}

// Whether the box meets the wall while it moves on by `move`: tried along the wall's normal, the box's directions and
// each edge of the one across each of the other. (0x1966E0)
bool meets(const Room& box, const Point& move, const Quad& wall, Meeting& m)
{
    Quad edge;
    for (std::size_t i = 0; i < 4; ++i)
        edge[i] = wall[i] - wall[(i + 1) % 4];
    const Point face = vector_cross(edge[0], edge[1]);
    const Real on = dot(face, wall[0]);
    if (!narrow(m, dot(face, move), {on, on}, along(face, box))) return false;
    for (const Slab& s : box.slab) {
        const Real middle = dot(s.axis, box.centre);
        if (!narrow(m, dot(s.axis, move), along(s.axis, wall), {middle - s.half, middle + s.half})) return false;
    }
    for (const Point& e : edge)
        for (const Slab& s : box.slab) {
            const Point axis = vector_cross(e, s.axis);
            if (!narrow(m, dot(axis, move), along(axis, wall), along(axis, box))) return false;
        }
    return true;
}

// Keeps the part of the outline on the far side of a plane. (0x196D30)
void cut(std::vector<Point>& outline, const Point& normal, Real at)
{
    const std::size_t n = outline.size();
    std::vector<Real> past(n);
    std::size_t first = n, inside = 0;
    for (std::size_t i = 0; i < n; ++i) {
        past[i] = dot(normal, outline[i]) - at + Real(1.1920929e-07f) * ee::abs(at);
        if (past[i] < Real(kZero)) continue;
        ++inside;
        if (first == n) first = i;
    }
    if (inside == 0) outline.clear();
    if (inside == 0 || inside == n) return;
    const auto crossing = [&](std::size_t from, std::size_t to) {
        return outline[from] + (outline[to] - outline[from]) * (past[from] / (past[from] - past[to]));
    };
    if (n == 2) {
        const std::size_t other = first == 0 ? 1 : 0;
        outline[other] = crossing(first, other);
        return;
    }
    std::vector<Point> kept;
    std::size_t i = first;
    const auto keep = [&] {
        for (; i < n && !(past[i] < Real(kZero)); ++i)
            kept.push_back(outline[i]);
    };
    if (first > 0) {
        kept.push_back(crossing(first, first - 1));
        keep();
        kept.push_back(i < n ? crossing(i, i - 1) : crossing(0, n - 1));
    } else {
        keep();
        kept.push_back(crossing(i, i - 1));
        while (i < n && past[i] < Real(kZero))
            ++i;
        if (i < n) {
            kept.push_back(crossing(i, i - 1));
            keep();
        } else {
            kept.push_back(crossing(0, n - 1));
        }
    }
    outline = std::move(kept);
}

// How far the box has come in a frame: the mean of the ways its middle and its first corner went.
Point way_of(const physics::Hull& h)
{
    return ((h.now.corner[0] - h.before.corner[0]) + (h.now.centre - h.before.centre)) * kHalf;
}

// What a wall and a post have in common: how square it was met, and how far that puts the car back.
void weigh(Contact& c, Point way, Real depth)
{
    normalize(way);
    const Real square = ee::abs(dot(way, c.normal));
    c.depth = Real(0.949999988f) * (depth * square) + Real(0.0500000119f) * depth;
    const Real least = Real(0.00999999978f) + Real(0.00400000019f) * (Real(kOne) - square);
    if (c.depth < least) c.depth = least;
    c.speed = square * Real(9.0f);
}

Real height_on(const Quad& wall)
{
    return (wall[0].y + wall[3].y) / Real(2.0f) - Real(-1.0f) - Real(kOne);
}

bool meet_wall(const physics::Hull& hull, const Room& box, const Quad& wall, Contact& c) // 0x195830
{
    Meeting m;
    if (!meets(box, hull.now.centre - hull.before.centre, wall, m)) return false;
    std::vector<Point> part(wall.begin(), wall.end()); // of the wall inside the box
    for (const Real way : {Real(-1.0f), Real(kOne)})   // 0x1965D0
        for (const Slab& s : box.slab) {
            const Point normal = s.axis * way;
            cut(part, normal, dot(normal, box.centre) - s.half);
            if (part.empty()) return false;
        }
    const Point way = way_of(hull);
    const Real distance = length(way);
    c.normal = vector_cross(wall[2] - wall[1], wall[1] - wall[0]);
    normalize(c.normal);
    c.point = {};
    for (const Point& p : part)
        c.point += p;
    c.point *= Real(kOne) / Real(static_cast<float>(part.size()));
    c.point.y = (box.centre.y + height_on(wall)) * Real(kHalf);
    const Real late = Real(0.850000024f) - m.from;
    weigh(c, way, late * (distance * late));
    return true;
}

using Edges = std::vector<std::array<Point, 2>>;

Edges edges_of(const Box& box)
{
    static constexpr std::array<std::array<std::size_t, 2>, 12> edges{{ // 0x3B3170
        {0, 1}, {1, 3}, {3, 2}, {2, 0}, {0, 4}, {1, 5}, {3, 7}, {2, 6}, {4, 5}, {5, 7}, {7, 6}, {6, 4}}};
    Edges out;
    for (const auto& e : edges) out.push_back({box.corner[e[0]], box.corner[e[1]]});
    return out;
}

// The port's own (§7): the body's outline where the car is now; none when the car has no outline or lies on its side.
Edges outline_of(const physics::Hull& hull)
{
    Edges out;
    if (!hull.outline || hull.now.side[1].normal.y < Real(kHalf)) return out;
    const Box& box = hull.now;
    const auto place = [&](const physics::BodyOutline::Point& p) {
        return box.corner[0] + box.side[0].normal * (p.x - hull.high.x) + box.side[1].normal * (hull.outline->height - hull.high.y)
             + box.side[2].normal * (p.z - hull.high.z);
    };
    const auto& points = hull.outline->points;
    for (std::size_t i = 0; i < points.size(); ++i)
        out.push_back({i == 0 ? place(points[0]) : out.back()[1], place(points[(i + 1) % points.size()])});
    return out;
}

// The wall's part inside the outline, seen from above. The contact is what `meet_wall` makes of one that overlaps already.
bool meet_wall(const physics::Hull& hull, const Edges& outline, const Quad& wall, Contact& c)
{
    const Point &a = wall[0], &b = wall[3];
    Real from = kZero, to = kOne;
    for (const auto& [p, q] : outline) {
        const Real x = q.x - p.x, z = q.z - p.z;
        const Real first = x * (a.z - p.z) - z * (a.x - p.x), last = x * (b.z - p.z) - z * (b.x - p.x);
        if (first < Real(kZero) && last < Real(kZero)) return false;
        if (first < Real(kZero)) {
            if (const Real at = first / (first - last); from < at) from = at;
        } else if (last < Real(kZero)) {
            if (const Real at = first / (first - last); at < to) to = at;
        }
    }
    if (to < from) return false;
    const Point way = way_of(hull);
    c.normal = vector_cross(wall[2] - wall[1], wall[1] - wall[0]);
    normalize(c.normal);
    c.point = a + (b - a) * (Real(kHalf) * (from + to));
    c.point.y = (hull.now.centre.y + height_on(wall)) * Real(kHalf);
    const Real late = 0.850000024f;
    weigh(c, way, late * (length(way) * late));
    return true;
}

// A post stands on the middle of its record's two ends and is as wide as they are apart. (0x1950F0)
bool meet_post(const physics::Hull& hull, const Edges& edges, const Quad& ends, Contact& c)
{
    Point middle = (ends[0] + ends[3]) * kHalf;
    Point apart = ends[0] - ends[3];
    const Real radius = Real(kHalf) * normalize(apart), squared = radius * radius;
    Real best = radius;
    bool found = false, through = false;
    for (const auto& [a, b] : edges) { // the car's edge that comes nearest, seen from above
        Real ux = b.x - a.x, uz = b.z - a.z;
        const Real size = ee::sqrt(uz * uz + ux * ux);
        ux = ux / size;
        uz = uz / size;
        const auto from_middle = [&](const Point& p) {
            const Real dx = p.x - middle.x, dz = p.z - middle.z;
            return std::array<Real, 2>{uz * dz + ux * dx, ux * dz + -uz * dx};
        };
        const auto [start, aside] = from_middle(a);
        const Real end = from_middle(b)[0], off = ee::abs(aside);
        if (!(off < best)) continue;
        const Real reach = ee::sqrt(squared - off * off);
        const Real high = start < end ? end : start, low = start <= end ? start : end;
        if (!(low < reach && reach < high) && !(low < -reach && -reach < high)) continue;
        Real distance = off, at;
        bool inside = false;
        if (high < Real(kZero)) {
            distance = ee::sqrt(off * off + high * high);
            at = high - start;
        } else if (!(low <= Real(kZero))) {
            distance = ee::sqrt(off * off + low * low);
            at = start - low;
        } else {
            const Real dx = a.x - middle.x, dz = a.z - middle.z;
            Real rest = dz * dz + dx * dx - off * off;
            if (rest < Real(kZero)) rest = kOne;
            at = ee::sqrt(rest);
            inside = true;
        }
        if (!(distance < best)) continue;
        Point along_edge = b - a;
        normalize(along_edge);
        c.point = along_edge * at + a;
        best = distance;
        through = inside;
        found = true;
    }
    if (!found) return false;

    const Point way = way_of(hull);
    middle.y = c.point.y;
    Real depth = radius - best;
    if (through) {
        Point out = c.point - middle;
        normalize(out);
        Point slide = way - out * dot(way, out);
        normalize(slide);
        c.point = c.point + slide * Real(0.0166666675f);
        depth = ee::sqrt(Real(0.000277777814f) + depth * depth);
        middle.y = c.point.y;
    }
    c.normal = c.point - middle;
    normalize(c.normal);
    c.point.y = kOne; // the game writes it over the height it has just worked out
    c.post = true;
    weigh(c, way, depth);
    return true;
}

struct Place { int area, block; };

// The blocks to look at: under each wheel, the ones before and after, and those that go on in another area. (0x196200)
std::vector<Place> blocks_around(const std::vector<RoadArea>& road, const std::array<RoadTracker, 5>& tracker)
{
    std::vector<Place> list;
    const auto add = [&](int area, int block) {
        for (const Place& p : list)
            if (p.area == area && p.block == block) return false;
        list.push_back({area, block});
        return true;
    };
    for (std::size_t i = 0; i < 4; ++i) {
        const int a = tracker[i].area, b = tracker[i].block;
        if (a < 0 || a >= static_cast<int>(road.size()) || b < 0 || !add(a, b)) continue;
        const RoadArea& area = road[static_cast<std::size_t>(a)];
        if (b + 1 < static_cast<int>(area.blocks.size())) add(a, b + 1);
        if (b - 1 >= 0) add(a, b - 1);
        for (const RoadLink& l : area.links)
            if (l.from != -1 && l.from >= b - 1 && l.from <= b + 1) add(l.area, l.block);
    }
    return list;
}

} // namespace

std::vector<Contact> wall_contacts(const CourseGround& ground, const physics::Hull& hull,
                                   const std::array<RoadTracker, 5>& tracker)
{
    struct Seen { int area; u16 a, b; };
    std::vector<Contact> out;
    std::vector<Seen> seen;
    const auto& road = ground.road();
    const Room box = room_of(hull.now);
    const Edges outline = outline_of(hull);
    Edges edges; // for posts, once there is one
    for (const Place& place : blocks_around(road, tracker)) { // 0x195C50
        if (place.area < 0 || place.area >= static_cast<int>(road.size())) continue;
        const RoadArea& area = road[static_cast<std::size_t>(place.area)];
        if (place.block < 0 || place.block >= static_cast<int>(area.blocks.size())) continue;
        const RoadBlock& block = area.blocks[static_cast<std::size_t>(place.block)];
        for (std::size_t i = 0; i < block.wall_count; ++i) {
            const RoadWall& w = area.walls.at(block.first_wall + i);
            if (std::ranges::any_of(seen, [&](const Seen& s) { return s.area == place.area && s.a == w.a && s.b == w.b; }))
                continue;
            if (seen.size() < kMostWalls) seen.push_back({place.area, w.a, w.b});
            const bool post = w.id >= 17 && w.id < 27;
            if (w.id != 0 && !post) continue;
            const auto corner = [&](u16 k) {
                const auto& v = ground.wall_end(place.area, k);
                return Point{v[0], v[1], v[2]};
            };
            Point a = corner(w.a), b = corner(w.b);
            const Real low = Real(-1.0f) + (a.y <= b.y ? a.y : b.y), tall = 100.0f;
            if (!(ee::abs(low - box.centre.y) <= tall)) continue;
            a.y = b.y = low;
            Quad quad{a, a, b, b};
            quad[1].y += tall;
            quad[2].y += tall;
            Contact c;
            c.id = static_cast<int>(seen.size());
            if (post && edges.empty()) edges = outline.empty() ? edges_of(hull.now) : outline;
            if (!(post ? meet_post(hull, edges, quad, c)
                       : outline.empty() ? meet_wall(hull, box, quad, c) : meet_wall(hull, outline, quad, c)))
                continue;
            if (out.size() < kMostContacts) out.push_back(c);
            else out.back() = c;
        }
    }
    return out;
}

CourseCar::CourseCar(const CourseGround& ground, physics::Car& car, const CourseLine* line)
    : footing(ground, line), ground_(&ground), car_(&car)
{
    hull.low = car.spec.hull_low;
    hull.high = car.spec.hull_high;
    hull.friction = car.spec.hull_friction;
    hull.own_friction = car.spec.own_friction;
}

void CourseCar::start(int area)
{
    footing.start(*car_, area);
    hull.place(car_->body);
}

void CourseCar::start(const StartPlace& place)
{
    footing.start(*car_, place);
    hull.place(car_->body);
    for (int i = 0; i < 60; ++i) {
        car_->in = {};
        car_->easy_steering = true; // as with a pad (the controls' byte +0x12 is 0)
        car_->step(Real(0.0166666675f));
        footing.follow(*car_);
    }
}

void CourseCar::frame()
{
    step();
    against_walls();
    finish();
}

void CourseCar::step()
{
    car_->step(Real(0.0166666675f));
    footing.follow(*car_);
    hull.advance(car_->body, car_->clearance);
}

void CourseCar::against_walls()
{
    const std::vector<Contact> walls = wall_contacts(*ground_, hull, footing.tracker);
    if (!walls.empty()) hull.answer(car_->body, walls);
    brush_ground();
}

void CourseCar::finish()
{
    hull.take_pushes(car_->body);
    car_->touches = hull.touches;
    footing.follow(*car_);
}

// The body never rests on the road: the answer takes only walls and posts. But asking leaves the kind of ground in the
// wheel's tracker, where the wheel's own next question may find it.
void CourseCar::brush_ground()
{
    static constexpr std::array<std::size_t, 4> order{0, 4, 1, 5}; // 0x3C8A50 into 0x3D55C0
    const auto corner = [&](std::size_t i) -> const Point& {
        const Point &high = hull.now.corner[order[i]], &low = hull.now.corner[order[i] ^ 2];
        return high.y < low.y ? high : low;
    };
    std::size_t lowest = 0;
    Real above = corner(0).y - footing.tracker[0].place.y;
    for (std::size_t i = 1; i < order.size(); ++i) {
        const Real gap = corner(i).y - footing.tracker[i].place.y;
        if (above <= gap) continue;
        above = gap;
        lowest = i;
    }
    if (above < Real(kZero)) (void)ground_->probe(corner(lowest), &footing.tracker[lowest]);
}

} // namespace txrd2r
