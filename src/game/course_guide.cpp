#include "game/course_guide.hpp"

#include "disc/exe_image.hpp"
#include "formats/pack.hpp"
#include "render/gpu_course.hpp"
#include "render/renderer2d.hpp"
#include "vfs/vfs.hpp"

#include <cmath>

namespace txrd2r {

namespace {

constexpr u32 kGuideEntry = 19081;
constexpr u32 kMaps = 0x3C89A0; // an archive entry for each row of the course table
constexpr i32 kPicture = 0;     // docs/formats/anim.md §3
constexpr int kDigits = 3, kPointPicture = 13;
constexpr float kKmPerMile = 1.6093423f; // 0x3FCDFEFC

constexpr float kLeft = 24, kTop = 72, kSize = 127; // the window
constexpr float kAbove = 16, kMetre = 0.01f;
constexpr float kArrowWide = 0.6f, kArrowLong = 0.9f;
constexpr Rgba kCourseColour{255, 255, 255, 255}, kPlayersColour{159, 4, 42, 255}, kOthersColour{7, 90, 147, 255};

std::vector<CourseGuide::Triangle> triangles_of(const CourseModel& model)
{
    std::vector<CourseGuide::Triangle> out;
    for (const SceneryMesh& mesh : model.meshes)
        for (const auto& strip : mesh.batches)
            for (std::size_t i = 2; i < strip.size(); ++i)
                if (!strip[i].no_triangle) out.push_back({strip[i - 2].pos, strip[i - 1].pos, strip[i].pos});
    return out;
}

struct Heading {
    float x = 1, z = 0; // to the right of the car, on the ground; ahead of it is (z, -x)
};
Heading heading_of(const CourseGuide::Car& car)
{
    const float length = std::hypot(car.side[0], car.side[2]);
    return length > 0 ? Heading{car.side[0] / length, car.side[2] / length} : Heading{};
}

} // namespace

std::array<int, 4> guide_places(float metres, bool metric)
{
    int n = static_cast<int>(metres); // thousandths of a km
    if (!metric) n = static_cast<int>(static_cast<float>(n) / kKmPerMile); // and of a mile
    const std::size_t point = n < 10000 ? 2 : 1;
    n /= point == 2 ? 10 : 100;
    std::array<int, 4> places{};
    for (std::size_t i = 0; i < places.size(); ++i) {
        places[i] = i == point ? kGuidePoint : n % 10;
        if (i != point) n /= 10;
    }
    return places;
}

std::optional<int> CourseGuide::map_entry(const ExeImage& exe, int course, std::string* error)
{
    const auto entry = course >= 0 && course < kCourseCount ? exe.word(kMaps + 4 * static_cast<u32>(course)) : std::nullopt;
    if (!entry) {
        if (error) *error = "course guide: no such course";
        return std::nullopt;
    }
    return static_cast<int>(*entry);
}

std::optional<CourseGuide> CourseGuide::load(const Vfs& vfs, const ExeImage& exe, int course, std::string* error)
{
    const auto fail = [&](const char* what) {
        if (error) *error = what;
        return std::nullopt;
    };
    const auto entry = map_entry(exe, course, error);
    if (!entry) return std::nullopt;
    if (*entry < 0) return fail("course guide: this course has no map");
    auto screen = ScreenView::load(vfs, kGuideEntry, error);
    const auto file = vfs.load(static_cast<std::size_t>(*entry), error);
    if (!screen || !file) return std::nullopt;
    const auto items = parse_pack(*file);
    if (!items || items->size() < 2) return fail("course guide: not a pack of a map and an arrow");

    CourseGuide guide(std::move(*screen));
    for (const std::size_t i : {0, 1}) {
        const auto model = decode_course_model(ByteSpan(*file).subspan((*items)[i].offset, (*items)[i].size), error);
        if (!model) return std::nullopt;
        (i == 0 ? guide.course_ : guide.arrow_) = triangles_of(*model);
    }
    return guide;
}

void CourseGuide::frame(float metres_left, bool metric)
{
    const auto places = guide_places(metres_left, metric);
    for (std::size_t i = 0; i < places.size(); ++i)
        screen_.set_property(screen_.item_by_id(3 - static_cast<i32>(i)), kPicture,
                             static_cast<float>(places[i] == kGuidePoint ? kPointPicture : kDigits + places[i]));
}

std::optional<std::array<float, 2>> on_guide(const Vec3& place, const CourseGuide::Car& player)
{
    const Heading h = heading_of(player);
    const float x = place[0] - kMetre * player.at[0], z = place[2] - kMetre * player.at[2];
    const float depth = kAbove + kMetre * player.at[1] - place[1];
    if (depth < CourseCamera::kNear) return std::nullopt;
    const CourseCamera main; // as far from its picture, in pixels, as the main view's
    const float across = main.focal_x * kScreenWidth / 2 / depth, down = main.focal_y * kScreenHeight / 2 / depth;
    return std::array{across * (x * h.x + z * h.z), -down * (x * h.z - z * h.x)};
}

void CourseGuide::draw(Renderer2D& r, const std::vector<Car>& cars) const
{
    r.put(Renderer2D::Place::Left, HudPiece::Map); // of a wide picture
    draw_map(r, cars);
    screen_.draw(r);
    r.put(Renderer2D::Place::Middle);
}

void CourseGuide::draw_map(Renderer2D& r, const std::vector<Car>& cars) const
{
    if (cars.empty()) return;

    constexpr Rgba kDim{128, 128, 128, 128}; // takes 64 of 255 away
    const std::array<Vertex2D, 4> window{{{kLeft, kTop, 0, 0, kDim},
                                          {kLeft + kSize, kTop, 0, 0, kDim},
                                          {kLeft, kTop + kSize, 0, 0, kDim},
                                          {kLeft + kSize, kTop + kSize, 0, 0, kDim}}};
    r.draw_strip(nullptr, window.data(), window.size(), Blend::Subtract);

    r.set_clip(static_cast<int>(kLeft), static_cast<int>(kTop), static_cast<int>(kLeft + kSize), static_cast<int>(kTop + kSize));
    const auto draw = [&](const Triangle& t, Rgba colour) {
        std::array<Vertex2D, 3> v;
        for (std::size_t i = 0; i < 3; ++i) {
            const auto at = on_guide(t[i], cars[0]);
            if (!at) return;
            v[i] = {kLeft + kSize / 2 + (*at)[0], kTop + kSize / 2 + (*at)[1], 0, 0, colour};
        }
        r.draw_strip(nullptr, v.data(), v.size(), Blend::Opaque);
    };
    for (const Triangle& t : course_) draw(t, kCourseColour);
    for (std::size_t i = cars.size(); i-- > 0;) { // the player's last
        const Heading h = heading_of(cars[i]);
        for (Triangle t : arrow_) {
            for (Vec3& p : t) {
                const float aside = kArrowWide * p[0], ahead = -kArrowLong * p[2];
                p = {kMetre * cars[i].at[0] + aside * h.x + ahead * h.z, kMetre * cars[i].at[1], kMetre * cars[i].at[2] + aside * h.z - ahead * h.x};
            }
            draw(t, i == 0 ? kPlayersColour : kOthersColour);
        }
    }
    r.clear_clip();
}

} // namespace txrd2r
