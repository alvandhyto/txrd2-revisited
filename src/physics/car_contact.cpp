#include "physics/car_contact.hpp"

#include "base/ee_math.hpp"

#include <algorithm>

namespace txrd2r::physics {

namespace {

constexpr float kZero = 0.0f, kOne = 1.0f, kHalf = 0.5f, kTwo = 2.0f, kFar = 100000.0f;

using View = BoxPair::View;
using Corner = BoxPair::Corner;

constexpr std::array<Real Vec3::*, 3> kAxis{&Vec3::x, &Vec3::y, &Vec3::z};

// A box's twelve edges by the numbers of their corners. (0x3974E0, 0x397510)
struct Edge { std::size_t from, to; };
constexpr std::array<Edge, 12> kEdges{{{0, 1}, {0, 2}, {0, 4}, {1, 3}, {1, 5}, {2, 3}, {2, 6}, {3, 7}, {4, 5}, {4, 6}, {5, 7}, {6, 7}}};

// The way from the middle of an edge into the box. (0x15BAE0, 0x3F5060)
Vec3 inward(const Box& box, const Edge& e)
{
    const auto part = [&](std::size_t axis) {
        const std::size_t bit = std::size_t{1} << axis;
        if ((e.from ^ e.to) & bit) return Real(kZero);
        return Real(e.from & bit ? 0.707099974f : -0.707099974f);
    };
    return box.side[0].normal * part(0) + box.side[1].normal * part(1) + box.side[2].normal * part(2);
}

// The other box's middle as `from` sees it. (0x15AC60)
Vec3 centre_seen(const Box& from, const Box& other)
{
    Vec3 c;
    for (std::size_t i = 0; i < 3; ++i)
        c.*kAxis[i] = Real(kOne) + from.inverse_half.*kAxis[i] * (dot(other.centre, from.side[i].normal) - from.side[i].at);
    return c;
}

// Beyond bits: 1 and 2 the high and low side along the first axis, 4 and 8 the second, 16 and 32 the third. (0x15E270)
int all_beyond(const View& v)
{
    int beyond = 0;
    for (std::size_t i = 0; i < 3; ++i) {
        const auto part = kAxis[i];
        const Real reach = Real(kOne) + (ee::abs(v.axis[2].*part) + (ee::abs(v.axis[0].*part) + ee::abs(v.axis[1].*part)));
        const Real at = v.centre.*part;
        if (!(at - reach <= Real(kZero))) beyond |= 1 << (2 * i);
        else if (at + reach < Real(kZero)) beyond |= 2 << (2 * i);
    }
    return beyond;
}

void mark(Corner& c)
{
    c.beyond = 0;
    for (std::size_t i = 0; i < 3; ++i) {
        const Real at = c.at.*kAxis[i];
        if (!(at <= Real(kOne))) c.beyond |= 1 << (2 * i);
        else if (at < Real(-1.0f)) c.beyond |= 2 << (2 * i);
    }
}

View see(const Box& from, const Box& other) // 0x15AD40
{
    View v;
    v.centre = centre_seen(from, other);
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t j = 0; j < 3; ++j)
            v.axis[i].*kAxis[j] = from.inverse_half.*kAxis[j]
                                * (other.half.*kAxis[i] * dot(other.side[i].normal, from.side[j].normal));
    v.beyond = all_beyond(v);
    return v;
}

// The corners one after the other, each a whole edge from the last, so that they round as the game's. (0x15DF00)
void find_corners(View& v)
{
    const auto edge = [&](std::size_t axis) { return v.axis[axis] * Real(kTwo); };
    auto& c = v.corner;
    c[0].at = v.centre + v.axis[0] + v.axis[1] + v.axis[2];
    c[1].at = c[0].at - edge(0);
    c[3].at = c[1].at - edge(1);
    c[2].at = c[3].at + edge(0);
    c[6].at = c[2].at - edge(2);
    c[4].at = c[6].at + edge(1);
    c[5].at = c[4].at - edge(0);
    c[7].at = c[5].at - edge(1);
    std::ranges::for_each(c, mark);
}

// How far a box reaches along `way` from its middle.
Real reach_along(const Box& box, const Vec3& way)
{
    const auto part = [&](std::size_t i) { return ee::abs(dot(box.side[i].normal, way)); };
    return box.half.y * part(1) + box.half.x * part(0) + box.half.z * part(2);
}

// Whether a side of `one` had all of `other` before it a frame ago and has now. (0x15AAF0)
bool side_between(const Hull& one, const Hull& other, std::size_t side)
{
    const Box::Side &before = one.before.side[side], &now = one.now.side[side];
    return !(dot(other.before.centre, before.normal) - before.at < reach_along(other.before, before.normal))
        && !(dot(other.now.centre, now.normal) - now.at <= reach_along(other.now, now.normal));
}

std::size_t side_of(int beyond) // 0x15E7E8
{
    for (std::size_t i = 0; i < 5; ++i)
        if (beyond & (1 << i)) return i / 2 + (i & 1 ? 3 : 0);
    return 5;
}

// The first time a corner of `a` came in through a side of `b`; its depth now is measured from that side. (0x1602A0)
void corners_through(const View& before, const View& now, const Box& a, const Box& b, Meeting& m, Real& time)
{
    Real best = time;
    for (std::size_t k = 0; k < 8; ++k) {
        const Corner &from = before.corner[k], &to = now.corner[k];
        const int entered = from.beyond & ~to.beyond;
        if ((from.beyond & to.beyond) || !entered) continue;
        std::size_t side = 0;
        for (std::size_t bit = 0; bit < 6; ++bit) {
            if (!(entered & (1 << bit))) continue;
            const std::size_t axis = bit / 2;
            const Real x0 = from.at.*kAxis[axis], x1 = to.at.*kAxis[axis];
            const bool low = bit & 1;
            const Real way = low ? x1 - x0 : x0 - x1, gap = low ? -(Real(kOne) + x0) : x0 - Real(kOne);
            if (!(gap < best * way)) continue;
            const Real t = gap / way;
            const auto within = [&](std::size_t other) {
                const Real y0 = from.at.*kAxis[other], y1 = to.at.*kAxis[other];
                return ee::abs(y0 + t * (y1 - y0)) < Real(kOne);
            };
            if (!within((axis + 1) % 3) || !within((axis + 2) % 3)) continue;
            best = t;
            side = axis + (low ? 3 : 0);
        }
        if (!(best < time)) continue;
        const Box::Side& s = b.side[side];
        m.point = a.corner[k];
        m.normal = m.out = s.normal;
        m.depth = -(dot(s.normal, a.corner[k]) - s.at);
        time = best;
    }
}

// The corner of `a` inside `b` that has the longest way out along `way`. (0x15FD70)
void corner_inside(const View& now, const Box& a, const Box& b, const Vec3& way, Meeting& m)
{
    Vec3 seen;
    for (std::size_t i = 0; i < 3; ++i)
        seen.*kAxis[i] = dot(b.side[i].normal, way) * b.inverse_half.*kAxis[i];
    if (Real(kZero) == dot(seen, seen)) return;
    Real longest = kZero;
    std::size_t corner = 0, side = 0;
    for (std::size_t k = 0; k < 8; ++k) {
        if (now.corner[k].beyond) continue;
        Real out = ee::kMax;
        std::size_t through = 0;
        for (std::size_t i = 0; i < 3; ++i) {
            const Real speed = seen.*kAxis[i], at = now.corner[k].at.*kAxis[i];
            const bool low = speed < Real(kZero);
            if (!low && speed <= Real(kZero)) continue;
            const Real gap = low ? Real(kOne) + at : Real(kOne) - at, along = low ? -speed : speed;
            if (out * along <= gap) continue;
            out = gap / along;
            through = i + (low ? 3 : 0);
        }
        if (!(longest < out)) continue;
        longest = out;
        corner = k;
        side = through;
    }
    if (longest <= Real(kZero)) return;
    const Vec3 d = seen * longest;
    const Real depth = length(b.side[0].normal * (d.x * b.half.x) + b.side[1].normal * (d.y * b.half.y)
                              + b.side[2].normal * (d.z * b.half.z));
    if (depth <= m.depth) return;
    m = {a.corner[corner], b.side[side].normal, way, depth};
}

// Which edges of the box in `v` pass through the sides of the one it is seen from. (0x15F730)
bool crossing_edges(const View& v, std::array<bool, 12>& crosses)
{
    bool any = false;
    for (std::size_t e = 0; e < kEdges.size(); ++e) {
        crosses[e] = false;
        const Corner &p = v.corner[kEdges[e].from], &q = v.corner[kEdges[e].to];
        const int through = p.beyond ^ q.beyond;
        if ((p.beyond & q.beyond) || !through) continue;
        for (std::size_t bit = 0; bit < 6 && !crosses[e]; ++bit) {
            if (!(through & (1 << bit))) continue;
            const std::size_t axis = bit / 2;
            const Real x0 = p.at.*kAxis[axis], x1 = q.at.*kAxis[axis];
            const Real t = (bit & 1 ? Real(kOne) + x0 : x0 - Real(kOne)) / (x0 - x1);
            const auto within = [&](std::size_t other) {
                const Real y0 = p.at.*kAxis[other], y1 = q.at.*kAxis[other];
                return ee::abs(y0 + t * (y1 - y0)) <= Real(kOne);
            };
            crosses[e] = within((axis + 1) % 3) && within((axis + 2) % 3);
        }
        any |= crosses[e];
    }
    return any;
}

// The two edges that lie the least way through each other. (0x15F2E0)
void edges_crossed(const View& a_seen, const View& b_seen, const Box& a, const Box& b, const Vec3& way, Meeting& m)
{
    std::array<bool, 12> of_a, of_b;
    if (!crossing_edges(a_seen, of_a) || !crossing_edges(b_seen, of_b)) return;
    Real least = kFar;
    Vec3 point, normal;
    for (std::size_t i = 0; i < kEdges.size(); ++i) {
        if (!of_a[i]) continue;
        const Vec3 &a0 = a.corner[kEdges[i].from], &a1 = a.corner[kEdges[i].to], along_a = a1 - a0;
        for (std::size_t j = 0; j < kEdges.size(); ++j) {
            if (!of_b[j]) continue;
            const Vec3 &b0 = b.corner[kEdges[j].from], &b1 = b.corner[kEdges[j].to], along_b = b1 - b0;
            Vec3 n = cross(along_a, along_b);
            if (Real(kZero) == dot(n, n)) continue;
            normalize(n);
            if (!(dot(n, inward(b, kEdges[j])) <= Real(kZero))) n = n * Real(-1.0f);
            const Real depth = dot(b0 - a0, n);
            if (static_cast<double>(depth.v) < 0.001) continue;
            const Vec3 between = ((a0 + a1) - (b0 + b1)) * kHalf;
            if (!(dot(between, between) <= dot(along_a, along_a)) && !(dot(between, between) <= dot(along_b, along_b))) continue;
            if (dot(way, n) <= Real(kZero) || !(depth < least)) continue;
            normal = n;
            point = b0 - (b0 - b1) * kHalf;
            least = depth;
        }
    }
    if (least < Real(kFar) && !(least <= m.depth)) m = {point, normal, normal, least};
}

// The push along `normal` that stops the two closing at `point`. (0x16ED20)
Real stopping_push(const RigidBody& a, const RigidBody& b, const Vec3& point, const Vec3& normal)
{
    const Real closing = -dot(a.velocity_at(point) - b.velocity_at(point), normal);
    if (closing <= Real(kZero)) return kZero;
    const auto given = [&](const RigidBody& body) {
        const Vec3 arm = point - body.position;
        return cross(rotate(cross(arm, normal), body.world_inverse_inertia), arm);
    };
    return closing * (Real(kOne) / (a.inverse_mass + dot(given(a) + given(b), normal) + b.inverse_mass));
}

void shift(Hull& hull, RigidBody& body, const Vec3& by) // 0x1587B0
{
    body.set_position(body.position + by);
    hull.now.move(by);
    hull.shifted += by;
}

void gather(Hull& hull, const RigidBody& body, const Vec3& point, const Vec3& push) // 0x158820
{
    hull.turning += cross(point - body.position, push);
    for (const auto part : kAxis)
        if (!(ee::abs(push.*part) <= ee::abs(hull.push.*part))) hull.push.*part = push.*part;
    ++hull.pushes;
}

void answer(Hull& a, RigidBody& body_a, Hull& b, RigidBody& body_b, const Meeting& m) // 0x15CEE0
{
    const Real depth = Real(0.00999999978f) + m.depth;
    if (!(depth <= Real(kZero))) {
        const Vec3 way = m.out * depth;
        const Real share = Real(kOne) / (body_a.mass + body_b.mass);
        shift(a, body_a, way * (share * body_b.mass)); // the lighter one gives way more
        shift(b, body_b, way * (share * -body_a.mass));
    }
    const Real blow = stopping_push(body_a, body_b, m.point, m.normal);
    const Vec3 push = m.normal * (blow * Real(1.10000002f));
    gather(a, body_a, m.point, push);
    gather(b, body_b, m.point, push * Real(-1.0f));
    a.keep({Touch::Of::Car, m.point, m.normal, blow});
    b.keep({Touch::Of::Car, m.point, m.normal * Real(-1.0f), blow});
}

} // namespace

bool BoxPair::apart(int& side)
{
    if (const int of_a = side & 0x3F, of_b = side >> 8;
        side != 0 && (of_a ? side_between(a_, b_, side_of(of_a)) : side_between(b_, a_, side_of(of_b))))
        return true;
    b_before_ = see(a_.before, b_.before);
    b_now_ = see(a_.now, b_.now);
    side = b_before_.beyond & b_now_.beyond;
    if (side) return true;
    a_before_ = see(b_.before, a_.before);
    a_now_ = see(b_.now, a_.now);
    side = (a_before_.beyond & a_now_.beyond) << 8;
    if (side) return true;
    for (View* v : {&b_before_, &b_now_, &a_before_, &a_now_}) find_corners(*v);
    return false;
}

bool BoxPair::apart_after_move()
{
    const Vec3 b_was = b_now_.centre, a_was = a_now_.centre;
    b_now_.centre = centre_seen(a_.now, b_.now);
    b_now_.beyond = all_beyond(b_now_);
    if (b_before_.beyond & b_now_.beyond) return true;
    a_now_.centre = centre_seen(b_.now, a_.now);
    a_now_.beyond = all_beyond(a_now_);
    if (a_before_.beyond & a_now_.beyond) return true;
    for (auto [view, was] : {std::pair{&b_now_, b_was}, std::pair{&a_now_, a_was}}) {
        const Vec3 by = view->centre - was;
        for (Corner& c : view->corner) {
            c.at += by;
            mark(c);
        }
    }
    return false;
}

bool BoxPair::struck(Meeting& m) const
{
    m = {};
    Real time = kTwo;
    corners_through(a_before_, a_now_, a_.now, b_.now, m, time);
    const Real first = time;
    corners_through(b_before_, b_now_, b_.now, a_.now, m, time);
    if (time < first) m.normal = m.out = m.normal * Real(-1.0f);
    return time < Real(1.00999999f);
}

bool BoxPair::overlap(const Vec3& way, Meeting& m) const
{
    m = {};
    if (b_now_.beyond || a_now_.beyond) return false;
    corner_inside(a_now_, a_.now, b_.now, way, m);
    const Real first = m.depth;
    corner_inside(b_now_, b_.now, a_.now, way * Real(-1.0f), m);
    if (first < m.depth) {
        m.normal *= Real(-1.0f);
        m.out *= Real(-1.0f);
    }
    if (m.depth <= Real(kZero)) edges_crossed(a_now_, b_now_, a_.now, b_.now, way, m);
    return !(m.depth <= Real(kZero));
}

bool meet(Hull& a, RigidBody& body_a, Hull& b, RigidBody& body_b, int& side)
{
    BoxPair boxes(a, b);
    if (boxes.apart(side)) return false;
    bool met = false;
    Meeting m;
    for (int i = 0; i < 10 && boxes.struck(m); ++i) {
        answer(a, body_a, b, body_b, m);
        met = true;
        if (boxes.apart_after_move()) return true;
    }
    // Still in each other: apart along the line between them a frame ago, hardly up or down.
    Vec3 way = scaled(a.before.centre - b.before.centre, scaled(Hull::kShiftShare, Hull::kShiftShare));
    if (dot(way, way) < Real(0.00999999978f)) way = {kOne, kZero, kZero};
    normalize(way);
    for (int i = 0; i < 3 && boxes.overlap(way, m); ++i) {
        answer(a, body_a, b, body_b, m);
        met = true;
        if (boxes.apart_after_move()) return true;
    }
    return met;
}

} // namespace txrd2r::physics
