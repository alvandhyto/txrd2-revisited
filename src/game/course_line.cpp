#include "game/course_line.hpp"

#include <algorithm>
#include <utility>

namespace txrd2r {

using ee::Real;
using Point = physics::Vec3;

namespace {

constexpr float kReach2 = 62500.0f; // 250 m, squared
Point point_of(const Vec3& v) { return {v[0], v[1], v[2]}; }

// Above zero when p is on one side of the line from a to b, times its length. Only x and z.
Real side_of(const Vec3& a, const Vec3& b, const Point& p)
{
    return (Real(b[2]) - Real(a[2])) * (Real(b[0]) - p.x) - (Real(b[0]) - Real(a[0])) * (Real(b[2]) - p.z);
}

} // namespace

CourseLine::CourseLine(DrivingLine line) : line_(std::move(line))
{
    for (const LineArea& a : line_.areas) segments_ += static_cast<int>(a.segments.size());
}

bool CourseLine::has(CoursePlace p) const
{
    return p.area >= 0 && p.area < static_cast<int>(line_.areas.size()) && p.segment >= 0 &&
           p.segment < static_cast<int>(line_.areas[static_cast<std::size_t>(p.area)].segments.size());
}

int CourseLine::number_of(CoursePlace p) const
{
    const int last = static_cast<int>(line_.areas.size()) - 1;
    int n = p.segment;
    for (int a = 0; a < std::min(p.area, last + 1); ++a) n += static_cast<int>(line_.areas[static_cast<std::size_t>(a)].segments.size());
    return n;
}

CoursePlace CourseLine::place_of(int number) const
{
    CoursePlace p{0, std::max(number, 0)};
    for (const LineArea& a : line_.areas) {
        const int count = static_cast<int>(a.segments.size());
        if (p.segment < count) return p;
        p.segment -= count;
        ++p.area;
    }
    --p.area;
    p.segment = static_cast<int>(line_.areas.back().segments.size()) - 1;
    return p;
}

CoursePlace CourseLine::within(CoursePlace p) const
{
    if (p.area < 0 || p.area >= static_cast<int>(line_.areas.size())) return p;
    const auto area = [&] () -> const LineArea& { return line_.areas[static_cast<std::size_t>(p.area)]; };
    const auto count = [&] { return static_cast<int>(area().segments.size()); };
    while (p.segment < 0) {
        const int type = area().type & 0xF;
        if (type == 1 || type == 3) return p;
        if (!area().previous.empty()) p.area = area().previous.front().area; // else round its own area
        p.segment += count();
    }
    while (p.segment >= count()) {
        const int type = area().type & 0xF;
        if (type == 2 || type == 4) return p;
        p.segment -= count();
        if (area().next.empty()) return p;
        p.area = area().next.front().area;
    }
    return p;
}

Point CourseLine::point(CoursePlace p, Across where) const
{
    const bool before = p.segment == -1 && has({p.area, 0});
    if (!before && !has(p)) return {};
    const LineArea& area = line_.areas[static_cast<std::size_t>(p.area)];
    const LineSegment& s = before ? area.before_first : area.segments[static_cast<std::size_t>(p.segment)];
    const Point centre = point_of(s.centre), a = point_of(s.edge_a), b = point_of(s.edge_b);
    const auto from = [](const Point& start, const Point& towards, float metres) {
        Point way = towards - start;
        physics::normalize(way);
        return start + way * Real(metres);
    };
    switch (where) {
    case Across::Centre: break;
    case Across::EdgeA: return a;
    case Across::EdgeB: return b;
    case Across::A3: return from(a, b, 3.0f);
    case Across::B3: return from(b, a, 3.0f);
    case Across::CentreA15: return from(centre, a, 1.5f);
    case Across::CentreB15: return from(centre, b, 1.5f);
    case Across::A12: return from(a, b, 1.20000005f);
    case Across::B12: return from(b, a, 1.20000005f);
    case Across::A2: return from(a, b, 2.0f);
    case Across::B2: return from(b, a, 2.0f);
    case Across::CentreA25: return from(centre, a, 2.5f);
    case Across::CentreB25: return from(centre, b, 2.5f);
    }
    return centre;
}

// The last segments of a line are 250 m long.
Point CourseLine::point_from_end(Real metres, Across where) const
{
    const Real step = 250.0f;
    int number = segments_ - 1;
    while (!(metres <= step)) {
        metres = metres - step;
        --number;
    }
    const Point here = point(place_of(number), where);
    Point back = point(place_of(number - 1), where) - here;
    physics::normalize(back);
    return here + back * metres;
}

bool CourseLine::near_area(int area, const Point& p) const
{
    if (area < 0 || area >= static_cast<int>(line_.areas.size())) return false;
    const LineArea& a = line_.areas[static_cast<std::size_t>(area)];
    const Real more = 20.0f;
    const auto in = [&](Real x, float low, float high) { return !(x < Real(low) - more) && x <= more + Real(high); };
    return in(p.x, a.min[0], a.max[0]) && in(p.y, a.min[1], a.max[1]) && in(p.z, a.min[2], a.max[2]);
}

// Between the line across the road at this segment and the one at the next. `distance` is that to the next one's centre.
bool CourseLine::beside(CoursePlace p, const Point& place, Real& distance) const
{
    if (!near_area(p.area, place)) return false;
    const LineArea& area = line_.areas[static_cast<std::size_t>(p.area)];
    CoursePlace next{p.area, p.segment + 1};
    const int count = static_cast<int>(area.segments.size());
    if (next.segment >= count) {
        if (area.next.empty() || area.next.front().area == p.area) return false;
        next = {area.next.front().area, next.segment - count};
    }
    if ((!has(p) && p.segment != -1) || !has(next)) return false;
    const LineSegment& here = p.segment == -1 ? area.before_first : area.segments[static_cast<std::size_t>(p.segment)];
    const LineSegment& there = line_.areas[static_cast<std::size_t>(next.area)].segments[static_cast<std::size_t>(next.segment)];
    if (!(ee::abs(Real(there.centre[1]) - place.y) <= Real(100.0f))) return false;
    const Real zero = 0.0f, first = side_of(here.edge_a, here.edge_b, place), second = side_of(there.edge_a, there.edge_b, place);
    if (!(!(second < zero) && first <= zero) && !(second <= zero && !(first < zero))) return false;
    const Real dx = place.x - Real(there.centre[0]), dz = place.z - Real(there.centre[2]);
    distance = dz * dz + dx * dx;
    return true;
}

void CourseLine::look_in(int area, const Point& place, Best& best) const
{
    if (!near_area(area, place)) return;
    const int count = static_cast<int>(line_.areas[static_cast<std::size_t>(area)].segments.size());
    for (int s = 0; s < count; ++s) {
        Real distance;
        if (beside({area, s}, place, distance) && distance < best.distance) best = {{area, s}, distance};
    }
}

CoursePlace CourseLine::search(CoursePlace found, const Point& place, int own, int hint) const
{
    Best best;
    const auto good = [&] { return best.at.area != -1 && best.distance < Real(kReach2); };
    const int count = static_cast<int>(line_.areas.size());
    if (own >= 0 && own < count) {
        const LineArea& a = line_.areas[static_cast<std::size_t>(own)];
        for (const auto* links : {&a.next, &a.previous})
            for (const CoursePlace& l : *links) look_in(l.area, place, best);
        if (good()) return best.at;
    }
    if (hint >= 0 && hint < count && hint != own) {
        // Two slips of the game, kept: it means to look in the hint's own area but looks in none, and it goes on with the
        // links of each area it looks in, from the same position in the list.
        const LineArea* a = &line_.areas[static_cast<std::size_t>(hint)];
        for (std::size_t k = 0; k < 6; ++k) {
            const auto& links = k < 3 ? a->next : a->previous;
            if (k % 3 >= links.size() || !near_area(links[k % 3].area, place)) continue;
            const int area = links[k % 3].area;
            a = &line_.areas[static_cast<std::size_t>(area)];
            look_in(area, place, best);
        }
        if (good()) return best.at;
    }
    for (int a = 0; a < count; ++a)
        if (line_.areas[static_cast<std::size_t>(a)].type >= 48) look_in(a, place, best);
    if (best.at.area != -1) return best.at;
    if (found.area != -1 && found.segment != -1) return found;
    return hint != -1 ? CoursePlace{hint, found.segment} : CoursePlace{};
}

void CourseLine::follow(CoursePlace& at, const Point& place, CoursePlace hint) const
{
    const auto level = [&](CoursePlace p) { return ee::abs(point(p, Across::Centre).y - place.y) <= Real(150.0f); };
    const int count = at.area < 0 || at.area >= static_cast<int>(line_.areas.size())
                          ? 0 : static_cast<int>(line_.areas[static_cast<std::size_t>(at.area)].segments.size());
    CoursePlace next{at.area, at.segment + 1}, before{at.area, at.segment - 1};
    if (count > 0 && next.segment >= count) {
        const auto& links = line_.areas[static_cast<std::size_t>(at.area)].next;
        next = {links.empty() ? -1 : links.front().area, next.segment - count};
    }
    if (count > 0 && before.segment < 0) {
        const auto& links = line_.areas[static_cast<std::size_t>(at.area)].previous;
        if (!links.empty())
            before = {links.front().area, static_cast<int>(line_.areas[static_cast<std::size_t>(links.front().area)].segments.size()) - 1};
        else
            before = hint.area != -1 ? hint : at;
    }
    Real distance = 1000000.0f;
    CoursePlace found{-1, -1}; // 0x3B3168
    if (beside(at, place, distance)) found = at;
    else if (beside(next, place, distance)) found = next;
    else if (beside(before, place, distance)) found = before;
    else if (hint.area != -1 && beside(hint, place, distance)) found = hint;
    else found = search(found, place, at.area, hint.area);
    if (!level(found) || !(distance <= Real(kReach2))) {
        const CoursePlace first = found;
        found = search(found, place, at.area, hint.area);
        if (!level(found)) found = first;
    }
    at = found;
}

bool runs_down_line(const StartOrder& order, CoursePlace start, CoursePlace goal)
{
    if (order.course == 7) return order.direction == 0; // the one that goes round
    return std::pair(goal.area, goal.segment) < std::pair(start.area, start.segment);
}

std::vector<StartPlace> start_grid(const CourseLine& line, const StartOrder& order, CoursePlace start, CoursePlace goal)
{
    const bool down = runs_down_line(order, start, goal);
    const int back = down ? 1 : -1, side = down ? 7 : 8;
    CoursePlace at = line.moved(line.place_of(line.number_of(start)), 3 * back);
    int spot = 0, gap = 2 * back; // the gap is from each car to the one behind it
    bool first_in_front = false;
    if (order.sort == 4) {
        spot = side;
        gap = 0;
    } else if (order.kind == 4) {
        gap = 4 * back;
    } else if (order.kind == 3) {
        gap = 4 * back;
        first_in_front = true;
    } else if (order.cars == 1 || order.shadow) {
        gap = 0;
    } else {
        spot = side;
    }
    if (first_in_front) {
        at = line.moved(at, gap * (order.cars - 1));
        gap = -gap;
    }
    at = line.moved(at, gap * (order.cars - 1));
    std::vector<StartPlace> out;
    for (int i = 0; i < order.cars; ++i) {
        out.push_back({at, spot, !down, {}, {}});
        at = line.moved(at, -gap);
        if (spot != 0) spot = spot == 7 ? 8 : 7;
    }
    return out;
}

std::vector<StartPlace> start_from_far_end(const CourseLine& line, const StartOrder& order, CoursePlace start, CoursePlace goal,
                                           bool both)
{
    const bool down = runs_down_line(order, start, goal);
    const bool up = (order.direction == 0) != down; // the way of a car that starts from the far end
    const CoursePlace gate = line.place_of(line.number_of(start));
    std::vector<StartPlace> out(static_cast<std::size_t>(std::max(order.cars, 1)), StartPlace{gate, 0, !down, {}, {}});
    const int last = line.segments() - 1;
    if (both) out.front() = {line.place_of(last - 2), 10, up, {}, 387.5f};
    StartPlace& other = out.back();
    if (order.course == 16) other = {line.place_of(243), 0, up, {}, {}};
    else if (order.course == 6) other = {line.place_of(4280), 0, up, {}, {}};
    else other = {line.place_of(last - 1), 0, up, 70.0f, 245.0f};
    return out;
}

} // namespace txrd2r
