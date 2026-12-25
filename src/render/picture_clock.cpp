#include "render/picture_clock.hpp"

#include <algorithm>
#include <cmath>

namespace txrd2r {

float PictureClock::share(u64 now, u64 into, u64 tick, u64 refresh)
{
    constexpr double kPull = 1.0 / 16; // of the difference to the real time that goes with each picture
    const double real = static_cast<double>(now), whole = static_cast<double>(tick);
    double even = real;
    if (any_ && refresh > 0) {
        const double each = static_cast<double>(refresh), gone = std::max(1.0, std::round((real - last_) / each));
        const double due = last_ + gone * each;
        if (std::fabs(real - due) < each) even = due + (real - due) * kPull; // else something held the program up: start over
    }
    any_ = true;
    last_ = even;
    return static_cast<float>(std::clamp((static_cast<double>(into) + even - real) / whole, 0.0, 1.0));
}

} // namespace txrd2r
