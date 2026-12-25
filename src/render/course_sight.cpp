// Which parts of a course's scenery the game draws from a place (docs/formats/course.md §9.5).
#include "render/course_sight.hpp"

#include <algorithm>
#include <cmath>

namespace txrd2r {

namespace {

constexpr float kGroupsBeyond = 70.0F; // metres past the draw distance
constexpr float kChunksBeyond = 50.0F;
constexpr float kNearWall = 6.0F;

float nearest_corner(const VisibilityBox& box, const Vec3& eye)
{
    float nearest = INFINITY;
    for (const Vec3& c : box.corners) nearest = std::min(nearest, std::hypot(c[0] - eye[0], c[2] - eye[2]));
    return nearest;
}

bool stands_in(const VisibilityBox& box, float x, float z)
{
    return x >= box.corners[0][0] && x <= box.corners[2][0] && z >= box.corners[0][2] && z <= box.corners[2][2];
}

// On which side of the line from `c` to `b` the point `a` lies.
float side(const Vec3& a, const Vec3& b, const Vec3& c) { return (a[2] - c[2]) * (b[0] - c[0]) - (a[0] - c[0]) * (b[2] - c[2]); }

bool hides(const std::array<Vec3, 2>& wall, const Vec3& eye, const Vec3& point)
{
    const auto& [a, b] = wall;
    const float first = side(a, eye, point);
    if (first > 0 || !(first * side(b, eye, point) < 0)) return false;
    const float front = side(eye, a, b); // a wall hides from one side only
    if (front < 0 || !(front * side(point, a, b) < 0)) return false;
    // A camera right in front of a wall, nearer than six metres, looks through it.
    const float wx = b[0] - a[0], wz = b[2] - a[2], ex = eye[0] - a[0], ez = eye[2] - a[2];
    const float length = std::hypot(wx, wz), along = (wx * ex + wz * ez) / length;
    if (along < 0 || along > length) return true;
    const float away = std::hypot(ex - along * wx / length, ez - along * wz / length);
    return away <= 0 || away >= kNearWall;
}

} // namespace

float distance_to_group(const VisibilityBox& box, const Vec3& eye, float draw_distance)
{
    if (stands_in(box, eye[0], eye[2])) return 0;
    const float half = draw_distance / 2;
    for (const float x : {-half, half})
        for (const float z : {-half, half})
            if (stands_in(box, eye[0] + x, eye[2] + z)) return half;
    return nearest_corner(box, eye);
}

bool in_sight(std::span<const HidingWalls> hiding, const Vec3& eye, const Vec3& point)
{
    const auto [x0, x1] = std::minmax(eye[0], point[0]);
    const auto [z0, z1] = std::minmax(eye[2], point[2]);
    for (const HidingWalls& h : hiding) {
        if (h.min[0] > x1 || h.max[0] < x0 || h.min[2] > z1 || h.max[2] < z0) continue;
        for (const auto& w : h.walls)
            if (hides(w, eye, point)) return false;
    }
    return true;
}

std::vector<bool> chunks_in_sight(const VisibilityTable& group, std::span<const HidingWalls> hiding, const Vec3& eye, float draw_distance)
{
    if (distance_to_group(group.box, eye, draw_distance) > draw_distance + kGroupsBeyond) return {};
    int last = 0;
    for (const VisibilitySlot& s : group.slots) last = std::max(last, s.slot); // the table can leave numbers out
    std::vector<bool> seen(static_cast<std::size_t>(last) + 1);
    for (const VisibilitySlot& s : group.slots)
        seen[static_cast<std::size_t>(s.slot)] = nearest_corner(s.box, eye) <= draw_distance + kChunksBeyond && in_sight(hiding, eye, s.box.centre);
    return seen;
}

} // namespace txrd2r
