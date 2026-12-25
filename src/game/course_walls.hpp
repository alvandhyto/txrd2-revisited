// The walls along a course: which of them a car has run into, and a car's frame against them
// (docs/specs/course_walls.md).
#pragma once

#include "game/course_ground.hpp"
#include "physics/hull.hpp"

#include <vector>

namespace txrd2r {

// The walls `hull` has reached in the blocks of road around the car's wheels, each as a contact. (0x32BF20)
std::vector<physics::Contact> wall_contacts(const CourseGround& ground, const physics::Hull& hull,
                                            const std::array<RoadTracker, 5>& tracker);

// A car on a course: its step, the ground under it and the walls around it.
class CourseCar {
public:
    CourseCar(const CourseGround& ground, physics::Car& car, const CourseLine* line = nullptr);
    CourseCar(const CourseCar&) = delete; // the car holds on to `footing`
    CourseCar& operator=(const CourseCar&) = delete;

    void start(int area); // from where the car's body is now
    void start(const StartPlace& place); // on the grid, with a second for the springs to settle (0x170840, 0x13F060)
    void frame();                    // the car's step of a sixtieth of a second, then the walls

    // The parts of a frame, for `CourseCars`.
    void step();
    void against_walls();            // 0x157D20
    void finish();

    physics::RigidBody& body() { return car_->body; }

    CarFooting footing;
    physics::Hull hull;

private:
    void brush_ground(); // 0x32BAA0

    const CourseGround* ground_;
    physics::Car* car_;
};

} // namespace txrd2r
