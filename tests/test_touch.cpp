// The touch controls (docs/dev/TOUCH.md). Unit tests only.

#include "test.hpp"

#include "input/pad.hpp"
#include "input/touch.hpp"
#include "menu/tap_targets.hpp"
#include "menu/touch_pictures.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>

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
    t.set_steering(TouchSettings::kSlider);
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
    t.set_steering(TouchSettings::kSlider);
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
        if (c.id == Id::SteerLeft || c.id == Id::SteerRight) continue;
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

TXRD2R_TEST(touch_steering_buttons_share_the_left_side)
{
    TouchControls t = on_phone(TouchUse::Drive);
    const TouchPoint left = place(t, Id::SteerLeft), right = place(t, Id::SteerRight);
    t.finger_down(1, left);
    t.finger_up(1); // a short one still steers for a frame
    CHECK(t.next_frame().steer == -1.0f);
    CHECK(!t.next_frame().steer);
    t.finger_down(1, {left.x - 0.1f, 0.4f}); // beside the button
    CHECK(t.next_frame().steer == -1.0f && t.pressed(Id::SteerLeft));
    t.finger_moved(1, right); // the thumb slides over
    CHECK(t.next_frame().steer == 1.0f && t.pressed(Id::SteerRight) && !t.pressed(Id::SteerLeft));
    t.finger_down(2, left);
    CHECK(t.next_frame().steer == 0.0f);
    t.finger_down(3, place(t, Id::Accel));
    CHECK(t.next_frame().functions == key_function_bit(KeyFunction::Accel));
}

TXRD2R_TEST(touch_gyro_steers_without_a_finger_and_has_buttons_without_a_sensor)
{
    TouchControls t = on_phone(TouchUse::Drive);
    const auto buttons = [&] { return std::ranges::any_of(t.controls(), [](const TouchControl& c) { return c.id == Id::SteerLeft; }); };
    t.finger_down(1, place(t, Id::Accel));
    t.set_steering(TouchSettings::kGyro, 0.4f);
    CHECK(!buttons());
    TouchFrame f = t.next_frame();
    CHECK(f.steer == 0.4f && f.functions == key_function_bit(KeyFunction::Accel)); // the pedal stays down
    t.finger_down(2, {0.3f, 0.7f});
    CHECK(t.next_frame().steer == 0.4f);
    t.set_steering(TouchSettings::kGyro);
    CHECK(buttons() && !t.next_frame().steer);
    t.set_steering(TouchSettings::kGyro, 0.4f);
    t.set_use(TouchUse::Menu);
    CHECK(!t.next_frame().steer);
}

TXRD2R_TEST(touch_editor_moves_resizes_hides_and_resets)
{
    TouchControls t = on_phone(TouchUse::Edit);
    const auto get = [](const TouchControls& of, Id id) {
        for (const TouchControl& c : of.controls())
            if (c.id == id) return c;
        CHECK(false);
        return TouchControl{};
    };
    const auto press = [&](Id id) {
        t.finger_down(9, place(t, id));
        t.finger_up(9);
    };
    const TouchPoint gas = place(t, Id::Accel);
    // Dragged by its edge it moves with the finger, without jumping to it.
    t.finger_down(1, {gas.x + 0.05f, gas.y});
    CHECK(t.pressed(Id::Accel) && t.next_frame().functions == 0);
    t.finger_moved(1, {gas.x - 0.15f, gas.y - 0.1f});
    CHECK(near(place(t, Id::Accel).x, gas.x - 0.2f) && near(place(t, Id::Accel).y, gas.y - 0.1f));
    t.finger_moved(1, {kPhoneWidth + 1, 2}); // it stays on the screen
    CHECK(place(t, Id::Accel).x <= kPhoneWidth - 0.124f && place(t, Id::Accel).y <= 0.876f);
    t.finger_moved(1, {gas.x - 0.15f, gas.y});
    // A second finger pinches; when one goes the other moves nothing.
    t.finger_down(2, {gas.x - 0.35f, gas.y});
    t.finger_moved(2, {gas.x - 0.45f, gas.y});
    CHECK(near(get(t, Id::Accel).across, 0.125f * 1.5f));
    t.finger_up(2);
    const TouchPoint now = place(t, Id::Accel);
    t.finger_moved(1, {0.5f, 0.5f});
    CHECK(place(t, Id::Accel).x == now.x);
    t.finger_up(1);
    press(Id::Smaller);
    CHECK(near(get(t, Id::Accel).across, 0.125f * 1.4f));
    press(Id::Hide); // there is no driving without it
    CHECK(!get(t, Id::Accel).hidden);
    press(Id::Passing);
    press(Id::Hide);
    CHECK(get(t, Id::Passing).hidden && t.second_word(Id::Hide));

    // Driving has it like that, and so does a file.
    TouchSettings kept;
    kept.layout = t.layout();
    TouchSettings read;
    std::istringstream lines(kept.to_text());
    for (std::string name, equals, value; lines >> name >> equals >> value;) CHECK(read.read(name, value));
    CHECK(read == kept);
    TouchControls drive = on_phone(TouchUse::Drive);
    drive.set_layout(read.layout);
    CHECK(near(place(drive, Id::Accel).x, now.x) && near(get(drive, Id::Accel).across, 0.125f * 1.4f));
    CHECK(std::ranges::none_of(drive.controls(), [](const TouchControl& c) { return c.id == Id::Passing; }));

    press(Id::Reset);
    CHECK(t.second_word(Id::Reset) && !(t.layout() == TouchLayout{}));
    t.finger_down(1, {kPhoneWidth / 2, 0.9f}); // anything else takes it back
    t.finger_up(1);
    CHECK(!t.second_word(Id::Reset));
    press(Id::Reset);
    press(Id::Reset);
    CHECK(t.layout() == TouchLayout{});
    CHECK(t.next_frame().buttons == 0);
    press(Id::Done);
    CHECK(t.next_frame().buttons == kPadTriangle);
}

TXRD2R_TEST(touch_editor_moves_the_display)
{
    TouchControls t = on_phone(TouchUse::Edit);
    const auto rect = [](const HudMove& m, float x0, float y0, float x1, float y1) {
        return std::array{m.x_of(x0, y0), m.y_of(x0, y0), m.x_of(x1, y1), m.y_of(x1, y1)};
    };
    // Untouched nothing moves, on any screen.
    for (const float width : {4.0f / 3, 16.0f / 9, kPhoneWidth})
        for (const HudMove& m : hud_moves({}, width)) {
            const auto r = rect(m, 100, 50, 300, 200);
            CHECK(std::fabs(r[0] - 100) < 0.01f && std::fabs(r[1] - 50) < 0.01f && std::fabs(r[2] - 300) < 0.01f && std::fabs(r[3] - 200) < 0.01f && !m.hidden && !m.turned);
        }
    CHECK(std::ranges::none_of(t.controls(), [](const TouchControl& c) { return c.id == Id::Fps || c.id == Id::Turn; }));
    t.show_fps(true);
    CHECK(std::ranges::any_of(t.controls(), [](const TouchControl& c) { return c.id == Id::Fps; }));

    // The meters go a tenth of the height up and grow by 10 % around their middle.
    const TouchPoint meters = place(t, Id::Meters);
    t.finger_down(1, meters);
    CHECK(t.pressed(Id::Meters));
    t.finger_moved(1, {meters.x, meters.y - 0.1f});
    t.finger_up(1);
    t.finger_down(1, place(t, Id::Bigger));
    t.finger_up(1);
    const HudMove m = hud_moves(t.layout(), kPhoneWidth)[static_cast<std::size_t>(HudPiece::Meters)];
    CHECK(near(m.scale, 1.1f) && std::fabs(m.x_of(532, 320) - 532) < 0.3f && std::fabs(m.y_of(532, 320) - (320 - 44.8f)) < 0.3f);

    // The course bar lies down: its goal, at the top, comes to the right.
    t.finger_down(1, {place(t, Id::CourseBar).x, 0.6f});
    t.finger_up(1);
    CHECK(t.pressed(Id::CourseBar));
    t.finger_down(1, place(t, Id::Turn));
    t.finger_up(1);
    const HudMove bar = hud_moves(t.layout(), kPhoneWidth)[static_cast<std::size_t>(HudPiece::CourseBar)];
    CHECK(bar.turned && bar.x_of(32, 216) > bar.x_of(32, 408) + 190 && near(bar.y_of(32, 216), bar.y_of(32, 408)));

    TouchSettings kept, read;
    kept.layout = t.layout();
    std::istringstream lines(kept.to_text());
    for (std::string name, equals, value; lines >> name >> equals >> value;) CHECK(read.read(name, value));
    CHECK(read == kept);
    CHECK(read.read("touch_view", "10,20,100,0,1") && read.layout.places[8] == (TouchLayout::Place{10, 20, 100, false, false})); // only the bar turns
    CHECK(read.read("touch_view", "1,2,3") && read.read("touch_view", "1,2,100,0,0,0") && read.layout.places[8].x == 10);        // not whole, or too much
    // Driving has no controls for the display.
    TouchControls drive = on_phone(TouchUse::Drive);
    CHECK(std::ranges::none_of(drive.controls(), [](const TouchControl& c) { return c.id >= Id::Car && c.id <= Id::Fps; }));
}

TXRD2R_TEST(touch_steering_works_wherever_it_was_put)
{
    const auto at = [](Id id) { return static_cast<std::size_t>(id) - static_cast<std::size_t>(Id::Steer); };
    // Left-handed: steering at the right, the accelerator at the left.
    TouchLayout swapped;
    swapped.places[at(Id::SteerLeft)].x = 1500;
    swapped.places[at(Id::SteerRight)].x = 1500;
    swapped.places[at(Id::Accel)].x = -1700;
    swapped.places[at(Id::Brake)].x = -1000;
    swapped.places[at(Id::SideBrake)].x = -1700;
    TouchControls t = on_phone(TouchUse::Drive);
    t.set_layout(swapped);
    t.finger_down(1, {1.6f, 0.5f}); // beside the buttons
    CHECK(t.next_frame().steer == -1.0f);
    t.finger_down(2, place(t, Id::Accel));
    TouchFrame f = t.next_frame();
    CHECK(f.steer == -1.0f && f.functions == key_function_bit(KeyFunction::Accel));
    // One button at each side: only they steer, not the halves around them.
    TouchLayout apart;
    apart.places[at(Id::SteerRight)].x = 1650;
    apart.places[at(Id::Accel)].y = -300;
    TouchControls u = on_phone(TouchUse::Drive);
    u.set_layout(apart);
    u.finger_down(1, {0.7f, 0.5f});
    CHECK(!u.next_frame().steer);
    u.finger_up(1);
    u.finger_down(1, place(u, Id::SteerRight));
    CHECK(u.next_frame().steer == 1.0f);
}

TXRD2R_TEST(tilt_follows_the_phone_like_a_wheel)
{
    constexpr float kG = 9.81f, kDegree = 3.14159265f / 180;
    // The phone's right side is up; turned to the right by `turn`, and leaning back by `lean`, its top end sinks.
    const auto held = [&](float turn, float lean) {
        const float t = turn * kDegree, l = lean * kDegree;
        return TiltSteering::Axes{kG * std::cos(t) * std::cos(l), kG * std::sin(t), kG * std::cos(t) * std::sin(l)};
    };
    TiltSteering level;
    CHECK(!level.steer(false, 30));
    level.step(held(0, 40), std::nullopt, 1.0f / 60);
    CHECK(level.steer(false, 30) == 0.0f);
    for (const float lean : {0.0f, 40.0f, 80.0f}) {
        TiltSteering t;
        t.step(held(20, lean), std::nullopt, 1.0f / 60);
        CHECK(*t.steer(false, 30) > 0.6f && *t.steer(false, 30) < 0.7f);
        CHECK(near(*t.steer(true, 30), -*t.steer(false, 30))); // the other way up
        t = {};
        t.step(held(-50, lean), std::nullopt, 1.0f / 60);
        CHECK(*t.steer(false, 30) == -1.0f);
    }
    // The gyroscope alone carries a turn: 90 degrees a second for a sixth of a second, while gravity still says level.
    TiltSteering quick;
    quick.step(held(0, 0), TiltSteering::Axes{}, 1.0f / 60);
    for (int i = 0; i < 10; ++i) quick.step(held(0, 0), TiltSteering::Axes{0, 0, -90 * kDegree}, 1.0f / 60);
    CHECK(*quick.steer(false, 30) > 0.3f);
    // And both together end where the phone is.
    TiltSteering both;
    both.step(held(0, 30), TiltSteering::Axes{}, 1.0f / 60);
    for (int i = 0; i < 180; ++i) both.step(held(20, 30), TiltSteering::Axes{}, 1.0f / 60);
    CHECK(std::fabs(*both.steer(false, 30) - 18.5f / 28.5f) < 0.02f);
}

TXRD2R_TEST(touch_settings_are_kept_as_text)
{
    TouchSettings t;
    CHECK(t.steering == TouchSettings::kTouch);
    t.step(TouchSettings::kSteering, -1);
    t.step(TouchSettings::kGyroTurn, 1);
    CHECK(t.steering == TouchSettings::kGyro && t.gyro_turn == 2);
    TouchSettings back;
    CHECK(back.read("steering", "GYRO") && back.read("gyro", "SHORT") && !back.read("wide", "1") && !back.read("friend", "1"));
    CHECK(back == t && t.to_text() == "steering = GYRO\ngyro = SHORT\ntouch_opacity = 80%\n");
    CHECK(back.read("touch_accel", "nonsense") && back.read("touch_accel", "1,2") && back == t);
    CHECK(back.read("touch_accel", "-100,20,900,1"));
    CHECK(back.layout.places[3] == (TouchLayout::Place{-100, 20, TouchLayout::kMost, false}));
    back = t;
    CHECK(back.read("steering", "NONSENSE") && back == t);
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
    for (int id = 0; id <= static_cast<int>(Id::Done); ++id) {
        const auto plain = draw_touch_control(static_cast<Id>(id), 60, 60, false), lit = draw_touch_control(static_cast<Id>(id), 60, 60, true, kPadUp);
        CHECK(plain.size() == 60 * 60 * 4 && plain[3] == 0); // the corner is clear
        CHECK(std::ranges::any_of(plain, [](u8 v) { return v > 200; }));
        if (static_cast<Id>(id) != Id::Steer) CHECK(plain != lit);
    }
}

TXRD2R_TEST(lying_course_bar_is_level)
{
    const auto bar = draw_lying_bar_picture();
    REQUIRE(bar.size() == 4u * kLyingBarWide * kLyingBarHigh);
    const auto alpha = [&](int x, int y) { return bar[4 * static_cast<std::size_t>(y * kLyingBarWide + x) + 3]; };
    int upper = 0, lower = 0;
    for (int x = 0; x < kLyingBarWide; ++x) {
        const bool in_bar = x >= 14 && x < kLyingBarWide - 14;
        CHECK((alpha(x, 0) > 0) == in_bar && (alpha(x, 15) > 0) == in_bar); // nothing of it behind the letters
        for (int y = 0; y < 8 && !in_bar; ++y) upper += alpha(x, y) > 0, lower += alpha(x, 15 - y) > 0;
    }
    CHECK(upper > 0 && std::abs(upper - lower) <= 4); // the letters are in the middle
    CHECK(alpha(100, 8) == alpha(16, 8) && alpha(100, 8) == alpha(207, 8) && alpha(100, 8) < alpha(100, 0)); // where the marks go
}

TXRD2R_TEST(touch_controls_stay_when_a_pad_is_used_beside_them)
{
    constexpr u64 second = 1000000000ull;
    TouchPresence p(true);
    CHECK(!p.others_used(10 * second)); // the first press takes nothing away
    CHECK(!p.others_used(12 * second));
    CHECK(p.touched());
    CHECK(!p.others_used(16 * second)); // the time starts over with a touch
    CHECK(p.shown());
    CHECK(p.others_used(21 * second));
    CHECK(!p.shown());
    CHECK(!p.others_used(22 * second)); // gone already
    CHECK(!p.touched()); // this one brings them back
    CHECK(p.shown());
    CHECK(p.touched());
}

TXRD2R_TEST(touch_a_movie_has_a_button_and_takes_a_tap_anywhere)
{
    TouchControls t = on_phone(TouchUse::Skip);
    CHECK(t.controls().size() == 1);
    t.finger_down(1, place(t, Id::Skip));
    CHECK(t.pressed(Id::Skip));
    t.finger_up(1);
    CHECK(t.next_frame().buttons == (kPadStart | kPadCross));
    CHECK(t.next_frame().buttons == 0);
    t.finger_down(1, {0.1f, 0.9f});
    t.set_use(TouchUse::Skip); // as the app does every frame; it once forgot the tap
    CHECK(t.next_frame().buttons == (kPadStart | kPadCross));
    t.set_use(TouchUse::Watch);
    t.finger_up(1);
    t.finger_down(1, {0.1f, 0.9f});
    CHECK(t.controls().empty());
    CHECK(t.next_frame().buttons == 0);
}

TXRD2R_TEST(touch_photo_mode_drags_its_camera)
{
    TouchControls t = on_phone(TouchUse::Photo);
    CHECK(t.in_menu());
    // Its buttons
    for (const auto& [id, button] : {std::pair{Id::Ok, u16{kPadCross}}, {Id::Back, u16{kPadTriangle}}, {Id::Hide, u16{kPadSquare}}}) {
        t.finger_down(1, place(t, id));
        t.finger_up(1);
        CHECK(t.next_frame().buttons == button);
    }
    // One finger turns, and gives no presses as a swipe in a menu does
    t.finger_down(1, {1, 0.5f});
    t.finger_moved(1, {1.2f, 0.4f});
    TouchFrame f = t.next_frame();
    CHECK(near(f.view.turn_x, 0.2f) && near(f.view.turn_y, -0.1f) && f.view.move_x == 0 && f.buttons == 0);
    CHECK(t.next_frame().view == ViewDrag{});
    // Two move and pinch
    t.finger_down(2, {1.2f, 0.6f});
    t.finger_moved(2, {1.2f, 0.8f});
    f = t.next_frame();
    CHECK(f.view.turn_x == 0 && near(f.view.move_y, 0.1f) && near(f.view.closer, std::log(2.0f)));
    t.finger_up(1);
    t.finger_up(2);
    CHECK(!t.next_frame().tap);
    // A finger that hardly moves taps a line of the panel
    t.finger_down(1, {0.8f, 0.3f});
    t.finger_moved(1, {0.81f, 0.3f});
    t.finger_up(1);
    f = t.next_frame();
    CHECK(f.tap && f.view == ViewDrag{});
    // Without the panel there are no buttons; a tap brings it back
    t.set_use(TouchUse::PhotoAlone);
    CHECK(t.controls().empty());
    t.finger_down(1, {1, 0.5f});
    t.finger_moved(1, {1.2f, 0.5f});
    t.finger_up(1);
    CHECK(t.next_frame().view.turn_x > 0);
    t.finger_down(1, {1, 0.5f});
    t.finger_up(1);
    f = t.next_frame();
    CHECK(f.buttons == kPadSquare && !f.tap);
}
