// GAME OPTION's logic and the option settings (docs/specs/frontend.md §6). Unit tests only.

#include "test.hpp"

#include "audio/menu_sound.hpp"
#include "game/system_config.hpp"
#include "menu/fps_counter.hpp"
#include "menu/option_menu.hpp"

using namespace txrd2r;

namespace {

// Runs a state switch to its end, the way the page does once its close animation is over.
void settle(OptionMenu& m)
{
    if (m.switch_pending()) m.complete_switch();
}

void press(OptionMenu& m, MenuCode code)
{
    m.input(code);
    settle(m);
}

} // namespace

TXRD2R_TEST(option_value_steps)
{
    // Options wrap (0x2185C0 / 0x2186D0) and report the move kind like a cursor.
    CHECK(step_wrapping(0, 7, -1).index == 6);
    CHECK(step_wrapping(0, 7, -1).kind == MoveKind::Wrapped);
    CHECK(step_wrapping(3, 7, 1).index == 4);
    CHECK(step_wrapping(3, 7, 1).kind == MoveKind::Moved);
    CHECK(step_wrapping(1, 2, 1).index == 0);
    CHECK(step_wrapping(0, 1, 1).kind == MoveKind::Stayed);
    // Sliders stop at the ends (0x216040 / 0x216150).
    CHECK(step_clamped(15, kVolumeSteps, 1).index == 15);
    CHECK(step_clamped(15, kVolumeSteps, 1).kind == MoveKind::Stayed);
    CHECK(step_clamped(0, kVolumeSteps, -1).kind == MoveKind::Stayed);
    CHECK(step_clamped(7, kVolumeSteps, -1).index == 6);
}

TXRD2R_TEST(system_config_defaults_and_volume)
{
    SystemConfig c;
    c.se_volume = 3;
    c.game_switches[4] = 0;
    c.view_point = 4;
    c.reset_to_defaults();
    CHECK(c.se_volume == 15 && c.bgm_volume == 15);
    CHECK(c.game_switches[4] == 1);
    CHECK(c.view_point == 2 && c.view == 0 && c.ca_sign == 0 && c.window == 0);
    // sound_bank.md §4: volume × setting / 15, in integers.
    CHECK(scale_se_request(0x60, 15) == 0x60);
    CHECK(scale_se_request(0x60, 7) == 44);
    CHECK(scale_se_request(0x60, 0) == 0);
}

TXRD2R_TEST(option_menu_icons_and_leaving)
{
    SystemConfig c;
    OptionMenu m(c, 15);
    CHECK(m.state() == OptionState::Icons && m.entering());
    m.input(MenuCode::Left);
    CHECK(m.icon() == 6); // wraps to ALL DEFAULT
    CHECK(last_menu_sound() == kMenuSoundCursor);
    m.input(MenuCode::Up); // the icon row doesn't handle up/down
    CHECK(m.icon() == 6 && m.last_move_kind() == 4);
    // Back on the icon row leaves for the page the player came from, with the timer.
    m.input(MenuCode::Back);
    CHECK(m.requested_page() == 15 && m.requested_page_timer());
    CHECK(last_menu_sound() == kMenuSoundBack);
    OptionMenu tour(c, 33);
    tour.input(MenuCode::Back);
    CHECK(tour.requested_page() == 15); // no Record Tour save: the main menu
}

TXRD2R_TEST(option_menu_game_config_confirm_and_back)
{
    SystemConfig c;
    OptionMenu m(c, 15);
    press(m, MenuCode::Confirm); // GAME CONFIG
    CHECK(m.state() == OptionState::Game && m.game_row() == 0);
    CHECK(!m.entering());
    m.input(MenuCode::Right); // VIBRATION OFF
    CHECK(m.game_value(0) == 1);
    m.input(MenuCode::Up); // the list wraps to CA SIGN
    CHECK(m.game_row() == 9);
    m.input(MenuCode::Left);
    CHECK(m.game_value(9) == 2); // SE
    CHECK(c.game_switches[0] == 1); // nothing kept yet
    // Confirm keeps the changes and goes back to the icon row.
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Icons);
    CHECK(c.game_switches[0] == 0 && c.ca_sign == 2);
    CHECK(last_menu_sound() == kMenuSoundConfirm);
    // A second visit starts on the first row with the kept values; back drops what changed.
    press(m, MenuCode::Confirm);
    CHECK(m.game_row() == 0 && m.game_value(0) == 1);
    m.input(MenuCode::Right);
    CHECK(m.game_value(0) == 0);
    press(m, MenuCode::Back);
    CHECK(m.state() == OptionState::Icons && c.game_switches[0] == 0);
}

TXRD2R_TEST(option_menu_r1_default)
{
    SystemConfig c;
    c.game_switches[2] = 0;
    c.view = 1;
    OptionMenu m(c, 15);
    press(m, MenuCode::Confirm);
    CHECK(m.game_value(2) == 1);
    m.input(MenuCode::R1); // working copies only
    CHECK(m.game_value(2) == 0);
    CHECK(last_menu_sound() == kMenuSoundConfirm);
    CHECK(c.game_switches[2] == 0);
    press(m, MenuCode::Confirm);
    CHECK(c.game_switches[2] == 1);
    // R1 does nothing on the icon row.
    m.input(MenuCode::R1);
    CHECK(m.state() == OptionState::Icons && !m.switch_pending());
}

TXRD2R_TEST(option_menu_sound_live_and_cancel)
{
    SystemConfig c;
    OptionMenu m(c, 15);
    m.input(MenuCode::Right);
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Sound);
    m.input(MenuCode::Right); // BGM already at 15: refused
    CHECK(last_menu_sound() == kMenuSoundRefused && m.bgm() == 15);
    m.input(MenuCode::Down);
    m.input(MenuCode::Left);
    m.input(MenuCode::Left);
    CHECK(m.se() == 13);
    CHECK(c.se_volume == 13); // heard at once (0x292CD0)
    // Back puts the volumes from before the section back.
    press(m, MenuCode::Back);
    CHECK(c.se_volume == 15);
    // Confirm keeps them, and the window option.
    press(m, MenuCode::Confirm);
    m.input(MenuCode::Left);
    m.input(MenuCode::Up); // wraps to WINDOW
    m.input(MenuCode::Right);
    CHECK(m.bgm() == 14 && m.window() == 1);
    press(m, MenuCode::Confirm);
    CHECK(c.bgm_volume == 14 && c.window == 1);
}

TXRD2R_TEST(option_menu_view_config)
{
    SystemConfig c;
    OptionMenu m(c, 15);
    for (int i = 0; i < 3; ++i) m.input(MenuCode::Right);
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::View && m.view_point() == 2);
    m.input(MenuCode::Right);
    m.input(MenuCode::Down);
    m.input(MenuCode::Right);
    m.input(MenuCode::Right);
    m.input(MenuCode::Right); // 2 → 3 → 4 → wraps to 0
    press(m, MenuCode::Confirm);
    CHECK(c.view == 1 && c.view_point == 0);
}

// FPS COUNTER, the port's own row under VIEW CONFIG's.
TXRD2R_TEST(option_menu_fps_counter)
{
    SystemConfig c;
    bool fps = false;
    OptionMenu original(c, 15);
    CHECK(original.view_rows() == 2);
    OptionMenu m(c, 15, nullptr, nullptr, nullptr, 8, nullptr, &fps);
    const auto open = [&] {
        while (m.icon() != OptionMenu::kViewConfig) m.input(MenuCode::Right);
        press(m, MenuCode::Confirm);
        m.input(MenuCode::Up);
        CHECK(m.view_row() == OptionMenu::kFpsRow && m.view_rows() == 3);
    };
    open();
    CHECK(m.fps() == 1);
    m.input(MenuCode::Right);
    CHECK(m.fps() == 0 && !fps); // not before a confirm
    press(m, MenuCode::Back);
    CHECK(!fps);
    open();
    CHECK(m.fps() == 1);
    m.input(MenuCode::Left);
    press(m, MenuCode::Confirm);
    CHECK(fps);
    open();
    CHECK(m.fps() == 0);
    m.input(MenuCode::R1);
    CHECK(m.fps() == 1 && fps);
}

TXRD2R_TEST(fps_counter_counts_pictures)
{
    constexpr u64 second = 1000000000;
    FpsCounter f;
    CHECK(f.shown() == -1);
    u64 now = 5 * second;
    for (int i = 0; i < 40; ++i) f.frame(now += second / 60);
    CHECK(f.shown() == 60);
    for (int i = 0; i < 40; ++i) f.frame(now += second / 30);
    CHECK(f.shown() == 30);
    f.frame(now += 20 * second); // away for a while
    CHECK(f.shown() == 30);
    const auto picture = draw_fps_picture(120);
    CHECK(picture.size() == std::size_t{4} * kFpsPictureWidth * kFpsPictureHeight && picture[3] == 0 && picture != draw_fps_picture(60));
}

// UNITS, the port's own row under GAME CONFIG's.
TXRD2R_TEST(option_menu_units)
{
    SystemConfig c;
    const SystemConfig before = c;
    bool metric = false;
    OptionMenu original(c, 15);
    CHECK(original.game_rows() == 10);
    press(original, MenuCode::Confirm);
    original.input(MenuCode::Up);
    CHECK(original.game_row() == 9);
    original.input(MenuCode::Down);
    CHECK(original.game_row() == 0);

    OptionMenu m(c, 15, nullptr, &metric);
    CHECK(m.game_rows() == 11);
    press(m, MenuCode::Confirm);
    m.input(MenuCode::Up);
    CHECK(m.game_row() == OptionMenu::kUnitsRow && m.units() == 0);
    m.input(MenuCode::Right);
    CHECK(m.units() == 1 && !metric); // not before a confirm
    press(m, MenuCode::Back);
    CHECK(!metric);
    press(m, MenuCode::Confirm);
    CHECK(m.units() == 0);
    m.input(MenuCode::Up);
    m.input(MenuCode::Left);
    press(m, MenuCode::Confirm);
    CHECK(metric && c.view_point == before.view_point && c.ca_sign == before.ca_sign);
    press(m, MenuCode::Confirm);
    CHECK(m.units() == 1);
    m.input(MenuCode::R1);
    CHECK(m.units() == 0 && metric);
    press(m, MenuCode::Back);
    m.input(MenuCode::Left); // ALL DEFAULT
    press(m, MenuCode::Confirm);
    press(m, MenuCode::Confirm);
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Icons && !metric);
}

TXRD2R_TEST(option_menu_all_default)
{
    SystemConfig c;
    c.se_volume = 4;
    c.view_point = 0;
    OptionMenu m(c, 15);
    m.input(MenuCode::Left); // ALL DEFAULT
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::DefaultAsk && m.dialog_cursor() == 0);
    // Back answers NO and keeps the question; confirm on NO goes back to the icons and keeps the settings.
    m.input(MenuCode::Back);
    CHECK(m.state() == OptionState::DefaultAsk && m.dialog_cursor() == 1 && !m.switch_pending());
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Icons && c.se_volume == 4);
    // YES, then the message: leaving it resets everything (0x157C10).
    press(m, MenuCode::Confirm);
    CHECK(m.dialog_cursor() == 0);
    m.input(MenuCode::Down);
    m.input(MenuCode::Up); // wraps around the two answers
    CHECK(m.dialog_cursor() == 0);
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::DefaultDone && c.se_volume == 4);
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Icons);
    CHECK(c.se_volume == 15 && c.view_point == 2);
}

TXRD2R_TEST(option_menu_button_config)
{
    SystemConfig c;
    OptionMenu m(c, 15);
    m.input(MenuCode::Right);
    m.input(MenuCode::Right); // BUTTON CONFIG
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Device && m.device() == 0);
    press(m, MenuCode::Confirm); // CONTROLLER
    CHECK(m.state() == OptionState::Pad);
    CHECK(m.pad_value(0) == 1 && m.pad_value(1) == 0); // right stick OFF, D/A SETUP ON
    m.input(MenuCode::Down);
    m.input(MenuCode::Right); // D/A SETUP OFF
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Buttons);
    // The default map: ACCEL ✕ (3), BRAKE □ (1), SHIFT DOWN L1 (4), VIEW CHANGE △ (0).
    CHECK(m.button_value(0, 0) == 3 && m.button_value(0, 1) == 1 && m.button_value(0, 4) == 4);
    CHECK(m.button_value(0, 6) == 0 && m.button_value(1, 0) == 3);
    CHECK(!m.buttons_redundant());
    m.input(MenuCode::Right); // ACCEL: L1, which SHIFT DOWN has too
    CHECK(m.button_value(0, 0) == 4 && m.buttons_redundant());
    press(m, MenuCode::Confirm); // refused while a button is named twice
    CHECK(m.state() == OptionState::Buttons && last_menu_sound() == kMenuSoundRefused);
    for (int i = 0; i < 4; ++i) m.input(MenuCode::Down); // SHIFT DOWN
    CHECK(m.button_row(0) == 4);
    for (int i = 0; i < 9; ++i) m.input(MenuCode::Right); // 4 → … wraps to 3 (✕)
    CHECK(m.button_value(0, 4) == 3 && !m.buttons_redundant());
    // Confirm goes back to the device list and keeps the swap: L1 now gives ACCEL (8), ✕ gives SHIFT DOWN (10).
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Device);
    CHECK(c.players[0].maps[0][10] == 8 && c.players[0].maps[0][8] == 10);
    CHECK(c.players[0].analog_buttons == 0 && c.players[0].stick_accel == 0);
    CHECK(c.players[1].maps[0] == identity_button_map());
    // ACCEL and BRAKE can't take L3 or R3.
    press(m, MenuCode::Confirm);
    press(m, MenuCode::Confirm);
    for (int i = 0; i < 10; ++i) m.input(MenuCode::Right);
    CHECK(m.button_value(0, 0) != 6 && m.button_value(0, 0) != 9);
    // R1 puts pad 1's default map back on screen.
    m.input(MenuCode::R1);
    CHECK(m.button_value(0, 0) == 3 && m.button_value(0, 4) == 4);
}

// KEYBOARD in BUTTON CONFIG (docs/dev/APP.md "Keyboard"): an addition of the port.
TXRD2R_TEST(option_keyboard)
{
    SystemConfig c;
    OptionMenu original(c, 15);
    CHECK(original.devices() == 3);

    KeyBindings keys = KeyBindings::defaults();
    OptionMenu m(c, 15, &keys);
    const auto open = [&] {
        while (m.state() != OptionState::Icons) press(m, MenuCode::Back);
        m.restore_icon(OptionMenu::kButtonConfig);
        press(m, MenuCode::Confirm);
        press(m, MenuCode::Up); // wraps to the last device
        CHECK(m.device() == OptionMenu::kKeyboardDevice);
        press(m, MenuCode::Confirm);
        REQUIRE(m.state() == OptionState::Keyboard);
    };
    open();
    // A row waits for its key, and nothing else moves meanwhile.
    press(m, MenuCode::Down);
    press(m, MenuCode::Confirm);
    CHECK(m.waiting_for_key() && m.key_row() == 1);
    press(m, MenuCode::Down);
    press(m, MenuCode::Back);
    CHECK(m.waiting_for_key() && m.key_row() == 1 && m.state() == OptionState::Keyboard);
    // The key counts at once: nothing has to be confirmed afterwards, and back keeps it.
    m.bind_key('b');
    CHECK(!m.waiting_for_key() && keys.keys[1][0] == 'b');
    m.bind_key('x'); // not waiting: ignored
    CHECK(keys.keys[1][0] == 'b');
    press(m, MenuCode::Back);
    CHECK(m.state() == OptionState::Device && keys.keys[1][0] == 'b');

    // Right goes to the function's other key; no key, no change.
    open();
    press(m, MenuCode::Right);
    press(m, MenuCode::Confirm);
    m.bind_key('g');
    CHECK(m.key_slot() == 1 && keys.keys[0][1] == 'g');
    press(m, MenuCode::Confirm);
    m.bind_key(0);
    CHECK(!m.waiting_for_key() && keys.keys[0][1] == 'g');
    // The row above the first is the last function; R1 puts the defaults back.
    press(m, MenuCode::Up);
    CHECK(m.key_row() == kKeyFunctions - 1 && m.key_first_row() == OptionMenu::kKeyRows - OptionMenu::kKeyRowsShown);
    press(m, MenuCode::R1);
    press(m, MenuCode::Back);
    CHECK(m.state() == OptionState::Device && keys == KeyBindings::defaults());
}

// TOUCH SCREEN in BUTTON CONFIG (docs/dev/TOUCH.md), on a touch screen only.
TXRD2R_TEST(option_touch_screen)
{
    SystemConfig c;
    KeyBindings keys = KeyBindings::defaults();
    TouchSettings touch;
    OptionMenu m(c, 15, &keys, nullptr, nullptr, 8, &touch);
    CHECK(m.devices() == 5);
    m.restore_icon(OptionMenu::kButtonConfig);
    press(m, MenuCode::Confirm);
    press(m, MenuCode::Up);
    CHECK(m.device() == OptionMenu::kTouchDevice);
    press(m, MenuCode::Confirm);
    REQUIRE(m.state() == OptionState::Touch);
    press(m, MenuCode::Right);
    CHECK(touch.steering == TouchSettings::kSlider);
    press(m, MenuCode::Down);
    press(m, MenuCode::Right);
    CHECK(m.touch_row() == TouchSettings::kGyroTurn && touch.gyro_turn == 2);
    press(m, MenuCode::Down);
    press(m, MenuCode::Down);
    press(m, MenuCode::Confirm); // BUTTON LAYOUT
    CHECK(m.state() == OptionState::Layout);
    press(m, MenuCode::Back);
    CHECK(m.state() == OptionState::Touch && m.touch_row() == TouchSettings::kLayout);
    press(m, MenuCode::Back); // what was changed stays
    CHECK(m.state() == OptionState::Device && touch.steering == TouchSettings::kSlider);
    press(m, MenuCode::Confirm);
    press(m, MenuCode::R1);
    CHECK(touch == TouchSettings{});
    press(m, MenuCode::Confirm);
    CHECK(m.state() == OptionState::Device);
}
