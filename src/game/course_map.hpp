// The course as a model seen from above: the picture behind COURSE INFORMATION's sheet (docs/specs/course_data.md §4), and
// how long a course's sections are (§3).
#pragma once

#include "base/bytes.hpp"
#include "formats/course.hpp"
#include "render/renderer2d.hpp"

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace txrd2r {

class ExeImage;
class Vfs;

inline constexpr int kLongCourses = 11, kCoursePlaces = 10; // courses 0-10 have ten places, the others two

// A course's place in the order of its names and models (0x22AE80).
inline constexpr std::array<u8, 21> kCourseOrder{1, 9, 0, 4, 10, 3, 12, 2, 6, 5, 11, 20, 13, 14, 15, 16, 18, 19, 17, 7, 8};

// The way from one place of a course to another, m. The places count from the bottom, so the way down starts at the higher one.
float way_length(const ExeImage& exe, int course, int from, int to); // 0x31B660
float way_climb(const ExeImage& exe, int course, int from, int to);  // 0x31B230

class CourseMap {
public:
    // What of the course is in colour.
    struct Marks {
        int from = 0, to = 0;    // the run's places; the rest is dark
        bool corners = false;    // the stretches where drifts count are blue
        u32 night = 0;           // bit n: mark n of the course's seven is orange
    };
    using Look = std::pair<Vec3, Vec3>; // the camera's place and what it looks at

    static std::optional<CourseMap> load(const Vfs& vfs, const ExeImage& exe, int course, std::string* error);

    void look_at(int section); // 0 the whole course; it gets there in 15 frames
    void frame();
    void draw(Renderer2D& r, const Marks& marks) const;

    // The colour of a part by its number in the game's list of 27.
    static Rgba colour(int part, const Marks& marks);

    const std::vector<Look>& looks() const { return looks_; }
    const std::vector<Vec3>& places() const { return places_; }
    std::size_t parts() const { return course_.size(); }

private:
    struct Piece {
        int part = -1; // whose colour it takes; -1 for its own
        bool subtract = false;
        std::vector<SceneryVertex> strip; // of one piece, joined by triangles without an area
    };
    using Model = std::vector<Piece>;
    static Model pieces(const CourseModel& model, const std::vector<std::pair<int, int>>& list);
    void draw(Renderer2D& r, const Model& model, const Vec3& at, const Marks& marks) const;

    Model ground_, course_, start_, goal_;
    std::vector<Look> looks_;
    std::vector<Vec3> places_;
    Vec3 eye_{0, 40, 0}, from_ = eye_; // (0x3CC510)
    int section_ = 0, step_ = 0;
};

} // namespace txrd2r
