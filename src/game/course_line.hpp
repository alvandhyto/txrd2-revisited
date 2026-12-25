// The driving line of a course: which segment something is beside, places across the road, and where the cars of a race
// stand at the start (docs/specs/course_line.md).
#pragma once

#include "formats/course.hpp"
#include "physics/vector.hpp"

#include <vector>

namespace txrd2r {

enum class Across : u8 { // a place across the road at a segment (0x192EF0)
    Centre,              // kinds 0, 3 and 4 of the game
    EdgeA, EdgeB,        // 1, 2
    A3, B3,              // 5, 6: so many metres in from an edge
    CentreA15, CentreB15, // 7, 8: so many tenths of a metre from the centre towards an edge
    A12, B12,            // 9, 10: tenths
    A2, B2,              // 11, 12
    CentreA25, CentreB25 // 13, 14: tenths
};

class CourseLine {
public:
    explicit CourseLine(DrivingLine line);

    const std::vector<LineArea>& areas() const { return line_.areas; }
    int segments() const { return segments_; } // of all areas together

    // Segments counted through all areas in file order. Numbers and places off either end give the first or last one.
    int number_of(CoursePlace p) const;          // 0x138C00
    CoursePlace place_of(int number) const;      // 0x138AE0
    CoursePlace moved(CoursePlace p, int by) const { return place_of(number_of(place_of(number_of(p) + by))); } // 0x138720

    // Puts a segment past an end of its area into the area that follows or comes before. (0x194270)
    CoursePlace within(CoursePlace p) const;
    physics::Vec3 point(CoursePlace p, Across where) const;                       // 0x192EF0
    physics::Vec3 point_from_end(physics::Real metres, Across where) const;       // 0x193880

    // Brings `at` to the segment `place` is beside. `hint` is one more segment to try before looking everywhere. (0x193CF0)
    void follow(CoursePlace& at, const physics::Vec3& place, CoursePlace hint) const;
    bool is_beside(CoursePlace p, const physics::Vec3& place) const
    {
        physics::Real distance;
        return beside(p, place, distance);
    }

private:
    struct Best { CoursePlace at{-1, 0}; physics::Real distance = 1000000.0f; };

    bool has(CoursePlace p) const;
    bool near_area(int area, const physics::Vec3& place) const;                                    // 0x193BA0
    bool beside(CoursePlace p, const physics::Vec3& place, physics::Real& distance) const;         // 0x194990
    void look_in(int area, const physics::Vec3& place, Best& best) const;
    CoursePlace search(CoursePlace found, const physics::Vec3& place, int own, int hint) const;    // 0x194440

    DrivingLine line_;
    int segments_ = 0;
};

// Where a car is put. `spot` is its place across the road: 0 the centre; 1, 3, 5 and 8 are 1.5, 3, 4.5 and 1.5 m towards
// edge a; 2, 4, 6 and 7 the same towards edge b; 9 and 10 half way to edge a and to edge b.
struct StartPlace {
    CoursePlace at;
    int spot = 0;
    bool up_line = true;       // facing the way the segments count
    physics::Real speed;       // km/h
    physics::Real from_end;    // metres back from the end of the line; 0: at `at`
};

// What the race's settings say about the way the cars stand (row +0x04, +0x05, +0xED0, +0xED1, +0xF04).
struct StartOrder {
    int course = 0;           // row of the course table
    int direction = 1;        // 1: gates of direction A, 0: direction B
    int kind = 0, sort = 0;   // +0xED0, +0xED1; what each value means is open
    bool shadow = false;      // one of the cars has bit 3 of its record's +0x6A0
    int cars = 1;
};
// Whether a race from `start` to `goal` goes against the way the segments count.
bool runs_down_line(const StartOrder& order, CoursePlace start, CoursePlace goal);
// The cars behind the start gate. (0x13ED20)
std::vector<StartPlace> start_grid(const CourseLine& line, const StartOrder& order, CoursePlace start, CoursePlace goal);
// The other start, with the last car coming back from the far end; `both` puts the first one there too. (0x13F830)
std::vector<StartPlace> start_from_far_end(const CourseLine& line, const StartOrder& order, CoursePlace start, CoursePlace goal,
                                           bool both);

} // namespace txrd2r
