// The port's own: walls that stop a car where the picture shows it touching them (docs/specs/course_walls.md §7).
// Both work in whole numbers, so that every machine gets the same shapes and VS BATTLE stays one race.
#pragma once

#include "game/course_ground.hpp"
#include "physics/hull.hpp"
#include "render/car_scene.hpp"
#include "render/course_scene.hpp"

namespace txrd2r {

// The outline of a driven car's body seen from above, from its bumpers to its wings. Empty for a model without a body.
physics::BodyOutline body_outline(const CarScene& car);

// Moves the walls nobody sees out to the rails and walls of the scenery, as far as there is road to stand on. Gates that
// are to be closed have to be so already.
void let_walls_out(CourseGround& ground, const CourseScene& scene);

} // namespace txrd2r
