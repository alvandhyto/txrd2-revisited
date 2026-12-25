// When the pictures between two ticks are for (docs/dev/APP.md "More pictures than ticks").
#pragma once

#include "base/bytes.hpp"

namespace txrd2r {

class PictureClock {
public:
    // How far a picture drawn `now` is from the last tick but one to the last, 0 to 1, when `into` of the next one has passed. Pictures
    // reach the screen evenly, `refresh` apart (0: not known), but the program comes round to them now a little earlier, now later:
    // that is evened out. All in nanoseconds.
    float share(u64 now, u64 into, u64 tick, u64 refresh);

private:
    double last_ = 0;  // when the last picture was for
    bool any_ = false;
};

} // namespace txrd2r
