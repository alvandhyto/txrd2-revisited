// Two cars' boxes against each other: where they meet, and what that does to both (docs/specs/car_contact.md).
#pragma once

#include "physics/hull.hpp"

#include <array>

namespace txrd2r::physics {

struct Meeting {
    Vec3 point, normal;         // the normal points from b to a
    Vec3 out;                   // the way the two are put apart, a along it and b against it
    Real depth;
};

// The boxes of two cars, a frame ago and at present, each seen from the other: a point is measured in half sizes of the
// box it is seen from, so that box reaches from -1 to 1 along all three axes.
class BoxPair {
public:
    BoxPair(const Hull& a, const Hull& b) : a_(a), b_(b) {}

    // Whether a side of either box keeps the two apart now and did a frame ago. `side` remembers which, for the next
    // frame: 0 for none, else one bit. (0x15E770)
    bool apart(int& side);
    bool apart_after_move();                              // 0x15E560
    bool struck(Meeting& m) const;                        // 0x15EC60, 0x160200
    bool overlap(const Vec3& way, Meeting& m) const;      // 0x15ED20, 0x15FC90

    struct Corner { Vec3 at; int beyond; };               // which sides it lies beyond
    struct View {
        std::array<Vec3, 3> axis;                         // half the other box along its own axes
        Vec3 centre;
        int beyond = 0;                                   // which sides all of the other box lies beyond
        std::array<Corner, 8> corner;
    };

private:
    const Hull &a_, &b_;
    View b_before_, b_now_, a_before_, a_now_;            // of b as seen from a, and of a as seen from b
};

// Puts two cars apart and gathers in each what the other gives it. False when they don't meet. (0x15D210)
bool meet(Hull& a, RigidBody& body_a, Hull& b, RigidBody& body_b, int& side);

} // namespace txrd2r::physics
