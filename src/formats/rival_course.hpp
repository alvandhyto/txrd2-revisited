// What a rival knows about a course: where to drive, how fast, and its bends (docs/formats/rival_course.md).
#pragma once

#include "base/bytes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace txrd2r {

class ExeImage;

struct RivalPoint {  // one for every two segments of the driving line
    int speed = 0;   // km/h, for a car that holds the road as `RivalCourse::steady` says
    int across = 0;  // thousandths of the road's width from edge a
    int hold = 0;    // thousandths: what the car's own hold is measured against
};

struct RivalSection { // a bend or a straight
    int kind = 0;     // 1 and 2 bends, seen going up the line; 3 a straight; others as they are
    int first = 0, last = 0; // segments, counted through all areas
    float radius = 0; // of a bend, m, either sign. A straight has its direction here and in what follows
    int middle = -1;  // the segment in the middle of a bend

    // Going down the line the two kinds of bends change places.
    int kind_seen(bool down) const { return down && kind == 1 ? 2 : down && kind == 2 ? 1 : kind; }
};

struct RivalCourse {
    float steady = 0;  // +0x0C
    std::vector<RivalPoint> points;
    std::vector<RivalSection> sections;
    // The section `step` (1 or −1) from `section`. The game doesn't stop at the ends of the list. Before the first one it
    // reads the last points as one, kept here; what comes after the last one isn't in the file, and here has kind 0.
    const RivalSection& beside(int section, int step) const;
    RivalSection before_first, after_last;
};

// The archive entry for a row of the course table and a direction (1 for A, 0 for B); −1 for none. (0x1BCCF0)
int rival_course_entry(const ExeImage& exe, int course, int direction);
std::optional<RivalCourse> decode_rival_course(ByteSpan file, std::string* error); // 0x1BC780

} // namespace txrd2r
