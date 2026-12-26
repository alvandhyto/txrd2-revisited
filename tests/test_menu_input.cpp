// Menu codes and cursors (docs/specs/input.md §3, docs/specs/frontend.md §4.3–4.4). Unit tests only.

#include "test.hpp"

#include "input/menu_code.hpp"
#include "menu/cursor.hpp"

using namespace txrd2r;

namespace {

PadState press(u16 buttons, u16 held_before = 0)
{
    PadState p;
    p.held = static_cast<u16>(buttons | held_before);
    p.pressed = buttons;
    return p;
}

} // namespace

TXRD2R_TEST(menu_code_confirm_back)
{
    MenuCodeReader r;
    CHECK(r.next(press(kPadCross)) == MenuCode::Confirm);
    CHECK(r.next(press(kPadCircle)) == MenuCode::Confirm);
    CHECK(r.next(press(kPadTriangle)) == MenuCode::Back);
    CHECK(r.next(press(kPadSquare)) == MenuCode::Back);
    CHECK(r.next(PadState{}) == MenuCode::None);
}

TXRD2R_TEST(menu_code_priority)
{
    // input.md §3: confirm beats back beats start; left beats up.
    MenuCodeReader r;
    CHECK(r.next(press(kPadCross | kPadTriangle | kPadStart)) == MenuCode::Confirm);
    MenuCodeReader r2;
    CHECK(r2.next(press(kPadTriangle | kPadStart)) == MenuCode::Back);
    MenuCodeReader r3;
    CHECK(r3.next(press(kPadUp | kPadLeft)) == MenuCode::Left);
}

TXRD2R_TEST(menu_code_repeat_and_stick)
{
    MenuCodeReader r;
    PadState held;
    held.held = kPadRight;
    held.pressed = kPadRight;
    CHECK(r.next(held) == MenuCode::Right); // first frame
    held.pressed = 0;
    int repeats = 0;
    for (int f = 1; f < MenuCodeReader::kRepeatDelay; ++f) repeats += r.next(held) == MenuCode::Right;
    CHECK(repeats == 0);
    CHECK(r.next(held) == MenuCode::Right); // the delay has passed
    MenuCodeReader s;
    PadState stick;
    stick.ly = 10;
    CHECK(s.next(PadState{}) == MenuCode::None);
    CHECK(s.next(stick) == MenuCode::Up);
}

TXRD2R_TEST(menu_code_held_from_the_page_before)
{
    // What is still down when a page comes is no press there, until it repeats.
    MenuCodeReader r;
    PadState held;
    held.held = kPadR1;
    held.ly = 10;
    int codes = 0;
    for (int f = 0; f < MenuCodeReader::kRepeatDelay - 1; ++f) codes += r.next(held) != MenuCode::None;
    CHECK(codes == 0);
    CHECK(r.next(held) != MenuCode::None);
}

TXRD2R_TEST(cursor_step_wraps_and_skips)
{
    // frontend.md §4.3: six icons, VS (bit 3) disabled.
    const u32 mask = 0x3F & ~(1u << 3);
    CHECK(step_enabled(mask, 2, 1) == 4);
    CHECK(step_enabled(mask, 4, -1) == 2);
    CHECK(step_enabled(mask, 5, 1) == 0);
    CHECK(step_enabled(mask, 0, -1) == 5);
    CHECK(step_enabled(mask, 3, 0) == 4); // disabled: search upward
    CHECK(step_enabled(mask, 2, 0) == 2);
    CHECK(step_enabled(0, 7, 1) == 7);
    // List: only NEW GAME (bit 1).
    CHECK(step_enabled(0x2, 0, 0) == 1);
}

TXRD2R_TEST(cursor_move_kinds)
{
    CHECK(move_cursor(0x3F, 1, 1).kind == MoveKind::Moved);
    CHECK(move_cursor(0x3F, 5, 1).kind == MoveKind::Wrapped);
    CHECK(move_cursor(0x3F, 0, -1).kind == MoveKind::Wrapped);
    CHECK(move_cursor(0x3F, 3, -1).kind == MoveKind::Moved);
    const CursorMove one = move_cursor(0x2, 1, 1);
    CHECK(one.index == 1 && one.kind == MoveKind::Stayed);
}
