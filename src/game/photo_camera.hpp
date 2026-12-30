// The camera of the photo mode and what can be set on it (docs/dev/PHOTO.md). An addition of the port, after Gran Turismo 4's Photo
// Mode. Without drawing: only where the camera is, and the many slightly different views that add up to one photo.
#pragma once

#include "render/gpu_course.hpp"

#include <array>
#include <string>

namespace txrd2r {

struct PhotoSettings {
    enum Row { kLens, kAperture, kFocus, kShutter, kPanning, kExposure, kFilter, kVignette, kTilt, kShape, kCar, kRows };
    enum Filter { kNormal, kVivid, kMature, kMonochrome, kSepia, kWarm, kCool };

    int lens = 4;       // of its choices, as the next three
    int aperture = 4;   // 0: a pinhole, everything is sharp
    int focus = 0;      // 0: what is in the middle of the picture
    int shutter = 3;    // 0: nothing moves
    int panning = 1;    // the camera follows the car, else it stands still
    int exposure = 0;   // thirds of a stop
    int filter = kNormal;
    int vignette = 0;   // quarters
    int tilt = 0;       // degrees
    int shape = 0;      // 0: the screen's
    int car = 0;        // which one the camera looks at

    bool operator==(const PhotoSettings&) const = default;

    int cars = 1; // how many there are; with one there is no such row
    int rows() const { return cars > 1 ? kRows : kRows - 1; }
    bool step(Row row, int by); // false: there is nothing further that way
    static const char* name(Row row);
    std::string text(Row row) const;

    float focal_mm() const;     // of a camera with 24 x 36 mm film
    float lens_radius() const;  // m, of what lets the light in; 0: a pinhole
    float focus_distance() const; // m; 0: by itself
    float open_ticks() const;   // how long the shutter is open, in 60ths of a second
    float aspect(float screen) const; // width by height
    float gain() const;         // of the light
    std::array<float, 4> colours() const; // of the filter: red, green, blue, and how much colour there is
    float contrast() const;
};

// Looks at a point that is at the car to begin with, from all sides.
class PhotoCamera {
public:
    static constexpr float kNearest = 1.0f, kFarthest = 25.0f; // m from the point
    static constexpr float kLowest = 0.12f;                    // m over the ground
    static constexpr float kMostAway = 15.0f;                  // m the point may go from the car

    // Before the car's nose and to its side, `side` radians around. `ahead`: where the car points; `middle`: of the car.
    void start(const Vec3& middle, const Vec3& ahead, float side = 0.6f);
    void turn(float across, float up); // radians
    void move(float right, float up);  // shares of the picture's height at the point
    void closer(float by);             // the distance shrinks by e^by
    void aim_at(const Vec3& middle);   // the same view of another car

    // `ground`: the height of what is under the eye.
    CourseCamera camera(const PhotoSettings& s, float screen_aspect, float ground) const;
    Vec3 eye() const;
    float distance() const { return distance_; }

private:
    Vec3 middle_{}, away_{};
    float heading_ = 0, pitch_ = 0, distance_ = 8;
    mutable float high_ = 0.112f; // how high the picture is at the point, m a metre of distance
};

// One of the views of a photo: where on the lens, when, and where within a pixel.
struct PhotoView {
    float lens_x = 0, lens_y = 0; // in a round of radius 1
    float ago = 0;                // 0 now, 1 when the shutter opened
    float pixel_x = 0, pixel_y = 0; // -0.5 to 0.5
};
PhotoView photo_view(int number); // the first is the plain view

// The camera seen through another place of the lens: what is `focus` metres ahead stays where it is on the picture. `shift`: of the whole
// picture, in its half widths and heights.
CourseCamera through_lens(const CourseCamera& camera, float right, float up, float focus, std::array<float, 2> shift = {});

// How far ahead of the camera the middle of the picture meets a car's box: `at` and `axes` (ahead, up, across) of its body and `size` (length,
// height, width). If it doesn't: how far ahead the middle of the car is.
float focus_on(const CourseCamera& camera, const Vec3& at, const std::array<Vec3, 3>& axes, const Vec3& size);

} // namespace txrd2r
