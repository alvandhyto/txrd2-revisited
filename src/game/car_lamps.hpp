// How bright the lamps of a car are, and where its headlights shine (docs/specs/race_place.md §4, car_model.md §10 "Lamps").
#pragma once

#include "game/race_car.hpp"
#include "render/car_scene.hpp"
#include "render/gpu_car.hpp"
#include "render/gpu_course.hpp"

#include <optional>

namespace txrd2r {

class CarLamps {
public:
    CarLamps(bool night, int light_level) : night_(night), light_level_(light_level) {}

    void frame(u8 lit); // RaceCar::lit
    LampLevels levels() const;
    // Of a car whose body is there; none when the headlamps are off.
    std::optional<HeadlightBeam> beam(const PartPlace& body) const;

private:
    bool night_;
    int light_level_; // 0 stock to 3
    u8 lit_ = 0;
    std::array<float, 8> level_{}; // by bit of `lit`
};

// The light on a car: the course's, as far as the ground under it is lit (1 = full). (0x1861D0)
CarLight light_over(const CourseAtmosphere& air, bool night, const std::array<float, 3>& ground);
// Where a car's two shadows lie (race_camera.md §4): the one right under it and the one the sun throws, both on the plane
// of the road under the wheels (front left, front right, rear left, rear right). (0x1812A0)
std::array<PartPlace, 2> shadow_places(const PartPlace& body, const std::array<Vec3, 4>& ground, const Vec3& to_sun);
// How dark they are, by the light on the road there. (0x183AD0)
float shadow_strength(const Vec3& ground, bool night, int weather);

// The camera as the lamps' glows of a car see it (place_road_glows()).
GlowView glow_view(const CourseCamera& camera, const PartPlace& body, float draw_distance);

} // namespace txrd2r
