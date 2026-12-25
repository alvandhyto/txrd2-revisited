#include "menu/cursor.hpp"

namespace txrd2r {

int step_enabled(u32 mask, int index, int step)
{
    if (mask == 0) return index;
    auto enabled = [&](int i) { return ((mask >> i) & 1u) != 0; };
    if (step == 0) {
        if (index >= 0 && index < 32 && enabled(index)) return index;
        step = 1;
    }
    int i = index;
    for (int n = 0; n < 33; ++n) {
        if (step < 0)
            i = (i <= 0) ? 31 : i - 1;
        else
            i = (i >= 31) ? 0 : i + 1;
        if (enabled(i)) return i;
    }
    return index;
}

CursorMove move_cursor(u32 mask, int index, int step)
{
    const int to = step_enabled(mask, index, step);
    MoveKind kind = MoveKind::Stayed;
    if (to != index) kind = ((to > index) == (step > 0)) ? MoveKind::Moved : MoveKind::Wrapped;
    return {to, kind};
}

} // namespace txrd2r
