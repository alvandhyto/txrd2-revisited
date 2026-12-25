#include "physics/vector.hpp"

#include "base/ee_math.hpp"

namespace txrd2r::physics {

namespace {

Real vadd(Real a, Real b) { return ee::vector_add(a.v, b.v); }

// y before x is the order the game's routines run in, and it decides the last bit.
Real along(const Vec3& v, Real x, Real y, Real z) { return v.y * y + v.x * x + v.z * z; }

} // namespace

Vec3 operator+(const Vec3& a, const Vec3& b) { return {vadd(a.x, b.x), vadd(a.y, b.y), vadd(a.z, b.z)}; }
Vec3 operator-(const Vec3& a, const Vec3& b) { return {vadd(a.x, -b.x), vadd(a.y, -b.y), vadd(a.z, -b.z)}; }
Vec3 operator*(const Vec3& a, Real s) { return {a.x * s, a.y * s, a.z * s}; }
Vec3 scaled(const Vec3& a, const Vec3& b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
Real dot(const Vec3& a, const Vec3& b) { return vadd(vadd(a.x * b.x, a.y * b.y), a.z * b.z); }
Real root(Real a) { return ee::vector_sqrt(a.v); }
Real length(const Vec3& a) { return root(dot(a, a)); }

Vec3 cross(const Vec3& a, const Vec3& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Real normalize(Vec3& a)
{
    const Real size = length(a);
    a = a * (Real(1.0f) / size);
    return size;
}

Quat turn_about(const Vec3& axis, Real angle)
{
    if (angle == Real(0.0f))
        return {};
    const Real half = Real(0.5f) * angle, s = ee::sin(half);
    return {s * axis.x, s * axis.y, s * axis.z, ee::cos(half)};
}

Quat operator*(const Quat& a, const Quat& b)
{
    return {a.x * b.w + a.w * b.x + a.y * b.z - a.z * b.y, a.y * b.w + a.w * b.y + a.z * b.x - a.x * b.z,
            a.z * b.w + a.w * b.z + a.x * b.y - a.y * b.x, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

void normalize(Quat& q)
{
    const Real s = Real(1.0f) / ee::sqrt(q.x * q.x + q.w * q.w + q.y * q.y + q.z * q.z);
    q = {q.x * s, q.y * s, q.z * s, q.w * s};
}

Mat4 identity()
{
    Mat4 r;
    for (std::size_t i = 0; i < 4; ++i)
        r.m[i][i] = 1.0f;
    return r;
}

Mat4 operator*(const Mat4& a, const Mat4& b)
{
    Mat4 r;
    for (std::size_t i = 0; i < 4; ++i)
        for (std::size_t k = 0; k < 4; ++k) {
            Real sum = a.m[i][0] * b.m[0][k];
            for (std::size_t j = 1; j < 4; ++j)
                sum = vadd(sum, a.m[i][j] * b.m[j][k]);
            r.m[i][k] = sum;
        }
    return r;
}

void set_turn(Mat4& m, const Quat& q)
{
    const Real s = Real(2.0f) / (q.y * q.y + q.x * q.x + q.z * q.z + q.w * q.w);
    const Real xs = q.x * s, ys = q.y * s, zs = q.z * s;
    const Real wx = q.w * xs, wy = q.w * ys, wz = q.w * zs;
    const Real xx = q.x * xs, xy = q.x * ys, xz = q.x * zs, yy = q.y * ys, yz = q.y * zs, zz = q.z * zs;
    const Real one = 1.0f;
    m.set_row(0, {one - (yy + zz), xy + wz, xz - wy});
    m.set_row(1, {xy - wz, one - (xx + zz), yz + wx});
    m.set_row(2, {xz + wy, yz - wx, one - (xx + yy)});
}

Quat turn_of(const Mat4& matrix)
{
    const auto& m = matrix.m;
    const Real trace = m[2][2] + (m[0][0] + m[1][1]);
    const Real half = 0.5f, one = 1.0f;
    if (trace > Real(0.0f)) {
        const Real r = root(one + trace), s = half / r;
        return {s * (m[1][2] - m[2][1]), s * (m[2][0] - m[0][2]), s * (m[0][1] - m[1][0]), half * r};
    }
    std::size_t i = m[1][1] <= m[0][0] ? 0 : 1;
    if (!(m[2][2] <= m[i][i]))
        i = 2;
    const std::size_t j = (i + 1) % 3, k = (j + 1) % 3;
    const Real r = root(one + (m[i][i] - (m[j][j] + m[k][k])));
    std::array<Real, 3> v;
    v[i] = half * r;
    const Real s = r == Real(0.0f) ? r : half / r;
    v[j] = s * (m[i][j] + m[j][i]);
    v[k] = s * (m[i][k] + m[k][i]);
    return {v[0], v[1], v[2], s * (m[j][k] - m[k][j])};
}

Vec3 rotate(const Vec3& v, const Mat4& m)
{
    const Vec3 a = m.row(0), b = m.row(1), c = m.row(2);
    return {along(v, a.x, b.x, c.x), along(v, a.y, b.y, c.y), along(v, a.z, b.z, c.z)};
}

Vec3 rotate_back(const Vec3& v, const Mat4& m)
{
    const Vec3 a = m.row(0), b = m.row(1), c = m.row(2);
    return {along(v, a.x, a.y, a.z), along(v, b.x, b.y, b.z), along(v, c.x, c.y, c.z)};
}

Vec3 transform(const Vec3& v, const Mat4& m)
{
    const Vec3 r = rotate(v, m), at = m.row(3); // here the place is added on the main unit
    return {at.x + r.x, at.y + r.y, at.z + r.z};
}

} // namespace txrd2r::physics
