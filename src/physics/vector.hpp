// Vectors, turns and matrices as the game's shared 3-D routines work them out (docs/specs/physics.md §2). Some run on
// the console's vector unit and some on the main one, and the two add differently, so each says which it is.
#pragma once

#include <array>

#include "base/ee_float.hpp"

namespace txrd2r::physics {

using ee::Real;

struct Vec3 {
    Real x, y, z;
};

Vec3 operator+(const Vec3& a, const Vec3& b);  // vector unit
Vec3 operator-(const Vec3& a, const Vec3& b);  // vector unit
Vec3 operator*(const Vec3& a, Real s);
Vec3 scaled(const Vec3& a, const Vec3& b);     // axis by axis
inline Vec3& operator+=(Vec3& a, const Vec3& b) { return a = a + b; }
inline Vec3& operator*=(Vec3& a, Real s) { return a = a * s; }
Real dot(const Vec3& a, const Vec3& b);        // vector unit
Real length(const Vec3& a);                    // vector unit
Real root(Real a);                             // vector unit
Vec3 cross(const Vec3& a, const Vec3& b);      // main unit
// Scales `a` to length one and returns how long it was; a vector of no length stays one.
Real normalize(Vec3& a);

// A turn about an axis, w last.
struct Quat {
    Real x, y, z, w = 1.0f;
};
Quat turn_about(const Vec3& axis, Real angle);
Quat operator*(const Quat& a, const Quat& b);
void normalize(Quat& q);

// Rows are the axes of the thing and then its place, so a point goes through as a row on the left.
struct Mat4 {
    std::array<std::array<Real, 4>, 4> m{};
    Vec3 row(int i) const { const auto& r = m[static_cast<std::size_t>(i)]; return {r[0], r[1], r[2]}; }
    void set_row(int i, const Vec3& v) { auto& r = m[static_cast<std::size_t>(i)]; r[0] = v.x; r[1] = v.y; r[2] = v.z; }
};
Mat4 identity();
Mat4 operator*(const Mat4& a, const Mat4& b);          // a first, then b; vector unit
void set_turn(Mat4& m, const Quat& q);                 // the three axes only
Quat turn_of(const Mat4& m);
Vec3 rotate(const Vec3& v, const Mat4& m);             // from the thing's axes to the world's
Vec3 rotate_back(const Vec3& v, const Mat4& m);
Vec3 transform(const Vec3& v, const Mat4& m);          // rotate, then add the place

} // namespace txrd2r::physics
