// Where a race is seen from: the driver's view and the one from behind (docs/specs/race_camera.md). In plain floats:
// nothing of it goes back into the race.
#pragma once

#include "base/bytes.hpp"
#include "game/course_line.hpp"
#include "physics/car.hpp"
#include "render/gpu_course.hpp"

#include <array>
#include <optional>

namespace txrd2r {

void look(CourseCamera& camera, const Vec3& eye, const Vec3& target, const Vec3& up);
// What a car at `car` reflects of its surroundings: from there back to the camera, as a mirror shows it (§6).
CourseCamera reflection_at(const Vec3& car, const CourseCamera& camera);
CourseCamera mirror_of(const CourseCamera& driver); // what the driver's mirror shows (§7)

class RaceCamera {
public:
    enum class View { Driver, Behind }; // VIEW CONFIG's VIEW (frontend.md §6.2)

    // `size_mm`: the car's length and height from the database; `line` may be null, `view_point` is 0 to 4,
    // `at` as in set_view().
    RaceCamera(const physics::Car& car, const std::array<u32, 3>& size_mm, const CourseLine* line, View view, int view_point,
               CoursePlace at);

    void set_view(View view, CoursePlace at); // `at`: the segment of the line the car is beside
    View view() const { return view_; }
    void look_back(bool held, CoursePlace at); // BACK VIEW: the driver's view the other way for as long as it is held
    bool looking_back() const { return kept_.has_value(); }
    void frame();                             // once a frame, after the car's step

    const CourseCamera& camera() const { return camera_; }
    CourseCamera reflection() const;          // reflection_at() the car
    CourseCamera mirror() const { return mirror_of(camera_); }

private:
    void from_driver();
    void from_behind();
    void keep_on_road(Vec3& eye);

    const physics::Car* car_;
    const CourseLine* line_;
    View view_;
    std::optional<View> kept_; // while looking back: what comes again
    int view_point_;
    float length_, height_;             // m
    std::array<float, 4> turn_{};       // the car's, behind by some frames
    std::array<float, 30> looks_{};     // the driver's last looks to the side, radians
    std::size_t next_look_ = 0;
    CoursePlace at_{};                  // where the eye last was along the course
    float pull_ = 0;                    // how much of `keep_on_road` counts
    CourseCamera camera_;
};

} // namespace txrd2r
