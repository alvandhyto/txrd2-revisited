// The touch controls (docs/dev/TOUCH.md). Unit tests only.

#include "test.hpp"

#include "input/pad.hpp"
#include "input/touch.hpp"
#include "menu/tap_targets.hpp"
#include "menu/touch_pictures.hpp"

#include <algorithm>
#include <cmath>

using namespace txrd2r;

namespace {

using Id = TouchControl::Id;

constexpr float kPhoneWidth = 19.5f / 9;

TouchControls on_phone(TouchUse use)
{
    TouchControls t;
    t.set_window(kPhoneWidth);
    t.set_use(use);
    return t;
}

TouchPoint place(const TouchControls& t, Id id)
{
    for (const TouchControl& c : t.controls())
        if (c.id == id) return c.at;
    CHECK(false);
    return {};
}

bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

std::vector<TapPlace> column(int n)
{
    std::vector<TapPlace> places;
    for (int i = 0; i < n; ++i) places.push_back({100, 100 + 30.0f * static_cast<float>(i), 300, 124 + 30.0f * static_cast<float>(i)});
    return places;
}

} // namespace

TXRD2R_TEST(touch_a_short_tap_on_a_button_lasts_one_frame)
{
    TouchControls t = on_phone(TouchUse::Menu);
    t.finger_down(1, place(t, Id::Ok));
    t.finger_up(1);
    CHECK(t.next_frame().buttons == kPadCross);
    CHECK(t.next_frame().buttons == 0);
}

TXRD2R_TEST(touch_dpad_follows_the_finger)
{
    TouchControls t = on_phone(TouchUse::Menu);
    const TouchPoint pad = place(t, Id::DPad);
    t.finger_down(1, {pad.x - 0.1f, pad.y});
    CHECK(t.next_frame().buttons == kPadLeft);
    CHECK(t.next_frame().buttons == kPadLeft); // held
    t.finger_moved(1, {pad.x, pad.y + 0.1f});
    t.next_frame();
    CHECK(t.next_frame().buttons == kPadDown);
    t.finger_up(1);
    t.next_frame();
    CHECK(t.next_frame().buttons == 0);
}

TXRD2R_TEST(touch_menu_buttons_stay_beside_the_picture_on_a_phone)
{
    const float beside = (kPhoneWidth - 4.0f / 3) / 2;
    const TouchControls t = on_phone(TouchUse::Menu);
    for (const TouchControl& c : t.controls()) {
        CHECK(c.at.x + c.across <= beside || c.at.x - c.across >= kPhoneWidth - beside);
        CHECK(c.at.x - c.across > 0 && c.at.x + c.across < kPhoneWidth && c.at.y - c.down > 0 && c.at.y + c.down < 1);
    }
}

TXRD2R_TEST(touch_steers_from_where_the_thumb_lands)
{
    TouchControls t = on_phone(TouchUse::Drive);
    t.finger_down(1, {0.5f, 0.6f});
    CHECK(t.next_frame().steer == 0.0f);
    t.finger_moved(1, {0.5f + TouchControls::kFullLock / 2, 0.7f});
    CHECK(near(*t.next_frame().steer, 0.5f));
    t.finger_moved(1, {0.9f, 0.7f});
    CHECK(near(*t.next_frame().steer, 1.0f));
    t.finger_moved(1, {0.9f - TouchControls::kFullLock, 0.7f}); // the middle came along
    CHECK(near(*t.next_frame().steer, 0.0f));
    t.finger_up(1);
    CHECK(!t.next_frame().steer);
}

TXRD2R_TEST(touch_pedals_and_steering_work_together)
{
    TouchControls t = on_phone(TouchUse::Drive);
    const TouchPoint gas = place(t, Id::Accel), hand = place(t, Id::SideBrake), brake = place(t, Id::Brake);
    t.finger_down(1, {0.4f, 0.7f});
    t.finger_moved(1, {0.3f, 0.7f});
    t.finger_down(2, gas);
    TouchFrame f = t.next_frame();
    CHECK(f.steer && *f.steer < 0);
    CHECK(f.functions == key_function_bit(KeyFunction::Accel));
    // One thumb between gas and hand brake has both.
    t.finger_moved(2, {gas.x + (hand.x - gas.x) * 0.64f, gas.y + (hand.y - gas.y) * 0.64f});
    t.next_frame();
    f = t.next_frame();
    CHECK(f.functions == (key_function_bit(KeyFunction::Accel) | key_function_bit(KeyFunction::SideBrake)));
    t.finger_moved(2, brake);
    t.next_frame();
    CHECK(t.next_frame().functions == key_function_bit(KeyFunction::Brake));
}

TXRD2R_TEST(touch_every_driving_control_can_be_had_alone)
{
    TouchControls t = on_phone(TouchUse::DriveManual);
    u64 finger = 0;
    for (const TouchControl& c : std::vector(t.controls().begin(), t.controls().end())) {
        if (c.id == Id::Steer) continue;
        t.finger_down(++finger, c.at);
        t.finger_up(finger);
        const TouchFrame f = t.next_frame();
        CHECK(f.functions == c.functions && f.buttons == c.buttons);
    }
}

TXRD2R_TEST(touch_a_finger_kept_down_means_nothing_on_the_next_screen)
{
    TouchControls t = on_phone(TouchUse::Drive);
    t.finger_down(1, place(t, Id::Accel));
    t.next_frame();
    t.set_use(TouchUse::Menu); // where the confirm button is there
    const TouchFrame f = t.next_frame();
    CHECK(f.buttons == 0 && f.functions == 0);
    t.finger_up(1);
    CHECK(!t.next_frame().tap);
}

TXRD2R_TEST(touch_swipes_step_and_do_not_tap)
{
    TouchControls t = on_phone(TouchUse::Menu);
    t.finger_down(1, {1.0f, 0.5f});
    t.finger_moved(1, {1.0f - 0.24f, 0.5f});
    CHECK(t.next_frame().buttons == kPadRight);
    CHECK(t.next_frame().buttons == 0); // so that it counts as two presses
    CHECK(t.next_frame().buttons == kPadRight);
    t.finger_up(1);
    CHECK(!t.next_frame().tap);
    t.finger_down(1, {1.0f, 0.5f});
    t.finger_up(1);
    const TouchFrame f = t.next_frame();
    CHECK(f.tap && f.tap->x == 1.0f && f.buttons == 0);
}

TXRD2R_TEST(touch_pause_only_while_driving)
{
    TouchControls t = on_phone(TouchUse::Drive);
    t.pause();
    for (int i = 0; i < 5; ++i) CHECK(t.next_frame().functions == key_function_bit(KeyFunction::Pause));
    t.set_use(TouchUse::Menu);
    CHECK(t.next_frame().functions == 0);
    t.set_use(TouchUse::Drive);
    CHECK(t.next_frame().functions == 0);
}

TXRD2R_TEST(touch_stick_covers_its_whole_travel)
{
    CHECK(stick_for_steering(0) == 128);
    CHECK(stick_for_steering(1) > 245 && stick_for_steering(-1) < 10);
    for (float s = 0.05f; s < 1; s += 0.05f) {
        CHECK(stick_for_steering(s) >= stick_for_steering(s - 0.05f));
        const int right = 2 * stick_for_steering(s) - 255, left = 255 - 2 * stick_for_steering(-s);
        CHECK(std::abs(right - left) <= 2);
    }
}

TXRD2R_TEST(tap_moves_the_cursor_then_confirms)
{
    TapTargets taps;
    int cursor = 0, confirmed = 0, presses = 0;
    const auto frame = [&] {
        const u16 b = taps.next_buttons();
        taps.begin_frame();
        if (b & kPadDown) ++cursor, ++presses;
        if (b & kPadUp) --cursor, ++presses;
        if (b & kPadCross) ++confirmed;
        CHECK((b & (kPadLeft | kPadRight)) == 0);
        taps.offer(&cursor, cursor, column(6), false, false);
    };
    frame();
    taps.tap(200, 100 + 30 * 4 + 10);
    for (int i = 0; i < 60; ++i) frame();
    CHECK(cursor == 4 && presses == 4 && confirmed == 0);
    taps.tap(200, 100 + 30 * 4 + 10);
    for (int i = 0; i < 5; ++i) frame();
    CHECK(cursor == 4 && confirmed == 1);
    taps.tap(500, 100 + 30 * 3 + 10); // the line goes on beyond its frame
    for (int i = 0; i < 30; ++i) frame();
    CHECK(cursor == 3 && confirmed == 1);
    taps.tap(500, 20); // beside everything
    for (int i = 0; i < 5; ++i) frame();
    CHECK(cursor == 3 && confirmed == 1);
}

TXRD2R_TEST(tap_gives_up_where_the_cursor_cannot_go)
{
    TapTargets taps;
    int presses = 0;
    const int stuck = 0;
    for (int i = 0; i < 400; ++i) {
        presses += taps.next_buttons() != 0;
        taps.begin_frame();
        taps.offer(&stuck, 0, column(3), false, false);
        if (i == 0) taps.tap(200, 170);
    }
    CHECK(presses == 2); // down, and once the other way
}

TXRD2R_TEST(tap_a_window_over_the_page_comes_first_and_takes_one_tap)
{
    TapTargets taps;
    int page = 0, answer = 1, confirmed = 0;
    for (int i = 0; i < 40; ++i) {
        const u16 b = taps.next_buttons();
        taps.begin_frame();
        if (b & kPadUp) answer = 0;
        confirmed += (b & kPadCross) != 0;
        taps.offer(&page, page, column(6), false, false);
        taps.offer(&answer, answer, column(2), true, true);
        if (i == 0) taps.tap(200, 110);
    }
    CHECK(answer == 0 && confirmed == 1);
}

TXRD2R_TEST(touch_pictures_have_a_plate_and_a_mark)
{
    for (int id = 0; id <= static_cast<int>(Id::Pause); ++id) {
        const auto plain = draw_touch_control(static_cast<Id>(id), 60, 60, false), lit = draw_touch_control(static_cast<Id>(id), 60, 60, true, kPadUp);
        CHECK(plain.size() == 60 * 60 * 4 && plain[3] == 0); // the corner is clear
        CHECK(std::ranges::any_of(plain, [](u8 v) { return v > 200; }));
        if (static_cast<Id>(id) != Id::Steer) CHECK(plain != lit);
    }
}
