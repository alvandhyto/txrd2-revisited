#include "menu/option_menu.hpp"

#include "audio/menu_sound.hpp"
#include "base/log.hpp"

#include <algorithm>

namespace txrd2r {

namespace {

// frontend.md §6.5 (0x292E50): Record Tour's page, whose way back depends on the save state.
constexpr int kPageRecordTour = 33, kPageMainMenu = 15;
// frontend.md §6.4 (0x293050): LOAD and SAVE SYSTEM DATA lead to page 1.
constexpr int kPageSystemData = 1;

bool is_step(MenuCode code, MenuCode minus, MenuCode plus, int* step)
{
    *step = code == minus ? -1 : code == plus ? 1 : 0;
    return *step != 0;
}

// frontend.md §6.2: a GAME CONFIG byte is 0 when its setting is set (ON, AT), 1 when it is clear.
int game_byte(u32 setting) { return setting == 0 ? 1 : 0; }
u32 game_setting(int byte) { return byte == 0 ? 1 : 0; }

// frontend.md §6.10, for the controller: the logical button each function row stands for (0x291DE0), and the
// logical button of each value (0x291D20; 0x291EF0 is its inverse).
constexpr std::array<u8, 10> kRowButton{8, 9, 13, 11, 10, 7, 6, 15, 12, 14};
constexpr std::array<u8, 11> kValueButton{6, 9, 7, 8, 10, 12, 14, 11, 13, 15, kNoButton};

int value_of_button(int button)
{
    for (std::size_t v = 0; v < 10; ++v)
        if (kValueButton[v] == button) return static_cast<int>(v);
    return OptionMenu::kButtonNone;
}

int row_of_button(int button)
{
    for (std::size_t r = 0; r < kRowButton.size(); ++r)
        if (kRowButton[r] == button) return static_cast<int>(r);
    return -1;
}

MoveKind kind_of(int from, int to, int step)
{
    if (to == from) return MoveKind::Stayed;
    return ((to > from) == (step > 0)) ? MoveKind::Moved : MoveKind::Wrapped;
}

} // namespace

CursorMove step_wrapping(int value, int count, int step)
{
    if (count <= 0) return {value, MoveKind::Stayed};
    // 0x1EE130: a value past the range is first taken as its last entry.
    const int from = value >= count ? count - 1 : value;
    const int to = ((from + step) % count + count) % count;
    return {to, kind_of(value, to, step)};
}

CursorMove step_clamped(int value, int count, int step)
{
    if (count <= 0) return {value, MoveKind::Stayed};
    int to = value + step;
    if (to < 0) to = 0;
    if (to >= count) to = count - 1;
    return {to, kind_of(value, to, step)};
}

OptionMenu::OptionMenu(SystemConfig& config, int from_page, KeyBindings* keys, bool* metric, Graphics* graphics, int most_samples,
                       TouchSettings* touch, bool* fps)
    : config_(config), from_page_(from_page), keys_(keys), metric_(metric), fps_(fps), graphics_(graphics), most_samples_(most_samples), touch_(touch)
{
    // 0x296F10: the icon cursor starts at 0 (coming back from page 1 the page restores it, restore_icon), every
    // working value comes from the settings, and the page is being entered (+0x258 = 1).
    load_working();
}

void OptionMenu::load_working()
{
    // 0x296F10 / 0x293380.
    for (std::size_t r = 0; r < 9; ++r) game_[r] = game_byte(config_.game_switches[r]);
    game_[9] = config_.ca_sign;
    game_row_ = 0;
    sound_row_ = 0;
    bgm_ = saved_bgm_ = config_.bgm_volume;
    se_ = saved_se_ = config_.se_volume;
    window_ = config_.window != 0 ? 1 : 0;
    view_row_ = 0;
    dialog_cursor_ = 0;
    device_ = 0;
    view_ = config_.view;
    view_point_ = config_.view_point;
    units_ = metric_ && *metric_ ? 1 : 0;
    fps_value_ = fps_ && *fps_ ? 0 : 1;
}

// Left and right over the icons, round at the ends.
OptionMenu::Move OptionMenu::move_icon(int step)
{
    static constexpr std::array<int, kIconCount + 1> kOurs{kGameConfig, kSoundConfig, kButtonConfig, kViewConfig, kGraphicsIcon, kLoad, kSave, kAllDefault};
    if (!graphics_) {
        const CursorMove m = step_wrapping(icon_, kIconCount, step);
        icon_ = m.index;
        return {true, m.kind};
    }
    const int at = static_cast<int>(std::ranges::find(kOurs, icon_) - kOurs.begin());
    const CursorMove m = step_wrapping(at, static_cast<int>(kOurs.size()), step);
    icon_ = kOurs[static_cast<std::size_t>(m.index)];
    return {true, m.kind};
}

OptionMenu::Move OptionMenu::navigate(MenuCode code)
{
    // frontend.md §6.3: the navigator of the state. A list handles up and down; the option of the row under the list
    // cursor handles left and right (codes go to the deepest focused navigator first, frontend.md §4.4).
    int step = 0;
    auto apply = [&](int& v, CursorMove m) {
        v = m.index;
        return Move{true, m.kind};
    };
    switch (state_) {
    case OptionState::Icons:
        if (is_step(code, MenuCode::Left, MenuCode::Right, &step))
            return move_icon(step);
        break;
    case OptionState::Game:
        if (is_step(code, MenuCode::Up, MenuCode::Down, &step))
            return apply(game_row_, step_wrapping(game_row_, game_rows(), step));
        if (is_step(code, MenuCode::Left, MenuCode::Right, &step)) {
            if (game_row_ == kUnitsRow) return apply(units_, step_wrapping(units_, 2, step));
            int& v = game_[static_cast<std::size_t>(game_row_)];
            return apply(v, step_wrapping(v, game_value_count(game_row_), step));
        }
        break;
    case OptionState::Sound:
        if (is_step(code, MenuCode::Up, MenuCode::Down, &step))
            return apply(sound_row_, step_wrapping(sound_row_, kSoundRows, step));
        if (is_step(code, MenuCode::Left, MenuCode::Right, &step)) {
            // Rows 0 and 1 are sliders over {0, 16} (0x2162B0), row 2 a two-way option.
            if (sound_row_ == 0) return apply(bgm_, step_clamped(bgm_, kVolumeSteps, step));
            if (sound_row_ == 1) return apply(se_, step_clamped(se_, kVolumeSteps, step));
            return apply(window_, step_wrapping(window_, 2, step));
        }
        break;
    case OptionState::View:
        if (is_step(code, MenuCode::Up, MenuCode::Down, &step))
            return apply(view_row_, step_wrapping(view_row_, view_rows(), step));
        if (is_step(code, MenuCode::Left, MenuCode::Right, &step)) {
            if (view_row_ == kFpsRow) return apply(fps_value_, step_wrapping(fps_value_, 2, step));
            if (view_row_ == 0) return apply(view_, step_wrapping(view_, 2, step));
            return apply(view_point_, step_wrapping(view_point_, kViewPoints, step));
        }
        break;
    case OptionState::Device:
        // A vertical option over the three devices (method table 0x3E37D0).
        if (is_step(code, MenuCode::Up, MenuCode::Down, &step))
            return apply(device_, step_wrapping(device_, devices(), step));
        break;
    case OptionState::Pad:
        if (is_step(code, MenuCode::Up, MenuCode::Down, &step))
            return apply(pad_row_, step_wrapping(pad_row_, kPadRows, step));
        if (is_step(code, MenuCode::Left, MenuCode::Right, &step)) {
            int& v = pad_[static_cast<std::size_t>(pad_row_)];
            return apply(v, step_wrapping(v, 2, step));
        }
        break;
    case OptionState::Buttons: {
        // Pad 1's grid (0x214A90): up and down over the enabled rows, left and right over the buttons the row may
        // take (row navigators, 0x217270); both wrap and skip like the main menu's cursors.
        int& row = button_row_[0];
        if (is_step(code, MenuCode::Up, MenuCode::Down, &step)) {
            const CursorMove m = move_cursor(row_mask_, row, step);
            row = m.index;
            return {true, m.kind};
        }
        if (is_step(code, MenuCode::Left, MenuCode::Right, &step)) {
            int& v = buttons_[0][static_cast<std::size_t>(row)];
            const CursorMove m = move_cursor(row < 2 ? value_mask_first_ : value_mask_, v, step);
            v = m.index;
            check_redundant();
            return {true, m.kind};
        }
        break;
    }
    case OptionState::Keyboard:
        if (is_step(code, MenuCode::Up, MenuCode::Down, &step)) {
            const Move m = apply(key_row_, step_wrapping(key_row_, kKeyRows, step));
            key_first_row_ = std::clamp(key_first_row_, key_row_ - kKeyRowsShown + 1, key_row_);
            return m;
        }
        if (is_step(code, MenuCode::Left, MenuCode::Right, &step))
            return apply(key_slot_, step_wrapping(key_slot_, kKeysEach, step));
        break;
    case OptionState::Graphics:
        if (is_step(code, MenuCode::Up, MenuCode::Down, &step))
            return apply(graphics_row_, step_wrapping(graphics_row_, Graphics::kRows, step));
        if (graphics_ && is_step(code, MenuCode::Left, MenuCode::Right, &step)) {
            graphics_->step(static_cast<Graphics::Row>(graphics_row_), step, most_samples_);
            return {true, MoveKind::Moved};
        }
        break;
    case OptionState::Touch:
        if (is_step(code, MenuCode::Up, MenuCode::Down, &step))
            return apply(touch_row_, step_wrapping(touch_row_, TouchSettings::kRows, step));
        if (touch_ && is_step(code, MenuCode::Left, MenuCode::Right, &step)) {
            touch_->step(static_cast<TouchSettings::Row>(touch_row_), step);
            return {true, MoveKind::Moved};
        }
        break;
    case OptionState::DefaultAsk:
        // A vertical option (method table 0x3E37D0): up and down change YES / NO, wrapping.
        if (is_step(code, MenuCode::Up, MenuCode::Down, &step))
            return apply(dialog_cursor_, step_wrapping(dialog_cursor_, 2, step));
        break;
    default:
        // PLACEHOLDER: states 5 and 7 (Driving Force) aren't written yet (frontend.md §6.9); they are never entered.
        break;
    }
    return {};
}

void OptionMenu::input(MenuCode code)
{
    requested_page_ = -1;
    requested_page_timer_ = false;
    if (waiting_for_key_) { // KEYBOARD: only bind_key goes on from here
        last_move_kind_ = 4;
        return;
    }
    // 0x293990: the navigators first, with their sound (kind 0, 1, 3 → menu sound 3; kind 2 → 4).
    const Move m = navigate(code);
    last_move_kind_ = m.handled ? static_cast<int>(m.kind) : 4;
    if (m.handled) play_menu_sound(m.kind == MoveKind::Stayed ? kMenuSoundRefused : kMenuSoundCursor);
    if (code == MenuCode::Back) play_menu_sound(kMenuSoundBack);
    // Then the live values (0x292CD0): this runs after the move's sound, so that sound still has the old SE volume.
    live_apply();
    if (code == MenuCode::R1) {
        // R1 DEFAULT, pad 1, in the states that show it (0x292800).
        if (state_ == OptionState::Game || state_ == OptionState::Sound || state_ == OptionState::Pad ||
            state_ == OptionState::Buttons || state_ == OptionState::View || state_ == OptionState::Keyboard ||
            state_ == OptionState::Graphics || state_ == OptionState::Touch) {
            // Pad 2's R1 (state 6 only) isn't read: ours has one menu pad. [PLACEHOLDER]
            restore_section();
            play_menu_sound(kMenuSoundConfirm);
        }
    } else if (code == MenuCode::Back) {
        back();
    } else if (code == MenuCode::Confirm) {
        confirm();
    }
}

void OptionMenu::bind_key(u32 key)
{
    if (!waiting_for_key_) return;
    waiting_for_key_ = false;
    if (key && keys_) keys_->bind(key_row_, key_slot_, key);
    play_menu_sound(key ? kMenuSoundConfirm : kMenuSoundBack);
}

void OptionMenu::live_apply()
{
    // 0x292CD0: in SOUND CONFIG the two volumes go to the settings every frame, so they are heard at once.
    if (state_ == OptionState::Sound) {
        config_.bgm_volume = static_cast<u8>(bgm_);
        config_.se_volume = static_cast<u8>(se_);
    }
}

void OptionMenu::restore_section()
{
    // 0x292800: the section's defaults go into the working copies; nothing is kept until a confirm.
    SystemConfig d = config_;
    switch (state_) {
    case OptionState::Game:
        d.reset_game_section();
        for (std::size_t r = 0; r < 9; ++r) game_[r] = game_byte(d.game_switches[r]);
        game_[9] = d.ca_sign;
        units_ = 0;
        break;
    case OptionState::Sound:
        d.reset_sound_section();
        bgm_ = d.bgm_volume;
        se_ = d.se_volume;
        window_ = d.window != 0 ? 1 : 0;
        last_move_kind_ = 0; // +0x1E8 = 0: the page redraws the sliders and restarts the frame pulse
        break;
    case OptionState::View:
        d.reset_view_section();
        view_ = d.view;
        view_point_ = d.view_point;
        fps_value_ = 1;
        break;
    case OptionState::Pad: {
        const PlayerControls defaults; // 0x157B40
        pad_[0] = game_byte(defaults.stick_accel);
        pad_[1] = game_byte(defaults.analog_buttons);
        break;
    }
    case OptionState::Buttons:
        // Pad 1's rows from the controller's default map.
        buttons_[0].fill(kButtonNone);
        load_button_map(0, PlayerControls::default_map(0));
        check_redundant();
        last_move_kind_ = 0; // the page redraws the buttons
        break;
    case OptionState::Keyboard:
        if (keys_) *keys_ = KeyBindings::defaults();
        break;
    case OptionState::Graphics:
        if (graphics_) *graphics_ = Graphics{};
        break;
    case OptionState::Touch:
        if (touch_) *touch_ = TouchSettings{};
        break;
    default:
        not_implemented("R1 DEFAULT of this state");
        break;
    }
}

void OptionMenu::request(OptionState s, bool entering)
{
    requested_ = s;
    entering_ = entering;
}

void OptionMenu::not_implemented(const char* what)
{
    TXRD2R_LOG_INFO("game option: %s isn't implemented yet", what);
}

void OptionMenu::back()
{
    confirmed_ = false; // +0x25C
    switch (state_) {
    case OptionState::DefaultAsk:
        dialog_cursor_ = 1; // back answers NO, and the question stays
        return;
    case OptionState::DefaultDone:
        // The history is popped down to (and including) the icon row's entry, without a state request; only a
        // confirm leaves the message.
        while (!history_.empty()) {
            const OptionState s = history_.back().state;
            history_.pop_back();
            if (s == OptionState::Icons) break;
        }
        return;
    case OptionState::Calibration: // ignored
        return;
    case OptionState::Icons: {
        // Leave the page for the one the player came from, with the front end's timer.
        int page = from_page_;
        // PLACEHOLDER (no save data yet): coming from Conquest's pages 12 / 13 the original picks 12 or 13 from the
        // save state, and from Record Tour (33) the main menu when there is no Record Tour save. Without save data
        // that leaves 12 / 13 as they are and turns 33 into 15.
        if (page == kPageRecordTour) page = kPageMainMenu;
        if (page >= 0) {
            requested_page_ = page;
            requested_page_timer_ = true;
        }
        entering_ = true;
        return;
    }
    default:
        if (!history_.empty()) {
            const HistoryEntry e = history_.back();
            history_.pop_back();
            request(e.state, e.entering);
        } else {
            request(state_, false);
        }
        return;
    }
}

void OptionMenu::confirm()
{
    confirmed_ = true; // +0x25C
    OptionState target = state_;
    bool forward = true; // s0 in 0x293050: push the current state and go on; otherwise go back to `target`
    switch (state_) {
    case OptionState::Icons:
        switch (icon_) {
        case kGameConfig: target = OptionState::Game; break;
        case kSoundConfig: target = OptionState::Sound; break;
        case kViewConfig: target = OptionState::View; break;
        case kLoad:
        case kSave:
            // Page 1, without the timer. The original then also requests the icon row itself (no switch) and pushes it.
            requested_page_ = kPageSystemData;
            requested_page_timer_ = false;
            break;
        case kAllDefault: target = OptionState::DefaultAsk; break;
        case kButtonConfig: target = OptionState::Device; break;
        case kGraphicsIcon: target = OptionState::Graphics; break;
        default: break;
        }
        break;
    case OptionState::Game:
    case OptionState::Sound:
    case OptionState::View:
    case OptionState::Graphics: // whose changes are kept already
    case OptionState::Layout:
        forward = false; // back to the icon row, keeping the changes
        break;
    case OptionState::Touch:
        if (touch_row_ == TouchSettings::kLayout) target = OptionState::Layout;
        else forward = false;
        break;
    case OptionState::Device:
        if (device_ == kKeyboardDevice) {
            target = OptionState::Keyboard;
            break;
        }
        if (device_ == kTouchDevice) {
            target = OptionState::Touch;
            break;
        }
        if (device_ != 0) {
            // PLACEHOLDER: the Driving Force wheels (state 5, and state 6 for the Pro) aren't written yet. The
            // original plays the confirm sound and opens them; ours plays the sound and stays.
            not_implemented(device_ == 1 ? "Driving Force settings" : "Driving Force Pro buttons");
            play_menu_sound(kMenuSoundConfirm);
            return;
        }
        target = OptionState::Pad;
        break;
    case OptionState::Pad: target = OptionState::Buttons; break;
    case OptionState::Keyboard:
        waiting_for_key_ = true;
        play_menu_sound(kMenuSoundConfirm);
        return;
    case OptionState::Buttons:
        if (redundant_) {
            play_menu_sound(kMenuSoundRefused); // a button named twice: nothing happens
            return;
        }
        target = OptionState::Device; // back to the device list, keeping the changes
        forward = false;
        break;
    case OptionState::DefaultAsk:
        if (dialog_cursor_ == 0) target = OptionState::DefaultDone; // YES
        else forward = false;                                     // NO: back where the question came from
        break;
    case OptionState::DefaultDone:
        target = OptionState::Icons;
        forward = false;
        break;
    case OptionState::Calibration:
        return; // no sound either
    default:
        not_implemented("confirm in this state");
        return;
    }

    if (forward) {
        request(target, false);
        history_.push_back({state_, false});
    } else if (history_.empty()) {
        request(target, false);
    } else if (target == state_) {
        const HistoryEntry e = history_.back();
        history_.pop_back();
        request(e.state, e.entering);
    } else {
        HistoryEntry e = history_.back();
        while (!history_.empty() && history_.back().state != target) history_.pop_back();
        if (!history_.empty()) {
            e = history_.back();
            history_.pop_back();
        }
        request(target, e.entering);
    }
    play_menu_sound(kMenuSoundConfirm);
}

void OptionMenu::complete_switch()
{
    if (requested_ == state_) return;
    // 0x293380 with the state being left: a confirm keeps the changes, a back drops them.
    if (confirmed_) {
        switch (state_) {
        case OptionState::Game:
            for (std::size_t r = 0; r < 9; ++r) config_.game_switches[r] = game_setting(game_[r]);
            config_.ca_sign = static_cast<u8>(game_[9]);
            if (metric_) *metric_ = units_ == 1;
            break;
        case OptionState::Sound: config_.window = window_ == 1 ? 1 : 0; break;
        case OptionState::View:
            config_.view = static_cast<u8>(view_);
            config_.view_point = static_cast<u8>(view_point_);
            if (fps_) *fps_ = fps_value_ == 0;
            break;
        case OptionState::DefaultDone:
            config_.reset_to_defaults();
            if (metric_) *metric_ = false;
            if (fps_) *fps_ = false;
            if (graphics_) *graphics_ = Graphics{};
            if (touch_) *touch_ = TouchSettings{};
            break;
        case OptionState::Buttons: commit_buttons(); break;
        default: break;
        }
    } else if (state_ == OptionState::Sound) {
        // The volumes were changed live; back puts the ones from before the section back.
        config_.bgm_volume = static_cast<u8>(saved_bgm_);
        config_.se_volume = static_cast<u8>(saved_se_);
    }
    // Leaving the icon row: every section starts on its first row with the values from the settings.
    if (state_ == OptionState::Icons) load_working();
    // Leaving the device list (either way): the chosen device's values are loaded.
    if (state_ == OptionState::Device && device_ == 0) {
        pad_row_ = 0;
        pad_[0] = game_byte(config_.players[0].stick_accel);
        pad_[1] = game_byte(config_.players[0].analog_buttons);
        load_buttons();
    }
    if (requested_ == OptionState::Keyboard) key_row_ = key_first_row_ = key_slot_ = 0;
    if (requested_ == OptionState::Graphics) graphics_row_ = 0;
    if (requested_ == OptionState::Touch && state_ != OptionState::Layout) touch_row_ = 0;
    state_ = requested_;
}

} // namespace txrd2r

namespace txrd2r {

void OptionMenu::load_buttons()
{
    // 0x292490 for the controller: both grids on row 0, every row enabled, any button for rows 2..9 and anything
    // but L3 and R3 for ACCEL and BRAKE; then each controller's map.
    button_row_ = {0, 0};
    redundant_ = false;
    row_mask_ = 0x3FF;
    value_mask_ = 0x3FF;
    value_mask_first_ = 0x3FF & ~0x240u;
    for (int p = 0; p < 2; ++p) {
        buttons_[static_cast<std::size_t>(p)].fill(kButtonNone);
        load_button_map(p, config_.players[static_cast<std::size_t>(p)].maps[0]);
    }
    check_redundant();
}

void OptionMenu::load_button_map(int pad, const ButtonMap& map)
{
    // 0x292040 for buttons 6..15: the row of the function the button gives takes that button as its value.
    for (int b = 6; b < 16; ++b) {
        const int row = row_of_button(map[static_cast<std::size_t>(b)]);
        const int v = value_of_button(b);
        if (row >= 0 && v != kButtonNone)
            buttons_[static_cast<std::size_t>(pad)][static_cast<std::size_t>(row)] = v;
    }
}

void OptionMenu::check_redundant()
{
    redundant_ = false;
    for (const auto& rows : buttons_)
        for (int r = 0; r < kButtonRows; ++r) {
            if (!button_row_enabled(r) || rows[static_cast<std::size_t>(r)] == kButtonNone) continue;
            for (int k = 0; k < kButtonRows; ++k)
                if (k != r && rows[static_cast<std::size_t>(k)] == rows[static_cast<std::size_t>(r)]) redundant_ = true;
        }
}

void OptionMenu::commit_buttons()
{
    // 0x293380 for the controller, per player: each enabled row's button now gives the row's function, and no other
    // button gives it; then the two switches of state 4.
    for (std::size_t p = 0; p < 2; ++p) {
        PlayerControls& pc = config_.players[p];
        ButtonMap map = pc.maps[0];
        for (int r = 0; r < kButtonRows; ++r) {
            if (!button_row_enabled(r)) continue;
            const u8 function = kRowButton[static_cast<std::size_t>(r)];
            const u8 button = kValueButton[static_cast<std::size_t>(buttons_[p][static_cast<std::size_t>(r)])];
            if (button < 16) map[button] = function;
            for (std::size_t b = 0; b < 16; ++b)
                if (b != button && map[b] == function) map[b] = kNoButton;
        }
        pc.maps[0] = map;
        pc.stick_accel = game_setting(pad_[0]);
        pc.analog_buttons = game_setting(pad_[1]);
    }
}

} // namespace txrd2r
