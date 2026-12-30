#include "game/photo_camera.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace txrd2r {

namespace {

constexpr std::array<int, 10> kLenses{18, 24, 28, 35, 50, 70, 85, 105, 135, 200};
constexpr std::array<float, 9> kApertures{0, 16, 11, 8, 5.6f, 4, 2.8f, 2, 1.4f};
constexpr std::array<float, 12> kFocuses{0, 1, 1.5f, 2, 3, 4, 5, 7, 10, 15, 30, 100};
constexpr std::array<int, 7> kShutters{0, 500, 250, 125, 60, 30, 15};
constexpr std::array<const char*, 7> kFilters{"NORMAL", "VIVID", "MATURE", "MONOCHROME", "SEPIA", "WARM", "COOL"};
struct Shape {
    const char* name;
    float aspect;
};
constexpr std::array<Shape, 7> kShapes{{{"SCREEN", 0}, {"16:9", 16.0f / 9}, {"3:2", 1.5f}, {"4:3", 4.0f / 3}, {"1:1", 1}, {"2:3", 2.0f / 3}, {"9:16", 9.0f / 16}}};
constexpr int kMostExposure = 9, kMostTilt = 90, kMostVignette = 4;
constexpr float kFilmShort = 24; // mm

template <class T> constexpr int last(const T& of) { return static_cast<int>(of.size()) - 1; }

Vec3 plus(const Vec3& a, const Vec3& b, float times = 1) { return {a[0] + b[0] * times, a[1] + b[1] * times, a[2] + b[2] * times}; }
float dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

float halton(int n, int base)
{
    float share = 1, sum = 0;
    for (; n > 0; n /= base) {
        share /= static_cast<float>(base);
        sum += share * static_cast<float>(n % base);
    }
    return sum;
}

std::string number(const char* format, double v)
{
    char text[24];
    std::snprintf(text, sizeof text, format, v);
    return text;
}

} // namespace

bool PhotoSettings::step(Row row, int by)
{
    const auto within = [by](int& v, int least, int most) {
        const int to = std::clamp(v + by, least, most);
        const bool moved = to != v;
        v = to;
        return moved;
    };
    const auto round = [by](int& v, int count) {
        v = ((v + by) % count + count) % count;
        return count > 1;
    };
    switch (row) {
    case kLens: return within(lens, 0, last(kLenses));
    case kAperture: return within(aperture, 0, last(kApertures));
    case kFocus: return within(focus, 0, last(kFocuses));
    case kShutter: return within(shutter, 0, last(kShutters));
    case kPanning: return round(panning, 2);
    case kExposure: return within(exposure, -kMostExposure, kMostExposure);
    case kFilter: return round(filter, last(kFilters) + 1);
    case kVignette: return within(vignette, 0, kMostVignette);
    case kTilt: return within(tilt, -kMostTilt, kMostTilt);
    case kShape: return round(shape, last(kShapes) + 1);
    case kCar: return round(car, cars);
    case kRows: break;
    }
    return false;
}

const char* PhotoSettings::name(Row row)
{
    constexpr std::array<const char*, kRows> kNames{"LENS", "APERTURE", "FOCUS", "SHUTTER", "PANNING", "EXPOSURE", "FILTER", "VIGNETTE", "TILT", "SHAPE", "CAR"};
    return row < kRows ? kNames[static_cast<std::size_t>(row)] : "";
}

std::string PhotoSettings::text(Row row) const
{
    const auto at = [](int i) { return static_cast<std::size_t>(i); };
    switch (row) {
    case kLens: return std::to_string(kLenses[at(lens)]) + " mm";
    case kAperture: return aperture == 0 ? "OFF" : number("f/%.3g", static_cast<double>(kApertures[at(aperture)]));
    case kFocus: return focus == 0 ? "AUTO" : number("%.3g m", static_cast<double>(kFocuses[at(focus)]));
    case kShutter: return shutter == 0 ? "FREEZE" : "1/" + std::to_string(kShutters[at(shutter)]);
    case kPanning: return panning ? "ON" : "OFF";
    case kExposure: return exposure == 0 ? "0" : number("%+.1f", static_cast<double>(exposure) / 3);
    case kFilter: return kFilters[at(filter)];
    case kVignette: return vignette == 0 ? "OFF" : std::to_string(25 * vignette) + "%";
    case kTilt: return std::to_string(tilt);
    case kShape: return kShapes[at(shape)].name;
    case kCar: return car == 0 ? "YOURS" : "RIVAL";
    case kRows: break;
    }
    return "";
}

float PhotoSettings::focal_mm() const { return static_cast<float>(kLenses[static_cast<std::size_t>(lens)]); }
float PhotoSettings::lens_radius() const { return aperture == 0 ? 0 : focal_mm() / 1000 / (2 * kApertures[static_cast<std::size_t>(aperture)]); }
float PhotoSettings::focus_distance() const { return kFocuses[static_cast<std::size_t>(focus)]; }
float PhotoSettings::open_ticks() const { return shutter == 0 ? 0 : 60 / static_cast<float>(kShutters[static_cast<std::size_t>(shutter)]); }
float PhotoSettings::aspect(float screen) const { return shape == 0 ? screen : kShapes[static_cast<std::size_t>(shape)].aspect; }
float PhotoSettings::gain() const { return std::exp2(static_cast<float>(exposure) / 3); }

std::array<float, 4> PhotoSettings::colours() const
{
    constexpr std::array<std::array<float, 4>, 7> kColours{{{1, 1, 1, 1}, {1, 1, 1, 1.35f}, {1, 1, 1, 0.6f}, {1, 1, 1, 0}, {1.1f, 0.96f, 0.76f, 0}, {1.07f, 1, 0.88f, 1}, {0.9f, 1, 1.1f, 1}}};
    return kColours[static_cast<std::size_t>(filter)];
}
float PhotoSettings::contrast() const { return filter == kVivid ? 1.08f : filter == kMonochrome ? 1.12f : 1; }

void PhotoCamera::start(const Vec3& middle, const Vec3& ahead, float side)
{
    middle_ = middle;
    away_ = {};
    heading_ = std::atan2(ahead[0], ahead[2]) + side;
    pitch_ = 0.12f;
    distance_ = 8.5f;
}

void PhotoCamera::turn(float across, float up)
{
    heading_ = std::remainder(heading_ + across, 2 * std::numbers::pi_v<float>);
    pitch_ = std::clamp(pitch_ + up, -0.35f, 1.4f);
}

void PhotoCamera::move(float right, float up)
{
    // The view's own right and up, without the tilt
    const Vec3 to_right{std::cos(heading_), 0, -std::sin(heading_)}; // seen from the eye, which looks back at the point
    const Vec3 u{-std::sin(pitch_) * std::sin(heading_), std::cos(pitch_), -std::sin(pitch_) * std::cos(heading_)};
    const float metres = distance_ * high_;
    away_ = plus(plus(away_, to_right, right * metres), u, up * metres);
    if (const float far = std::sqrt(dot(away_, away_)); far > kMostAway)
        for (float& v : away_) v *= kMostAway / far;
}

void PhotoCamera::closer(float by) { distance_ = std::clamp(distance_ * std::exp(-by), kNearest, kFarthest); }

void PhotoCamera::aim_at(const Vec3& middle)
{
    middle_ = middle;
    away_ = {};
}

Vec3 PhotoCamera::eye() const
{
    const Vec3 out{std::cos(pitch_) * std::sin(heading_), std::sin(pitch_), std::cos(pitch_) * std::cos(heading_)};
    return plus(plus(middle_, away_), out, distance_);
}

CourseCamera PhotoCamera::camera(const PhotoSettings& s, float screen_aspect, float ground) const
{
    Vec3 from = eye();
    from[1] = std::max(from[1], ground + kLowest);
    const Vec3 point = plus(middle_, away_), way = plus(point, from, -1);
    const float level = std::hypot(way[0], way[2]);
    CourseCamera c = CourseCamera::looking(from, std::atan2(way[0], way[2]), std::atan2(way[1], level));

    const float turned = static_cast<float>(s.tilt) * std::numbers::pi_v<float> / 180, cs = std::cos(turned), sn = std::sin(turned);
    const Vec3 right = c.right, up = c.up;
    for (std::size_t i = 0; i < 3; ++i) {
        c.right[i] = cs * right[i] + sn * up[i];
        c.up[i] = cs * up[i] - sn * right[i];
    }
    c.tilt = turned;

    // The film's short side is 24 mm, whichever way the camera is held.
    const float aspect = s.aspect(screen_aspect), sharp = 2 * s.focal_mm() / kFilmShort;
    c.focal_y = aspect >= 1 ? sharp : sharp * aspect;
    c.focal_x = c.focal_y / aspect;
    c.across = 480 * aspect;
    high_ = 2 / c.focal_y;
    return c;
}

PhotoView photo_view(int n)
{
    if (n <= 0) return {};
    PhotoView v;
    const float far = std::sqrt(halton(n, 2)), turn = 2 * std::numbers::pi_v<float> * halton(n, 3);
    v.lens_x = far * std::cos(turn);
    v.lens_y = far * std::sin(turn);
    const float golden = static_cast<float>(n) * 0.61803399f;
    v.ago = golden - std::floor(golden);
    v.pixel_x = halton(n, 5) - 0.5f;
    v.pixel_y = halton(n, 7) - 0.5f;
    return v;
}

CourseCamera through_lens(const CourseCamera& camera, float right, float up, float focus, std::array<float, 2> shift)
{
    CourseCamera c = camera;
    c.eye = plus(plus(camera.eye, camera.right, right), camera.up, up);
    // An axis that leans forward shifts the picture, the same everywhere on it.
    c.right = plus(camera.right, camera.forward, right / focus + shift[0] / camera.focal_x);
    c.up = plus(camera.up, camera.forward, up / focus + shift[1] / camera.focal_y);
    return c;
}

float focus_on(const CourseCamera& camera, const Vec3& at, const std::array<Vec3, 3>& axes, const Vec3& size)
{
    const Vec3 from = plus(camera.eye, at, -1);
    const Vec3 low{-size[0] / 2, 0, -size[2] / 2}, high{size[0] / 2, size[1], size[2] / 2};
    float in = 0, out = 1e6f;
    for (std::size_t i = 0; i < 3; ++i) {
        const float start = dot(from, axes[i]), way = dot(camera.forward, axes[i]);
        if (std::fabs(way) < 1e-6f) {
            if (start < low[i] || start > high[i]) out = -1;
            continue;
        }
        const float a = (low[i] - start) / way, b = (high[i] - start) / way;
        in = std::max(in, std::min(a, b));
        out = std::min(out, std::max(a, b));
    }
    if (in < out && in > CourseCamera::kNear) return in;
    const Vec3 middle = plus(at, axes[1], size[1] / 2);
    return std::max(dot(plus(middle, camera.eye, -1), camera.forward), CourseCamera::kNear);
}

} // namespace txrd2r
