// The photo mode's camera, settings and views (docs/dev/PHOTO.md). No disc needed.

#include "test.hpp"

#include "game/photo_camera.hpp"
#include "game/photo_mode.hpp"

#include <cmath>

using namespace txrd2r;

namespace {

float dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
struct Seen {
    float x, y, ahead; // on the picture, -1 to 1; m
};
Seen seen(const CourseCamera& c, const Vec3& p)
{
    const Vec3 way{p[0] - c.eye[0], p[1] - c.eye[1], p[2] - c.eye[2]};
    const float z = dot(way, c.forward);
    return {dot(way, c.right) * c.focal_x / z, dot(way, c.up) * c.focal_y / z, z};
}
bool near(float a, float b, float by = 1e-3f) { return std::fabs(a - b) < by; }

} // namespace

TXRD2R_TEST(photo_camera_looks_at_the_car)
{
    PhotoCamera camera;
    PhotoSettings s;
    const Vec3 car{10, 5, -20};
    camera.start(car, {1, 0, 0});
    CHECK(camera.eye()[0] > car[0] && camera.eye()[1] > car[1]); // before it and above
    for (int i = 0; i < 40; ++i) {
        const Seen at = seen(camera.camera(s, 16.0f / 9, 0), car);
        CHECK(near(at.x, 0) && near(at.y, 0) && near(at.ahead, camera.distance()));
        camera.turn(0.3f, 0.1f);
        camera.closer(0.05f);
    }
    // The point moves by shares of the picture's height, and the car the other way
    camera.start(car, {1, 0, 0});
    camera.camera(s, 16.0f / 9, 0);
    camera.move(0.25f, 0.1f);
    const CourseCamera moved = camera.camera(s, 16.0f / 9, 0);
    CHECK(near(seen(moved, car).x, -0.5f * 9 / 16, 0.02f) && near(seen(moved, car).y, -0.2f, 0.02f));
    // Never under the ground
    CHECK(near(camera.camera(s, 16.0f / 9, 30).eye[1], 30 + PhotoCamera::kLowest));
}

TXRD2R_TEST(photo_camera_shapes_and_tilt)
{
    PhotoCamera camera;
    PhotoSettings s;
    camera.start({0, 0, 0}, {0, 0, 1});
    const CourseCamera wide = camera.camera(s, 16.0f / 9, -10);
    CHECK(near(wide.focal_x * 16 / 9, wide.focal_y));
    CHECK(near(2 * std::atan(1 / wide.focal_y), 2 * std::atan(12.0f / 50))); // 24 mm of film behind 50
    s.shape = 6; // 9:16: the short side is the width now
    const CourseCamera high = camera.camera(s, 16.0f / 9, -10);
    CHECK(near(high.focal_x, wide.focal_y) && high.focal_y < high.focal_x);
    s.tilt = 90;
    const CourseCamera turned = camera.camera(s, 16.0f / 9, -10);
    CHECK(near(dot(turned.right, high.up), 1) && near(dot(turned.up, high.right), -1));
}

TXRD2R_TEST(photo_lens_keeps_the_focus_still)
{
    PhotoCamera camera;
    PhotoSettings s;
    camera.start({0, 0, 0}, {0, 0, 1});
    const CourseCamera c = camera.camera(s, 1.5f, -10), shifted = through_lens(c, 0.03f, -0.02f, 6);
    const auto ahead = [&](float metres) {
        Vec3 p = c.eye;
        for (std::size_t i = 0; i < 3; ++i) p[i] += metres * c.forward[i] + 0.4f * c.right[i];
        return p;
    };
    CHECK(near(seen(c, ahead(6)).x, seen(shifted, ahead(6)).x) && near(seen(c, ahead(6)).y, seen(shifted, ahead(6)).y));
    CHECK(!near(seen(c, ahead(60)).x, seen(shifted, ahead(60)).x)); // what is behind goes out of focus
}

TXRD2R_TEST(photo_views_begin_with_the_plain_one)
{
    const PhotoView first = photo_view(0);
    CHECK(first.lens_x == 0 && first.lens_y == 0 && first.ago == 0 && first.pixel_x == 0 && first.pixel_y == 0);
    float x = 0, y = 0, ago = 0;
    for (int i = 1; i <= 64; ++i) {
        const PhotoView v = photo_view(i);
        CHECK(std::hypot(v.lens_x, v.lens_y) <= 1.0001f && v.ago >= 0 && v.ago < 1 && std::fabs(v.pixel_x) <= 0.5f && std::fabs(v.pixel_y) <= 0.5f);
        x += v.lens_x / 64, y += v.lens_y / 64, ago += v.ago / 64;
    }
    CHECK(std::fabs(x) < 0.05f && std::fabs(y) < 0.05f && near(ago, 0.5f, 0.03f)); // spread evenly
}

TXRD2R_TEST(photo_focus_is_on_the_side_of_the_car)
{
    CourseCamera c = CourseCamera::looking({0, 0.6f, -10}, 0, 0);
    const std::array<Vec3, 3> axes{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}; // it stands across
    CHECK(near(focus_on(c, {0, 0, 0}, axes, {4, 1.4f, 1.8f}), 10 - 0.9f));
    CHECK(near(focus_on(c, {5, 0, 0}, axes, {4, 1.4f, 1.8f}), 10)); // beside the middle: as far as the car is
}

TXRD2R_TEST(photo_settings_step_and_stop)
{
    PhotoSettings s;
    CHECK(s.rows() == PhotoSettings::kCar && s.text(PhotoSettings::kLens) == "50 mm" && s.text(PhotoSettings::kAperture) == "f/5.6");
    s.cars = 2;
    CHECK(s.rows() == PhotoSettings::kRows);
    CHECK(s.step(PhotoSettings::kCar, 1) && s.text(PhotoSettings::kCar) == "RIVAL");
    while (s.step(PhotoSettings::kLens, 1)) {}
    CHECK(s.focal_mm() == 200 && !s.step(PhotoSettings::kLens, 1));
    while (s.step(PhotoSettings::kAperture, -1)) {}
    CHECK(s.lens_radius() == 0 && s.text(PhotoSettings::kAperture) == "OFF");
    while (s.step(PhotoSettings::kShutter, 1)) {}
    CHECK(s.open_ticks() == 4);
    while (s.step(PhotoSettings::kExposure, 1)) {}
    CHECK(s.text(PhotoSettings::kExposure) == "+3.0" && near(s.gain(), 8));
    CHECK(s.step(PhotoSettings::kFilter, -1) && s.filter == PhotoSettings::kCool); // round the end
    // A wide open lens or a slow shutter needs more views, but not without end
    PhotoSettings sharp;
    sharp.aperture = sharp.shutter = 0;
    CHECK(PhotoMode::views_wanted(sharp, 8) == 24 && PhotoMode::views_wanted(s, 8) > 200 && PhotoMode::views_wanted(s, 0.1f) <= 256);
}
