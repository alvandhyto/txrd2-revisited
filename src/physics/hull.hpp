// A car's body as a box, and what a wall does to it (docs/specs/course_walls.md §1 and §4). What another car does to it is
// in car_contact.hpp.
#pragma once

#include <array>
#include <vector>

#include "physics/rigid_body.hpp"

namespace txrd2r::physics {

struct Box {
    struct Side { Vec3 normal; Real at; }; // `at`: the normal times any point of that side

    Vec3 centre, half, inverse_half;
    std::array<Vec3, 8> corner; // bit 0, 1 and 2: the low end along the first, second and third axis
    std::array<Side, 6> side;   // high ends of the three axes, then the low ends

    Box() = default;
    Box(const Vec3& low, const Vec3& high); // 0x15BEC0
    Box placed(const Mat4& at) const;       // 0x15BBD0
    void move(const Vec3& by);              // 0x15AFE0
};

struct Contact {                // +0x00 … +0x3C
    Vec3 point, normal;         // the normal points from the wall to the car
    Real depth;                 // how far the car is put back, m
    bool post = false;          // else a wall
    int id = 0;                 // contacts of one id count as one
    Real speed;                 // 9 when met head on, 0 when only grazed
};

struct Touch {                  // what is left of a contact until the next frame
    enum class Of : unsigned char { Wall, Post, Car };
    Of of = Of::Wall;
    Vec3 point, normal;
    Real blow;                  // the push that stopped the car going in, N s
};

// The port's own (course_walls.md §7): the body seen from above, the way round that has its inside where a turn goes on.
struct BodyOutline {
    struct Point { Real x, z; };
    std::vector<Point> points; // in the car's own axes
    Real height;               // that they are at
};

struct Hull {
    Vec3 low, high;             // the box in the car's own axes
    Real friction;              // +0x704 of the figures
    bool own_friction = false;  // a wall's own friction doesn't count (+0x10C)
    const BodyOutline* outline = nullptr; // meets walls and posts in place of the box; null: the box, as in the game
    Box before, now;            // in the world, a frame ago and at present
    std::vector<Touch> touches; // the latest first
    int* touch_room = nullptr;  // how many more all the cars together may keep in this frame; none: no end

    // What other cars do in a frame, until `take_pushes`.
    static constexpr Vec3 kShiftShare{1.0f, 0.25f, 1.0f}; // +0xC0: how much of a shift counts along the world's axes
    Vec3 shifted;               // +0x120
    Vec3 push, turning;         // +0x90, +0xA0
    int pushes = 0;             // +0xB0
    bool placed = true;         // +0x114: put somewhere since the last frame

    Real radius() const { return Real(0.5f) * length(high - low); }
    void place(const RigidBody& body);   // where the body is, at rest
    void advance(const RigidBody& body, Real lift); // 0x15A100; its floor is `lift` higher
    // Puts the body out of the deepest contact and takes the speed into each of them from it. (0x157E90)
    void answer(RigidBody& body, const std::vector<Contact>& contacts);
    void keep(const Touch& touch);     // 0x1586F0
    void take_pushes(RigidBody& body); // the end of 0x159340
};

} // namespace txrd2r::physics
