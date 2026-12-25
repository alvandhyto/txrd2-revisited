#include "base/ee_math.hpp"

#include <array>

namespace txrd2r::ee {

namespace {

// The published constants, as decimals. The game's compiler cut them off where others round.
constexpr Real cut(double published)
{
    const float f = static_cast<float>(published);
    const bool beyond = published < 0 ? static_cast<double>(f) < published : static_cast<double>(f) > published;
    return beyond ? std::bit_cast<float>(std::bit_cast<std::uint32_t>(f) - 1) : f;
}
std::uint32_t size_of(Real x) { return bits(x.v) & 0x7FFFFFFFu; } // orders numbers by how large they are
bool negative(Real x) { return bits(x.v) >> 31; }
float whole(Real x) { return static_cast<float>(static_cast<std::int32_t>(x.v)); }

constexpr Real kHalfPi = cut(1.5707962513e+00), kPi = cut(3.1415925026e+00), kPiTail = cut(1.5099578832e-07);
constexpr std::uint32_t kQuarterPi = 0x3F490FD8; // as far as the sine and cosine series are used as they are

// One polynomial in z, highest power first.
template <std::size_t N>
Real series(Real z, const std::array<Real, N>& k)
{
    Real sum = k[0];
    for (std::size_t i = 1; i < N; ++i)
        sum = k[i] + z * sum;
    return sum;
}

// What an angle leaves after taking away quarter turns, with the part that no longer fitted.
struct Reduced {
    Real rest, tail;
    int quarters = 0;
};

Reduced reduce(Real x)
{
    static constexpr Real kFirst = cut(1.5707855225e+00), kFirstTail = cut(1.0804334124e-05),
                          kSecond = cut(1.0804273188e-05), kSecondTail = cut(6.0770999344e-11),
                          kThird = cut(6.0770943833e-11), kThirdTail = cut(6.1232342629e-17);
    static constexpr Real kPerQuarter = cut(6.3661980629e-01);
    const std::uint32_t size = size_of(x);
    if (size <= kQuarterPi)
        return {x, 0.0f, 0};
    const Real sign = negative(x) ? -1.0f : 1.0f;
    const Real a = abs(x);
    if (size <= 0x4016CBE3) { // up to three eighths of a turn
        Real z = a - kFirst, tail = kFirstTail;
        if ((size & 0xFFFFFFF0u) == 0x3FC90FD0) { // close to a quarter turn
            z = z - kSecond;
            tail = kSecondTail;
        }
        const Real rest = z - tail;
        return {sign * rest, sign * ((z - rest) - tail), negative(x) ? -1 : 1};
    }
    if (size > 0x43490F80) {
        // Beyond 128 quarter turns the game multiplies by a long table of 2/pi. The car step never gets there (wheel
        // angles are kept within one turn), so this is only a sound answer, not the game's last bit.
        const double turn = 1.5707963267948966192, d = x.v, n = std::nearbyint(d / turn);
        const double rest = std::fma(-n, turn, d) - n * 6.123233995736766e-17;
        return {toward_zero(rest), 0.0f, static_cast<int>(std::fmod(n, 4.0))};
    }
    const auto n = static_cast<std::int32_t>((a * kPerQuarter + Real(0.5f)).v);
    const Real fn = static_cast<float>(n);
    Real r = a - fn * kFirst, w = fn * kFirstTail, rest = r - w;
    // Close to a whole number of quarter turns? (A list in the original: the top of n x pi/2 for n up to 32.)
    const auto whole_turns = static_cast<float>(n * 1.5707963267948966);
    if (n >= 32 || (size & 0xFFFFFF00u) == (bits(whole_turns) & 0xFFFFFF00u)) {
        const int top = static_cast<int>(size >> 23);
        if (top - exponent(rest.v) > 8) { // too much cancelled: take the next piece of pi/2
            Real before = r;
            w = fn * kSecond;
            r = before - w;
            w = fn * kSecondTail - ((before - r) - w);
            rest = r - w;
            if (top - exponent(rest.v) > 25) {
                before = r;
                w = fn * kThird;
                r = before - w;
                w = fn * kThirdTail - ((before - r) - w);
                rest = r - w;
            }
        }
    }
    const Real tail = (r - rest) - w;
    return negative(x) ? Reduced{-rest, -tail, -n} : Reduced{rest, tail, n};
}

Real sin_series(Real x, Real tail, bool has_tail)
{
    if (size_of(x) < 0x32000000 && whole(x) == 0.0f)
        return x;
    const Real z = x * x, v = z * x;
    const Real r = series(z, std::array<Real, 5>{
        cut(1.5896910177e-10), cut(-2.5050759689e-08), cut(2.7557314297e-06), cut(-1.9841270114e-04),
        cut(8.3333337680e-03)});
    const Real first = cut(-1.6666667163e-01);
    if (!has_tail)
        return x + v * (first + z * r);
    return x - ((z * (Real(0.5f) * tail - v * r) - tail) - v * first);
}

Real cos_series(Real x, Real tail)
{
    const std::uint32_t size = size_of(x);
    if (size < 0x32000000 && whole(x) == 0.0f)
        return 1.0f;
    const Real z = x * x;
    const Real r = z * series(z, std::array<Real, 6>{
        cut(-1.1359647598e-11), cut(2.0875723372e-09), cut(-2.7557314297e-07), cut(2.4801587642e-05),
        cut(-1.3888889225e-03), cut(4.1666667908e-02)});
    const Real half = Real(0.5f) * z;
    if (size < 0x3E99999A)
        return Real(1.0f) - (half - (z * r - x * tail));
    const Real q = size > 0x3F480000 ? Real(0.28125f) : Real(from_bits(size - 0x01000000));
    return (Real(1.0f) - q) - ((half - q) - (z * r - x * tail));
}

Real tan_series(Real x, Real tail, bool inverse) // minus one over the tangent when inverse
{
    std::uint32_t size = size_of(x);
    const bool minus = negative(x);
    if (size < 0x31800000 && whole(x) == 0.0f) {
        if (inverse)
            return size == 0 ? Real(kMax) : Real(-1.0f) / x;
        return x;
    }
    const bool large = size > 0x3F2CA13F;
    if (large) {
        if (minus) {
            x = -x;
            tail = -tail;
        }
        x = (cut(7.8539812565e-01) - x) + (cut(3.7748947079e-08) - tail);
        tail = 0.0f;
    }
    const Real z = x * x, w = z * z;
    const Real odd = series(w, std::array<Real, 6>{
        cut(-1.8558637748e-05), cut(7.8179444245e-05), cut(5.8804126456e-04), cut(3.5920790397e-03),
        cut(2.1869488060e-02), cut(1.3333334029e-01)});
    const Real even = z * series(w, std::array<Real, 6>{
        cut(2.5907305768e-05), cut(7.1407252108e-05), cut(2.4646313977e-04), cut(1.4562094584e-03),
        cut(8.8632395491e-03), cut(5.3968254477e-02)});
    const Real s = z * x;
    Real r = tail + z * (s * (odd + even) + tail);
    r = r + cut(3.3333334327e-01) * s;
    const Real sum = x + r;
    if (large) {
        const Real v = inverse ? -1.0f : 1.0f;
        const Real part = x - (sum * sum / (sum + v) - r);
        return Real(minus ? -1.0f : 1.0f) * (v - (part + part));
    }
    if (!inverse)
        return sum;
    const auto top = [](Real f) { return Real(from_bits(bits(f.v) & 0xFFFFF000u)); };
    const Real head = top(sum), rest = r - (head - x);
    const Real a = Real(-1.0f) / sum, t = top(a);
    return t + a * ((t * head + Real(1.0f)) + t * rest);
}

} // namespace

Real sin(Real angle)
{
    if (size_of(angle) <= kQuarterPi)
        return sin_series(angle, 0.0f, false);
    const Reduced r = reduce(angle);
    switch (r.quarters & 3) {
    case 0: return sin_series(r.rest, r.tail, true);
    case 1: return cos_series(r.rest, r.tail);
    case 2: return -sin_series(r.rest, r.tail, true);
    default: return -cos_series(r.rest, r.tail);
    }
}

Real cos(Real angle)
{
    if (size_of(angle) <= kQuarterPi)
        return cos_series(angle, 0.0f);
    const Reduced r = reduce(angle);
    switch (r.quarters & 3) {
    case 0: return cos_series(r.rest, r.tail);
    case 1: return -sin_series(r.rest, r.tail, true);
    case 2: return -cos_series(r.rest, r.tail);
    default: return sin_series(r.rest, r.tail, true);
    }
}

Real tan(Real angle)
{
    if (size_of(angle) <= 0x3F490FDA)
        return tan_series(angle, 0.0f, false);
    const Reduced r = reduce(angle);
    return tan_series(r.rest, r.tail, r.quarters & 1);
}

Real atan(Real x)
{
    static constexpr std::array<Real, 4> kHigh{
        cut(4.6364760399e-01), cut(7.8539812565e-01), cut(9.8279368877e-01), cut(1.5707962513e+00)};
    static constexpr std::array<Real, 4> kLow{
        cut(5.0121582440e-09), cut(3.7748947079e-08), cut(3.4473217170e-08), cut(7.5497894159e-08)};
    const std::uint32_t size = size_of(x);
    const bool minus = negative(x);
    if (size >= 0x50800000)
        return minus ? -kHalfPi : kHalfPi;
    int piece = -1;
    if (size < 0x3EE00000) {
        if (size < 0x31000000)
            return x;
    } else {
        x = abs(x);
        if (size < 0x3F300000) {
            piece = 0;
            x = ((x + x) - Real(1.0f)) / (x + Real(2.0f));
        } else if (size < 0x3F980000) {
            piece = 1;
            x = (x - Real(1.0f)) / (x + Real(1.0f));
        } else if (size < 0x401C0000) {
            piece = 2;
            x = (x - Real(1.5f)) / (x * Real(1.5f) + Real(1.0f));
        } else {
            piece = 3;
            x = Real(-1.0f) / x;
        }
    }
    const Real z = x * x, w = z * z;
    const Real s1 = z * series(w, std::array<Real, 6>{
        cut(1.6285819933e-02), cut(4.9768779427e-02), cut(6.6610731184e-02), cut(9.0908870101e-02),
        cut(1.4285714924e-01), cut(3.3333334327e-01)});
    const Real s2 = w * series(w, std::array<Real, 5>{
        cut(-3.6531571299e-02), cut(-5.8335702866e-02), cut(-7.6918758452e-02), cut(-1.1111110449e-01),
        cut(-2.0000000298e-01)});
    if (piece < 0)
        return x - x * (s1 + s2);
    const auto i = static_cast<std::size_t>(piece);
    const Real angle = kHigh[i] - ((x * (s1 + s2) - kLow[i]) - x);
    return minus ? -angle : angle;
}

Real atan2(Real y, Real x)
{
    if (bits(x.v) == 0x3F800000)
        return atan(y);
    const bool left = negative(x), below = negative(y);
    if (size_of(y) <= 0x007FFFFF)
        return !left ? y : below ? -kPi : kPi;
    if (size_of(x) <= 0x007FFFFF)
        return below ? -kHalfPi : kHalfPi;
    const int apart = (static_cast<int>(size_of(y)) - static_cast<int>(size_of(x))) >> 23;
    Real angle;
    if (apart > 60)
        angle = kHalfPi;
    else if (left && apart < -60)
        angle = 0.0f;
    else
        angle = atan(abs(y / x));
    if (!left)
        return below ? -angle : angle;
    return below ? (angle - kPiTail) - kPi : kPi - (angle - kPiTail);
}

Real floor(Real x)
{
    const Real f = flush(x.v);
    return exponent(f.v) >= 127 + 23 ? f : Real(std::floor(f.v));
}

Real asin(Real x)
{
    if (abs(x) < Real(7.450580597e-9f)) // 1 / 2^27: too small to differ
        return x;
    if (abs(x) >= Real(0.5f)) // nothing in the port asks for this
        return atan2(x, sqrt(Real(1.0f) - x * x));
    const Real t = x * x;
    const Real p = t * series(t, std::array<Real, 6>{
        cut(3.4793309169e-05), cut(7.9153501429e-04), cut(-4.0055535734e-02), cut(2.0121252537e-01),
        cut(-3.2556581497e-01), cut(1.6666667163e-01)});
    const Real q = series(t, std::array<Real, 5>{
        cut(7.7038154006e-02), cut(-6.8828397989e-01), cut(2.0209457874e+00), cut(-2.4033949375e+00), 1.0f});
    return x + x * (p / q);
}

Real acos(Real x)
{
    const Real half_pi = cut(1.5707962513e+00), rest = cut(7.5497894159e-08), one = 1.0f, half = 0.5f;
    const auto ratio = [&](Real t) {
        const Real p = t * series(t, std::array<Real, 6>{
            cut(3.4793309169e-05), cut(7.9153501429e-04), cut(-4.0055535734e-02), cut(2.0121252537e-01),
            cut(-3.2556581497e-01), cut(1.6666667163e-01)});
        return p / series(t, std::array<Real, 5>{
            cut(7.7038154006e-02), cut(-6.8828397989e-01), cut(2.0209457874e+00), cut(-2.4033949375e+00), one});
    };
    const Real size = abs(x);
    if (size == one)
        return negative(x) ? kPi : Real(0.0f);
    if (size > one)
        return (x - x) / (x - x);
    if (size < half)
        return size <= Real(6.938893904e-18f) ? half_pi : half_pi - (x - (rest - x * ratio(x * x)));
    if (negative(x)) {
        const Real t = (x + one) * half, s = sqrt(t), a = s + (ratio(t) * s - rest);
        return kPi - (a + a);
    }
    const Real t = (one - x) * half, s = sqrt(t), high = from_bits(bits(s.v) & 0xFFFFF000u);
    const Real a = high + (ratio(t) * s + (t - high * high) / (s + high));
    return a + a;
}

Real pow(Real x, Real y)
{
    const Real one = 1.0f;
    if (y == Real(0.0f) || x == one)
        return one;
    if (y == one)
        return x;
    if (y == Real(2.0f))
        return x * x;
    if (y == Real(0.5f))
        return sqrt(x);
    const auto top = [](Real f) { return Real(from_bits(bits(f.v) & 0xFFFFF000u)); };

    // The logarithm to base two, in two parts: x is near 1 or near 1.5 once its exponent is off.
    std::uint32_t ix = size_of(x);
    int n = static_cast<int>(ix >> 23) - 127;
    const std::uint32_t part = ix & 0x7FFFFFu;
    ix = part | 0x3F800000u;
    std::uint32_t k = 0;
    if (part > 0x1CC471 && part <= 0x5DB3D6) {
        k = 1;
    } else if (part > 0x5DB3D6) {
        ++n;
        ix -= 0x00800000u;
    }
    const Real base = k ? 1.5f : 1.0f, high = k ? cut(5.8496093750e-01) : Real(0.0f);
    const Real low = k ? cut(1.56322085e-06) : Real(0.0f);
    const Real a = from_bits(ix), u = a - base, v = one / (a + base), s = u * v, sh = top(s);
    const Real th = from_bits(((ix >> 1) | 0x20000000u) + 0x00040000u + (k << 21)), tl = a - (th - base);
    const Real sl = v * ((u - sh * th) - sh * tl);
    const Real s2 = s * s;
    Real r = s2 * s2 * series(s2, std::array<Real, 6>{
        cut(2.0697501302e-01), cut(2.3066075146e-01), cut(2.7272811532e-01), cut(3.3333334327e-01),
        cut(4.2857143283e-01), cut(6.0000002384e-01)});
    r = r + sl * (sh + s);
    const Real sh2 = sh * sh, three = 3.0f;
    const Real ch = top((sh2 + three) + r), cl = r - ((ch - three) - sh2);
    const Real uh = sh * ch, ul = sl * ch + cl * s;
    const Real ph = top(uh + ul), pl = ul - (ph - uh);
    const Real zh = cut(9.6179199219e-01) * ph;
    const Real zl = (ph * cut(4.7017383622e-06) + pl * cut(9.6179670095e-01)) + low;
    const Real whole_part = static_cast<float>(n);
    const Real t1 = top(((zh + zl) + high) + whole_part), t2 = zl - (((t1 - whole_part) - high) - zh);

    // Times y, again in two parts, and back.
    const Real y1 = top(y);
    const Real l = (y - y1) * t1 + y * t2;
    Real h = y1 * t1;
    Real z = l + h;
    if (z >= Real(128.0f))
        return kMax;
    if (z <= Real(-126.0f))
        return 0.0f;
    const auto j = static_cast<std::int32_t>(bits(z.v));
    const std::uint32_t size = size_of(z);
    int m = 0;
    if (size > 0x3F000000) { // take the nearest whole power of two out
        const auto up = static_cast<std::uint32_t>(j) + (0x00800000u >> (static_cast<int>(size >> 23) - 126));
        const int e = static_cast<int>((up & 0x7FFFFFFFu) >> 23) - 127;
        m = static_cast<int>(((up & 0x7FFFFFu) | 0x00800000u) >> (23 - e));
        if (j < 0)
            m = -m;
        h = h - Real(from_bits(up & ~(0x7FFFFFu >> e)));
        z = l + h;
    }
    const Real t = top(z);
    const Real eh = t * cut(6.93145752e-01);
    const Real el = (l - (t - h)) * cut(6.9314718246e-01) + t * cut(1.42860654e-06);
    z = eh + el;
    const Real rest = el - (z - eh);
    const Real zz = z * z;
    const Real c = z - zz * series(zz, std::array<Real, 5>{
        cut(4.1381369442e-08), cut(-1.6533901999e-06), cut(6.6137559770e-05), cut(-2.7777778450e-03),
        cut(1.6666667163e-01)});
    const Real e = (z * c) / (c - Real(2.0f)) - (rest + z * rest);
    const Real f = one - (e - z);
    return from_bits(bits(f.v) + (static_cast<std::uint32_t>(m) << 23));
}

} // namespace txrd2r::ee
