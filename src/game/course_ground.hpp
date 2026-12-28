// What is under a place on a course, found the way the game finds it, and what each kind of ground does to a tyre
// (docs/specs/course_ground.md).
#pragma once

#include "formats/course.hpp"
#include "game/course_line.hpp"
#include "physics/car.hpp"

#include <array>
#include <vector>

namespace txrd2r {

// Something on the course and the block of road it was last over. A search starts from there.
struct RoadTracker {
    int area = -1, block = -1;
    CoursePlace line{-1, -1}; // the segment of the driving line it is beside
    physics::Vec3 place;
    physics::Vec3 colour;  // the road's own colour there, 0-1: its top five bits, the middle five, the low five
    physics::Vec3 normal;
    int surface = 0;       // of the last probe that wasn't answered from `place`
};

class CourseGround {
public:
    static constexpr int kNoFace = -1, kTooFar = -2; // instead of a kind of ground
    static constexpr int kSurfaces = 9;

    // `zones` turns seven kinds of patches (surfaces 8 to 36 of the file) into kind 8, a bit each from bit 1.
    explicit CourseGround(std::vector<RoadArea> road, std::uint32_t zones = 0);

    const std::vector<RoadArea>& road() const { return road_; }
    // Where a wall's end is. The port can have them elsewhere than the course's file has (course_walls.md §7).
    const Vec3& wall_end(int area_index, u16 vertex) const
    {
        const auto a = static_cast<std::size_t>(area_index);
        return wall_ends_.empty() ? road_[a].vertices.at(vertex) : wall_ends_[a].at(vertex);
    }
    void set_wall_ends(std::vector<std::vector<Vec3>> ends) { wall_ends_ = std::move(ends); } // for each area, all its vertices
    void close_gate(int id);                                           // 0x18FBE0: its walls count from now on
    int kind_of(int surface) const;                                    // 0x1928B0
    int block_under(int area, const physics::Vec3& place) const;        // the first of its blocks with a face there, or −1
    void find_block(RoadTracker& t, const physics::Vec3& place) const; // 0x18FFE0
    // Puts `place` on the road near the tracker's block and returns the kind of ground; it stays as it is when there
    // is no face there, or one 100 m away. `colour` and `normal` may be null. (0x190550)
    int settle(physics::Vec3& place, const RoadTracker& t, physics::Vec3* colour, physics::Vec3* normal) const;
    void follow(RoadTracker& t) const;                                 // 0x1929D0, up to the driving line
    physics::Ground probe(const physics::Vec3& place, RoadTracker* t) const; // 0x32BF90, 0x32BFE0

private:
    struct Face { int area = -1, block = -1, face = -1; };

    const RoadArea& area(int i) const { return road_[static_cast<std::size_t>(i)]; }
    bool has_block(int area_index, int block) const;
    bool over_block(int area_index, int block, const physics::Vec3& p) const;                  // 0x1924F0
    bool near_area(int area_index, const physics::Vec3& p) const;                              // 0x18FEE0
    int block_near(int area_index, int block, const physics::Vec3& p) const;                   // 0x192400
    int nearest_block(int area_index, const physics::Vec3& p, ee::Real& best) const;           // 0x1920A0
    void leave_row(RoadTracker& t, const physics::Vec3& p, bool& found) const;                 // 0x191560
    bool search_everywhere(RoadTracker& t, const physics::Vec3& p) const;                      // 0x191D40
    void take_nearest(RoadTracker& t, const physics::Vec3& p) const;                           // 0x191F90
    int face_in(int area_index, int block, const physics::Vec3& p, bool pass_by_overlays) const; // 0x191310
    Face find_face(const RoadTracker& t, const physics::Vec3& p) const;                        // 0x1908E0
    physics::Vec3 vertex(int area_index, int i) const;
    physics::Vec3 face_normal(int area_index, const RoadFace& f, int i, int j, int k) const;   // 0x1911E0
    ee::Real smooth_height(int area_index, const RoadFace& f, const physics::Vec3& p, physics::Vec3& normal) const;
    physics::Vec3 colour_at(int area_index, const RoadFace& f, const physics::Vec3& p) const;  // 0x191790

    std::vector<RoadArea> road_;
    std::vector<std::vector<Vec3>> wall_ends_; // empty: the road's own
    std::uint32_t zones_ = 0;
};

// A car's five places on a course: under each wheel and under its body. The game moves them on once a frame, after the
// car's step (0x1712D0), and the step's own questions about the ground start from them.
class CarFooting {
public:
    using Surfaces = std::array<physics::Surface, CourseGround::kSurfaces>;

    explicit CarFooting(const CourseGround& ground, const CourseLine* line = nullptr) : ground_(&ground), line_(line) {}
    CarFooting(const CarFooting&) = delete; // the car holds on to it
    CarFooting& operator=(const CarFooting&) = delete;

    // The car stands somewhere in `area` and asks this course from now on.
    void start(physics::Car& car, int area);
    // Puts the car at rest, or rolling, where a race starts it. Needs the driving line. (0x170840)
    void start(physics::Car& car, const StartPlace& start);
    // Gives the car's tyres their grip on every kind of ground, from its garage record; they wear from now on.
    void fit_tyres(physics::Car& car, const std::vector<u8>& record, int weather, bool sure_footed = false);
    void follow(const physics::Car& car);

    std::array<RoadTracker, 5> tracker; // front left, front right, rear left, rear right, body

private:
    void follow(RoadTracker& t) const; // 0x1929D0
    void begin(physics::Car& car, const RoadTracker& from);

    const CourseGround* ground_;
    const CourseLine* line_;
    std::array<Surfaces, 2> surfaces_; // front, rear
};

// What the nine kinds of ground do to the tyres of one axle (0x171790). `tyre` and `level` are the record's +0x29 and
// +0x2A (front) or +0x2D and +0x2E (rear).
CarFooting::Surfaces tyre_surfaces(int tyre, int level, int weather, bool sure_footed);

} // namespace txrd2r
