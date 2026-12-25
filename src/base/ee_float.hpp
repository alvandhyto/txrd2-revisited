// The console's float units (docs/specs/physics.md §1). They cut results off instead of rounding them, have no
// denormals, no infinities and no not-a-numbers, and the main unit drops low bits of the smaller operand before it
// adds. Values the game cuts to whole numbers for show, or steps many times a second, come out different unless that is
// copied, and copying it is also what makes every computer the port runs on agree.
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>

namespace txrd2r::ee {

inline constexpr float kMax = 3.40282347e38f; // what an overflow or a division by zero gives

inline std::uint32_t bits(float f) { return std::bit_cast<std::uint32_t>(f); }
inline float from_bits(std::uint32_t b) { return std::bit_cast<float>(b); }
inline int exponent(float f) { return static_cast<int>(bits(f) >> 23 & 0xFF); }
inline float flush(float f) { return exponent(f) ? f : from_bits(bits(f) & 0x80000000u); }

inline float toward_zero(double exact)
{
    float f = static_cast<float>(exact);
    if (std::isinf(f))
        f = std::copysign(kMax, f);
    else if (std::fabs(static_cast<double>(f)) > std::fabs(exact))
        f = std::nextafter(f, 0.0f);
    return flush(f);
}

// The main unit lines the smaller operand up with the larger and keeps one bit below the larger one's last.
inline float add(float a, float b)
{
    a = flush(a);
    b = flush(b);
    const auto keep = [](float f, int apart) {
        return from_bits(bits(f) & (apart >= 25 ? 0x80000000u : 0xFFFFFFFFu << (apart - 1)));
    };
    const int apart = exponent(a) - exponent(b);
    if (apart > 0)
        b = keep(b, apart);
    else if (apart < 0)
        a = keep(a, -apart);
    return toward_zero(static_cast<double>(a) + b);
}
inline float sub(float a, float b) { return add(a, -b); }
inline float mul(float a, float b) { return toward_zero(static_cast<double>(flush(a)) * flush(b)); }
inline float div(float a, float b)
{
    a = flush(a);
    b = flush(b);
    return b == 0.0f ? std::copysign(kMax, std::signbit(a) != std::signbit(b) ? -1.0f : 1.0f)
                     : toward_zero(static_cast<double>(a) / b);
}
inline float sqrt(float a) { return static_cast<float>(std::sqrt(static_cast<double>(std::fabs(flush(a))))); }

// The game's own double multiplication (0x129548, software) also drops what doesn't fit: 1280 x 0.7 is a hair under 896.
inline double mul_double(double a, double b)
{
    const double p = a * b, error = std::fma(a, b, -p);
    return (p > 0 && error < 0) || (p < 0 && error > 0) ? std::nextafter(p, 0.0) : p;
}

// The vector unit adds without dropping bits first. Everything else about it is the same, but its root is cut off too.
inline float vector_add(float a, float b)
{
    const double x = flush(a), y = flush(b), sum = x + y;
    const double t = sum - x, error = (x - (sum - t)) + (y - t);
    return toward_zero((sum > 0 && error < 0) || (sum < 0 && error > 0) ? std::nextafter(sum, 0.0) : sum);
}
inline float vector_sqrt(float a) { return toward_zero(std::sqrt(static_cast<double>(std::fabs(flush(a))))); }

// A number of the main unit, so that formulas can be written as formulas. a + b * c cuts twice, as the console does.
struct Real {
    float v = 0.0f;
    constexpr Real() = default;
    constexpr Real(float f) : v(f) {}
    explicit operator float() const { return v; }
    Real operator-() const { return {-v}; }
    Real& operator+=(Real o) { return *this = add(v, o.v); }
    Real& operator-=(Real o) { return *this = sub(v, o.v); }
    Real& operator*=(Real o) { return *this = mul(v, o.v); }
    friend Real operator+(Real a, Real b) { return add(a.v, b.v); }
    friend Real operator-(Real a, Real b) { return sub(a.v, b.v); }
    friend Real operator*(Real a, Real b) { return mul(a.v, b.v); }
    friend Real operator/(Real a, Real b) { return div(a.v, b.v); }
    friend bool operator==(Real a, Real b) { return a.v == b.v; }
    friend bool operator<(Real a, Real b) { return a.v < b.v; }
    friend bool operator<=(Real a, Real b) { return a.v <= b.v; }
    friend bool operator>(Real a, Real b) { return a.v > b.v; }
    friend bool operator>=(Real a, Real b) { return a.v >= b.v; }
};
inline Real abs(Real a) { return std::fabs(a.v); }
inline Real sqrt(Real a) { return sqrt(a.v); }

} // namespace txrd2r::ee
