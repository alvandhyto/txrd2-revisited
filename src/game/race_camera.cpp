#include "game/race_camera.hpp"

#include <algorithm>
#include <cmath>

namespace txrd2r {

namespace {

constexpr float kRadian = 3.14159265F / 180;
constexpr std::array<float, 5> kViewPoints{6, 9, 12, 17, 22}; // degrees above the car (0x3D3120)
constexpr float kBehind = 4.5F;                              // m, from the car's tail
constexpr float kLookAt = 1.3F;                              // m above the wheels
constexpr Vec3 kPivot{0.75F, 1.8F, 0};                       // turns with the car at once; the rest follows

Vec3 plus(const Vec3& a, const Vec3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
Vec3 minus(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
Vec3 times(const Vec3& a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }
float dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
Vec3 cross(const Vec3& a, const Vec3& b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
Vec3 unit(const Vec3& a)
{
    const float n = std::sqrt(dot(a, a));
    return n > 0 ? times(a, 1 / n) : a;
}
Vec3 plain(const physics::Vec3& v) { return {v.x.v, v.y.v, v.z.v}; }

// `v` from the axes of `m` to the world's
Vec3 turned(const Vec3& v, const physics::Mat4& m)
{
    return plus(plus(times(plain(m.row(0)), v[0]), times(plain(m.row(1)), v[1])), times(plain(m.row(2)), v[2]));
}
Vec3 turned(const Vec3& v, const std::array<float, 4>& q)
{
    const Vec3 axis{q[0], q[1], q[2]};
    return plus(plus(times(axis, 2 * dot(axis, v)), times(v, q[3] * q[3] - dot(axis, axis))), times(cross(axis, v), 2 * q[3]));
}
std::array<float, 4> turn_of(const physics::Car& car)
{
    const physics::Quat& q = car.body.turn;
    return {q.x.v, q.y.v, q.z.v, q.w.v};
}
// So much of the way from one turn to another. The game doesn't care which of a turn's two signs it has.
std::array<float, 4> part_way(const std::array<float, 4>& from, const std::array<float, 4>& to, float share)
{
    std::array<float, 4> q{};
    for (std::size_t i = 0; i < 4; ++i) q[i] = to[i] * share + from[i] * (1 - share);
    return q;
}

} // namespace

void look(CourseCamera& c, const Vec3& eye, const Vec3& target, const Vec3& up)
{
    c.eye = eye;
    c.forward = unit(minus(target, eye));
    c.right = unit(cross(c.forward, up));
    c.up = cross(c.right, c.forward);
}

CourseCamera reflection_at(const Vec3& car, const CourseCamera& camera) // 0x156900
{
    CourseCamera c;
    look(c, plus(car, {0, 0.5F, 0}), minus(camera.eye, {0, 1.57F, 0}), camera.up);
    c.right = times(c.right, -1);
    c.mirrored = true;
    c.focal_x = c.focal_y = 0.5F; // 126.9 degrees both ways
    return c;
}

RaceCamera::RaceCamera(const physics::Car& car, const std::array<u32, 3>& size_mm, const CourseLine* line, View view, int view_point,
                       CoursePlace at)
    : car_(&car), line_(line), view_point_(std::clamp(view_point, 0, 4)), length_(static_cast<float>(size_mm[0]) / 1000),
      height_(static_cast<float>(size_mm[1]) / 1000)
{
    set_view(view, at);
}

void RaceCamera::set_view(View view, CoursePlace at)
{
    view_ = view;
    turn_ = turn_of(*car_);
    looks_.fill(0);
    at_ = at;
    pull_ = 0;
    frame();
}

void RaceCamera::look_back(bool held, CoursePlace at) // 0x132F60
{
    if (held == looking_back()) return;
    if (held) {
        kept_ = view_;
        set_view(View::Driver, at);
    } else {
        const View before = *kept_;
        kept_.reset();
        set_view(before, at);
    }
}

void RaceCamera::frame()
{
    if (view_ == View::Driver)
        from_driver();
    else
        from_behind();
    if (!looking_back()) return;
    camera_.forward = times(camera_.forward, -1);
    camera_.right = times(camera_.right, -1);
}

CourseCamera RaceCamera::reflection() const { return reflection_at(plain(car_->body.origin), camera_); }

CourseCamera mirror_of(const CourseCamera& driver) // 0x156900, 0x156500, 0x163940
{
    CourseCamera c = driver;
    c.forward = times(driver.forward, -1); // its right is the driver's, as in a real one
    c.mirrored = true;
    // Half as far from the eye as the main picture would be at its size: 256 x 64 of 640 x 448
    c.focal_x = driver.focal_x / 2;
    c.focal_y = driver.focal_y / 2 * (256.0F / 640) * (448.0F / 64);
    return c;
}

void RaceCamera::from_driver() // 0x1392B0
{
    const physics::Mat4& m = car_->body.origin_frame;
    const Vec3 origin = plain(car_->body.origin);
    const Vec3 eye = plus(origin, turned({-length_ / 10, height_ / 2, 0}, m));
    const Vec3 ahead = plus(origin, turned({length_ / 2, height_ / 2, 0}, m));
    const Vec3 up = plain(m.row(1));

    // The driver looks to where the car is turning, by how far its nose is ahead of where it has pointed on average.
    turn_ = part_way(turn_, turn_of(*car_), 0.05F);
    const Vec3 was = turned({1, 0, 0}, turn_);
    const float off = 1 - dot(was, plain(m.row(0)));
    looks_[next_look_] = off * (dot(was, plain(m.row(2))) < 0 ? 2.0F : -2.0F);
    next_look_ = (next_look_ + 1) % looks_.size();
    float by = 0;
    for (const float l : looks_) by += l / static_cast<float>(looks_.size());

    const Vec3 d = minus(ahead, eye);
    const float c = std::cos(by), s = std::sin(by);
    // from forward (x) towards the side (z) for a `by` above nothing
    const Vec3 to = plus(plus(times(d, c), times(up, (1 - c) * dot(up, d))), times(cross(d, up), s));
    look(camera_, eye, plus(eye, to), up);
}

void RaceCamera::from_behind() // 0x138F70
{
    const physics::Mat4& m = car_->body.origin_frame;
    Vec3 middle{}; // of the four places the wheels hang at
    for (const physics::Wheel& w : car_->wheel) middle = plus(middle, times(plain(w.mount), 0.25F));

    const float back = kBehind + length_ / 2, steep = kViewPoints[static_cast<std::size_t>(view_point_)] * kRadian;
    const Vec3 place{-back * std::cos(steep), height_ / 2 + back * std::sin(steep), 0};
    turn_ = part_way(turn_, turn_of(*car_), 0.07F);
    float n = 0;
    for (const float q : turn_) n += q * q;
    for (float& q : turn_) q /= std::sqrt(n);

    Vec3 eye = plus(plus(middle, turned(kPivot, m)), turned(minus(place, kPivot), turn_));
    keep_on_road(eye);
    look(camera_, eye, plus(middle, turned({0, kLookAt, 0}, m)), {0, 1, 0});
}

void RaceCamera::keep_on_road(Vec3& eye) // 0x137C00
{
    if (!line_ || line_->segments() == 0) return;
    const physics::Vec3 at{eye[0], eye[1], eye[2]};
    CoursePlace here = at_;
    bool found = false;
    for (int i = 0; i <= 20 && !found; ++i) { // the segment it was over, then one ahead, one back, two ahead and so on, up to ten
        here = line_->moved(here, i % 2 ? i : -i);
        found = line_->is_beside(here, at);
    }
    if (!found) return;
    at_ = here;
    const CoursePlace next = line_->place_of(line_->number_of(here) + 1);
    const Vec3 a0 = plain(line_->point(here, Across::EdgeA)), b0 = plain(line_->point(here, Across::EdgeB));
    const Vec3 a1 = plain(line_->point(next, Across::EdgeA)), b1 = plain(line_->point(next, Across::EdgeB));
    const Vec3 up{0, 1, 0};

    // The way across the road at the eye, from edge b to edge a, between those of the two segments
    const Vec3 along0 = unit(cross(up, minus(b0, a0))), along1 = unit(cross(up, minus(b1, a1)));
    const float past = dot(along0, eye) - dot(along0, b0), before = dot(along1, b1) - dot(along1, eye);
    const Vec3 across = unit(times(plus(times(cross(up, along0), before), times(cross(up, along1), past)), 1 / (past + before)));

    // The faster the car, the less of it: nothing from 248 km/h on, all of it below 8.
    const float kmh = 3.6F * car_->speed.v;
    const float wanted = 1 - std::clamp((kmh - 8) / 240, 0.0F, 1.0F);
    pull_ += (wanted - pull_) / 16;

    // Each edge is a slope that rises half a metre in the middle. An eye beyond it comes back in, and up.
    const auto beyond = [&](const Vec3& from, const Vec3& to, float side) {
        const Vec3 mid = times(plus(plus(from, to), up), 0.5F);
        const Vec3 face = unit(cross(minus(mid, from), minus(to, mid)));
        const float deep = dot(face, side > 0 ? b0 : a1) - dot(face, eye);
        if (deep <= 0) return false;
        const float far = deep / dot(face, across);
        eye = plus(eye, times(across, 0.85F * far * pull_));
        eye[1] += side * 0.15F * far * pull_;
        return true;
    };
    if (!beyond(b0, b1, 1)) beyond(a1, a0, -1);
}

} // namespace txrd2r
