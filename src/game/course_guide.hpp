// COURSE GUIDE: the small map of the course that turns with the car, and the way that is left (docs/specs/race_hud.md §11).
#pragma once

#include "base/bytes.hpp"
#include "formats/course.hpp"
#include "menu/screen_view.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class ExeImage;
class Renderer2D;
class Vfs;

// Miles to the goal, or km, in four places, the last first, with the point: 1.23, 12.3. (0x1F62F0)
inline constexpr int kGuidePoint = 10;
std::array<int, 4> guide_places(float metres, bool metric = false);

class CourseGuide {
public:
    // A car as the map shows it: its middle, m, and its side, the third axis of its frame.
    struct Car {
        Vec3 at{}, side{};
    };
    using Triangle = std::array<Vec3, 3>;

    // The archive entry with the map of a row of the course table; -1 for the lot with the posts, which has none.
    static std::optional<int> map_entry(const ExeImage& exe, int course, std::string* error);
    static std::optional<CourseGuide> load(const Vfs& vfs, const ExeImage& exe, int course, std::string* error);

    void frame(float metres_left, bool metric = false);
    // The first car is the player's.
    void draw(Renderer2D& r, const std::vector<Car>& cars) const;
    const ScreenView& screen() const { return screen_; }
    const std::vector<Triangle>& course() const { return course_; } // 1 is 100 m

private:
    explicit CourseGuide(ScreenView screen) : screen_(std::move(screen)) {}
    void draw_map(Renderer2D& r, const std::vector<Car>& cars) const; // under the frame and the text

    ScreenView screen_;
    std::vector<Triangle> course_, arrow_;
};

// Where the map's camera, above the player's car, sees a place of the map: px from the middle of the window to the right and
// down. None behind the camera. (0x329FA0)
std::optional<std::array<float, 2>> on_guide(const Vec3& place, const CourseGuide::Car& player);

} // namespace txrd2r
