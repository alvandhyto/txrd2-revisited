// Which parts of a course's scenery the game draws from a place (docs/formats/course.md §9.5).
#pragma once

#include "formats/course.hpp"

#include <span>
#include <vector>

namespace txrd2r {

// Which way the ground of a chunk faces, all its one-sided solid triangles together.
struct ChunkGround {
    Vec3 area{};    // the sum of their areas, each along the way its triangle faces
    float lift = 0; // the sum of area x corner, the corners taken from the middle of the chunk's box
};

// How far the camera counts as being from a scenery group, along the ground.
float distance_to_group(const VisibilityBox& box, const Vec3& eye, float draw_distance);

// False if a hiding wall stands between the camera and a point.
bool in_sight(std::span<const HidingWalls> hiding, const Vec3& eye, const Vec3& point);

// The same of a model that stands by itself: false if its middle and all of its `marks` are hidden.
bool in_sight(std::span<const HidingWalls> hiding, const Vec3& eye, const Vec3& middle, std::span<const Vec3> marks);

// For each slot of a group whether it is near enough and in sight. Empty if the whole group is too far away.
std::vector<bool> chunks_in_sight(const VisibilityTable& group, std::span<const HidingWalls> hiding, const Vec3& eye, float draw_distance);

// One group of a course's scenery. `ground` has one for each slot of the table.
struct SceneryInSight {
    const VisibilityTable& table;
    std::span<const ChunkGround> ground;
};

// chunks_in_sight of every group. If `draw_distance` is more than the game's own, what only comes into sight by that is left out where it
// would hang in the sky (docs/formats/course.md §9.5, "Drawn farther than the game does").
std::vector<std::vector<bool>> scenery_in_sight(std::span<const SceneryInSight> groups, std::span<const HidingWalls> hiding, const Vec3& eye,
                                                float own_distance, float draw_distance);

} // namespace txrd2r
