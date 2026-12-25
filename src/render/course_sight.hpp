// Which parts of a course's scenery the game draws from a place (docs/formats/course.md §9.5).
#pragma once

#include "formats/course.hpp"

#include <span>
#include <vector>

namespace txrd2r {

// How far the camera counts as being from a scenery group, along the ground.
float distance_to_group(const VisibilityBox& box, const Vec3& eye, float draw_distance);

// False if a hiding wall stands between the camera and a point.
bool in_sight(std::span<const HidingWalls> hiding, const Vec3& eye, const Vec3& point);

// For each slot of a group whether it is near enough and in sight. Empty if the whole group is too far away.
std::vector<bool> chunks_in_sight(const VisibilityTable& group, std::span<const HidingWalls> hiding, const Vec3& eye, float draw_distance);

} // namespace txrd2r
