// Menu cursors over a mask of enabled items (docs/specs/frontend.md §4.3–4.4).
#pragma once

#include "base/bytes.hpp"

namespace txrd2r {

// frontend.md §4.3 (0x1E9B70): from `index`, step by `step` (-1, 0 or +1) through bit positions 0..31 of `mask`,
// wrapping 31 → 0 and 0 → 31, until a set bit. Step 0 keeps an enabled index, otherwise searches upward. An empty
// mask returns `index` unchanged.
int step_enabled(u32 mask, int index, int step);

// frontend.md §4.4: what a cursor move reports.
enum class MoveKind : u8 {
    Moved = 0,   // moved the expected way
    Wrapped = 1, // went past an end
    Stayed = 2,  // index unchanged
};

struct CursorMove {
    int index;
    MoveKind kind;
};

// A move by -1 (left/up) or +1 (right/down), with the kind the original's navigator returns.
CursorMove move_cursor(u32 mask, int index, int step);

} // namespace txrd2r
